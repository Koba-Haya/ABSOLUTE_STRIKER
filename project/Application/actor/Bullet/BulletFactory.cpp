#include "BulletFactory.h"
#include "GustComponent.h"
#include "GustVisualComponent.h"
#include "BulletTag.h"
#include "HomingBulletComponent.h"
#include "RibbonTrailComponent.h"
#include "AbsoluteEngine/scene/GameObject.h"
#include "AbsoluteEngine/scene/ColliderComponent.h"

namespace {
// ホーミング弾の尾の色。背景が青い空なので、水色系ではなく暖色にして目立たせる(加算合成で、芯は白く光る)
constexpr Vector4 kHomingTrailColor = { 1.0f, 0.55f, 0.15f, 1.0f };

// ホーミング弾の GameObject の名前
constexpr const char* kHomingBulletName = "PlayerHomingBullet";

// ホーミング弾の尾の太さ・長さ。画面全体が動く中でも目で追えるよう、既定値(幅 0.4、寿命 0.5 秒、尾は尖る)より太く長くする
constexpr float kHomingTrailWidth = 0.8f;
constexpr float kHomingTrailLifetime = 0.7f;
// 尾の幅の割合。0 だと尾が針のように細くなり、見えなくなるので、少し幅を残す
constexpr float kHomingTrailTailWidthRatio = 0.2f;

// ホーミング弾の尾の設定(間隔と点の上限は RibbonTrail::Params の既定値を使う)
RibbonTrail::Params MakeHomingTrailParams() {
  RibbonTrail::Params params;
  params.color = kHomingTrailColor;
  params.width = kHomingTrailWidth;
  params.lifetime = kHomingTrailLifetime;
  params.tailWidthRatio = kHomingTrailTailWidthRatio;
  return params;
}
} // namespace

namespace BulletFactory {

std::shared_ptr<AbsoluteEngine::GameObject> CreatePlayerHoming(const HomingBulletSpec& spec, AbsoluteEngine::ISpawner& spawner) {
  // 弾自体は描かない(モデルを付けない)。尾のリボンだけで見せる
  auto bulletObj = std::make_shared<AbsoluteEngine::GameObject>(kHomingBulletName);
  bulletObj->SetTag(BulletTag::kPlayer);

  AbsoluteEngine::ColliderComponent::Settings colliderSettings;
  colliderSettings.type   = AbsoluteEngine::ColliderComponent::Type::Sphere;
  colliderSettings.radius = spec.radius;
  bulletObj->AddComponent(std::make_unique<AbsoluteEngine::ColliderComponent>(colliderSettings));
  bulletObj->SetPosition(spec.startPos);

  auto homingComp = std::make_unique<HomingBulletComponent>();
  homingComp->Initialize(spec.startPos, spec.controlPos, spec.duration, spec.target);
  bulletObj->AddComponent(std::move(homingComp));

  // 軌跡の記録。弾の移動(HomingBulletComponent)のあとに Update されるよう、後から追加する
  auto trailComp = std::make_unique<RibbonTrailComponent>(spawner);
  trailComp->Initialize(MakeHomingTrailParams());
  bulletObj->AddComponent(std::move(trailComp));
  return bulletObj;
}

std::shared_ptr<AbsoluteEngine::GameObject> CreatePlayerGust(const Vector3& position, const Vector3& direction,
                                                             const GustSettings& settings, const AbsoluteEngine::IScreenView& view) {
  auto gustObj = std::make_shared<AbsoluteEngine::GameObject>("PlayerGust");
  gustObj->SetTag(BulletTag::kPlayer);

  AbsoluteEngine::ColliderComponent::Settings colliderSettings;
  colliderSettings.type = AbsoluteEngine::ColliderComponent::Type::Sphere;
  colliderSettings.radius = settings.startRadius; // 進むと、GustComponent が広げる
  gustObj->AddComponent(std::make_unique<AbsoluteEngine::ColliderComponent>(colliderSettings));
  gustObj->SetPosition(position);

  auto motion = std::make_unique<GustComponent>(settings, view);
  GustComponent* launcher = motion.get();
  gustObj->AddComponent(std::move(motion));
  launcher->Launch(direction); // 持ち主が決まったあとに呼ぶ
  gustObj->AddComponent(std::make_unique<GustVisualComponent>());
  return gustObj;
}

} // namespace BulletFactory
