#pragma once
#include "Vector.h"

// UI(ui/ と hud/)で共通に使う、色の小さな道具。
// 分けた理由: 「色のアルファに倍率を掛ける」関数を、UI の部品ごとにコピーして持っていたため。
// hud/ は ui/ を使う側(hud -> ui の向き)なので、共通の道具は、下の層の ui/ に置く。
namespace UiColor {
/// 色のアルファ(不透明度)に倍率を掛けた色を返す。RGB は変えない。フェードの表現に使う
inline Vector4 WithAlphaScale(const Vector4 &color, float scale) { return {color.x, color.y, color.z, color.w * scale}; }
} // namespace UiColor
