#pragma once
#include <array>

#include "AbsoluteEngine/graphics/primitive/ArcRing.h"
#include "AbsoluteEngine/scene/Component.h"

// 突風の見た目(仮)。切れ目のある輪を、進む向きに重ねて回し、渦に見せる。輪の大きさは、当たりの半径に合わせる。
// 竜巻の本番の見た目に差し替えるときは、このクラスを置き換える(動きと当たりは GustComponent が持つので、影響しない)
class GustVisualComponent : public AbsoluteEngine::IComponent {
public:
  std::string GetTypeName() const override { return "GustVisualComponent"; }
  // 雲の中を飛んでも見えるように、雲の合成のあとに描く
  void DrawAfterClouds() override;

private:
  static constexpr size_t kRingCount = 3;
  std::array<ArcRing, kRingCount> rings_;
  bool ready_ = false;
  bool initializeFailed_ = false;
};
