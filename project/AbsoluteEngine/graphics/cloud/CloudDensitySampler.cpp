#include "CloudDensitySampler.h"

#include <algorithm>
#include <array>
#include <cmath>

#include "AbsoluteEngine/graphics/texture/CloudNoiseTextures.h"

namespace {
// ここから下の 6 つは、シェーダー(VolumeCloud.hlsli と CloudObjects.PS.hlsl)の同じ意味の定数と、同じ値にすること
constexpr float kFbmWeightA = 0.625f;
constexpr float kFbmWeightB = 0.25f;
constexpr float kFbmWeightC = 0.125f;
constexpr float kHardRemainingLow = 0.35f;
constexpr float kHardRemainingHigh = 0.65f;
constexpr float kHardShapeHigh = 0.18f;
constexpr float kDetailMotionRatio = 2.0f;
constexpr float kMinEdgeFade = 1.0e-3f;
constexpr float kMinRange = 1.0e-4f;

// 判定の歩幅(ユニット)。模様の周期(数ユニット)より細かくする
constexpr float kStepLength = 1.5f;
// 1 本の線分で扱う雲の数の上限
constexpr size_t kMaxHits = 8;

struct Hit {
  const CloudVolume *volume;
  float tNear; // 線分の始点からの距離
  float tFar;
};

float Saturate(float value) { return std::clamp(value, 0.0f, 1.0f); }
float Lerp(float a, float b, float t) { return a + (b - a) * t; }
float SmoothStep(float edge0, float edge1, float x) {
  const float t = Saturate((x - edge0) / (edge1 - edge0));
  return t * t * (3.0f - 2.0f * t);
}
float Remap(float v, float oldMin, float oldMax) { return (v - oldMin) / (std::max)(oldMax - oldMin, kMinRange); }
float Fbm(const std::array<float, 4> &value, int first) {
  return value[first] * kFbmWeightA + value[first + 1] * kFbmWeightB + value[first + 2] * kFbmWeightC;
}

// 模様を引く位置を、動き方に合わせてずらす(シェーダーの MovedPosition と同じ)
Vector3 MovedPosition(const CloudVolume &volume, const VolumeCloudSettings &look, float time, const Vector3 &local, float rate) {
  const CloudMotion &motion = look.motion;
  if (motion.style == CloudMotionStyle::Drift) {
    return {local.x - look.wind.x * time, local.y - look.wind.y * time, local.z - look.wind.z * time};
  }
  const float distance = motion.speed * rate * time;
  if (motion.style == CloudMotionStyle::Boil) {
    return {local.x, local.y - distance, local.z};
  }
  const float angle = distance / (std::max)(volume.GetHalfSize().x, volume.GetHalfSize().z);
  const float s = std::sin(angle);
  const float c = std::cos(angle);
  return {local.x * c - local.z * s, local.y, local.x * s + local.z * c};
}

Vector3 NoisePosition(const CloudVolume &volume, const Vector3 &moved, float scale) {
  const Vector3 &offset = volume.GetNoiseOffset();
  return {moved.x * scale + offset.x, moved.y * scale + offset.y, moved.z * scale + offset.z};
}

// 点 p の、雲 1 個の濃さ(シェーダーの CloudInstanceDensity と同じ)
float Density(const CloudVolume &volume, const VolumeCloudSettings &look, float time, const CloudNoiseTextures &noise,
              const Vector3 &p) {
  const Vector3 &center = volume.GetCenter();
  const Vector3 &half = volume.GetHalfSize();
  const Vector3 local{p.x - center.x, p.y - center.y, p.z - center.z};
  const float nx = local.x / half.x;
  const float ny = local.y / half.y;
  const float nz = local.z / half.z;
  const float radius = std::sqrt(nx * nx + ny * ny + nz * nz);
  const float fade = 1.0f - SmoothStep(1.0f - (std::max)(look.edgeFade, kMinEdgeFade), 1.0f, radius);
  if (fade <= 0.0f) {
    return 0.0f;
  }
  const float hardness = look.edge.style == CloudEdgeStyle::SharpLightRim ? look.edge.hardness : 0.0f;
  float remaining = volume.MaskValueAt(p);
  remaining = Lerp(remaining, SmoothStep(kHardRemainingLow, kHardRemainingHigh, remaining), hardness);
  if (remaining <= 0.0f) {
    return 0.0f;
  }

  const std::array<float, 4> shape = noise.GetShapeVolume().Sample(
      NoisePosition(volume, MovedPosition(volume, look, time, local, 1.0f), look.noiseScale));
  const float base = Saturate(Remap(shape[0], Fbm(shape, 1) - 1.0f, 1.0f));
  float density = Saturate(Remap(base * fade, look.threshold, 1.0f));
  if (density > 0.0f) {
    const Vector3 position = NoisePosition(volume, MovedPosition(volume, look, time, local, kDetailMotionRatio), look.noiseScale);
    const std::array<float, 4> detail = noise.GetDetailVolume().Sample(
        {position.x * look.detailScale, position.y * look.detailScale, position.z * look.detailScale});
    density = Saturate(Remap(density, Fbm(detail, 0) * look.erosion, 1.0f));
  }
  density = Lerp(density, SmoothStep(0.0f, kHardShapeHigh, density), hardness);
  return density * remaining * volume.GetDensityScale();
}

// 線分(from から単位ベクトル dir の向きに length)が、雲の楕円体を通る区間
bool Intersect(const CloudVolume &volume, const Vector3 &from, const Vector3 &dir, float length, Hit &hit) {
  const Vector3 &center = volume.GetCenter();
  const Vector3 &half = volume.GetHalfSize();
  const Vector3 o{(from.x - center.x) / half.x, (from.y - center.y) / half.y, (from.z - center.z) / half.z};
  const Vector3 d{dir.x / half.x, dir.y / half.y, dir.z / half.z};
  const float a = d.x * d.x + d.y * d.y + d.z * d.z;
  const float b = o.x * d.x + o.y * d.y + o.z * d.z;
  const float c = o.x * o.x + o.y * o.y + o.z * o.z - 1.0f;
  const float discriminant = b * b - a * c;
  if (discriminant <= 0.0f) {
    return false;
  }
  const float root = std::sqrt(discriminant);
  hit = {&volume, (std::max)((-b - root) / a, 0.0f), (std::min)((-b + root) / a, length)};
  return hit.tFar > hit.tNear;
}
} // namespace

