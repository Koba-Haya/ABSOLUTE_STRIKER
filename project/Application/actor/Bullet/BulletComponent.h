#pragma once
#include "Type/Vector.h"
#include "AbsoluteEngine/scene/Component.h"
#include "AbsoluteEngine/scene/GameObject.h"

namespace AbsoluteEngine {
class IScreenView;
}

class BulletComponent : public AbsoluteEngine::IComponent {
public:
  BulletComponent() = default;
  ~BulletComponent() override = default;

  void Initialize(const Vector3 &vel);
  // 以後の動きを、カメラから見た座標で進める(カメラと一緒に移動し、向きも一緒に回る)。
  // レールを進むカメラの画面上で、弾が撃った瞬間の照準へまっすぐ飛んで見えるようにするため(自機の弾に使う)。
  // 位置と速度を入れたあと(BulletBuilder::Launch のあと)に呼ぶ。Initialize で解除される。
  // view は所有しない。弾より長く生きること
  void FollowView(const AbsoluteEngine::IScreenView &view);
  void Update(float deltaTime) override;
  void OnCollision(AbsoluteEngine::GameObject* other) override;
  
  std::string GetTypeName() const override { return "BulletComponent"; }

  bool IsActive() const { return isActive_; }
  void Deactivate() { isActive_ = false; }
  float GetCollisionRadius() const { return radius_; }

  // 自機の通常弾で撃ち落とせる弾か(敵弾用)。既定は true
  bool CanBeShotDown() const { return canBeShotDown_; }
  void SetCanBeShotDown(bool canBeShotDown) { canBeShotDown_ = canBeShotDown; }

private:
  Vector3 velocity_{ 0, 0, 0 };
  // FollowView を呼んだ弾だけが使う。nullptr ならワールド座標で進む。
  // local の x, y, z は、カメラの右、上、前の成分
  const AbsoluteEngine::IScreenView *followView_ = nullptr;
  Vector3 localPosition_{ 0, 0, 0 };
  Vector3 localVelocity_{ 0, 0, 0 };
  bool isActive_ = false;
  float lifeTimer_ = 0.0f;
  float maxLife_ = 3.0f; // 3秒で消滅
  float radius_ = 0.2f;  // 当たり判定半径
  bool canBeShotDown_ = true; // 通常弾で撃ち落とせるか(敵弾にだけ意味がある)
};
