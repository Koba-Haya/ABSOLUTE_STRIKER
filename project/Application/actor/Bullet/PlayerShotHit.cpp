#include "PlayerShotHit.h"

#include "AbsoluteEngine/scene/GameObject.h"
#include "GustComponent.h"
#include "HomingBulletComponent.h"

namespace PlayerShotHit {

bool TryHit(AbsoluteEngine::GameObject &shot, const AbsoluteEngine::GameObject *victim) {
  if (auto *gust = shot.GetComponent<GustComponent>()) {
    return gust->TryHit(victim);
  }
  return HomingBulletComponent::CanHit(shot, victim);
}

} // namespace PlayerShotHit
