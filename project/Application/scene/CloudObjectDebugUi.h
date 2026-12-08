#pragma once
#include "Type/Vector.h"

class CloudOccluders;
class StageClouds;

// 地形の雲に穴を開けて確かめるための開発用の UI(突風が無い状態で、晴れ方と、残量の読み取りを確認する)。
// Release(USE_IMGUI なし)では何も描かない。
// 指定した位置と半径と威力を持ち続けるので、関数ではなくクラスにしている
class CloudObjectDebugUi {
public:
  // 呼び出し側が開いている ImGui のウィンドウの中に出す。eye、target: 今のカメラの位置と注視点
  void Draw(StageClouds &clouds, CloudOccluders &occluders, const Vector3 &eye, const Vector3 &target);

private:
  int selected_ = 0;               // 選んでいる雲
  Vector3 position_{0.0f, 0.0f, 0.0f}; // 穴の中心(ワールド)
  bool positionSet_ = false;       // false の間は、選んでいる雲の中心を使う
  float aheadDistance_ = 40.0f;    // 「カメラの前」で置くときの距離
  float radius_ = 8.0f;
  float power_ = 1.0f;
};
