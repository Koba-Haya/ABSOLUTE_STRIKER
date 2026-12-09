#pragma once
#include <memory>
#include <vector>

#include "ActionDemoScript.h"
#include "Application/actor/Player/PlayerInput.h"

class RailCameraComponent;
class StageClouds;
namespace AbsoluteEngine {
struct ComponentDeps;
class GameObject;
}

// 展示のアクションのデモを進める。台本(ActionDemoScript)のとおりに、レールの速さを変え、敵を出し、
// 自機の操作(照準の移動と発射ボタン)を作る。弾や当たり判定は、人が遊ぶときと同じ処理が動く。
//
// 分けた理由: 「デモの進行と操作づくり」だけを担当する。シーンは毎フレーム Update を呼び、終わったらやり直すだけ
class ActionDemoDirector : public IPlayerInputSource {
public:
  // 台本を最初から始める
  void Reset();

  // 世界の更新の前に毎フレーム呼ぶ。deps: 敵を出す窓口と、画面と敵の一覧を調べる窓口
  void Update(float deltaTime, const AbsoluteEngine::ComponentDeps &deps, RailCameraComponent &rail, const StageClouds &clouds);

  // 台本を最後まで進めたか
  bool IsFinished() const { return step_ >= ActionDemoScript::kSteps.size(); }

  PlayerInputState Poll(const Vector2 &cursorPos) override;

private:
  void EnterStep_(const AbsoluteEngine::ComponentDeps &deps, RailCameraComponent &rail);
  // 今の段の照準の行き先(画面座標)を target_ へ入れる。行き先が無ければ、前の値のまま
  void UpdateTarget_(const AbsoluteEngine::ComponentDeps &deps, const StageClouds &clouds);

  size_t step_ = 0;
  float stepTime_ = 0.0f;
  bool entered_ = false;      // 今の段の始まりの処理を済ませたか
  Vector2 target_{640.0f, 360.0f};
  bool fireHeld_ = false;
  bool fireReleased_ = false; // 次の Poll で 1 回だけ伝える
  std::vector<std::weak_ptr<AbsoluteEngine::GameObject>> spawned_;
};
