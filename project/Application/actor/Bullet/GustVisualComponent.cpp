#include "GustVisualComponent.h"

#include <algorithm>
#include <cmath>

#include "AbsoluteEngine/graphics/Renderer.h"
#include "AbsoluteEngine/graphics/particle/ParticleManager.h"
#include "AbsoluteEngine/scene/GameObject.h"
#include "GustComponent.h"
#include "GustEffectParticles.h"
#include "Method.h"

namespace {
constexpr float kTwoPi = 6.2831853f;
constexpr float kAppearSeconds = 0.12f; // 撃った直後に、大きくなりながら現れる時間
constexpr float kAppearStartScale = 0.4f;
constexpr float kBodyAlpha = 1.0f;      // 全体の濃さ(筋の間は薄いので、奥の敵は透けて見える)

// 色(リニア)。白い雲の上でも形が読めるように、影を濃くした青緑
constexpr Vector4 kDarkColor{0.02f, 0.18f, 0.28f, 1.0f};
constexpr Vector4 kMidColor{0.16f, 0.60f, 0.66f, 1.0f};
constexpr Vector4 kBrightColor{0.85f, 1.00f, 0.96f, 1.0f};

// 層の並び(先ほど下に描く)。値の意味は TornadoMesh::Layer
//   形, 下(内)の半径, 上(外)の半径, 下の高さ, 上の高さ, うねり, 傾き, 回る速さ, 筋の本数, 筋の短さ, 傾き, しきい値, 濃さ
constexpr TornadoMesh::Layer kLayers[] = {
    // 芯: 細く濃い漏斗
    {TornadoMesh::Shape::Funnel, 0.16f, 0.55f, -1.00f, 1.00f, 0.12f, 0.00f, 1.6f, 14.0f, 0.8f, 3.0f, 0.25f, 1.00f},
    // 本体: 渦の筋
    {TornadoMesh::Shape::Funnel, 0.26f, 0.86f, -0.95f, 1.06f, 0.17f, 0.00f, 2.3f, 19.0f, 0.7f, 4.5f, 0.48f, 0.95f},
    // 外側: まばらにほどける筋
    {TornadoMesh::Shape::Funnel, 0.40f, 1.14f, -0.85f, 0.90f, 0.24f, 0.00f, 1.2f, 13.0f, 0.9f, 4.0f, 0.57f, 0.75f},
    // 足元の輪
    {TornadoMesh::Shape::Band, 0.30f, 1.40f, -0.90f, 0.00f, 0.50f, 0.05f, 1.7f, 7.0f, 0.8f, 0.8f, 0.32f, 1.00f},
    // 横に流れる風の線(高さ違いで 3 本)
    {TornadoMesh::Shape::Band, 0.78f, 0.94f, -0.35f, 0.00f, 0.70f, 0.18f, 2.6f, 2.0f, 1.0f, 0.4f, 0.46f, 0.95f},
    {TornadoMesh::Shape::Band, 0.98f, 1.10f, 0.22f, 0.00f, 0.55f, 0.13f, 2.0f, 2.0f, 1.1f, 0.5f, 0.50f, 0.85f},
    {TornadoMesh::Shape::Band, 0.90f, 1.03f, 0.68f, 0.00f, 0.80f, 0.20f, 3.1f, 2.0f, 0.9f, 0.4f, 0.48f, 0.85f},
};

// 足元の煙
constexpr float kSmokePerSecond = 60.0f;
constexpr int kSmokeBurstCount = 26;     // 散るときに一度に出す数
constexpr float kSmokeRing = 0.75f;      // 出す位置の半径(突風の半径に対する割合)
constexpr float kSmokeHeight = -0.8f;    // 出す高さ(同上)
constexpr float kSmokeSwirlSpeed = 1.6f; // 回る向きの速さ(同上、毎秒)
constexpr float kSmokeRise = 0.5f;
constexpr float kSmokeStartSize = 0.30f;
constexpr float kSmokeEndSize = 0.80f;
constexpr float kSmokeLife = 0.5f;
constexpr Vector4 kSmokeColor{0.42f, 0.72f, 0.74f, 0.55f};
constexpr int kLaunchSmokeCount = 14;    // 撃ち始めに一度に出す数

// 巻き込んだ雲のかたまり
constexpr float kCloudPuffPerSecond = 55.0f;
constexpr float kCloudPuffRadiusMin = 0.75f; // 出す位置(当たりの半径に対する割合)
constexpr float kCloudPuffRadiusMax = 1.15f;
constexpr float kCloudPuffTargetRadius = 0.6f; // 吸い込まれる先(見た目の半径に対する割合)
constexpr float kCloudPuffSwirlSpeed = 2.6f;
constexpr float kCloudPuffRise = 1.1f;
constexpr float kCloudPuffStartSize = 0.65f;
constexpr float kCloudPuffEndSize = 0.25f;
constexpr float kCloudPuffLife = 0.6f;
constexpr Vector4 kCloudPuffColor{0.92f, 0.95f, 1.0f, 0.8f};
constexpr Vector4 kCloudTint{0.80f, 0.90f, 0.98f, 1.0f}; // 雲を巻き込んでいる間、本体の色を寄せる先
constexpr float kCloudTintStrength = 0.6f;

// 飛び散る風の粒
constexpr float kSparkPerSecond = 70.0f;
constexpr float kSparkTargetRadius = 0.7f; // 吸い込まれる先(見た目の半径に対する割合)
constexpr float kSparkSwirlSpeed = 4.0f;
constexpr float kSparkRise = 1.2f;
constexpr float kSparkLength = 0.34f;
constexpr float kSparkWidth = 0.07f;
constexpr float kSparkTilt = 0.35f;      // 画面の上での傾きの幅(ラジアン)
constexpr float kSparkLife = 0.3f;
constexpr Vector4 kSparkColor{0.88f, 1.0f, 0.95f, 0.9f};
} // namespace

