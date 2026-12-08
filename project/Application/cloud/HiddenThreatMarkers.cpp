#include "HiddenThreatMarkers.h"

#include "AbsoluteEngine/graphics/primitive/ArcRing.h"
#include "AbsoluteEngine/graphics/Renderer.h"
#include "AbsoluteEngine/scene/GameObject.h"
#include "AbsoluteEngine/scene/ModelComponent.h"
#include "Application/actor/Bullet/BulletComponent.h"
#include "Application/actor/Bullet/BulletTag.h"
#include "Application/actor/Player/LockOnTarget.h"
#include "Application/occlusion/OcclusionWorld.h"

namespace {
// 1 フレームに出す目印の上限
constexpr size_t kMaxMarkers = 32;
// 隠れた敵は、自機からこの距離以内に来たら目印を出す(ユニット)
constexpr float kNearEnemyDistance = 30.0f;
// 通常の敵のタグ(敵のプレハブと同じ文字)
constexpr const char *kEnemyTag = "Enemy";

// 目印の見た目(赤い光の点。大きさはワールドの板の半分の長さ)
constexpr float kQuadWorldRadius = 1.6f;
constexpr float kDiscRadius = 0.35f; // 板の半分を 1 とした割合
constexpr float kEdgeSoftness = 0.5f;
constexpr float kHaloStrength = 0.8f;
constexpr float kHaloWidth = 0.4f;
constexpr Vector4 kEdgeColor{1.0f, 0.12f, 0.08f, 0.9f};
constexpr Vector4 kCoreColor{1.0f, 0.75f, 0.55f, 1.0f};

// 雲に隠れていて、島には隠れていないか(島の陰のものは当たらないので、知らせない)
bool IsHiddenOnlyByCloud(const Vector3 &eye, const Vector3 &position) {
  const OcclusionWorld &world = OcclusionWorld::GetInstance();
  return world.IsSegmentBlocked(eye, position, OccluderKind::kCloud) &&
         !world.IsSegmentBlocked(eye, position, OccluderKind::kIsland);
}

// 当たると危ないものか(敵の弾か、自機の近くの敵)
bool IsThreat(AbsoluteEngine::GameObject &object, const AbsoluteEngine::GameObject *player) {
  if (object.GetTag() == BulletTag::kEnemy) {
    const auto *bullet = object.GetComponent<BulletComponent>();
    return bullet && bullet->IsActive() && object.GetComponent<AbsoluteEngine::ModelComponent>();
  }
  if (object.GetTag() != kEnemyTag || !player || !LockOnTarget::IsAlive(object)) {
    return false;
  }
  const Vector3 &a = object.GetTransform().translate;
  const Vector3 &b = player->GetTransform().translate;
  const float dx = a.x - b.x;
  const float dy = a.y - b.y;
  const float dz = a.z - b.z;
  return dx * dx + dy * dy + dz * dz <= kNearEnemyDistance * kNearEnemyDistance;
}
} // namespace

HiddenThreatMarkers::HiddenThreatMarkers() = default;
HiddenThreatMarkers::~HiddenThreatMarkers() = default;

void HiddenThreatMarkers::Draw(Renderer *renderer, const std::vector<std::shared_ptr<AbsoluteEngine::GameObject>> &objects,
                               const Vector3 &eye, const AbsoluteEngine::GameObject *player) {
  if (!renderer || initializeFailed_) {
    return;
  }
  size_t count = 0;
  for (const auto &object : objects) {
    if (count >= kMaxMarkers) {
      break;
    }
    if (!object || !IsThreat(*object, player)) {
      continue;
    }
    const Vector3 position = object->GetTransform().translate;
    if (IsHiddenOnlyByCloud(eye, position) && DrawMarker_(renderer, count, position)) {
      ++count;
    }
  }
}

bool HiddenThreatMarkers::DrawMarker_(Renderer *renderer, size_t index, const Vector3 &position) {
  if (index >= rings_.size()) {
    auto ring = std::make_unique<ArcRing>();
    if (!renderer->InitializeArcRing(*ring)) {
      initializeFailed_ = true; // 目印が出ないだけで、ゲームは続ける
      return false;
    }
    rings_.push_back(std::move(ring));
  }
  ArcRing &ring = *rings_[index];

  // 内側の半径を負にして、切れ目なしの帯にすると、中心が最も濃い円盤になる(ボスの弾の芯と同じ作り方)
  ArcRing::Params params;
  params.innerRadius = -kDiscRadius;
  params.outerRadius = kDiscRadius;
  params.arcCount = 1;
  params.gapRatio = 0.0f;
  params.edgeSoftness = kEdgeSoftness;
  params.haloStrength = kHaloStrength;
  params.haloWidth = kHaloWidth;
  params.edgeColor = kEdgeColor;
  params.coreColor = kCoreColor;
  ring.SetParams(params);
  ring.SetBillboardTransform(position, kQuadWorldRadius, renderer->GetViewMatrix(), renderer->GetProjectionMatrix());
  renderer->DrawArcRing(&ring);
  return true;
}
