#pragma once
#include <array>
#include <cstdint>
#include <vector>

#include "Method.h"

namespace DirectX {
class ScratchImage;
} // namespace DirectX

// 雲の 3D ノイズ 1 枚の、CPU 側の写し。ゲームの判定が、画面に描かれる雲と同じ模様を読むために使う。
// 分けた理由: GPU のテクスチャ(CloudNoiseTextures)は CPU から読めないので、読み取り用のデータと
// 「GPU と同じ引き方(繰り返し + 線形補間)」をここに閉じ込める
class CloudNoiseVolume {
public:
  // R8G8B8A8 の立方体の 3D 画像(CloudNoiseGenerator の出力)を写し取る
  void Assign(const DirectX::ScratchImage &image);

  bool IsEmpty() const { return texels_.empty(); }

  // uvw(1 で 1 周期。範囲の外は繰り返し)の 4 チャンネルの値(0 から 1)
  std::array<float, 4> Sample(const Vector3 &uvw) const;

private:
  uint32_t size_ = 0;
  std::vector<uint8_t> texels_; // x が最も速く、次が y、最後が z
};
