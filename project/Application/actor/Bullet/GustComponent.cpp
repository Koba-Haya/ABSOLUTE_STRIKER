#include "GustComponent.h"

#include <algorithm>
#include <cmath>

#include "AbsoluteEngine/scene/ColliderComponent.h"
#include "AbsoluteEngine/scene/GameObject.h"
#include "AbsoluteEngine/scene/IScreenView.h"
#include "Application/occlusion/OcclusionWorld.h"

namespace {
// 雲を晴らす場所を記録する間隔(ワールドで進んだ距離)。毎フレーム記録すると、フレームの速さで削れる量が変わるため、距離で区切る
constexpr float kStampSpacing = 2.0f;
// 通り道の 1 点に、重なって当たる長さの目安(半径に対する倍率)。1 回分の威力は、この長さを通り過ぎる間の回数で割る
constexpr float kStampCoverage = 1.5f;
// 散って消えるまでの秒
constexpr float kFadeSeconds = 0.6f;
// 雲を抜けたあと、巻き込んだ雲が離れきるまでの秒
constexpr float kCloudCarrySeconds = 0.7f;

float Lerp(float a, float b, float t) { return a + (b - a) * t; }

// ワールドの向きを、カメラの右、上、前の成分に分ける
Vector3 ToViewAxes(const AbsoluteEngine::IScreenView &view, const Vector3 &world) {
  const Vector3 right = view.GetRight();
  const Vector3 up = view.GetActualUp();
  const Vector3 forward = view.GetForward();
  return {world.x * right.x + world.y * right.y + world.z * right.z, world.x * up.x + world.y * up.y + world.z * up.z,
          world.x * forward.x + world.y * forward.y + world.z * forward.z};
}

// カメラの右、上、前の成分を、いまのカメラの向きでワールドの向きに戻す
Vector3 ToWorldAxes(const AbsoluteEngine::IScreenView &view, const Vector3 &local) {
  const Vector3 right = view.GetRight();
  const Vector3 up = view.GetActualUp();
  const Vector3 forward = view.GetForward();
  return {right.x * local.x + up.x * local.y + forward.x * local.z, right.y * local.x + up.y * local.y + forward.y * local.z,
          right.z * local.x + up.z * local.y + forward.z * local.z};
}
} // namespace

GustComponent::GustComponent(const GustSettings &settings, const AbsoluteEngine::IScreenView &view)
    : view_(view), settings_(settings), radius_(settings.startRadius) {}

void GustComponent::Launch(const Vector3 &direction) {
  if (!GetOwner() || !view_.HasCamera()) return;
  const Vector3 eye = view_.GetEye();
  const Vector3 position = GetOwner()->GetTransform().translate;
  // カメラから見た座標で持つ。レールを進む画面の上で、撃った瞬間の照準へまっすぐ飛んで見えるようにするため
  localPosition_ = ToViewAxes(view_, {position.x - eye.x, position.y - eye.y, position.z - eye.z});
  localDirection_ = ToViewAxes(view_, direction);
}

void GustComponent::Update(float deltaTime) {
  if (!GetOwner() || !view_.HasCamera()) return;
  age_ += deltaTime;
  cloudCarry_ = (std::max)(cloudCarry_ - deltaTime / kCloudCarrySeconds, 0.0f);

  if (ending_) {
    fade_ += deltaTime / kFadeSeconds;
    if (fade_ >= 1.0f) GetOwner()->Destroy();
    return;
  }

  // カメラから見て、まっすぐ進む。射程の終わりは越えない
  const float step = (std::min)(settings_.speed * deltaTime, settings_.range - travelled_);
  travelled_ += step;
  localPosition_ = {localPosition_.x + localDirection_.x * step, localPosition_.y + localDirection_.y * step,
                    localPosition_.z + localDirection_.z * step};
  const Vector3 previous = GetOwner()->GetTransform().translate;
  const Vector3 offset = ToWorldAxes(view_, localPosition_);
  const Vector3 eye = view_.GetEye();
  const Vector3 current{eye.x + offset.x, eye.y + offset.y, eye.z + offset.z};
  GetOwner()->SetPosition(current);

  // 島は通り抜けない
  if (OcclusionWorld::GetInstance().IsSegmentBlocked(previous, current, OccluderKind::kIsland)) {
    GetOwner()->SetPosition(previous); // 島の中ではなく、手前で散る
    End_();
    return;
  }

  // 進むほど広がり、威力は下がる。当たり判定の球も合わせて広げる
  const float progress = travelled_ / settings_.range;
  radius_ = Lerp(settings_.startRadius, settings_.endRadius, progress);
  if (auto *collider = GetOwner()->GetComponent<AbsoluteEngine::ColliderComponent>()) {
    AbsoluteEngine::ColliderComponent::Settings shape = collider->GetSettings();
    shape.radius = radius_;
    collider->SetSettings(shape);
  }

  // このフレームに通った線の上に、一定の間隔で、雲を晴らす場所を記録する
  const Vector3 moved{current.x - previous.x, current.y - previous.y, current.z - previous.z};
  const float length = std::sqrt(moved.x * moved.x + moved.y * moved.y + moved.z * moved.z);
  if (deltaTime > 0.0f) {
    worldVelocity_ = {moved.x / deltaTime, moved.y / deltaTime, moved.z / deltaTime};
  }
  const float power = Lerp(settings_.startPower, settings_.endPower, progress) * kStampSpacing / (radius_ * kStampCoverage);
  for (float at = kStampSpacing - sinceStamp_; at <= length; at += kStampSpacing) {
    const float t = at / length;
    stamps_.push_back({{previous.x + moved.x * t, previous.y + moved.y * t, previous.z + moved.z * t}, radius_, power});
  }
  sinceStamp_ = std::fmod(sinceStamp_ + length, kStampSpacing);

  if (travelled_ >= settings_.range) {
    End_();
  }
}

void GustComponent::End_() {
  ending_ = true;
  if (auto *collider = GetOwner()->GetComponent<AbsoluteEngine::ColliderComponent>()) {
    AbsoluteEngine::ColliderComponent::Settings shape = collider->GetSettings();
    shape.type = AbsoluteEngine::ColliderComponent::Type::None;
    collider->SetSettings(shape);
  }
}

bool GustComponent::TryHit(const AbsoluteEngine::GameObject *victim) {
  if (std::find(hitVictims_.begin(), hitVictims_.end(), victim) != hitVictims_.end()) return false;
  hitVictims_.push_back(victim);
  return true;
}

std::vector<GustComponent::ClearStamp> GustComponent::ConsumeClearStamps() {
  std::vector<ClearStamp> result;
  result.swap(stamps_);
  return result;
}
