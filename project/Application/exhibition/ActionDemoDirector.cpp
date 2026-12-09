#include "ActionDemoDirector.h"

#include <algorithm>
#include <cmath>
#include <optional>

#include "AbsoluteEngine/scene/ComponentDeps.h"
#include "AbsoluteEngine/scene/GameObject.h"
#include "AbsoluteEngine/scene/IScreenView.h"
#include "AbsoluteEngine/scene/ISpawner.h"
#include "AbsoluteEngine/scene/SceneSerializer.h"
#include "AbsoluteEngine/scene/timeline/PrefabRegistry.h"
#include "Application/ScreenSize.h"
#include "Application/actor/Player/LockOnTarget.h"
#include "Application/camera/RailCameraComponent.h"
#include "Application/cloud/StageClouds.h"
#include "Logger.h"
#include "Method.h"

namespace {
constexpr float kFollowRate = 0.12f;     // 照準が、1 フレームに行き先との差のどれだけ動くか
constexpr float kMaxCursorStep = 22.0f;  // 照準が 1 フレームに動く距離の上限(画素)
constexpr float kSweepSeconds = 0.65f;   // ロックオンで、敵 1 体をなぞる時間
constexpr float kMinClipW = 0.001f;

// 世界の点を画面座標にする。カメラの後ろは空
std::optional<Vector2> Project(const AbsoluteEngine::IScreenView &screen, const Vector3 &p) {
  const Matrix4x4 vp = Multiply(screen.GetViewMatrix(), screen.GetProjectionMatrix());
  const float w = p.x * vp.m[0][3] + p.y * vp.m[1][3] + p.z * vp.m[2][3] + vp.m[3][3];
  if (w <= kMinClipW) {
    return std::nullopt;
  }
  const float x = (p.x * vp.m[0][0] + p.y * vp.m[1][0] + p.z * vp.m[2][0] + vp.m[3][0]) / w;
  const float y = (p.x * vp.m[0][1] + p.y * vp.m[1][1] + p.z * vp.m[2][1] + vp.m[3][1]) / w;
  return Vector2{(x + 1.0f) * 0.5f * ScreenSize::kWidth, (1.0f - y) * 0.5f * ScreenSize::kHeight};
}
} // namespace

void ActionDemoDirector::Reset() {
  step_ = 0;
  stepTime_ = 0.0f;
  entered_ = false;
  target_ = {ScreenSize::kWidth * 0.5f, ScreenSize::kHeight * 0.5f};
  fireHeld_ = false;
  fireReleased_ = false;
  spawned_.clear();
}

void ActionDemoDirector::EnterStep_(const AbsoluteEngine::ComponentDeps &deps, RailCameraComponent &rail) {
  rail.SetSpeed(ActionDemoScript::kSteps[step_].railSpeed);
  const float distance = rail.GetProgress() * rail.GetTotalLength();
  for (const ActionDemoScript::Spawn &spawn : ActionDemoScript::kSpawns) {
    if (spawn.step != step_ || !deps.spawner) {
      continue;
    }
    const std::string path = AbsoluteEngine::PrefabRegistry::GetInstance().ResolveId(spawn.prefabId);
    auto enemy = path.empty() ? nullptr : AbsoluteEngine::SceneSerializer::LoadPrefab(path, deps);
    if (!enemy) {
      Logger::GetInstance().Log("[ActionDemo] cannot load prefab: %s", spawn.prefabId);
      continue;
    }
    const AbsoluteEngine::RailFrame frame = rail.GetRailFrame(distance + spawn.ahead);
    enemy->SetPosition({frame.position.x + frame.right.x * spawn.lateral,
                        frame.position.y + frame.right.y * spawn.lateral + spawn.vertical,
                        frame.position.z + frame.right.z * spawn.lateral});
    deps.spawner->Spawn(enemy);
    spawned_.push_back(enemy);
  }
}

void ActionDemoDirector::Update(float deltaTime, const AbsoluteEngine::ComponentDeps &deps, RailCameraComponent &rail,
                                const StageClouds &clouds) {
  if (IsFinished()) {
    fireHeld_ = false;
    return;
  }
  if (!entered_) {
    entered_ = true;
    EnterStep_(deps, rail);
  }
  UpdateTarget_(deps, clouds);

  const ActionDemoScript::Step &step = ActionDemoScript::kSteps[step_];
  const bool held = step.pressAt >= 0.0f && stepTime_ >= step.pressAt && stepTime_ < step.releaseAt;
  if (fireHeld_ && !held) {
    fireReleased_ = true;
  }
  fireHeld_ = held;

  stepTime_ += deltaTime;
  if (stepTime_ >= step.seconds) {
    stepTime_ = 0.0f;
    entered_ = false;
    ++step_;
  }
}

void ActionDemoDirector::UpdateTarget_(const AbsoluteEngine::ComponentDeps &deps, const StageClouds &clouds) {
  if (!deps.screen || !deps.screen->HasCamera()) {
    return;
  }
  const ActionDemoScript::Step &step = ActionDemoScript::kSteps[step_];
  if (step.aim == ActionDemoScript::Aim::Point) {
    target_ = {step.point.x * ScreenSize::kWidth, step.point.y * ScreenSize::kHeight};
    return;
  }
  if (step.aim == ActionDemoScript::Aim::Cloud) {
    // 配置の最初の雲が、敵を隠す雲
    if (!clouds.GetVolumes().empty()) {
      if (const auto point = Project(*deps.screen, clouds.GetVolumes().front().GetCenter())) {
        target_ = *point;
      }
    }
    return;
  }

  // 生きていて、カメラの前にいる敵の画面位置を集める
  std::vector<Vector2> points;
  for (const auto &weak : spawned_) {
    const auto enemy = weak.lock();
    if (!enemy || !LockOnTarget::IsAlive(*enemy)) {
      continue;
    }
    if (const auto point = Project(*deps.screen, enemy->GetTransform().translate)) {
      points.push_back(*point);
    }
  }
  if (points.empty()) {
    return;
  }
  if (step.aim == ActionDemoScript::Aim::SweepAll) {
    const size_t index = static_cast<size_t>((std::max)(stepTime_ - step.pressAt, 0.0f) / kSweepSeconds);
    target_ = points[index % points.size()];
  } else {
    target_ = points.front(); // 出した順(左の敵から)
  }
}

PlayerInputState ActionDemoDirector::Poll(const Vector2 &cursorPos) {
  PlayerInputState state;
  Vector2 delta{(target_.x - cursorPos.x) * kFollowRate, (target_.y - cursorPos.y) * kFollowRate};
  const float length = std::sqrt(delta.x * delta.x + delta.y * delta.y);
  if (length > kMaxCursorStep) {
    delta = {delta.x * kMaxCursorStep / length, delta.y * kMaxCursorStep / length};
  }
  state.mouseDelta = delta;
  state.fireHeld = fireHeld_;
  state.fireReleased = fireReleased_;
  fireReleased_ = false;
  return state;
}
