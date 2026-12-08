#pragma once
#include <random>

#include "AbsoluteEngine/graphics/primitive/TornadoMesh.h"
#include "AbsoluteEngine/scene/Component.h"

class GustComponent;

// 突風の見た目: 立ったまま進む、雲を巻き込む太い竜巻。
// 渦巻く筋の漏斗と、足元の輪と横に流れる風の線(TornadoMesh)に、足元の煙と飛び散る風の粒(パーティクル)を重ねる。
// 雲を通ると、白い雲のかたまりを巻き込んで回し、筋も白くなる。竜巻の本体は当たりより細く(高さは見た目の直径)、当たりの端から雲の塊や風の粒が吸い込まれる。
// 終わりは、広がりながら煙になって散る。
// 動きと当たりは GustComponent が持つので、見た目を変えてもゲームには影響しない。
class GustVisualComponent : public AbsoluteEngine::IComponent {
public:
  GustVisualComponent();

  std::string GetTypeName() const override { return "GustVisualComponent"; }
  void Update(float deltaTime) override; // 煙と粒を出す(GustComponent より後に追加すること)
  // 雲の中を飛んでも見えるように、雲の合成のあとに描く
  void DrawAfterClouds() override;

private:
  void EmitSmoke_(const GustComponent &gust, bool burst);
  void EmitSpark_(const GustComponent &gust);
  void EmitCaughtCloud_(const GustComponent &gust);
  float Random_(float low, float high);

  TornadoMesh tornado_;
  bool ready_ = false;
  bool initializeFailed_ = false;
  bool launchDone_ = false;  // 撃ち始めの煙を出したか
  bool burstDone_ = false;   // 散るときの煙を出したか
  float cloudPuffCarry_ = 0.0f;
  float smokeCarry_ = 0.0f;  // 次の煙を出すまでの端数
  float sparkCarry_ = 0.0f;
  std::mt19937 random_;
};