namespace CloudDensitySampler {

float OpticalDepth(const std::vector<CloudVolume> &volumes, const VolumeCloudSettings &look, float time,
                   const CloudNoiseTextures &noise, const Vector3 &from, const Vector3 &to, float stopAt) {
  const Vector3 delta{to.x - from.x, to.y - from.y, to.z - from.z};
  const float length = std::sqrt(delta.x * delta.x + delta.y * delta.y + delta.z * delta.z);
  if (length <= kMinRange) {
    return 0.0f;
  }
  const Vector3 dir{delta.x / length, delta.y / length, delta.z / length};

  std::array<Hit, kMaxHits> hits{};
  size_t count = 0;
  float start = length;
  float end = 0.0f;
  for (const CloudVolume &volume : volumes) {
    Hit hit{};
    if (count < kMaxHits && Intersect(volume, from, dir, length, hit)) {
      hits[count++] = hit;
      start = (std::min)(start, hit.tNear);
      end = (std::max)(end, hit.tFar);
    }
  }

  float depth = 0.0f;
  for (float t = start; t < end && depth < stopAt; t += kStepLength) {
    const float step = (std::min)(kStepLength, end - t);
    const float middle = t + step * 0.5f;
    const Vector3 p{from.x + dir.x * middle, from.y + dir.y * middle, from.z + dir.z * middle};
    float density = 0.0f; // 重なる所は、濃い方の値(描画と同じ)
    for (size_t i = 0; i < count; ++i) {
      if (middle >= hits[i].tNear && middle <= hits[i].tFar) {
        density = (std::max)(density, Density(*hits[i].volume, look, time, noise, p));
      }
    }
    depth += density * look.density * step;
  }
  return depth;
}

} // namespace CloudDensitySampler
