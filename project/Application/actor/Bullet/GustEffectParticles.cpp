#include "GustEffectParticles.h"

#include "AbsoluteEngine/graphics/particle/ParticleManager.h"

namespace GustEffectParticles {
namespace {
void EnsureGroup(const char *name, const char *texturePath, uint32_t maxInstances) {
  auto *particles = ParticleManager::GetInstance();
  if (!particles->HasParticleGroup(name)) {
    particles->CreateParticleGroup(name, texturePath, maxInstances, /*softAlpha=*/true, /*afterClouds=*/true);
  }
}
} // namespace

void EnsureGroups() {
  EnsureGroup(kSmokeGroupName, kSmokeTexturePath, kSmokeMaxInstances);
  EnsureGroup(kSparkGroupName, kSparkTexturePath, kSparkMaxInstances);
}
} // namespace GustEffectParticles
