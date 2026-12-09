#include "CloudLensWetness.h"

#include <algorithm>

#include "AbsoluteEngine/graphics/Renderer.h"

namespace {

// 残量がこの値以下の薄い所(雲の外周)では濡れない。この値以上なら、最大まで濡れる
constexpr float kWetStartRemaining = 0.15f;
constexpr float kWetFullRemaining = 0.6f;
// 濡れ具合の上限(画面遷移は 1。プレイ中は控えめにする)
constexpr float kMaxWetness = 0.85f;
// 乾いた状態から最大まで濡れる秒と、最大から乾き切る秒
constexpr float kSoakSeconds = 0.35f;
constexpr float kDrySeconds = 2.5f;

// 水滴の寄せ方と数(意味は LensEdgeStyle)
constexpr float kEdgeInner = 0.65f;
constexpr float kEdgeOuter = 1.05f;
constexpr float kEdgeBlurRadius = 0.003f;
constexpr float kSmallDensity = 0.4f;
constexpr float kLargeDensity = 0.6f;

} // namespace

LensEdgeStyle CloudLensWetness::MakeEdgeStyle_() {
  LensEdgeStyle style;
  style.innerEdge = kEdgeInner;
  style.outerEdge = kEdgeOuter;
  style.blurRadius = kEdgeBlurRadius;
  style.smallDensity = kSmallDensity;
  style.largeDensity = kLargeDensity;
  return style;
}

void CloudLensWetness::Update(float deltaTime, float remainingAtLens) {
  const float depth = std::clamp((remainingAtLens - kWetStartRemaining) / (kWetFullRemaining - kWetStartRemaining), 0.0f, 1.0f);
  const float target = depth * kMaxWetness;

  // 目標より乾いていれば濡れていき、目標より濡れていれば乾いていく(どちらも一定の速さ)
  if (wetness_ < target) {
    wetness_ = (std::min)(target, wetness_ + kMaxWetness * deltaTime / kSoakSeconds);
  } else {
    wetness_ = (std::max)(target, wetness_ - kMaxWetness * deltaTime / kDrySeconds);
  }
  wetSeconds_ = wetness_ > 0.0f ? wetSeconds_ + deltaTime : 0.0f;
}

void CloudLensWetness::Draw(Renderer *renderer) const {
  if (renderer) {
    renderer->DrawLensDrops(edge_, wetness_, wetSeconds_);
  }
}
