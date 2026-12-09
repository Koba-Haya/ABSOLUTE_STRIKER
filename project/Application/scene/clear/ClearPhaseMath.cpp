#include "ClearPhaseMath.h"
#include "Easing.h"
#include <algorithm>

namespace ClearPhaseMath {

float Ratio(float elapsed, float length) {
  return length > 0.0f ? elapsed / length : 1.0f;
}

float SlowMotionScale(const ClearSettings &settings, float totalElapsed) {
  const float sinceStop = std::max(0.0f, totalElapsed - settings.hitStopSeconds);
  return settings.slowMotionScale * Easing::SmoothStep(Ratio(sinceStop, settings.slowMotionRampSeconds));
}

} // namespace ClearPhaseMath
