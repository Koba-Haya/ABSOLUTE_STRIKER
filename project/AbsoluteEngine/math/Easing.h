#pragma once
#include <algorithm>
#include <cmath>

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

/// <summary>
/// 0 〜 1 の値を、始まりと終わりがなめらかな S 字(smoothstep: t * t * (3 - 2t))に変える。傾きが両端で 0 になる。
/// 範囲の外は、先に 0 〜 1 に収める
/// </summary>
inline float SmoothStep(float t) {
  const float c = Saturate(t);
  return c * c * (3.0f - 2.0f * c);
}

/// <summary>
/// x を、edge0(= 0)から edge1(= 1)の間の位置にして、S 字に変える(GLSL の smoothstep と同じ)。範囲の外は 0 か 1 に収める。
/// edge1 が edge0 より小さい(逆向きの範囲)でも使える。edge0 と edge1 がほぼ同じ(幅が 0 に近い)ときは、割り算が壊れないよう、幅を下限にする
/// </summary>
inline float SmoothStep(float edge0, float edge1, float x) {
  constexpr float kMinEdgeRange = 1.0e-4f; // 幅の下限(0 での割り算を避ける)
  float range = edge1 - edge0;
  if (std::abs(range) < kMinEdgeRange) range = kMinEdgeRange;
  return SmoothStep((x - edge0) / range);
}

/// <summary>最初は速く、終わりに向かってゆっくり止まる動き(2 乗。1 - (1 - t)^2)。範囲の外は 0 〜 1 に収める</summary>
inline float EaseOutQuad(float t) {
  const float inv = 1.0f - Saturate(t);
  return 1.0f - inv * inv;
}

/// <summary>最初は速く、終わりに向かってゆっくり止まる動き(3 乗。1 - (1 - t)^3。EaseOutQuad より強く止まる)。範囲の外は 0 〜 1 に収める</summary>
inline float EaseOutCubic(float t) {
  const float inv = 1.0f - Saturate(t);
  return 1.0f - inv * inv * inv;
}

} // namespace Easing
