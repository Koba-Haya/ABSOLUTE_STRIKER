#include "LockMarkSources.h"
#include "AbsoluteEngine/scene/GameObject.h"
#include "AbsoluteEngine/scene/ISceneQuery.h"
#include "AbsoluteEngine/scene/IScreenView.h"
#include "Application/ScreenSize.h"
#include "Application/actor/Bullet/HomingBulletComponent.h"
#include "Application/actor/Player/LockOnSystem.h"
#include "Application/actor/Player/LockOnTarget.h"
#include "Application/actor/Player/ReticleAim.h"
#include "Method.h" // Multiply

namespace {
constexpr float kMinClipW = 0.001f; // これ以下はカメラの後ろとみなす

// 相手を一覧へ足す。カメラの後ろは足さない。同じ相手は 1 つにまとめ、飛んでいる弾があれば shot を立てる
void AddSource(std::vector<LockMarkSource> &sources, const AbsoluteEngine::GameObject &target,
               const AbsoluteEngine::IScreenView &screen, const Matrix4x4 &vp, bool shot) {
  for (LockMarkSource &source : sources) {
    if (source.id == &target) {
      source.shot = source.shot || shot;
      return;
    }
  }
  const Vector3 p = target.GetTransform().translate;
  const float w = p.x * vp.m[0][3] + p.y * vp.m[1][3] + p.z * vp.m[2][3] + vp.m[3][3];
  if (w <= kMinClipW) return;
  const float ndcX = (p.x * vp.m[0][0] + p.y * vp.m[1][0] + p.z * vp.m[2][0] + vp.m[3][0]) / w;
  const float ndcY = (p.x * vp.m[0][1] + p.y * vp.m[1][1] + p.z * vp.m[2][1] + vp.m[3][1]) / w;
  sources.push_back({&target,
                     {(ndcX + 1.0f) * 0.5f * ScreenSize::kWidth, (1.0f - ndcY) * 0.5f * ScreenSize::kHeight},
                     ReticleAim::ScreenRadius(screen, p, ReticleAim::TargetRadius(target)),
                     shot});
}
} // namespace

std::vector<LockMarkSource> CollectLockMarkSources(const LockOnSystem &lockOn, const AbsoluteEngine::ISceneQuery &query,
                                                   const AbsoluteEngine::IScreenView &screen) {
  std::vector<LockMarkSource> sources;
  if (!screen.HasCamera()) return sources;
  const Matrix4x4 vp = Multiply(screen.GetViewMatrix(), screen.GetProjectionMatrix());

  for (const auto &weak : lockOn.GetLockedTargets()) {
    if (const auto target = weak.lock()) AddSource(sources, *target, screen, vp, false);
  }
  for (const auto &obj : query.Objects()) {
    if (!obj) continue;
    const auto *homing = obj->GetComponent<HomingBulletComponent>();
    if (!homing || !homing->IsActive()) continue;
    const auto target = homing->GetTarget().lock();
    if (target && LockOnTarget::IsAlive(*target)) AddSource(sources, *target, screen, vp, true);
  }
  return sources;
}
