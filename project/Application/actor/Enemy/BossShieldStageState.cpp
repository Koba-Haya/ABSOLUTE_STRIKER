#include "BossShieldStageState.h"
#include "BossActions.h"
#include "BossIdleState.h"
#include "Logger.h"
#include <algorithm>
#include <memory>

namespace {
// 外へ見せる状態の名札を、ログ用の文字にする(シールドの流れを、実機のログで確認するため)
const char* StageName(BossShieldStage stage) {
    // 段ごとの名札の表。添え字は BossShieldStage の値(None, Deploy, Hold, Break, Burst の順)
    static constexpr const char* kStageNames[] = {"None", "Deploy", "Hold", "Break", "Burst"};
    constexpr std::size_t kStageNameCount = sizeof(kStageNames) / sizeof(kStageNames[0]);
    static_assert(kStageNameCount == static_cast<std::size_t>(BossShieldStage::Burst) + 1,
                  "kStageNames must have one entry per BossShieldStage");

    // 範囲外の値のときは、None の名札にする
    const std::size_t index = static_cast<std::size_t>(stage);
    return kStageNames[index < kStageNameCount ? index : static_cast<std::size_t>(BossShieldStage::None)];
}
} // namespace

BossShieldStageState::BossShieldStageState(BossPhase nextPhase, int shieldHp, const BossShieldParams& params)
    : nextPhase_(nextPhase), params_(params), shieldHp_(shieldHp) {
    // 攻撃の演出(輪、粒)に渡す情報: 展開を予告、維持を溜めとして見せるので、その長さを入れる。輪は標準の見せ方。弾は撃たない
    effectCue_.telegraphSec = params_.deploySeconds;
    effectCue_.chargeSec = params_.timeLimitSeconds;
}

void BossShieldStageState::Update(IBossActions& actions, float deltaTime) {
    timer_ += deltaTime;
    if (timer_ >= Seconds_()) {
        OnTimeUp_(actions);
        return;
    }
    PublishView_(actions);
}

bool BossShieldStageState::AbsorbDamage(IBossActions& actions, int damage) {
    OnShieldHit_(actions, damage);
    return true;
}

void BossShieldStageState::OnPhaseBoundaryCrossed(IBossActions& actions, BossPhase nextPhase) {
    (void)actions;
    (void)nextPhase;
}

void BossShieldStageState::EnterStage_(IBossActions& actions, BossAttackStage attackStage) {
    Logger::GetInstance().Log("[BossShield] stage=%s shieldHp=%d nextPhase=%d", StageName(ViewStage_()), shieldHp_,
                              static_cast<int>(nextPhase_));
    actions.SetAttackStage(attackStage, effectCue_);
    PublishView_(actions);
}

float BossShieldStageState::GetStageProgress() const {
    const float seconds = Seconds_();
    return (seconds > 0.0f) ? std::clamp(timer_ / seconds, 0.0f, 1.0f) : 1.0f;
}

void BossShieldStageState::PublishView_(IBossActions& actions) const {
    BossShieldView view;
    view.stage = ViewStage_();
    view.hpRatio = static_cast<float>(shieldHp_) / static_cast<float>(params_.shieldHp);
    view.stageProgress = GetStageProgress();
    FillTime_(view);
    actions.SetShieldView(view);
}

void BossShieldStageState::Finish_(IBossActions& actions) {
    actions.SetAttackStage(BossAttackStage::None, effectCue_);
    actions.SetShieldView(BossShieldView{});
    actions.FinishShield(nextPhase_);
    actions.ChangeState(std::make_unique<BossIdleState>(0));
}
