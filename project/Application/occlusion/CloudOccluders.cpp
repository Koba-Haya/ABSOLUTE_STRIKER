#include "CloudOccluders.h"

#include <algorithm>
#include <cmath>

#include "Application/cloud/StageClouds.h"
#include "Method.h"

namespace {
// 体を調べる点: 中心と、その周りの輪の上の点
constexpr int kRingPointCount = 8;
constexpr float kRingRadiusRatio = 0.7f; // 輪の半径(体の半径に対する割合。端すぎると、当たりの球の外側ばかりになる)
constexpr float kTwoPi = 6.2831853f;
// 光の割合のしきい値の下限(0 に近いと、厚みの上限が大きくなりすぎる)
constexpr float kMinLight = 0.001f;
} // namespace

float CloudOccluders::LightAlong(const Vector3 &from, const Vector3 &to) const {
  // しきい値を下回ることが分かれば十分なので、そこで打ち切る
  const float stopAt = -std::log((std::max)(minVisibleLight_, kMinLight));
  return std::exp(-clouds_.OpticalDepthAlong(from, to, stopAt));
}

bool CloudOccluders::IsSegmentBlocked(const Vector3 &from, const Vector3 &to) const {
  return LightAlong(from, to) < minVisibleLight_;
}

bool CloudOccluders::IsBodyBlocked(const Vector3 &from, const Vector3 &center, float radius) const {
  // from から見て、体を正面に向いた円とみなし、その上の点を調べる
  const Vector3 forward = Normalize({center.x - from.x, center.y - from.y, center.z - from.z});
  const Vector3 right = Normalize({forward.z, 0.0f, -forward.x});
  const Vector3 up{forward.y * right.z - forward.z * right.y, forward.z * right.x - forward.x * right.z,
                   forward.x * right.y - forward.y * right.x};

  int visible = IsSegmentBlocked(from, center) ? 0 : 1;
  const float ring = radius * kRingRadiusRatio;
  for (int i = 0; i < kRingPointCount; ++i) {
    const float angle = kTwoPi * static_cast<float>(i) / kRingPointCount;
    const float x = std::cos(angle) * ring;
    const float y = std::sin(angle) * ring;
    const Vector3 point{center.x + right.x * x + up.x * y, center.y + right.y * x + up.y * y,
                        center.z + right.z * x + up.z * y};
    visible += IsSegmentBlocked(from, point) ? 0 : 1;
  }
  return static_cast<float>(visible) / (kRingPointCount + 1) < requiredBodyRatio_;
}
