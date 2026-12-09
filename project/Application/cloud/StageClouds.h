#pragma once
#include <vector>

#include "AbsoluteEngine/graphics/VolumeCloudSettings.h"
#include "AbsoluteEngine/graphics/cloud/CloudVolume.h"
#include "CloudCatalog.h"

class CloudNoiseTextures;
class RailCameraComponent;
class Renderer;

// ステージに置いた、地形の雲の群れ。晴らせる雲はここが持つ(雲海は別で、晴らせない)。
//
// 責務は「データのとおりにレールへ配置すること」「全部の雲への穴あけと問い合わせの窓口」「描画の依頼」。
// 雲 1 個の残量マスは CloudVolume、描き方は Renderer の担当。
// 後の手順の突風(穴あけ)、ロックオンの遮蔽、雷雲のダメージは、このクラスを通して雲を読み書きする。
class StageClouds {
public:
  // placements(catalog が持つ配置の 1 組)を rail に沿って置く。catalog は、このクラスより長く生きること
  void Initialize(const CloudCatalog &catalog, const std::vector<CloudPlacement> &placements, const RailCameraComponent &rail);

  // このフレームに描くよう依頼する(雲海の層の依頼より後に呼ぶ)
  // 描いた時刻は覚えておき、OpticalDepthAlong が同じ模様を読むのに使う
  void Draw(Renderer *renderer, const Vector3 &sunDirection, float time);

  // 線分に沿って雲が光を弱める量(画面と同じ模様で調べる。透けて届く光の割合は exp(-戻り値))。
  // stopAt を超えたら打ち切る。一度も描いていない間は 0
  float OpticalDepthAlong(const Vector3 &from, const Vector3 &to, float stopAt) const;

  // position を中心にした球で、雲に穴を開ける。power: 威力。大きくて晴れにくい雲ほど、同じ威力で減る量が少ない。
  // 戻り値: 残量が変わった雲の数
  int Carve(const Vector3 &position, float radius, float power);
  // 全部の雲を元に戻す(確認用)
  void RestoreAll();

  // 点の雲の残量(0 から 1。重なる雲は大きい方。雲の外は 0)
  float RemainingAt(const Vector3 &position) const;
  // 線分に沿った残量の合計(ユニット。全部の雲の分を足す)
  float RemainingAlong(const Vector3 &from, const Vector3 &to) const;

  const std::vector<CloudVolume> &GetVolumes() const { return volumes_; }
  // index 番目の雲の種類
  const CloudTypeDefinition &GetType(size_t index) const;

  // 雲の色の組(通常、雷雲)。変えると、その色を使う全部の雲に反映する(調整 UI 用)
  size_t GetToneCount() const { return tones_.size(); }
  const std::string &GetToneName(size_t toneIndex) const;
  const CloudTone &GetTone(size_t toneIndex) const { return tones_[toneIndex]; }
  void SetTone(size_t toneIndex, const CloudTone &tone);
  // 見た目と色を、既定(JSON の値)へ戻す
  void ResetLook();

  // 全部の雲で共通の見た目(調整 UI が、コピーを編集して SetLook で戻す)
  const VolumeCloudSettings &GetLook() const { return look_; }
  void SetLook(const VolumeCloudSettings &look) { look_ = look; }

private:
  const CloudCatalog *catalog_ = nullptr;
  const std::vector<CloudPlacement> *placements_ = nullptr; // 置いた配置の組(catalog_ が持つ)
  const CloudNoiseTextures *noise_ = nullptr; // 描画に使っている模様(Draw で受け取る)
  float drawTime_ = 0.0f;
  VolumeCloudSettings look_ = MakeCloudObjectSettings();
  std::vector<CloudTone> tones_;     // 並びは catalog の GetTones() と同じ(調整 UI で変えられる現在の値)
  std::vector<CloudVolume> volumes_; // 並びは placements_ と同じ
};
