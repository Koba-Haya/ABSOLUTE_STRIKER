#pragma once
#include <algorithm>

#include "Vector.h"

// 補間・イージングなど、演出やアニメーションで広く使う、小さな数学の関数(ヘッダだけで使える)。
// 分けた理由: 同じ関数(0〜1 に収める、2 点の間を補間するなど)が、約 35 のファイルに、それぞれコピーして書かれていたため。
// 1 か所にまとめ、直すときも 1 か所で済むようにした。Application と AbsoluteEngine の両方が使うので、エンジン側(math/)に置く。
namespace Easing {

/// <summary>値を 0 〜 1 に収める</summary>
/// <param name="value">収める値</param>
/// <returns>0 未満なら 0、1 を超えるなら 1、それ以外はそのまま</returns>
inline float Saturate(float value) { return std::clamp(value, 0.0f, 1.0f); }

/// <summary>a から b へ、t(0 〜 1)で混ぜ合わせる(収めない。t が範囲外なら、延長線上の値になる)</summary>
inline float Lerp(float a, float b, float t) { return a + (b - a) * t; }

/// <summary>2 つの 3 次元ベクトルを、t(0 〜 1)で混ぜ合わせる(成分ごとの Lerp)</summary>
inline Vector3 Lerp(const Vector3 &a, const Vector3 &b, float t) { return {Lerp(a.x, b.x, t), Lerp(a.y, b.y, t), Lerp(a.z, b.z, t)}; }

/// <summary>2 つの 4 次元ベクトル(色など)を、t(0 〜 1)で混ぜ合わせる(成分ごとの Lerp)</summary>
inline Vector4 Lerp(const Vector4 &a, const Vector4 &b, float t) {
  return {Lerp(a.x, b.x, t), Lerp(a.y, b.y, t), Lerp(a.z, b.z, t), Lerp(a.w, b.w, t)};
}

} // namespace Easing
