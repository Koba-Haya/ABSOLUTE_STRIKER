#pragma once
#include <memory>
#include <vector>

#include "Vector.h"

class ArcRing;
class Renderer;
namespace AbsoluteEngine {
class GameObject;
}

// 雲に隠れた「当たると危ないもの」の目印。雲の手前に赤い光の点を重ねて、急に目の前へ現れて当たることを防ぐ。
//
// 対象: 雲に隠れた敵の弾と、雲に隠れたまま自機のすぐ近くまで来た敵(突進中、進路上にいる敵)。
// 遠くの敵は隠れたままにする(雲に隠れる意味を残す)。島に隠れたものは、当たらないので出さない。
// 自分で雲の手前に描いている弾(ボスの弾。モデルを持たない)は、対象にしない。
// 見た目は仮のもの(実際の見せ方は、あとで決める)。見た目を変えるときは、このクラスの DrawMarker_ だけを直す。
class HiddenThreatMarkers {
public:
  HiddenThreatMarkers();
  ~HiddenThreatMarkers();

  // 雲を合成したあとに呼ぶ。objects: シーンのオブジェクト、eye: カメラの位置、player: 自機(いなければ nullptr)
  void Draw(Renderer *renderer, const std::vector<std::shared_ptr<AbsoluteEngine::GameObject>> &objects, const Vector3 &eye,
            const AbsoluteEngine::GameObject *player);

private:
  // index 番目の輪を使って、position に目印を描く。輪を作れなければ false
  bool DrawMarker_(Renderer *renderer, size_t index, const Vector3 &position);

  // 目印ごとの描画物(定数バッファを持つので、同じフレームに同じものを使い回せない)。必要になった分だけ作る
  std::vector<std::unique_ptr<ArcRing>> rings_;
  bool initializeFailed_ = false;
};
