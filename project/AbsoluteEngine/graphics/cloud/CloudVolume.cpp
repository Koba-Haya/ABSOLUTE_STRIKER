#include "CloudVolume.h"

#include <algorithm>
#include <atomic>
#include <cmath>

namespace {

constexpr float kCarveCoreRatio = 0.5f;     // 穴の中心側の、弱まらずに減る範囲(半径に対する割合)
constexpr float kMinCarveRadius = 1.0e-3f;
constexpr float kMinEdgeFade = 1.0e-3f;     // シェーダーの kMinEdgeFade と同じ値
constexpr float kMinHalfSize = 1.0e-3f;
constexpr float kMinSegmentLength = 1.0e-4f;
constexpr float kStepPerCell = 0.5f;        // 線分の合計を取るときの刻み(いちばん小さいマスの辺に対する割合)

float SmoothStep(float edge0, float edge1, float x) {
  const float t = std::clamp((x - edge0) / (edge1 - edge0), 0.0f, 1.0f);
  return t * t * (3.0f - 2.0f * t);
}

size_t CellIndex(int32_t x, int32_t y, int32_t z) {
  return static_cast<size_t>(x) + static_cast<size_t>(kCloudMaskSizeX) * (static_cast<size_t>(y) + static_cast<size_t>(kCloudMaskSizeY) * z);
}

// 1 軸分の補間の位置。unit: 箱の中の位置(0 から 1)。size: その軸の分割数。
// マスの値は各マスの中心にあるとして、隣り合う 2 マスと混ぜ具合を返す。端の外側は、端のマスの値のまま
void AxisLerp(float unit, int32_t size, int32_t &low, int32_t &high, float &t) {
  const float texel = std::clamp(unit * size, 0.5f, size - 0.5f) - 0.5f;
  low = static_cast<int32_t>(texel);
  high = (std::min)(low + 1, size - 1);
  t = texel - low;
}

// 線分(origin + dir * t、t は 0 から 1)が、1 軸の範囲 [boxMin, boxMax] に入る t の区間で、[tNear, tFar] を狭める
bool ClipAxis(float origin, float dir, float boxMin, float boxMax, float &tNear, float &tFar) {
  if (std::abs(dir) < kMinSegmentLength) {
    return origin >= boxMin && origin <= boxMax;
  }
  float t0 = (boxMin - origin) / dir;
  float t1 = (boxMax - origin) / dir;
  if (t0 > t1) {
    std::swap(t0, t1);
  }
  tNear = (std::max)(tNear, t0);
  tFar = (std::min)(tFar, t1);
  return tNear < tFar;
}

} // namespace

float CloudVolume::MaskValueAt(const Vector3 &position) const {
  return SampleMask_({0.5f + (position.x - center_.x) / (2.0f * halfSize_.x),
                      0.5f + (position.y - center_.y) / (2.0f * halfSize_.y),
                      0.5f + (position.z - center_.z) / (2.0f * halfSize_.z)});
}

CloudVolume::CloudVolume(const Vector3 &center, const Vector3 &halfSize, const Vector3 &noiseOffset, float densityScale,
                         const CloudTone &tone)
    : center_(center),
      halfSize_{(std::max)(halfSize.x, kMinHalfSize), (std::max)(halfSize.y, kMinHalfSize), (std::max)(halfSize.z, kMinHalfSize)},
      noiseOffset_(noiseOffset), densityScale_(densityScale), tone_(tone) {
  Restore();
}

void CloudVolume::Touch_() {
  // 全部の雲で共通の通し番号。雲を作り直しても(シーンの切り替え)、前の雲と同じ版にならないようにする
  static std::atomic<uint64_t> nextStamp{0};
  stamp_ = ++nextStamp;
}

void CloudVolume::Restore() {
  cells_.fill(1.0f);
  Touch_();
}

