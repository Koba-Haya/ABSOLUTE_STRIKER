#pragma once
#include "Application/occlusion/Occluder.h"

class StageClouds;

// 地形の雲の遮蔽。画面に描かれる雲と同じ模様で調べ、向こうの光がほとんど届かなければ「遮られる」と答える。
//
// 点は、届く光の割合が minVisibleLight_ 未満なら見えない。敵のように大きさのある物は、体の何点かを調べて、
// 見える点の割合が requiredBodyRatio_ 未満なら隠れている(少し覗いただけでは狙えず、大半が見えれば狙える)。
// 分けた理由: 雲のデータと濃さの計算は StageClouds、見えるかどうかのルール(しきい値)は、ここが持つ。
class CloudOccluders : public IOccluderSet {
public:
  static constexpr float kDefaultMinVisibleLight = 0.30f;  // 向こうの光がこの割合以上届けば、その点は見える
  static constexpr float kDefaultRequiredBodyRatio = 0.60f; // 体の点がこの割合以上見えれば、狙える

  // clouds は、このクラスより長く生きること
  explicit CloudOccluders(const StageClouds &clouds) : clouds_(clouds) {}

  uint32_t GetKind() const override { return OccluderKind::kCloud; }
  bool IsSegmentBlocked(const Vector3 &from, const Vector3 &to) const override;
  bool IsBodyBlocked(const Vector3 &from, const Vector3 &center, float radius) const override;

  // 線分の向こうから届く光の割合(0 から 1)。確認用の表示にも使う
  float LightAlong(const Vector3 &from, const Vector3 &to) const;

  // 調整 UI 用
  float GetMinVisibleLight() const { return minVisibleLight_; }
  void SetMinVisibleLight(float light) { minVisibleLight_ = light; }
  float GetRequiredBodyRatio() const { return requiredBodyRatio_; }
  void SetRequiredBodyRatio(float ratio) { requiredBodyRatio_ = ratio; }

private:
  const StageClouds &clouds_;
  float minVisibleLight_ = kDefaultMinVisibleLight;
  float requiredBodyRatio_ = kDefaultRequiredBodyRatio;
};
