#include "DeathPhaseMath.h"
#include "Easing.h"
#include <algorithm>

namespace DeathPhaseMath {

float SlowMotionScale(const PlayerDeathSettings &settings, float totalElapsed) {
  const float sinceStop = std::max(0.0f, totalElapsed - settings.hitStopSeconds);
  const float ramp = settings.slowMotionRampSeconds > 0.0f ? sinceStop / settings.slowMotionRampSeconds : 1.0f;
  return settings.slowMotionScale * Easing::SmoothStep(ramp);
}

} // namespace DeathPhaseMath