GustVisualComponent::GustVisualComponent() : random_(std::random_device{}()) { GustEffectParticles::EnsureGroups(); }

float GustVisualComponent::Random_(float low, float high) { return std::uniform_real_distribution<float>(low, high)(random_); }

void GustVisualComponent::Update(float deltaTime) {
  if (!GetOwner()) return;
  const auto *gust = GetOwner()->GetComponent<GustComponent>();
  if (!gust) return;

  if (gust->IsEnding()) {
    // 散り始めに、まとめて煙を出す
    if (!burstDone_) {
      burstDone_ = true;
      for (int i = 0; i < kSmokeBurstCount; ++i) EmitSmoke_(*gust, true);
    }
    return;
  }
  if (!launchDone_) {
    launchDone_ = true;
    for (int i = 0; i < kLaunchSmokeCount; ++i) EmitSmoke_(*gust, false);
  }
  if (gust->GetCloudCarry() > 0.0f) {
    for (cloudPuffCarry_ += kCloudPuffPerSecond * gust->GetCloudCarry() * deltaTime; cloudPuffCarry_ >= 1.0f; cloudPuffCarry_ -= 1.0f) {
      EmitCaughtCloud_(*gust);
    }
  }
  for (smokeCarry_ += kSmokePerSecond * deltaTime; smokeCarry_ >= 1.0f; smokeCarry_ -= 1.0f) EmitSmoke_(*gust, false);
  for (sparkCarry_ += kSparkPerSecond * deltaTime; sparkCarry_ >= 1.0f; sparkCarry_ -= 1.0f) EmitSpark_(*gust);
}

void GustVisualComponent::EmitSmoke_(const GustComponent &gust, bool burst) {
  const float radius = gust.GetVisualRadius();
  const Vector3 center = GetOwner()->GetTransform().translate;
  const float angle = Random_(0.0f, kTwoPi);
  const float c = std::cos(angle);
  const float s = std::sin(angle);
  // 散るときは、胴の高さ全体から出す
  const float height = burst ? Random_(kSmokeHeight, -kSmokeHeight) : kSmokeHeight;
  const Vector3 position{center.x + c * radius * kSmokeRing, center.y + height * radius, center.z + s * radius * kSmokeRing};
  // 突風と一緒に流れながら回る(置いていかれて、後ろへ消えないように)
  const Vector3 &flow = gust.GetWorldVelocity();
  const Vector3 velocity{flow.x - s * radius * kSmokeSwirlSpeed, flow.y + radius * kSmokeRise, flow.z + c * radius * kSmokeSwirlSpeed};
  const float startSize = radius * kSmokeStartSize;
  const float endSize = radius * kSmokeEndSize;
  const Vector3 endScale{endSize, endSize, 1.0f};
  ParticleManager::GetInstance()->Emit(GustEffectParticles::kSmokeGroupName, position, velocity, {startSize, startSize, 1.0f},
                                       {0.0f, 0.0f, Random_(0.0f, kTwoPi)}, kSmokeLife, kSmokeColor, &endScale);
}

