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
constexpr float kMinClipW = 0.001f; // これ以下はカメラの後ろとみなす
} // namespace

namespace ReticleAim {

float TargetRadius(const AbsoluteEngine::GameObject& target) {
  const auto* collider = target.GetComponent<AbsoluteEngine::ColliderComponent>();
  if (!collider) return 0.0f;
  const auto& settings = collider->GetSettings();
  if (settings.type == AbsoluteEngine::ColliderComponent::Type::AABB) {
    return (std::max)({settings.size.x, settings.size.y, settings.size.z});
  }
  return settings.radius;
}

float ScreenRadius(const AbsoluteEngine::IScreenView& screen, const Vector3& center, float worldRadius) {
  const Matrix4x4 projection = screen.GetProjectionMatrix();
  const Matrix4x4 vp = Multiply(screen.GetViewMatrix(), projection);
  const float w = center.x * vp.m[0][3] + center.y * vp.m[1][3] + center.z * vp.m[2][3] + vp.m[3][3];
  if (w <= kMinClipW) return 0.0f;
  // 射影行列の縦の倍率と奥行きから、画面の高さの半分を基準にした大きさにする
  return worldRadius * projection.m[1][1] / w * ScreenSize::kHeight * 0.5f;
}

std::optional<AimTarget> FindTarget(const AbsoluteEngine::ISceneQuery& query, const Vector3& eye, const Vector3& rayDir,
                                 float minDistance, float maxDistance) {
  float nearest = maxDistance;
  std::optional<AimTarget> found;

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
    const float reach = TargetRadius(*obj) + depth * kAimAssistAngle;
    if (offset.x * offset.x + offset.y * offset.y + offset.z * offset.z > reach * reach) continue;

    // 島や雲の陰の対象には、照準を合わせない(隠れた敵の位置が、レティクルで分からないように)。
    // 距離の判定を通ったものだけに行い、問い合わせを減らす
    if (OcclusionWorld::GetInstance().IsBodyBlocked(eye, center, TargetRadius(*obj), OccluderKind::kAll)) continue;

    nearest = depth;
    found = AimTarget{depth, center, TargetRadius(*obj)};
  }

  return found;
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
