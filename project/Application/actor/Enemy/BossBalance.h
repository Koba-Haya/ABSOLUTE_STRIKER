#pragma once
#include <array>
#include <cstddef>
#include <vector>

#include "BossAttackPlan.h"
#include "BossPhase.h"
#include "BossShieldPlan.h"

// フェーズ 1 つ分の調整値。
struct BossPhaseBalance {
    // このフェーズに入る HP の境目(最大 HP に対する、残りの割合。この割合以下で、このフェーズへ進む)。最初のフェーズは 0
    float enterHpRatio = 0.0f;
    // このフェーズの攻撃の並び(順番に行い、最後まで進んだら先頭へ戻る)
    std::vector<BossAttackSpec> attacks;
};

// ボス 1 種類の、ゲームバランスに関わる調整値の一式(最大 HP、フェーズの境目、フェーズごとの攻撃の並び、シールドの数値)。
//
// 分けた理由: これらを、コード内の定数(以前は BossAttackPlan.h の表、BossComponent.cpp の割合、BossShieldDefaults)に置くと、
// 調整のたびに再ビルドが要り、プランナーが触れない。外部ファイル(resources/app/boss/*.json)に出し、読み込んだ結果を、この型で持つ。
// 値の読み込みと検証は BossBalanceCatalog が行う。このクラスは、読み込み済みの値を保持し、そこから引く計算(攻撃の選択、HP の境目)だけを持つ。
// 状態クラスは、グローバルな表ではなく、IBossActions::GetBalance を通して、この値を読む(依存が見える)。
class BossBalance {
public:
    // maxHp: 最大 HP。phases: フェーズごとの調整値(BossPhase の順)。shield: シールドの数値。
    // 値の正しさ(フェーズの境目が並び順に小さくなる、攻撃が 1 つ以上あるなど)は、呼び出し側(BossBalanceCatalog)が検証済みであること
    BossBalance(int maxHp, const std::array<BossPhaseBalance, kBossPhaseCount>& phases, const BossShieldParams& shield);

    int GetMaxHp() const { return maxHp_; }
    const BossShieldParams& GetShield() const { return shield_; }

    // フェーズの表から、index 番目の攻撃を取り出す。index が表の長さを超えたら、先頭へ戻る(剰余)
    const BossAttackSpec& PickAttack(BossPhase phase, std::size_t index) const;

    // nextPhase に入る HP の境目(この値以下になると、そのフェーズへ進む)。最初のフェーズには「入る」境目がないので 0
    int BoundaryHpOf(BossPhase nextPhase) const;
    // HP の残りから、いるべきフェーズ
    BossPhase PhaseFromHp(int hp) const;

private:
    // フェーズの調整値を、範囲外のフェーズ(キャストで作った不正な値)のときは最初のフェーズのものにして返す
    const BossPhaseBalance& GetPhase_(BossPhase phase) const;

    int maxHp_;
    std::array<BossPhaseBalance, kBossPhaseCount> phases_;
    BossShieldParams shield_;
};