void GustVisualComponent::EmitSpark_(const GustComponent &gust) {
  const float radius = gust.GetVisualRadius();
  const Vector3 center = GetOwner()->GetTransform().translate;
  const float angle = Random_(0.0f, kTwoPi);
  // 本体の表面から当たりの端までの間に出し、本体へ向かって吸い込ませる
  const float distance = radius + (gust.GetRadius() - radius) * Random_(0.0f, 1.0f);
  const float inward = (distance - radius * kSparkTargetRadius) / kSparkLife;
  const float c = std::cos(angle);
  const float s = std::sin(angle);
  const Vector3 position{center.x + c * distance, center.y + Random_(-radius, radius), center.z + s * distance};
  const Vector3 &flow = gust.GetWorldVelocity();
  const Vector3 velocity{flow.x - s * radius * kSparkSwirlSpeed - c * inward, flow.y + radius * kSparkRise,
                         flow.z + c * radius * kSparkSwirlSpeed - s * inward};
  ParticleManager::GetInstance()->Emit(GustEffectParticles::kSparkGroupName, position, velocity,
                                       {radius * kSparkLength, radius * kSparkWidth, 1.0f},
                                       {0.0f, 0.0f, Random_(-kSparkTilt, kSparkTilt)}, kSparkLife, kSparkColor);
}

void GustVisualComponent::EmitCaughtCloud_(const GustComponent &gust) {
  // 雲は当たりの端(実際に削れる所)でちぎれ、回りながら本体へ吸い込まれる
  const float radius = gust.GetVisualRadius();
  const Vector3 center = GetOwner()->GetTransform().translate;
  const float angle = Random_(0.0f, kTwoPi);
  const float distance = gust.GetRadius() * Random_(kCloudPuffRadiusMin, kCloudPuffRadiusMax);
  const float inward = (distance - radius * kCloudPuffTargetRadius) / kCloudPuffLife;
  const float c = std::cos(angle);
  const float s = std::sin(angle);
  const Vector3 position{center.x + c * distance, center.y + Random_(-gust.GetRadius(), radius * 0.5f), center.z + s * distance};
  const Vector3 &flow = gust.GetWorldVelocity();
  const Vector3 velocity{flow.x - s * radius * kCloudPuffSwirlSpeed - c * inward, flow.y + radius * kCloudPuffRise,
                         flow.z + c * radius * kCloudPuffSwirlSpeed - s * inward};
  const float startSize = radius * kCloudPuffStartSize;
  const float endSize = radius * kCloudPuffEndSize;
  const Vector3 endScale{endSize, endSize, 1.0f};
  ParticleManager::GetInstance()->Emit(GustEffectParticles::kSmokeGroupName, position, velocity, {startSize, startSize, 1.0f},
                                       {0.0f, 0.0f, Random_(0.0f, kTwoPi)}, kCloudPuffLife, kCloudPuffColor, &endScale);
}

void GustVisualComponent::DrawAfterClouds() {
  if (!GetOwner() || initializeFailed_) return;
  const auto *gust = GetOwner()->GetComponent<GustComponent>();
  if (!gust) return;

  auto *renderer = Renderer::GetInstance();
  if (!ready_) {
    ready_ = renderer->InitializeTornado(tornado_);
    initializeFailed_ = !ready_; // 見た目が出ないだけで、動きと当たりは続く
    if (!ready_) return;
  }

  const float appear = std::clamp(gust->GetAge() / kAppearSeconds, 0.0f, 1.0f);
  TornadoMesh::Params params;
  params.darkColor = kDarkColor;
  // 雲を巻き込んでいる間は、本体の色を雲の白へ寄せる
  const float tint = gust->GetCloudCarry() * kCloudTintStrength;
  params.midColor = {kMidColor.x + (kCloudTint.x - kMidColor.x) * tint, kMidColor.y + (kCloudTint.y - kMidColor.y) * tint,
                     kMidColor.z + (kCloudTint.z - kMidColor.z) * tint, 1.0f};
  params.brightColor = kBrightColor;
  const Matrix4x4 inverseView = Inverse(renderer->GetViewMatrix());
  params.cameraPosition = {inverseView.m[3][0], inverseView.m[3][1], inverseView.m[3][2]};
  params.time = gust->GetAge();
  params.alpha = kBodyAlpha * appear;
  params.dissolve = gust->GetFade();
  params.layerCount = static_cast<uint32_t>(std::size(kLayers));
  std::copy(std::begin(kLayers), std::end(kLayers), params.layers.begin());
  tornado_.SetParams(params);
  const float scale = gust->GetVisualRadius() * (kAppearStartScale + (1.0f - kAppearStartScale) * appear);
  tornado_.SetTransform(GetOwner()->GetTransform().translate, scale, renderer->GetViewMatrix(), renderer->GetProjectionMatrix());
  renderer->DrawTornado(&tornado_);
}
