#pragma once
#include <cmath>
#include <cstdint>

// 演出やアニメーションで広く使う、小さな数学の関数(ヘッダだけで使える)。Easing.h(補間・イージング)に入らないものを置く。
// 分けた理由: 同じ関数(周期での剰余、整数ハッシュ)が、複数のファイルにコピーして書かれていたため、1 か所にまとめた。
namespace MathUtil {

/// <summary>a を period で割った余りを、0 以上 period 未満で返す(a が負でも、負にならない。std::fmod は負を返すことがある)</summary>
/// <param name="a">割られる値</param>
/// <param name="period">周期(正の値)</param>
inline float PositiveMod(float a, float period) {
  const float m = std::fmod(a, period);
  return m < 0.0f ? m + period : m;
}

/// <summary>
/// 整数の組(番号と用途)から、0 〜 1 の値を作る。同じ番号・用途なら、いつも同じ値になる(状態を持たない)。
/// 筋や粒ごとの位置・長さのばらつきなど、乱数の並びに依存させたくないばらつきに使う
/// </summary>
/// <param name="index">番号(筋や粒の番号)</param>
/// <param name="salt">用途ごとに変える値(同じ番号でも、用途が違えば、別の値にするため)</param>
inline float Hash01(uint32_t index, uint32_t salt) {
  uint32_t h = index * 374761393u + salt * 668265263u;
  h = (h ^ (h >> 13u)) * 1274126177u;
  h ^= h >> 16u;
  return static_cast<float>(h) * (1.0f / 4294967295.0f);
}

} // namespace MathUtil
