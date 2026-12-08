#pragma once
#include "Application/occlusion/Occluder.h"

class StageClouds;

// 地形の雲の遮蔽。線分の途中に残っている雲の量が、しきい値以上なら「遮られる」と答える。
//
// 島と違って雲は半透明で、晴らすと減るので、当たったかどうかではなく、通り抜ける量で決める。
// 量は「残量 x 雲の濃さの倍率」を線分に沿って足した値(ユニット)。端の薄い所をかすめただけでは遮らず、
// 穴を開けると減るので、穴の向こうは狙えるようになる。
// 分けた理由: 雲のデータと穴あけは StageClouds、遮るかどうかのルール(しきい値)は、ここが持つ。
class CloudOccluders : public IOccluderSet {
public:
  // しきい値の既定値(濃さの倍率 1 の雲を、残量 1 でこのユニット数だけ通ると遮られる)
  static constexpr float kDefaultBlockThickness = 6.0f;

  // clouds は、このクラスより長く生きること
  explicit CloudOccluders(const StageClouds &clouds) : clouds_(clouds) {}

  uint32_t GetKind() const override { return OccluderKind::kCloud; }
  bool IsSegmentBlocked(const Vector3 &from, const Vector3 &to) const override;

  // 調整 UI 用
  float GetBlockThickness() const { return blockThickness_; }
  void SetBlockThickness(float thickness) { blockThickness_ = thickness; }
  // 線分の途中の雲の量(しきい値と比べる値)
  float ThicknessAlong(const Vector3 &from, const Vector3 &to) const;

private:
  const StageClouds &clouds_;
  float blockThickness_ = kDefaultBlockThickness;
};
