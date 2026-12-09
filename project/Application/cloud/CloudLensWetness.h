#pragma once
#include "AbsoluteEngine/graphics/TransitionStyle.h"

class Renderer;

// 地形の雲を抜けるときの、レンズ(カメラ)の濡れ具合。
//
// 責務は「カメラの位置の雲の残量から、濡れ具合の増減を決めること」と「その濡れ具合で水滴を描くよう依頼すること」。
// 雲の残量は StageClouds、水滴の描き方は Renderer の担当なので、ここはどちらの中身も知らない。
// 雲の中では素早く濡れ、出ると数秒かけて乾く。晴らして穴を開けた所は残量が無いので、濡れない。
class CloudLensWetness {
public:
  // remainingAtLens: カメラの位置の雲の残量(StageClouds::RemainingAt)
  void Update(float deltaTime, float remainingAtLens);
  // 濡れていれば、水滴を描く。HUD より前に呼ぶ
  void Draw(Renderer *renderer) const;

private:
  float wetness_ = 0.0f;    // 今の濡れ具合(0 から kMaxWetness)
  float wetSeconds_ = 0.0f; // 水滴が付き始めてからの秒。乾き切ったら 0 に戻す
  LensEdgeStyle edge_ = MakeEdgeStyle_();

  // 水滴の寄せ方と数。敵や弾が見えるように、画面遷移の水滴より縁へ寄せて、数を控える
  static LensEdgeStyle MakeEdgeStyle_();
};
