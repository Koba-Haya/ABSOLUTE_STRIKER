#pragma once
#include <vector>

#include "AbsoluteEngine/scene/Component.h"
#include "GustSettings.h"
#include "Type/Vector.h"

namespace AbsoluteEngine {
class GameObject;
class IScreenView;
} // namespace AbsoluteEngine

// 突風 1 発の動き。大きくなりながら前へ進み、雲と敵は通り抜け、島に当たるか射程の終わりで散って消える。
// 散っている間は、その場に残る(当たらず、雲も晴らさない)。見た目が、散る進み具合を読んで薄れる。
//
// 雲を直接は削らない: 通り道に「どこを、どれだけ晴らすか」を記録するだけにして、シーン側(GustCloudClearing)が雲へ反映する。
// 弾の部品が、雲を持つシーンを知らずに済むようにするため。
// 敵への当たりは、当たり判定の球(この部品が半径を広げる)で受け、同じ相手には 1 発につき 1 回だけ当たる。
class GustComponent : public AbsoluteEngine::IComponent {
public:
  // 雲を晴らす 1 か所分
  struct ClearStamp {
    Vector3 position;
    float radius;
    float power;
  };

  // view: カメラの向きと位置(突風は、カメラと一緒に進む)。所有しない。この部品より長く生きること
  GustComponent(const GustSettings &settings, const AbsoluteEngine::IScreenView &view);

  // 撃ち出す。direction: 進む向き(ワールド、長さ 1)。GameObject の位置を決めたあとに呼ぶ
  void Launch(const Vector3 &direction);

  void Update(float deltaTime) override;
  std::string GetTypeName() const override { return "GustComponent"; }

  // victim への当たりを受け付けるか。初めて当たる相手なら true(以後、同じ相手には false)
  bool TryHit(const AbsoluteEngine::GameObject *victim);
  // 前に呼んでから記録された、雲を晴らす場所を受け取る(受け取ったものは消える)
  std::vector<ClearStamp> ConsumeClearStamps();

  // 雲を削ったことを知らせる(GustCloudClearing が呼ぶ)。しばらく「雲を巻き込んでいる」状態になる
  void NotifyCaughtCloud() { cloudCarry_ = 1.0f; }
  // 雲を巻き込んでいる度合い(0 から 1。雲を抜けると、だんだん 0 へ戻る)
  float GetCloudCarry() const { return cloudCarry_; }

  float GetRadius() const { return radius_; } // 当たり(穴あけと敵)の半径
  float GetVisualRadius() const { return radius_ * settings_.visualScale; } // 竜巻の見た目の半径
  float GetAge() const { return age_; }
  // 散る進み具合(0 = 飛んでいる、1 = 消える)
  float GetFade() const { return fade_; }
  bool IsEnding() const { return ending_; }
  // 直前の更新で進んだ、ワールドの速度(煙や粒を、突風と一緒に流すのに使う)
  const Vector3 &GetWorldVelocity() const { return worldVelocity_; }

private:
  // 飛ぶのをやめて、散り始める(当たり判定を外す)
  void End_();

  const AbsoluteEngine::IScreenView &view_;
  GustSettings settings_;
  Vector3 localPosition_{0.0f, 0.0f, 0.0f};  // カメラの右、上、前の成分
  Vector3 localDirection_{0.0f, 0.0f, 1.0f}; // 同上
  float travelled_ = 0.0f;                   // カメラから見て進んだ距離
  float sinceStamp_ = 0.0f;                  // 前に記録してから、ワールドで進んだ距離
  float radius_ = 0.0f;
  float age_ = 0.0f;
  float cloudCarry_ = 0.0f;
  Vector3 worldVelocity_{0.0f, 0.0f, 0.0f};
  float fade_ = 0.0f;
  bool ending_ = false;
  std::vector<const AbsoluteEngine::GameObject *> hitVictims_; // 当たり済みの相手(比べるだけで、中は見ない)
  std::vector<ClearStamp> stamps_;
};
