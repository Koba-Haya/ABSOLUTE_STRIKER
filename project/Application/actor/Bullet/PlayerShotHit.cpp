#include "PlayerShotHit.h"

#include "AbsoluteEngine/scene/GameObject.h"
#include "GustComponent.h"
#include "HomingBulletComponent.h"

namespace {
constexpr int kGustDamage = 1;
constexpr int kLockShotDamage = 2; // 通常の敵(体力 2)を 1 発で倒せる
} // namespace

namespace PlayerShotHit {

int Damage(AbsoluteEngine::GameObject &shot) {
  return shot.GetComponent<GustComponent>() ? kGustDamage : kLockShotDamage;
}

bool TryHit(AbsoluteEngine::GameObject &shot, const AbsoluteEngine::GameObject *victim) {
  if (auto *gust = shot.GetComponent<GustComponent>()) {
    return gust->TryHit(victim);
  }
  return HomingBulletComponent::CanHit(shot, victim);
}

} // namespace PlayerShotHit
