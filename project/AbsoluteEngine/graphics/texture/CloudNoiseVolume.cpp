#include "CloudNoiseVolume.h"

#include <DirectXTex.h>
#include <cmath>
#include <cstring>

namespace {
constexpr uint32_t kChannels = 4;
constexpr float kByteMax = 255.0f;
} // namespace

void CloudNoiseVolume::Assign(const DirectX::ScratchImage &image) {
  const DirectX::TexMetadata &meta = image.GetMetadata();
  size_ = static_cast<uint32_t>(meta.width);
  const size_t rowBytes = static_cast<size_t>(size_) * kChannels;
  texels_.resize(rowBytes * size_ * size_);
  for (size_t z = 0; z < size_; ++z) {
    const DirectX::Image *slice = image.GetImage(0, 0, z);
    for (size_t y = 0; y < size_; ++y) {
      std::memcpy(&texels_[(z * size_ + y) * rowBytes], slice->pixels + y * slice->rowPitch, rowBytes);
    }
  }
}

std::array<float, 4> CloudNoiseVolume::Sample(const Vector3 &uvw) const {
  std::array<float, 4> result{};
  if (texels_.empty()) {
    return result;
  }
  // GPU の線形補間と同じく、値はマスの中心にあるとして、隣り合う 2 マスを混ぜる
  const float coords[3] = {uvw.x, uvw.y, uvw.z};
  uint32_t index[3][2];
  float weight[3];
  for (int axis = 0; axis < 3; ++axis) {
    const float texel = coords[axis] * static_cast<float>(size_) - 0.5f;
    const float low = std::floor(texel);
    weight[axis] = texel - low;
    int64_t i = static_cast<int64_t>(low) % static_cast<int64_t>(size_);
    if (i < 0) {
      i += size_;
    }
    index[axis][0] = static_cast<uint32_t>(i);
    index[axis][1] = (index[axis][0] + 1) % size_;
  }
  for (int corner = 0; corner < 8; ++corner) {
    const int cx = corner & 1;
    const int cy = (corner >> 1) & 1;
    const int cz = (corner >> 2) & 1;
    const float w = (cx ? weight[0] : 1.0f - weight[0]) * (cy ? weight[1] : 1.0f - weight[1]) *
                    (cz ? weight[2] : 1.0f - weight[2]);
    const size_t offset =
        ((static_cast<size_t>(index[2][cz]) * size_ + index[1][cy]) * size_ + index[0][cx]) * kChannels;
    for (uint32_t c = 0; c < kChannels; ++c) {
      result[c] += w * static_cast<float>(texels_[offset + c]) / kByteMax;
    }
  }
  return result;
}
