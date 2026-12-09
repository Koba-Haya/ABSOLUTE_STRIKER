#pragma once
#include <string>
#include <vector>

#include "AbsoluteEngine/graphics/cloud/CloudVolume.h"
#include "Type/Vector.h"

// 雲の色 1 組の定義(cloudTypes.json の "tones" の 1 要素)。複数の種類(大小の通常の雲)で同じ色を使うので、種類と分ける
struct CloudToneDefinition {
  std::string id;  // 識別子(種類の "tone" から指す)
  CloudTone tone;
};

// 雲の種類 1 つの定義(resources/cloud/cloudTypes.json の "types" の 1 要素)。データだけを持つ。
// 稲光の項目は、雷の演出を作る手順で、ここに足す
struct CloudTypeDefinition {
  std::string id;                       // 識別子(配置の JSON の "type" から指す)
  Vector3 halfSize{10.0f, 5.0f, 10.0f}; // 箱の中心から面までの距離(ユニット)
  float densityScale = 1.0f;            // 濃さの倍率(全部の雲で共通の濃さに掛ける)
  // 晴らすのに必要な量の基準。大きい雲ほど、この値に大きさの比を掛けた分だけ晴れにくい(計算は StageClouds)
  float clearResistance = 1.0f;
  size_t toneIndex = 0; // GetTones() の添字
};

// 雲 1 個の配置(resources/cloud/cloudPlacements.json の "clouds" の 1 要素)。レールを基準に置く
struct CloudPlacement {
  size_t typeIndex = 0;  // GetTypes() の添字
  float distance = 0.0f; // レール上の距離(始点から。ユニット)
  float lateral = 0.0f;  // レールからの横のずれ(正は右)
  float height = 0.0f;   // レールからの高さ(正は上)
};

// 雲の種類と配置を JSON から読み込んで持つクラス。
//
// 分けた理由: 「どんな雲があり、どこに置くか」(データ)の読み込みと検証だけを担当する(BulletCatalog と同じ形)。
// 雲を足す、動かす、大きさを変えるときは、JSON を書き換えるだけでよい。持ち主は GameData。
// 読み込みに失敗したとき(ファイルが無い、項目が不正)は、原因を表示して終了する。
class CloudCatalog {
public:
  void Load();

  const std::vector<CloudToneDefinition> &GetTones() const { return tones_; }
  const std::vector<CloudTypeDefinition> &GetTypes() const { return types_; }
  const std::vector<CloudPlacement> &GetPlacements() const { return placements_; }
  // 展示のアクションのデモで使う配置(cloudPlacements_demo.json)
  const std::vector<CloudPlacement> &GetDemoPlacements() const { return demoPlacements_; }

private:
  // path の配置を読んで placements へ入れる(types_ を読んだあとに呼ぶ)
  void LoadPlacements_(const char *path, std::vector<CloudPlacement> &placements) const;

  std::vector<CloudPlacement> demoPlacements_;
  std::vector<CloudToneDefinition> tones_;
  std::vector<CloudTypeDefinition> types_;
  std::vector<CloudPlacement> placements_;
};
