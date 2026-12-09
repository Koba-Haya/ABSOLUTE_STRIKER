#pragma once
#include "Method.h"
#include <array>
#include <cstdint>

// 残量マスの分割数(箱を、横 x、高さ y、奥行き z に分ける)。
// shaders/CloudObjects.PS.hlsl の kMaskSize と同じ値にすること
constexpr int32_t kCloudMaskSizeX = 16;
constexpr int32_t kCloudMaskSizeY = 8;
constexpr int32_t kCloudMaskSizeZ = 16;
constexpr size_t kCloudMaskCellCount = static_cast<size_t>(kCloudMaskSizeX) * kCloudMaskSizeY * kCloudMaskSizeZ;

// 雲の色(リニア色。雲の種類ごとに変えて、通常の雲と雷雲を見分ける)
struct CloudTone {
  Vector3 lit{0.55f, 0.62f, 0.80f};      // 光が当たる面の色(太陽の光と、上側の空の光に掛ける)
  Vector3 shadow{0.026f, 0.060f, 0.185f}; // 影の側の色(下側の空の光)
};

// 地形として置く雲 1 個。ワールドに固定した箱(に内接する楕円体の塊)と、その「残量マス」を持つ。
//
// 残量マス: 箱を細かいマスに分け、マスごとに、雲がどれだけ残っているか(1 = 全部ある、0 = 晴れた)を持つ。
// シェーダーは、この値を雲の濃さに掛ける(マスとマスの間は、線形補間でなめらかにつながる)。一度減った値は戻らない。
// この CPU 側の配列が本体で、GPU へは CloudMaskAtlas がコピーする。描画と、ゲーム側の判定が、同じ値を読む。
//
// 分けた理由: 雲 1 個の「場所と、どれだけ残っているか」のデータと、その読み書きだけを担当する。
// 描画(GPU への転送とシェーダー)も、どんな雲をどこに置くか(ゲーム側)も知らない。
class CloudVolume {
public:
  // center: 箱の中心(ワールド)。halfSize: 中心から面までの距離。
  // noiseOffset: 形のノイズを引く位置のずらし(ノイズ座標。同じ大きさの雲が、同じ形にならないように)。
  // densityScale: 濃さの倍率(見た目の共通の濃さに掛ける)。tone: 雲の色
  CloudVolume(const Vector3 &center, const Vector3 &halfSize, const Vector3 &noiseOffset, float densityScale,
              const CloudTone &tone);

  const Vector3 &GetCenter() const { return center_; }
  const Vector3 &GetHalfSize() const { return halfSize_; }
  const Vector3 &GetNoiseOffset() const { return noiseOffset_; }
  float GetDensityScale() const { return densityScale_; }
  const CloudTone &GetTone() const { return tone_; }
  void SetTone(const CloudTone &tone) { tone_ = tone; }

  // position(ワールド)を中心にした球の範囲の残量を減らす。
  // radius: 球の半径(ユニット)。中心の近くは amount そのまま、半径の外へ向けて 0 へなめらかに弱まる。
  // amount: 減らす残量(1 で、中心は完全に晴れる)。
  // 値が変わったら true。マス 1 つより小さい半径は、どのマスの中心にも届かず、何も起きないことがある
  bool Carve(const Vector3 &position, float radius, float amount);

  // 残量を全部 1 に戻す(確認用。ゲーム中は、晴れた雲は戻さない)
  void Restore();

  // 点 position の雲の残量(0 から 1)。残量マスの値に、箱の縁の薄まり(楕円体の外は 0)を掛ける。
  // edgeFade: 縁を薄くする幅(0 から 1。描画に使っている値と同じものを渡す)。ノイズの細かい隙間は考えない
  float RemainingAt(const Vector3 &position, float edgeFade) const;

  // 線分 from-to に沿った残量の合計(ユニット)。残量 1 の雲を 10 ユニット通れば 10 になる。通らなければ 0
  float RemainingAlong(const Vector3 &from, const Vector3 &to, float edgeFade) const;

  // 点 position の残量マスの値(縁の薄まりを掛けない。箱の外は、端のマスの値)。濃さの計算(CloudDensitySampler)用
  float MaskValueAt(const Vector3 &position) const;

  // 残りの量の割合(0 から 1。全部のマスの平均)。確認用
  float GetRemainingRatio() const;

  // 残量マスの値。並びは x が最も速く、次が y、最後が z(添字 = x + y * SizeX + z * SizeX * SizeY)
  const std::array<float, kCloudMaskCellCount> &GetCells() const { return cells_; }
  // 残量マスの内容の版。内容が変わるたびに、他のどの雲とも重ならない新しい値になる(GPU へ送り直すかの判定に使う)
  uint64_t GetStamp() const { return stamp_; }

private:
  // 残量マスを、箱の中の位置(各軸 0 から 1)で線形補間して引く
  float SampleMask_(const Vector3 &unit) const;
  void Touch_(); // stamp_ を新しい値にする

  Vector3 center_;
  Vector3 halfSize_;
  Vector3 noiseOffset_;
  float densityScale_;
  CloudTone tone_;
  std::array<float, kCloudMaskCellCount> cells_{};
  uint64_t stamp_ = 0;
};
