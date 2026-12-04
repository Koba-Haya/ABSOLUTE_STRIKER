#pragma once
#include "Type/Vector.h"

namespace AbsoluteEngine {
class IScreenView;
class ISceneQuery;
}

// カーソル（スクリーン座標）から3D空間上の照準を求める計算をまとめたもの。
namespace ReticleAim {

// カーソル位置を通るカメラレイの単位方向ベクトル（ワールド空間）。
// 逆投影に失敗した場合はカメラの前方向を返す。
Vector3 CursorRayDirection(const AbsoluteEngine::IScreenView& screen, const Vector2& cursorPos);

// 照準点の奥行き(カメラからカーソルレイに沿った距離)を決める。
// 弾はカメラではなく自機の頭から出るため、弾の線が画面上でカーソルと重なるのは、照準点の奥行きだけになる。
// そこで、カーソルが重なっている対象(敵、ボス、ボスの玉)があれば、その奥行きを照準点にする。
// 複数重なるときは、いちばん手前の対象を選ぶ。島に隠れた対象は選ばない。
//   query: シーンの対象を調べる窓口
//   eye: カメラの位置
//   rayDir: カーソルを通るレイの単位ベクトル
//   defaultDistance: 重なる対象が無いときの奥行き
//   minDistance, maxDistance: 対象を探す奥行きの範囲(自機より手前や、弾が届かない遠くは除く)
float AimDistance(const AbsoluteEngine::ISceneQuery& query, const Vector3& eye, const Vector3& rayDir,
                  float defaultDistance, float minDistance, float maxDistance);

} // namespace ReticleAim
