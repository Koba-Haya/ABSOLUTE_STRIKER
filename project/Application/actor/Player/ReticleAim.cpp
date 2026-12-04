#include "ReticleAim.h"
#include "AbsoluteEngine/scene/ColliderComponent.h"
#include "AbsoluteEngine/scene/GameObject.h"
#include "AbsoluteEngine/scene/ISceneQuery.h"
#include "AbsoluteEngine/scene/IScreenView.h"
#include "Application/occlusion/OcclusionWorld.h"
#include "LockOnTarget.h"
#include "Method.h" // Multiply, Inverse
#include "Application/ScreenSize.h"
#include <algorithm>
#include <cmath>

namespace {
// 当たり判定の外側にも持たせる、照準の余裕(カメラから見た角度。ラジアン)。
// 角度で持つので、画面上の余裕は奥行きによらず同じになる(約 20 ピクセル)
constexpr float kAimAssistAngle = 0.012f;

// 対象の当たり判定の半径。球はその半径、箱はいちばん長い半幅を使う
float TargetRadius(const AbsoluteEngine::ColliderComponent::Settings& settings) {
  if (settings.type == AbsoluteEngine::ColliderComponent::Type::AABB) {
    return (std::max)({settings.size.x, settings.size.y, settings.size.z});
  }
  return settings.radius;
}
} // namespace

namespace ReticleAim {

float AimDistance(const AbsoluteEngine::ISceneQuery& query, const Vector3& eye, const Vector3& rayDir,
                  float defaultDistance, float minDistance, float maxDistance) {
  float nearest = maxDistance;
  bool found = false;

  for (const auto& obj : query.Objects()) {
    if (!obj || !LockOnTarget::IsTargetTag(obj->GetTag()) || !LockOnTarget::IsAlive(*obj)) continue;
    const auto* collider = obj->GetComponent<AbsoluteEngine::ColliderComponent>();
    if (!collider || !collider->GetShape()) continue;

    // 対象の中心を、レイに沿った奥行きと、レイからの離れに分ける
    const Vector3 center = collider->GetCollisionPlacement().center;
    const Vector3 toTarget = {center.x - eye.x, center.y - eye.y, center.z - eye.z};
    const float depth = toTarget.x * rayDir.x + toTarget.y * rayDir.y + toTarget.z * rayDir.z;
    if (depth < minDistance || depth > nearest) continue;

    const Vector3 offset = {toTarget.x - rayDir.x * depth, toTarget.y - rayDir.y * depth, toTarget.z - rayDir.z * depth};
    const float reach = TargetRadius(collider->GetSettings()) + depth * kAimAssistAngle;
    if (offset.x * offset.x + offset.y * offset.y + offset.z * offset.z > reach * reach) continue;

    // 島の陰の対象には、照準を合わせない。距離の判定を通ったものだけに行い、問い合わせを減らす
    if (OcclusionWorld::GetInstance().IsSegmentBlocked(eye, center, OccluderKind::kIsland)) continue;

    nearest = depth;
    found = true;
  }

  return found ? nearest : defaultDistance;
}

Vector3 CursorRayDirection(const AbsoluteEngine::IScreenView& screen, const Vector2& cursorPos) {
  // カーソルのスクリーン座標 → NDC
  const float ndcX = (cursorPos.x / ScreenSize::kWidth)  * 2.0f - 1.0f;
  const float ndcY = 1.0f - (cursorPos.y / ScreenSize::kHeight) * 2.0f;

  const Matrix4x4 invVp = Inverse(Multiply(screen.GetViewMatrix(), screen.GetProjectionMatrix()));

  // NDC → ワールド座標
  auto unproject = [&](float z) -> Vector3 {
    const float w = ndcX * invVp.m[0][3] + ndcY * invVp.m[1][3] + z * invVp.m[2][3] + invVp.m[3][3];
    return {
      (ndcX * invVp.m[0][0] + ndcY * invVp.m[1][0] + z * invVp.m[2][0] + invVp.m[3][0]) / w,
      (ndcX * invVp.m[0][1] + ndcY * invVp.m[1][1] + z * invVp.m[2][1] + invVp.m[3][1]) / w,
      (ndcX * invVp.m[0][2] + ndcY * invVp.m[1][2] + z * invVp.m[2][2] + invVp.m[3][2]) / w
    };
  };

  const Vector3 nearPoint = unproject(0.0f);
  const Vector3 farPoint  = unproject(1.0f);
  Vector3 dir = { farPoint.x - nearPoint.x, farPoint.y - nearPoint.y, farPoint.z - nearPoint.z };

  const float len = std::sqrt(dir.x * dir.x + dir.y * dir.y + dir.z * dir.z);
  if (len <= 0.0001f) {
    return screen.GetForward();
  }
  return { dir.x / len, dir.y / len, dir.z / len };
}

} // namespace ReticleAim
