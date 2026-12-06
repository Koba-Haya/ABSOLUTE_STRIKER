#define NOMINMAX
#include "HudLockMarkEffect.h"
#include "AimPalette.h"
#include <algorithm>
#include <cmath>

namespace {
constexpr const char *kFlakeName = "Reticle/glow_flake";
constexpr const char *kUpperWingName = "Reticle/glow_wing_upper";
constexpr const char *kLowerWingName = "Reticle/glow_wing_lower";
constexpr const char *kLineName = "Reticle/glow_line";

constexpr float kDeltaTime = 1.0f / 60.0f;
constexpr float kPi = 3.14159265359f;
constexpr float kTwoPi = kPi * 2.0f;

// --- 時間(秒)。出てからの経過で区切る ---
constexpr float kGatherEnd = 0.25f; // 鱗粉が集まりきる
constexpr float kSnapEnd = 0.42f;   // 紋が締まりきる
constexpr float kFlapEnd = 0.75f;   // ひと羽ばたきが終わる
constexpr float kBurstSeconds = 0.45f; // 弾けて散る長さ
constexpr float kFadeSeconds = 0.15f;  // 撃たずに外れたとき、薄れる長さ
// 一覧から消えても、この間は消える動きを始めない(撃った瞬間の入れ替わりで、紋が消えないように)
constexpr float kLostGrace = 0.05f;

// --- 集まる鱗粉 ---
constexpr int kGatherCount = 12;
constexpr float kGatherRadius = 70.0f; // 出発する半径(px)。終わりは敵の外側(体の上へは重ねない)
constexpr float kGatherSwirl = 3.0f;   // 集まる間に回る角度(ラジアン)
constexpr float kGatherDelay = 0.07f;  // 粒ごとの出遅れの最大(全体に対する割合)
constexpr float kGatherFadeInRate = 3.0f; // 現れる速さ(1 / この値の時間で不透明になる)
constexpr float kGatherFlakeSize = 18.0f;

// --- 紋の大きさ。敵の見かけの半径(px)を unit とする ---
constexpr float kMinUnit = 16.0f; // 遠くの敵でも読める下限
constexpr float kMaxUnit = 60.0f; // 近くの敵やボスで広がりすぎない上限
constexpr float kWingTexture = 128.0f; // 翅の画像の一辺(画素)
// 画像内の、胴の付け根の位置(画素)。claude/tools/gen_reticle_textures.py と合わせる
constexpr float kWingHingeX = 22.0f;
constexpr float kUpperHingeY = 96.0f;
constexpr float kLowerHingeY = 36.0f;
constexpr float kWingPixel = 0.22f;       // 画像の 1 画素を、画面の何ピクセルで描くか(unit が下限のとき)
constexpr float kWingMaxScale = 1.8f;     // 大きい敵で翅を大きくする倍率の上限
constexpr float kUpperOffsetY = -0.45f;   // 付け根の位置(unit に対する割合)
constexpr float kLowerOffsetY = 0.30f;
constexpr float kHingeOffsetX = 1.0f;
constexpr float kSnapStartSpread = 2.4f;  // 締まる前の、四隅の離れ具合
constexpr float kFlapDepth = 0.65f;       // ひと羽ばたきで閉じる割合
constexpr float kIdleFlapDepth = 0.18f;
constexpr float kIdleFlapSpeed = 5.0f;    // 待つ間の開閉の速さ(ラジアン / 秒)
constexpr float kSnapRingStart = 1.2f;    // 締まる瞬間に広がる輪の半径(unit に対する割合)
constexpr float kSnapRingEnd = 3.0f;
constexpr float kSnapRingWidth = 12.0f;

// --- 周りを回る鱗粉 ---
constexpr int kOrbitCount = 4;
constexpr float kOrbitRadiusX = 2.3f; // unit に対する割合(翅の外側を回る)
constexpr float kOrbitRadiusY = 1.6f;
constexpr float kOrbitSpeed = 2.0f;
constexpr float kOrbitFlakeSize = 11.0f;

// --- 弾ける鱗粉 ---
constexpr int kBurstCount = 20;
constexpr float kBurstStartRadius = 12.0f;
constexpr float kBurstSpread = 40.0f;     // 広がる距離の基本(px)
constexpr float kBurstSpreadStep = 18.0f; // 粒ごとの距離の差
constexpr int kBurstSpreadKinds = 3;
constexpr float kBurstFall = 18.0f; // 落ちる距離
constexpr float kBurstSpin = 5.0f;
constexpr float kBurstFlakeSize = 17.0f;

float EaseOut(float t) {
  const float u = 1.0f - std::clamp(t, 0.0f, 1.0f);
  return 1.0f - u * u * u;
}

float Unit(float radius) { return std::clamp(radius, kMinUnit, kMaxUnit); }
} // namespace