bool CloudVolume::Carve(const Vector3 &position, float radius, float amount) {
  if (radius < kMinCarveRadius || amount <= 0.0f) {
    return false;
  }
  const Vector3 cellSize{2.0f * halfSize_.x / kCloudMaskSizeX, 2.0f * halfSize_.y / kCloudMaskSizeY,
                         2.0f * halfSize_.z / kCloudMaskSizeZ};
  const Vector3 boxMin{center_.x - halfSize_.x, center_.y - halfSize_.y, center_.z - halfSize_.z};

  bool changed = false;
  for (int32_t z = 0; z < kCloudMaskSizeZ; ++z) {
    const float dz = boxMin.z + (z + 0.5f) * cellSize.z - position.z;
    for (int32_t y = 0; y < kCloudMaskSizeY; ++y) {
      const float dy = boxMin.y + (y + 0.5f) * cellSize.y - position.y;
      for (int32_t x = 0; x < kCloudMaskSizeX; ++x) {
        const float dx = boxMin.x + (x + 0.5f) * cellSize.x - position.x;
        const float distance = std::sqrt(dx * dx + dy * dy + dz * dz);
        if (distance >= radius) {
          continue;
        }
        float &cell = cells_[CellIndex(x, y, z)];
        if (cell <= 0.0f) {
          continue;
        }
        const float falloff = 1.0f - SmoothStep(radius * kCarveCoreRatio, radius, distance);
        cell = (std::max)(cell - amount * falloff, 0.0f);
        changed = true;
      }
    }
  }
  if (changed) {
    Touch_();
  }
  return changed;
}

float CloudVolume::SampleMask_(const Vector3 &unit) const {
  int32_t x0, x1, y0, y1, z0, z1;
  float tx, ty, tz;
  AxisLerp(unit.x, kCloudMaskSizeX, x0, x1, tx);
  AxisLerp(unit.y, kCloudMaskSizeY, y0, y1, ty);
  AxisLerp(unit.z, kCloudMaskSizeZ, z0, z1, tz);

  const auto alongX = [&](int32_t y, int32_t z) { return std::lerp(cells_[CellIndex(x0, y, z)], cells_[CellIndex(x1, y, z)], tx); };
  const float front = std::lerp(alongX(y0, z0), alongX(y1, z0), ty);
  const float back = std::lerp(alongX(y0, z1), alongX(y1, z1), ty);
  return std::lerp(front, back, tz);
}

float CloudVolume::RemainingAt(const Vector3 &position, float edgeFade) const {
  // 箱の中心を 0、面を +-1 とした位置。楕円体の表面で長さが 1 になる
  const Vector3 n{(position.x - center_.x) / halfSize_.x, (position.y - center_.y) / halfSize_.y,
                  (position.z - center_.z) / halfSize_.z};
  const float radius = std::sqrt(n.x * n.x + n.y * n.y + n.z * n.z);
  const float fade = 1.0f - SmoothStep(1.0f - (std::max)(edgeFade, kMinEdgeFade), 1.0f, radius);
  if (fade <= 0.0f) {
    return 0.0f;
  }
  return fade * SampleMask_({n.x * 0.5f + 0.5f, n.y * 0.5f + 0.5f, n.z * 0.5f + 0.5f});
}

float CloudVolume::RemainingAlong(const Vector3 &from, const Vector3 &to, float edgeFade) const {
  const Vector3 dir{to.x - from.x, to.y - from.y, to.z - from.z};
  const float length = std::sqrt(dir.x * dir.x + dir.y * dir.y + dir.z * dir.z);
  if (length < kMinSegmentLength) {
    return 0.0f;
  }
  // 箱に入っている区間だけを調べる
  float tNear = 0.0f;
  float tFar = 1.0f;
  if (!ClipAxis(from.x, dir.x, center_.x - halfSize_.x, center_.x + halfSize_.x, tNear, tFar) ||
      !ClipAxis(from.y, dir.y, center_.y - halfSize_.y, center_.y + halfSize_.y, tNear, tFar) ||
      !ClipAxis(from.z, dir.z, center_.z - halfSize_.z, center_.z + halfSize_.z, tNear, tFar)) {
    return 0.0f;
  }

  const float smallestCell = (std::min)({2.0f * halfSize_.x / kCloudMaskSizeX, 2.0f * halfSize_.y / kCloudMaskSizeY,
                                         2.0f * halfSize_.z / kCloudMaskSizeZ});
  const float insideLength = (tFar - tNear) * length;
  const int32_t count = (std::max)(static_cast<int32_t>(std::ceil(insideLength / (smallestCell * kStepPerCell))), 1);

  // 区間を count 個に分け、それぞれの中央の残量を足す
  float sum = 0.0f;
  for (int32_t i = 0; i < count; ++i) {
    const float t = tNear + (tFar - tNear) * ((i + 0.5f) / count);
    sum += RemainingAt({from.x + dir.x * t, from.y + dir.y * t, from.z + dir.z * t}, edgeFade);
  }
  return sum * (insideLength / count);
}

float CloudVolume::GetRemainingRatio() const {
  float sum = 0.0f;
  for (float cell : cells_) {
    sum += cell;
  }
  return sum / static_cast<float>(kCloudMaskCellCount);
}
