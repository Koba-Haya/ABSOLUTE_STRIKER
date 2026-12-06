#pragma once
#include "../ui/UiGlowBatch.h"
#include <cmath>

/// <summary>
/// 照準とロックオンの色。見た目の色を直すときは、このファイルだけを直す。
/// 赤と橙は敵の色(予備動作の光)なので、使わない。
/// </summary>
namespace AimPalette {

/// 画面でこの色(0 から 255)に見えるように、描画へ渡す値に変える。
/// このゲームの描画は、渡した値を線形の明るさとして扱い、画面へ出すときに明るくするため、先に暗い側へ変えておく
inline Vector4 ScreenColor(int r, int g, int b, float alpha) {
  auto toLinear = [](int v) {
    const float c = static_cast<float>(v) / 255.0f;
    return c <= 0.04045f ? c / 12.92f : std::pow((c + 0.055f) / 1.055f, 2.4f);
  };
  return {toLinear(r), toLinear(g), toLinear(b), alpha};
}

constexpr float kCoreAlpha = 0.96f;
constexpr float kShadowAlpha = 0.97f; // 線形で混ぜるので、濃いめにしないと画面では影に見えない

// 通常の照準: 淡い光 + 濃紺の影
inline const UiGlowStyle kAim{ScreenColor(225, 248, 255, kCoreAlpha), ScreenColor(10, 30, 90, kShadowAlpha)};
// ロックオン中: 紫
inline const UiGlowStyle kLock{ScreenColor(190, 130, 255, kCoreAlpha), ScreenColor(30, 0, 70, kShadowAlpha)};
// ロック数が最大: 金
inline const UiGlowStyle kLockFull{ScreenColor(255, 214, 60, kCoreAlpha), ScreenColor(80, 45, 0, kShadowAlpha)};

} // namespace AimPalette