void HudLockMarkEffect::Initialize() {
  flakes_.Initialize(kFlakeName);
  upperWings_.Initialize(kUpperWingName);
  lowerWings_.Initialize(kLowerWingName);
  ring_.Initialize(kLineName);
}

void HudLockMarkEffect::Update(const std::vector<LockMarkSource> &sources, bool isFull) {
  for (Mark &mark : marks_) {
    mark.age += kDeltaTime;
    mark.lost += kDeltaTime;
  }

  for (const LockMarkSource &source : sources) {
    auto it = std::find_if(marks_.begin(), marks_.end(),
                           [&](const Mark &m) { return m.id == source.id && !m.leaving; });
    if (it == marks_.end()) {
      marks_.push_back(Mark{source.id, source.screenPos});
      it = marks_.end() - 1;
    }
    it->pos = source.screenPos;
    it->radius = source.screenRadius;
    it->shot = source.shot;
    // 撃ったあとは、色を変えない(撃つと捕まえた数が 0 に戻り、金色から紫へ戻ってしまうため)
    if (!source.shot) it->full = isFull;
    it->lost = 0.0f;
  }

  for (Mark &mark : marks_) {
    if (!mark.leaving && mark.lost > kLostGrace) {
      mark.leaving = true;
      mark.lost = 0.0f; // ここからは、消える動きの経過時間に使う
    }
  }
  marks_.erase(std::remove_if(marks_.begin(), marks_.end(),
                              [](const Mark &m) {
                                return m.leaving && m.lost >= (m.shot ? kBurstSeconds : kFadeSeconds);
                              }),
               marks_.end());
}

void HudLockMarkEffect::Draw() {
  for (const Mark &mark : marks_) {
    if (mark.leaving) {
      DrawLeaving_(mark);
    } else {
      DrawActive_(mark);
    }
  }
}

void HudLockMarkEffect::DrawWings_(const Mark &mark, float open, float spread, float alpha) {
  const float unit = Unit(mark.radius);
  const float pixel = kWingPixel * std::min(unit / kMinUnit, kWingMaxScale);
  const float size = kWingTexture * pixel;
  // 付け根から画像の中心までのずれ。横は、翅の開き具合で縮める
  const float centerOffsetX = (kWingTexture * 0.5f - kWingHingeX) * pixel * open;
  const float x = unit * kHingeOffsetX * spread + centerOffsetX;
  const float upperY = mark.pos.y + unit * kUpperOffsetY * spread + (kWingTexture * 0.5f - kUpperHingeY) * pixel;
  const float lowerY = mark.pos.y + unit * kLowerOffsetY * spread + (kWingTexture * 0.5f - kLowerHingeY) * pixel;
  const Vector2 drawSize{size * open, size};

  upperWings_.Add({mark.pos.x + x, upperY}, drawSize);
  upperWings_.Add({mark.pos.x - x, upperY}, drawSize, 0.0f, true);
  lowerWings_.Add({mark.pos.x + x, lowerY}, drawSize);
  lowerWings_.Add({mark.pos.x - x, lowerY}, drawSize, 0.0f, true);

  const UiGlowStyle &style = mark.full ? AimPalette::kLockFull : AimPalette::kLock;
  upperWings_.Draw(style, alpha);
  lowerWings_.Draw(style, alpha);
}

