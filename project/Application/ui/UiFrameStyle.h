#pragma once
#include "Vector.h"

/// <summary>
/// 枠つきのバーや枠の並び(UiPipBar、HUD の進行バーやロックオンの枠)が、共通に使う「枠の見た目」の寸法と色。
/// 分けた理由: 以前は、これらを hud/HudStyle.h が持ち、ui/ の UiPipBar が hud/ を include していた(ui -> hud の逆向きの依存)。
/// hud/ は ui/ を使う側なので、共有する値は、下の層の ui/ に置く。HudStyle は、この値を引いて、HUD 固有の値だけを持つ。
/// 見た目を変えたいときは、ここだけを直す(HUD と UiPipBar の両方に反映される)。
/// </summary>
namespace UiFrameStyle {
// --- 寸法(px) ---
inline constexpr float kBorderThickness = 1.0f; // バー(枠)の線の太さ
inline constexpr float kFillInset = 2.0f;       // 枠と中身の間隔

// --- 色(RGBA) ---
inline constexpr Vector4 kBackColor{0.02f, 0.06f, 0.12f, 0.60f};   // バーの背景
inline constexpr Vector4 kBorderColor{0.62f, 0.86f, 1.00f, 0.70f}; // 枠
} // namespace UiFrameStyle
