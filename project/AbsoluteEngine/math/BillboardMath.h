#pragma once
#include <cmath>

#include "Method.h"
#include "Vector.h"

// ビルボード(カメラへ正対する板)と、カメラに平行な面の向きを求める、小さな数学の関数(ヘッダだけで使える)。
// 分けた理由: 「ビュー行列から、カメラの向き(右、上、視線の軸)を取り出す」計算と、「画面に平行な面の向き」の計算が、
// ボスの演出(弾、攻撃の輪、玉)と、エンジンの板(ArcRing、ShaderQuad)に、それぞれコピーして書かれていたため。
namespace BillboardMath {

/// <summary>
/// ビュー行列から、ビルボード用の回転行列(カメラの向きをワールドに戻したもの)を返す。
/// 平行移動を 0 にしてから逆行列にするので、行 0 が右、行 1 が上、行 2 が視線の軸(ワールド)になる。位置は 0
/// </summary>
inline Matrix4x4 MakeBillboardRotation(const Matrix4x4 &view) {
  Matrix4x4 rotation = view;
  rotation.m[3][0] = 0.0f;
  rotation.m[3][1] = 0.0f;
  rotation.m[3][2] = 0.0f;
  return Inverse(rotation);
}

/// <summary>
/// ビュー行列から、カメラの右と上と、視線の軸(ワールド)を取り出す。
/// 視線の軸の向き(前か後ろか)は、使う側で決める(角度の絶対値だけを使う、などの場合は気にしない)
/// </summary>
inline void GetCameraAxes(const Matrix4x4 &view, Vector3 &right, Vector3 &up, Vector3 &axis) {
  const Matrix4x4 b = MakeBillboardRotation(view);
  right = {b.m[0][0], b.m[0][1], b.m[0][2]};
  up = {b.m[1][0], b.m[1][1], b.m[1][2]};
  axis = {b.m[2][0], b.m[2][1], b.m[2][2]};
}

/// <summary>ビュー行列から、カメラの右と上(ワールド)だけを取り出す(視線の軸が要らないとき用)</summary>
inline void GetCameraAxes(const Matrix4x4 &view, Vector3 &right, Vector3 &up) {
  Vector3 axis;
  GetCameraAxes(view, right, up, axis);
}

/// <summary>
/// カメラへ正対する板の、ワールド行列を返す。板は、半径 worldRadius の大きさで、position に置く
/// </summary>
/// <param name="position">板の中心(ワールド)</param>
/// <param name="worldRadius">板の半径(ワールドの長さ)</param>
/// <param name="view">ビュー行列</param>
inline Matrix4x4 MakeBillboardWorld(const Vector3 &position, float worldRadius, const Matrix4x4 &view) {
  Matrix4x4 billboard = MakeBillboardRotation(view);
  billboard.m[3][0] = position.x;
  billboard.m[3][1] = position.y;
  billboard.m[3][2] = position.z;
  return Multiply(MakeScaleMatrix(Vector3{worldRadius, worldRadius, worldRadius}), billboard);
}

/// <summary>画面に平行な面の、角度 angle の向き(長さ 1)。right と up は、カメラの右と上</summary>
inline Vector3 PlaneDirection(const Vector3 &right, const Vector3 &up, float angle) {
  const float c = std::cos(angle);
  const float s = std::sin(angle);
  return {right.x * c + up.x * s, right.y * c + up.y * s, right.z * c + up.z * s};
}

/// <summary>向き v(ワールド)を、画面に平行な面へ落としたときの角度(カメラの右を 0、上を +90 度)</summary>
inline float ScreenAngle(const Vector3 &v, const Vector3 &right, const Vector3 &up) {
  return std::atan2(Dot(v, up), Dot(v, right));
}

} // namespace BillboardMath
