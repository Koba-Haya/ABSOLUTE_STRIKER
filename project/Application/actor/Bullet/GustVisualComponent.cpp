#include "GustVisualComponent.h"

#include "AbsoluteEngine/graphics/Renderer.h"
#include "AbsoluteEngine/scene/GameObject.h"
#include "GustComponent.h"

namespace {
constexpr float kRingSpacing = 2.5f; // 輪を後ろへ並べる間隔(ユニット)
constexpr float kRingShrink = 0.22f; // 後ろの輪ほど小さくする割合(渦の尖り)
constexpr float kSpinSpeed = 14.0f;  // 回る速さ(ラジアン / 秒)
constexpr float kSpinOffset = 1.3f;  // 輪ごとの回転のずれ(ラジアン)
constexpr float kOuterRadius = 0.85f; // 板の半分を 1 とした輪の外側の半径(当たりの半径に合わせる)
constexpr float kInnerRadius = 0.68f;
constexpr uint32_t kArcCount = 3;
constexpr float kGapRatio = 0.4f;
constexpr float kTipSoftness = 0.45f;
constexpr float kAlpha = 0.85f;
constexpr Vector4 kEdgeColor{0.10f, 0.55f, 0.75f, 1.0f}; // 白い雲の上でも形が分かる青緑
constexpr Vector4 kCoreColor{0.85f, 1.0f, 1.0f, 1.0f};
} // namespace

void GustVisualComponent::DrawAfterClouds() {
  if (!GetOwner() || initializeFailed_) return;
  const auto *gust = GetOwner()->GetComponent<GustComponent>();
  if (!gust) return;

  auto *renderer = Renderer::GetInstance();
  if (!ready_) {
    for (ArcRing &ring : rings_) {
      if (!renderer->InitializeArcRing(ring)) {
        initializeFailed_ = true; // 見た目が出ないだけで、動きと当たりは続く
        return;
      }
    }
    ready_ = true;
  }

  const Vector3 head = GetOwner()->GetTransform().translate;
  const Vector3 direction = gust->GetWorldDirection();
  for (size_t i = 0; i < kRingCount; ++i) {
    const float order = static_cast<float>(i);
    const Vector3 center{head.x - direction.x * kRingSpacing * order, head.y - direction.y * kRingSpacing * order,
                         head.z - direction.z * kRingSpacing * order};
    ArcRing::Params params;
    params.innerRadius = kInnerRadius;
    params.outerRadius = kOuterRadius;
    params.arcCount = kArcCount;
    params.gapRatio = kGapRatio;
    params.rotation = gust->GetAge() * kSpinSpeed + kSpinOffset * order;
    params.tipSoftness = kTipSoftness;
    params.edgeColor = kEdgeColor;
    params.coreColor = kCoreColor;
    params.alpha = kAlpha;
    rings_[i].SetParams(params);
    const float radius = gust->GetRadius() * (1.0f - kRingShrink * order);
    rings_[i].SetBillboardTransform(center, radius / kOuterRadius, renderer->GetViewMatrix(), renderer->GetProjectionMatrix());
    renderer->DrawArcRing(&rings_[i]);
  }
}
