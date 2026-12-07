#pragma once
#include <vector>

#include "AbsoluteEngine/graphics/VolumeCloudSettings.h"
#include "AbsoluteEngine/graphics/cloud/CloudVolume.h"
#include "CloudCatalog.h"

class RailCameraComponent;
class Renderer;

// ステージに置いた、地形の雲の群れ。晴らせる雲はここが持つ(雲海は別で、晴らせない)。
//
// 責務は「データのとおりにレールへ配置すること」「全部の雲への穴あけと問い合わせの窓口」「描画の依頼」。
// 雲 1 個の残量マスは CloudVolume、描き方は Renderer の担当。
// 後の手順の突風(穴あけ)、ロックオンの遮蔽、雷雲のダメージは、このクラスを通して雲を読み書きする。
class StageClouds {
public:
  // catalog の配置を rail に沿って置く。catalog は、このクラスより長く生きること
  void Initialize(const CloudCatalog &catalog, const RailCameraComponent &rail);

  // このフレームに描くよう依頼する(雲海の層の依頼より後に呼ぶ)
  void Draw(Renderer *renderer, const Vector3 &sunDirection, float time) const;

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

  // 全部の雲で共通の見た目(調整 UI が、コピーを編集して SetLook で戻す)
  const VolumeCloudSettings &GetLook() const { return look_; }
  void SetLook(const VolumeCloudSettings &look) { look_ = look; }

private:
  const CloudCatalog *catalog_ = nullptr;
  VolumeCloudSettings look_ = MakeCloudObjectSettings();
  std::vector<CloudVolume> volumes_; // 並びは catalog の配置と同じ
};
