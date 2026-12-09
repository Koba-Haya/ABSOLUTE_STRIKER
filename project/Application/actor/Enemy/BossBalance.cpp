#include "BossBalance.h"

#include <cmath>
#include <utility>

namespace {
// 割合から HP の値を求めるときの、浮動小数点の誤差(30 x 2/3 = 20 が、19.9999 になって切り捨てられないようにする)
constexpr float kHpBoundaryEpsilon = 0.0001f;
} // namespace

BossBalance::BossBalance(int maxHp, std::array<BossPhaseBalance, kBossPhaseCount> phases, const BossShieldParams& shield)
    : maxHp_(maxHp), phases_(std::move(phases)), shield_(shield) {}

const BossPhaseBalance& BossBalance::GetPhase_(BossPhase phase) const {
    const std::size_t index = static_cast<std::size_t>(phase);
    return phases_[index < kBossPhaseCount ? index : static_cast<std::size_t>(BossPhase::Phase1)];
}

const BossAttackSpec& BossBalance::PickAttack(BossPhase phase, std::size_t index) const {
    const std::vector<BossAttackSpec>& attacks = GetPhase_(phase).attacks;
    return attacks[index % attacks.size()]; // 攻撃が 1 つ以上あることは、読み込みのときに検証済み
}

int BossBalance::BoundaryHpOf(BossPhase nextPhase) const {
    const float ratio = GetPhase_(nextPhase).enterHpRatio;
    return static_cast<int>(std::floor(static_cast<float>(maxHp_) * ratio + kHpBoundaryEpsilon));
}

BossPhase BossBalance::PhaseFromHp(int hp) const {
    const float hpRatio = static_cast<float>(hp) / static_cast<float>(maxHp_);
    // 後ろのフェーズ(境目が低い)から順に、境目を切っているかを調べる。どこも切っていなければ最初のフェーズ(添え字 0 は、境目がないので調べない)
    for (std::size_t phase = kBossPhaseCount - 1; phase >= 1; --phase) {
        if (hpRatio <= phases_[phase].enterHpRatio) return static_cast<BossPhase>(phase);
    }
    return BossPhase::Phase1;
}
