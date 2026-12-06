#pragma once
#include "Type/Vector.h"
#include <optional>

namespace AbsoluteEngine {
class GameObject;
class IScreenView;
class ISceneQuery;
}

// カーソル（スクリーン座標）から3D空間上の照準を求める計算をまとめたもの。
namespace ReticleAim {

// カーソル位置を通るカメラレイの単位方向ベクトル（ワールド空間）。
// 逆投影に失敗した場合はカメラの前方向を返す。
Vector3 CursorRayDirection(const AbsoluteEngine::IScreenView& screen, const Vector2& cursorPos);

// 対象の当たり判定の半径。球はその半径、箱はいちばん長い半幅。当たり判定が無ければ 0
float TargetRadius(const AbsoluteEngine::GameObject& target);

// ワールドの点 center にある半径 worldRadius の球が、画面上で何ピクセルの半径に見えるか。カメラの後ろは 0
float ScreenRadius(const AbsoluteEngine::IScreenView& screen, const Vector3& center, float worldRadius);

// カーソルが重なっている対象
struct AimTarget {
  float depth;   // カメラからカーソルレイに沿った距離
  Vector3 center; // 当たり判定の中心
  float radius;   // 当たり判定の半径
};

// カーソルが重なっている対象を返す。重なる対象が無ければ空。
// 弾はカメラではなく自機の頭から出るため、弾の線が画面上でカーソルと重なるのは、照準点の奥行きだけになる。
// そこで、カーソルが重なっている対象(敵、ボス、ボスの玉)があれば、その奥行きを照準点にする。
// 複数重なるときは、いちばん手前の対象を選ぶ。島に隠れた対象は選ばない。
//   query: シーンの対象を調べる窓口
//   eye: カメラの位置
//   rayDir: カーソルを通るレイの単位ベクトル
//   minDistance, maxDistance: 対象を探す奥行きの範囲(自機より手前や、弾が届かない遠くは除く)
std::optional<AimTarget> FindTarget(const AbsoluteEngine::ISceneQuery& query, const Vector3& eye, const Vector3& rayDir,
                                 float minDistance, float maxDistance);

} // namespace ReticleAim
