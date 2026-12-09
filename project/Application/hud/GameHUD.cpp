#define NOMINMAX
#include "GameHUD.h"
#include "AimPalette.h"
#include "Application/ScreenSize.h"
#include "Camera.h"
#include "Method.h" // Multiply, TransformPoint
#include <algorithm>

namespace {
// 弧の画像。claude/tools/gen_reticle_textures.py で生成する
constexpr const char *kLineName = "Reticle/glow_line";

constexpr float kDeltaTime = 1.0f / 60.0f; // シーンの固定の時間刻みと同じ
constexpr float kTwoPi = 6.28318530718f;
constexpr int kArcCount = 4;
constexpr float kArcStep = kTwoPi / kArcCount;

// --- 手前の大きい輪 ---
constexpr float kNearRadius = 28.0f;
constexpr float kNearWidth = 12.0f;      // 描く幅(px。光の芯はこの 3 割)
constexpr float kNearSweep = 1.1f;       // 弧 1 本の角度(ラジアン)
constexpr float kNearStart = -2.05f;     // 1 本目の始まり(上の弧が真上に来る角度)
// --- 奥の小さい輪 ---
constexpr float kFarRadius = 12.0f;
constexpr float kFarWidth = 10.0f;
constexpr float kFarSweep = 0.9f;
constexpr float kFarStart = -1.16f;      // 大きい輪の弧と、弧の中心が 45 度ずれる角度

// --- 敵に重なったとき ---
constexpr float kOpenScale = 1.25f;      // 敵の見かけの半径に掛ける倍率
constexpr float kOpenMargin = 8.0f;      // さらに足す余白(px)
constexpr float kMinOpenRadius = 38.0f;  // 遠くの敵でも、開いたことが分かる下限
constexpr float kMaxOpenRadius = 100.0f; // 近くの敵やボスで広がりすぎない上限
constexpr float kTargetBlendSeconds = 0.1f;

constexpr float kReloadRadius = 22.0f;   // 再装填の進みの弧の半径(px)
constexpr float kReloadWidth = 8.0f;
constexpr float kReloadStart = -1.5708f; // 弧の始まり(真上)
constexpr float kReloadDimAlpha = 0.35f; // 再装填の間の、手前の輪の濃さ
constexpr float kShotKickSeconds = 0.12f; // 撃った反動が戻るまでの時間
constexpr float kShotKickScale = 0.18f;   // 反動で広がる割合
constexpr float kRotationSpeed = 0.6f;    // 輪が回る速さ(ラジアン / 秒)。奥の輪は逆に回る

float Mix(float a, float b, float t) { return a + (b - a) * t; }
} // namespace

void GameHUD::Initialize() { arcs_.Initialize(kLineName); }

bool GameHUD::WorldToScreen_(Camera *camera, const Vector3 &worldPos, Vector2 &outScreen) const {
  if (!camera) return false;
  const Matrix4x4 vp = Multiply(camera->GetViewMatrix(), camera->GetProjectionMatrix());
  const Vector3 ndc = TransformPoint(worldPos, vp);
  // NDC の z が 0 から 1 の範囲外は、カメラの後ろか、描く範囲の外
  if (ndc.z < 0.0f || ndc.z > 1.0f) return false;
  outScreen.x = (ndc.x + 1.0f) * 0.5f * ScreenSize::kWidth;
  outScreen.y = (1.0f - ndc.y) * 0.5f * ScreenSize::kHeight;
  return true;
}

void GameHUD::Update(Camera *camera, const ReticleState &state) {
  aimVisible_ = WorldToScreen_(camera, state.aimWorldPos, aimScreen_);
  guideVisible_ = WorldToScreen_(camera, state.guideWorldPos, guideScreen_);
  lockingMode_ = state.lockingMode;
  reload_ = state.reload;

  const bool onTarget = state.targetRadius > 0.0f;
  if (onTarget) {
    openRadius_ = std::clamp(state.targetRadius * kOpenScale + kOpenMargin, kMinOpenRadius, kMaxOpenRadius);
  }
  const float step = kDeltaTime / kTargetBlendSeconds;
  targetBlend_ = std::clamp(targetBlend_ + (onTarget ? step : -step), 0.0f, 1.0f);

  if (state.shotCount > lastShotCount_) shotKick_ = 1.0f;
  lastShotCount_ = state.shotCount;
  shotKick_ = std::max(0.0f, shotKick_ - kDeltaTime / kShotKickSeconds);

  rotation_ += kRotationSpeed * kDeltaTime;
  if (rotation_ > kTwoPi) rotation_ -= kTwoPi;
}

void GameHUD::Draw() {
  // ロックオン中は、通常のレティクルを出さない(ロックオンの輪と取り違えないように)
  if (lockingMode_ || !aimVisible_) return;

  // 手前の輪: ふだんは弾道の途中の点。敵に重なると照準点へ寄り、敵の外側まで開く
  const Vector2 guide = guideVisible_ ? guideScreen_ : aimScreen_;
  const Vector2 nearCenter{Mix(guide.x, aimScreen_.x, targetBlend_), Mix(guide.y, aimScreen_.y, targetBlend_)};
  const float nearRadius = Mix(kNearRadius, openRadius_, targetBlend_) * (1.0f + kShotKickScale * shotKick_);
  for (int i = 0; i < kArcCount; ++i) {
    arcs_.AddArc(nearCenter, nearRadius, kNearWidth, kNearStart + rotation_ + kArcStep * i, kNearSweep);
  }
  const bool reloading = reload_ < 1.0f;
  arcs_.Draw(AimPalette::kAim, reloading ? kReloadDimAlpha : 1.0f);
  if (reloading) {
    arcs_.AddArc(nearCenter, kReloadRadius, kReloadWidth, kReloadStart, kTwoPi * reload_);
    arcs_.Draw(AimPalette::kAim);
  }

  // 奥の輪: 敵に重なる間は消す(敵の体の上に重なるため)
  if (targetBlend_ >= 1.0f) return;
  for (int i = 0; i < kArcCount; ++i) {
    arcs_.AddArc(aimScreen_, kFarRadius, kFarWidth, kFarStart - rotation_ + kArcStep * i, kFarSweep);
  }
  arcs_.Draw(AimPalette::kAim, 1.0f - targetBlend_);
}