void HudLockMarkEffect::DrawActive_(const Mark &mark) {
  const Vector2 &p = mark.pos;
  const float unit = Unit(mark.radius);
  const UiGlowStyle &style = mark.full ? AimPalette::kLockFull : AimPalette::kLock;
  if (mark.age < kGatherEnd) {
    const float t = mark.age / kGatherEnd;
    const float endRadius = unit * kSnapRingStart;
    for (int i = 0; i < kGatherCount; ++i) {
      const float u = EaseOut(t * (1.0f + kGatherDelay) - kGatherDelay * static_cast<float>(i) / kGatherCount);
      const float angle = kTwoPi * static_cast<float>(i) / kGatherCount + u * kGatherSwirl;
      const float radius = endRadius + std::max(0.0f, kGatherRadius - endRadius) * (1.0f - u);
      flakes_.Add({p.x + std::cos(angle) * radius, p.y + std::sin(angle) * radius},
                  {kGatherFlakeSize, kGatherFlakeSize}, angle + u * kPi);
    }
    flakes_.Draw(style, std::min(1.0f, t * kGatherFadeInRate));
    return;
  }

  if (mark.age < kSnapEnd) {
    const float u = EaseOut((mark.age - kGatherEnd) / (kSnapEnd - kGatherEnd));
    DrawWings_(mark, 1.0f, kSnapStartSpread + (1.0f - kSnapStartSpread) * u, u);
    ring_.AddRing(p, unit * (kSnapRingStart + (kSnapRingEnd - kSnapRingStart) * u), kSnapRingWidth);
    ring_.Draw(style, 1.0f - u);
    return;
  }

  float open = 1.0f;
  if (mark.age < kFlapEnd) {
    open = 1.0f - kFlapDepth * std::sin((mark.age - kSnapEnd) / (kFlapEnd - kSnapEnd) * kPi);
  } else {
    open = 1.0f - kIdleFlapDepth * (0.5f - 0.5f * std::cos((mark.age - kFlapEnd) * kIdleFlapSpeed));
  }
  DrawWings_(mark, open, 1.0f, 1.0f);
  for (int i = 0; i < kOrbitCount; ++i) {
    const float angle = mark.age * kOrbitSpeed + kTwoPi * static_cast<float>(i) / kOrbitCount;
    flakes_.Add({p.x + std::cos(angle) * unit * kOrbitRadiusX, p.y + std::sin(angle) * unit * kOrbitRadiusY},
                {kOrbitFlakeSize, kOrbitFlakeSize}, angle);
  }
  flakes_.Draw(style);
}

void HudLockMarkEffect::DrawLeaving_(const Mark &mark) {
  if (!mark.shot) {
    DrawWings_(mark, 1.0f, 1.0f, 1.0f - mark.lost / kFadeSeconds);
    return;
  }
  const float t = mark.lost / kBurstSeconds;
  const float spread = EaseOut(t);
  for (int i = 0; i < kBurstCount; ++i) {
    const float angle = kTwoPi * static_cast<float>(i) / kBurstCount;
    const float radius =
        kBurstStartRadius + spread * (kBurstSpread + kBurstSpreadStep * static_cast<float>(i % kBurstSpreadKinds));
    flakes_.Add({mark.pos.x + std::cos(angle) * radius, mark.pos.y + std::sin(angle) * radius + t * t * kBurstFall},
                {kBurstFlakeSize, kBurstFlakeSize}, angle + t * kBurstSpin);
  }
  flakes_.Draw(mark.full ? AimPalette::kLockFull : AimPalette::kLock, 1.0f - t);
}
