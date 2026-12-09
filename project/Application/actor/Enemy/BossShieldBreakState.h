#pragma once
#include "BossShieldStageState.h"

// ボスの状態: シールドの成功(砕けた)。溜めの演出を止めて、ボスがひるむ。少しの間、攻撃しない(自機の攻撃のチャンス)。
// 次へ進む条件: ひるむ時間が過ぎた -> シールドを終え、フェーズを進めて、待機(BossIdleState)へ
class BossShieldBreakState : public BossShieldStageState {
public:
    // nextPhase: シールドが終わったときに進めるフェーズ。params: シールドの数値。耐久は 0(壊れた)
    BossShieldBreakState(BossPhase nextPhase, const BossShieldParams& params) : BossShieldStageState(nextPhase, kBrokenShieldHp, params) {}

    void Enter(IBossActions& actions) override;

private:
    float Seconds_() const override { return GetParams().breakStaggerSeconds; }
    BossShieldStage ViewStage_() const override { return BossShieldStage::Break; }
    void OnTimeUp_(IBossActions& actions) override { Finish_(actions); }

    static constexpr int kBrokenShieldHp = 0;
};
