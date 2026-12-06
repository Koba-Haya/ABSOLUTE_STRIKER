#include "HudLockRing.h"
#include "AimPalette.h"
#include <cmath>

namespace {
constexpr const char *kFlakeName = "Reticle/glow_flake";
constexpr const char *kLineName = "Reticle/glow_line";
constexpr float kDeltaTime = 1.0f / 60.0f;
constexpr int kFlakeCount = 24;          // 輪に並べる粒の数(偶数。大小を交互にする)
constexpr float kLargeFlakeSize = 24.0f; // 大きい粒の画像を描く大きさ(px)
constexpr float kSmallFlakeSize = 15.0f; // 小さい粒
constexpr float kFullLineWidth = 16.0f;  // 上限のときの輪の描く幅(px。光の芯はこの 3 割)
constexpr float kRotationSpeed = 0.7f;   // 輪が回る速さ(ラジアン / 秒)
constexpr float kTwoPi = 6.28318530718f;
} // namespace

void HudLockRing::Initialize() {
  flakes_.Initialize(kFlakeName);
  line_.Initialize(kLineName);
}

void HudLockRing::Update(bool lockingMode, bool isFull) {
  lockingMode_ = lockingMode;
  isFull_ = isFull;
  rotation_ += kRotationSpeed * kDeltaTime;
  if (rotation_ > kTwoPi) rotation_ -= kTwoPi;
}

void HudLockRing::Draw(const Vector2 &cursorPos, float radius) {
  if (!lockingMode_) return;
  const UiGlowStyle &style = isFull_ ? AimPalette::kLockFull : AimPalette::kLock;
  if (isFull_) {
    line_.AddRing(cursorPos, radius, kFullLineWidth);
    line_.Draw(style);
  }
  for (int i = 0; i < kFlakeCount; ++i) {
    const float angle = rotation_ + kTwoPi * static_cast<float>(i) / kFlakeCount;
    const float size = i % 2 == 0 ? kLargeFlakeSize : kSmallFlakeSize;
    const Vector2 pos{cursorPos.x + std::cos(angle) * radius, cursorPos.y + std::sin(angle) * radius};
    // 粒の長い向き(画像の縦)が、輪の接線に沿うように回す
    flakes_.Add(pos, {size, size}, angle);
  }
  flakes_.Draw(style);
}
