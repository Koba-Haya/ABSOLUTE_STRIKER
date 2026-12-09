#include "BossComponent.h"
#include "../Bullet/PlayerShotHit.h"
#include "BossModelSpec.h"
#include "BossIdleState.h"
#include "AbsoluteEngine/scene/ColliderComponent.h"
#include "../Bullet/BossBulletVisualComponent.h"
#include "AbsoluteEngine/scene/GameObject.h"
#include "AbsoluteEngine/scene/ISceneQuery.h"
#include "AbsoluteEngine/scene/IScreenView.h"
#include "AbsoluteEngine/scene/ISpawner.h"
#include "AbsoluteEngine/scene/ModelComponent.h"
#include "../Bullet/BulletBuilder.h"
#include "../Bullet/BulletCatalog.h"
#include "../Bullet/BulletTag.h"
#include "Logger.h"
#include "../Player/PlayerFinder.h"
#include "../Bullet/HomingBulletComponent.h"
#include "../Player/PlayerComponent.h"
#include "GameCamera.h"
#include <cmath>

namespace {
// 攻撃の間隔・弾速・弾の数は、攻撃の表(BossAttackPlan.h)に移した

// 左右上下の揺れ幅と速さ。カメラの前方に留まる距離は、BossPlacement::kHoverDistanceFromCamera(BossComponent.h)
constexpr float kWeaveAmplitudeX = 6.0f;  // 左右の振れ幅
constexpr float kWeaveAmplitudeY = 3.0f;  // 上下の振れ幅
constexpr float kWeaveSpeedX = 0.5f;      // rad/sec
constexpr float kWeaveSpeedY = 0.7f;      // rad/sec（Xと素数っぽい比率にして周期がズレるようにする）

// ボスのモデルの正面を、カメラの方へ向けるための補正(ラジアン)。実機で、正面が奥を向いていたため、半回転(180 度)させる
constexpr float kModelFrontYawOffset = 3.14159265f;

// アニメーションの切り替えの混ぜ合わせ時間(秒)。急に切り替わって見えないようにする
constexpr float kHoverBlendSeconds = 0.25f;  // 待機へ戻る
constexpr float kAttackBlendSeconds = 0.15f; // 攻撃の予告へ入る
constexpr float kChargeBlendSeconds = 0.10f; // 溜めへ入る(予告の終わりと姿勢がつながっているので、短く)
constexpr float kFireBlendSeconds = 0.05f;   // 発射へ入る(突き出しを、すぐに始める)
constexpr float kHitBlendSeconds = 0.05f;    // 被弾のよろめきへ入る(すぐに反応して見えるよう短く)

// 攻撃の段ごとの、アニメーションの再生のしかた(表の 1 行)。クリップの名前は、モデルごとに違うので、ここには入れない(BossAttackClips が持つ)
struct AttackStageAnimStyle {
    bool loop;           // クリップを繰り返すか
    float blendSeconds;  // 前のクリップから混ぜ合わせる秒数
};

// 攻撃の段ごとの再生のしかたの表。添え字は BossAttackStage の値(None, 予告, 溜め, 発射の順)
constexpr AttackStageAnimStyle kAttackStageAnimStyles[] = {
    {false, 0.0f},                  // None: 攻撃の最中ではない(クリップは再生しない)
    {false, kAttackBlendSeconds},   // 予告
    {true,  kChargeBlendSeconds},   // 溜め: 段の長さが決まっていないので、ループさせる
    {false, kFireBlendSeconds},     // 発射
};
static_assert(sizeof(kAttackStageAnimStyles) / sizeof(kAttackStageAnimStyles[0]) == static_cast<std::size_t>(BossAttackStage::Fire) + 1,
              "kAttackStageAnimStyles must have one row per BossAttackStage");
}

void BossComponent::Update(float deltaTime) {
    if (!isActive_ || !GetOwner()) return;

    UpdateMovement(deltaTime);
    // 誘導弾の玉は、ボスの動きに合わせる(ボスが動いたあとの、ボスの位置を基準に渡す)
    if (screen_.HasCamera()) {
        orbGroup_.Update(GetOwner()->GetTransform().translate, screen_.GetRight(), screen_.GetActualUp());
    }
    UpdatePhase();

    // 状態の切り替えを済ませてから、今の状態を 1 回進める。状態の中で ChangeState が呼ばれても、
    // 切り替えは、この Update が終わったあと(次の ApplyPendingState)に行うので、実行中の状態が消えることはない
    ApplyPendingState();
    if (state_) state_->Update(*this, deltaTime);
    ApplyPendingState();

    UpdateAnimation();

    // 攻撃の演出は、口の前(muzzle ボーン)の位置に出す。モデルにそのボーンが無いとき(鷲)は、演出を出さない
    Vector3 muzzle{ 0.0f, 0.0f, 0.0f };
    const auto* model = GetOwner()->GetComponent<AbsoluteEngine::ModelComponent>();
    const bool hasMuzzle = model && model->TryGetBoneWorldPosition(BossBone::kMuzzle, muzzle);
    attackEffects_.Update(deltaTime, hasMuzzle ? &muzzle : nullptr);

    // シールドのドームの中心: ボスの位置から、正面(カメラ側。あごの側)へ、少しずらす。ボスは、カメラのほうを向いている
    Vector3 domeCenter = GetOwner()->GetTransform().translate;
    Vector3 cameraForward{ 0.0f, 0.0f, 1.0f };
    if (screen_.HasCamera()) {
        cameraForward = screen_.GetForward();
        domeCenter = { domeCenter.x - cameraForward.x * BossShieldEffectDefaults::kDomeCenterShift,
                       domeCenter.y - cameraForward.y * BossShieldEffectDefaults::kDomeCenterShift,
                       domeCenter.z - cameraForward.z * BossShieldEffectDefaults::kDomeCenterShift };
    }
    shieldEffects_.Update(deltaTime, shieldView_, domeCenter, cameraForward);
    UpdateColliderForShield_();
}

void BossComponent::DrawAfterClouds() {
    // ドームを先に描き、口の前の輪や粒を、その手前に重ねる。画面全体の白いフラッシュは、すべての手前に出すので、最後に描く
    shieldEffects_.Draw();
    attackEffects_.Draw();
    shieldEffects_.DrawFlash();
}

void BossComponent::UpdateColliderForShield_() {
    auto* collider = GetOwner()->GetComponent<AbsoluteEngine::ColliderComponent>();
    if (!collider) return;

    // 元の半径を、最初に覚える(ボスの種類ごとの定義で決まった値)
    AbsoluteEngine::ColliderComponent::Settings settings = collider->GetSettings();
    if (baseColliderRadius_ < 0.0f) baseColliderRadius_ = settings.radius;

    // シールドのドームがある間(展開と維持)は、当たり判定をドームの外側まで広げる。
    // 自機の弾が、ドームの表面で止まり、波紋が弾の当たった所から出るようにするため。ドームの中心は、ボスの位置から前へずれているので、その分を足す
    const bool domeActive = shieldView_.stage == BossShieldStage::Deploy || shieldView_.stage == BossShieldStage::Hold;
    const float target = domeActive ? BossShieldEffectDefaults::kDomeRadius + BossShieldEffectDefaults::kDomeCenterShift : baseColliderRadius_;
    if (settings.radius != target) {
        settings.radius = target;
        collider->SetSettings(settings);
    }
}

void BossComponent::ApplyPendingState() {
    // 最初の 1 回: まだ状態が無いので、待機から始める(表の 0 番目の攻撃を待つ)
    if (!state_ && !pendingState_) {
        pendingState_ = std::make_unique<BossIdleState>(0);
    }
    if (!pendingState_) return;

    if (state_) state_->Exit(*this);
    state_ = std::move(pendingState_);
    state_->Enter(*this);
}

void BossComponent::UpdateAnimation() {
    auto* model = GetOwner()->GetComponent<AbsoluteEngine::ModelComponent>();
    if (!model) return;

    // 被弾: すぐによろめく(攻撃の途中でも割り込む)。連射を受けたときも、毎回頭から再生し直す(restart)。
    // 攻撃の状態そのもの(弾を撃つ時刻)は止まらない。よろめきのアニメーションだけが、攻撃のアニメーションを一時的に上書きする
    if (hitRequested_) {
        hitRequested_ = false;
        attackStageChanged_ = false;
        model->PlayAnimation(BossAnimation::kHit, false, kHitBlendSeconds, true);
        animState_ = AnimState::Hit;
        return;
    }

    // 攻撃の段が変わったら、その段のクリップへ切り替える。よろめいている間は、切り替えない(Hit が終わってから)。
    // よろめきが終わったときに、予告か溜めの途中なら、待機へ戻らず、いまの段のクリップへ戻る(構えた姿勢へ戻る)。
    // 発射の途中なら、突き出しをやり直さず、待機へ戻る
    const bool hitFinished = animState_ == AnimState::Hit && model->IsAnimationFinished();
    if (animState_ != AnimState::Hit || hitFinished) {
        const bool backToHold = hitFinished &&
            (attackStage_ == BossAttackStage::Telegraph || attackStage_ == BossAttackStage::Charge);
        if (attackStageChanged_ || backToHold) {
            attackStageChanged_ = false;
            if (PlayAttackStageClip(*model)) return;
        }
    }

    // 予告と溜めの間は、クリップが最後まで再生されても、待機へ戻らず、最後の姿勢を保つ(次の段が始まるまで)
    const bool holdingAttackPose = animState_ == AnimState::Attack &&
        (attackStage_ == BossAttackStage::Telegraph || attackStage_ == BossAttackStage::Charge);
    // 最初の 1 回(None)と、Hit / Attack が最後まで再生されたあとは、待機へ戻る
    if (animState_ == AnimState::None || (animState_ != AnimState::Hover && !holdingAttackPose && model->IsAnimationFinished())) {
        model->PlayAnimation(BossAnimation::kHover, true, kHoverBlendSeconds, false);
        animState_ = AnimState::Hover;
    }
}

bool BossComponent::PlayAttackStageClip(AbsoluteEngine::ModelComponent& model) {
    // 段ごとのクリップ名の表(モデルごとに違う名前)。並びは BossAttackStage の順。None と、名前が nullptr の段は、切り替えない
    const char* const clips[] = {nullptr, attackClips_.telegraph, attackClips_.charge, attackClips_.fire};
    static_assert(sizeof(clips) / sizeof(clips[0]) == sizeof(kAttackStageAnimStyles) / sizeof(kAttackStageAnimStyles[0]),
                  "clips and kAttackStageAnimStyles must have the same length");

    // 段の番号で、クリップ名と、再生のしかたを引く(段ごとの分岐は書かない)
    const std::size_t stageIndex = static_cast<std::size_t>(attackStage_);
    const char* clip = clips[stageIndex];
    if (!clip) return false;
    const AttackStageAnimStyle& style = kAttackStageAnimStyles[stageIndex];

    model.PlayAnimation(clip, style.loop, style.blendSeconds, false);
    animState_ = AnimState::Attack;
    return true;
}

std::shared_ptr<AbsoluteEngine::GameObject> BossComponent::FindPlayer() const {
    return PlayerFinder::FindPlayer(query_);
}

void BossComponent::UpdateMovement(float deltaTime) {
    if (!screen_.HasCamera()) return;

    weaveTimer_ += deltaTime;

    // 位置の基準はカメラの目の位置。カメラはレールに沿って動くので、ボスもレールに追従する
    const Vector3 basePos = screen_.GetEye();
    const Vector3 forward = screen_.GetForward();
    const Vector3 right    = screen_.GetRight();
    const Vector3 up       = screen_.GetActualUp();

    const float weaveX = std::sin(weaveTimer_ * kWeaveSpeedX) * kWeaveAmplitudeX;
    const float weaveY = std::sin(weaveTimer_ * kWeaveSpeedY) * kWeaveAmplitudeY;

    GetOwner()->SetPosition({
        basePos.x + forward.x * BossPlacement::kHoverDistanceFromCamera + right.x * weaveX + up.x * weaveY,
        basePos.y + forward.y * BossPlacement::kHoverDistanceFromCamera + right.y * weaveX + up.y * weaveY,
        basePos.z + forward.z * BossPlacement::kHoverDistanceFromCamera + right.z * weaveX + up.z * weaveY
    });

    // 正面(モデルの +Z)を、カメラの方へ向ける。自機は、モデルの +Z を進行方向へ向けて飛ぶ(PlayerComponent と同じ規約)。
    // ボスは、その自機と向かい合うので、進行方向の逆(カメラの向きの逆)へ向く。左右(Y 軸)の向きだけを合わせる
    // (ボスのモデルは、自機のモデルと、書き出しの前後の向きが逆なので、kModelFrontYawOffset だけ回して合わせる)
    GetOwner()->SetRotation({ 0.0f, std::atan2(-forward.x, -forward.z) + kModelFrontYawOffset, 0.0f });
}

namespace {
// フェーズの境目(最大 HP に対する、残りの割合。この割合以下で、そのフェーズへ進む)。
// 添え字は BossPhase の値(Phase1, Phase2, Phase3 の順)。Phase1 には「入る」境目がないので 0
constexpr float kPhaseEnterHpRatios[] = {0.0f, 2.0f / 3.0f, 1.0f / 3.0f};
static_assert(sizeof(kPhaseEnterHpRatios) / sizeof(kPhaseEnterHpRatios[0]) == kBossPhaseCount,
              "kPhaseEnterHpRatios must have one entry per BossPhase");
// 割合から HP の値を求めるときの、浮動小数点の誤差(30 x 2/3 = 20 が、19.9999 になって切り捨てられないようにする)
constexpr float kHpBoundaryEpsilon = 0.0001f;

// 次のフェーズ(nextPhase)に入る HP の境目。この値以下になると、そのフェーズへ進む。Phase1 には「入る」境目がないので 0
int BoundaryHpOf(BossPhase nextPhase, int maxHp) {
    const float ratio = kPhaseEnterHpRatios[static_cast<std::size_t>(nextPhase)];
    return static_cast<int>(std::floor(static_cast<float>(maxHp) * ratio + kHpBoundaryEpsilon));
}

// HP の残りから、いるべきフェーズ
BossPhase PhaseFromHp(int hp, int maxHp) {
    const float hpRatio = static_cast<float>(hp) / static_cast<float>(maxHp);
    // 後ろのフェーズ(境目が低い)から順に、境目を切っているかを調べる。どこも切っていなければ Phase1(添え字 0 は、境目がないので調べない)
    for (std::size_t phase = kBossPhaseCount - 1; phase >= 1; --phase) {
        if (hpRatio <= kPhaseEnterHpRatios[phase]) return static_cast<BossPhase>(phase);
    }
    return BossPhase::Phase1;
}
} // namespace

int BossComponent::GetNextPhaseBoundaryHp() const {
    // 次のフェーズの番号(いまの番号 + 1)。最後のフェーズなら、次の境目は無いので 0
    const std::size_t next = static_cast<std::size_t>(phase_) + 1;
    if (next >= kBossPhaseCount) return 0;
    return BoundaryHpOf(static_cast<BossPhase>(next), maxHp_);
}

void BossComponent::UpdatePhase() {
    // 状態が無い(最初のフレームの切り替え前)ときは、次のフレームで伝える
    if (maxHp_ <= 0 || !state_) return;

    // HP が、いまのフェーズより先の境目を切ったら、すぐにはフェーズを進めず、今の状態へ伝える。
    // 待機や攻撃の状態はシールドの展開へ進み、シールドの段階は(すでに張っているので)無視する。
    // 一度に 2 つの境目を越えても、1 段ずつ進める(まず次のフェーズのシールド。そのあと、残りの境目で、もう一度)
    if (static_cast<int>(PhaseFromHp(hp_, maxHp_)) > static_cast<int>(phase_)) {
        state_->OnPhaseBoundaryCrossed(*this, static_cast<BossPhase>(static_cast<int>(phase_) + 1));
    }
}

void BossComponent::BeginShield(BossPhase nextPhase) {
    // 境目を大きく越えて減っていたら、境目の値へ戻す(シールドを壊すと、次のフェーズから、境目の HP で始まる)
    hp_ = (std::max)(hp_, BoundaryHpOf(nextPhase, maxHp_));
}

void BossComponent::ApplyBlastDamage(int damage) {
    auto playerObj = FindPlayer();
    if (!playerObj) return;
    auto* player = playerObj->GetComponent<PlayerComponent>();
    // 回避の無敵の間は受けない(通常の被弾と同じ扱い)
    if (!player || player->IsDead() || player->IsInvincible()) return;
    player->TakeDamage(damage);
}

namespace {
// ボスの弾の定義の id(bullets.json)。当たり判定の大きさは定義で決まる。モデルは付けない(見た目は BossBulletVisualComponent が描く)
constexpr const char* kBulletId = "BossBullet";

// ボスの弾に、定義の部品に加えて付ける部品(三日月の見た目)。新しく組み立てるときだけ呼ばれる
void AddBossBulletParts(AbsoluteEngine::GameObject& bullet) {
    bullet.AddComponent(std::make_unique<BossBulletVisualComponent>());
}
} // namespace

BossComponent::BossComponent(AbsoluteEngine::ISpawner& spawner, AbsoluteEngine::IScreenView& screen, AbsoluteEngine::ISceneQuery& query,
                             const BulletCatalog& bullets)
    : spawner_(spawner), screen_(screen), query_(query), bulletDef_(bullets.Find(kBulletId)) {
    if (!bulletDef_) {
        // bullets.json から BossBullet が消された。撃てないことが分かるよう、理由を出す
        Logger::GetInstance().Log("[BossComponent] bullet \"%s\" is not defined in bullets.json. boss shots are disabled", kBulletId);
        return;
    }
    // 弾を撃つ攻撃で、作る処理が重なって止まらないよう、前もって作っておく
    BulletBuilder::Prewarm(bulletPool_, *bulletDef_, BulletTag::kEnemy, AddBossBulletParts);
}

void BossComponent::SpawnBullet_(const Vector3& spawnPos, const Vector3& vel) {
    if (!bulletDef_) return;

    // 置き場所から借りる(空きが無ければ、定義と見た目の部品で組み立てる)。今回の位置と速度、見た目の飛行の状態を入れ直してから出す
    auto bullet = BulletBuilder::AcquireOrBuild(bulletPool_, *bulletDef_, BulletTag::kEnemy, AddBossBulletParts);
    BulletBuilder::Launch(*bullet, spawnPos, vel);
    if (auto* visual = bullet->GetComponent<BossBulletVisualComponent>()) {
        visual->Restart(vel);
    }
    spawner_.Spawn(bullet);
}

Vector3 BossComponent::GetBulletOrigin_() const {
    // 弾は、攻撃の演出(輪、粒)と同じ、口の前(muzzle ボーン)から出す。モデルにそのボーンが無いとき(鷲)は、ボスの位置から出す
    Vector3 muzzle{ 0.0f, 0.0f, 0.0f };
    const auto* model = GetOwner()->GetComponent<AbsoluteEngine::ModelComponent>();
    if (model && model->TryGetBoneWorldPosition(BossBone::kMuzzle, muzzle)) {
        return muzzle;
    }
    return GetOwner()->GetTransform().translate;
}

void BossComponent::SummonOrbs(int count, float appearSec, float chargeSec) {
    if (!GetOwner() || !screen_.HasCamera()) return;
    // 玉は、ボスの中心を基準に、画面に平行な面の上へ並べる(カメラは振り返らないので、必ず見える)
    orbGroup_.Summon(spawner_, count, appearSec, chargeSec,
                     GetOwner()->GetTransform().translate, screen_.GetRight(), screen_.GetActualUp());
}

void BossComponent::LaunchOrbs(float flightSec, float intervalSec) {
    const auto player = FindPlayer();
    if (!player) {
        orbGroup_.DismissHeld(); // 狙う相手がいないので、待っている玉は消す
        return;
    }
    orbGroup_.Launch(player, flightSec, intervalSec);
}

void BossComponent::FireAimedShot(float speed) {
    if (!GetOwner()) return;
    auto playerObj = FindPlayer();
    if (!playerObj) return;

    const Vector3 spawnPos = GetBulletOrigin_();
    Vector3 toPlayer = {
        playerObj->GetTransform().translate.x - spawnPos.x,
        playerObj->GetTransform().translate.y - spawnPos.y,
        playerObj->GetTransform().translate.z - spawnPos.z
    };
    const float len = std::sqrt(toPlayer.x * toPlayer.x + toPlayer.y * toPlayer.y + toPlayer.z * toPlayer.z);
    if (len < 0.001f) return;
    toPlayer.x /= len; toPlayer.y /= len; toPlayer.z /= len;

    SpawnBullet_(spawnPos, { toPlayer.x * speed, toPlayer.y * speed, toPlayer.z * speed });
}

void BossComponent::FireSpreadShot(int count, float spreadAngleDeg, float speed) {
    if (!GetOwner() || count <= 0) return;
    auto playerObj = FindPlayer();
    if (!playerObj) return;

    const Vector3 spawnPos = GetBulletOrigin_();
    Vector3 toPlayer = {
        playerObj->GetTransform().translate.x - spawnPos.x,
        playerObj->GetTransform().translate.y - spawnPos.y,
        playerObj->GetTransform().translate.z - spawnPos.z
    };
    const float len = std::sqrt(toPlayer.x * toPlayer.x + toPlayer.y * toPlayer.y + toPlayer.z * toPlayer.z);
    if (len < 0.001f) return;
    toPlayer.x /= len; toPlayer.y /= len; toPlayer.z /= len;

    // プレイヤーは主にXY平面（画面平面）上を動くため、Z軸周りに回転させて扇状に振り分ける。
    // 中心(0発分)から見て左右対称になるよう、-half〜+halfの角度で等間隔に配置する。
    const float spreadRad = spreadAngleDeg * 3.14159265f / 180.0f;
    const float half = static_cast<float>(count - 1) * 0.5f;
    for (int i = 0; i < count; ++i) {
        const float angle = (static_cast<float>(i) - half) * spreadRad;
        const float c = std::cos(angle);
        const float s = std::sin(angle);
        Vector3 dir = {
            toPlayer.x * c - toPlayer.y * s,
            toPlayer.x * s + toPlayer.y * c,
            toPlayer.z
        };
        SpawnBullet_(spawnPos, { dir.x * speed, dir.y * speed, dir.z * speed });
    }
}

void BossComponent::TakeDamage(int damage, const Vector3* hitPosition) {
    if (!isActive_) return;

    // いまの状態がダメージを受け止めるなら(シールド)、ボスの HP は減らさず、よろめきもしない。ドームには、被弾の波紋を出す
    if (state_ && state_->AbsorbDamage(*this, damage)) {
        if (hitPosition) shieldEffects_.AddHit(*hitPosition);
        return;
    }

    hp_ -= damage;
    if (hp_ <= 0) {
        hp_ = 0;
        // 撃破。オブジェクトはここでは消さない(撃破演出がボスの姿を使うため。消えるのはシーンの終わり)。
        // isActive_ が false になるので、以降は、移動・攻撃・被弾の処理が止まる。撃破の検知は IsActive() で行う
        isActive_ = false;
        attackEffects_.Stop(); // 撃破: 攻撃の演出(輪)を消す
        shieldEffects_.Stop();
        orbGroup_.DismissAll(); // 撃破: 誘導弾の玉を、飛行中のものも含めて、すべて消す
    } else {
        // 即死しなかった場合の被弾リアクション(よろめきのアニメーション。次の UpdateAnimation で再生する)
        hitRequested_ = true;
    }
}

void BossComponent::OnCollision(AbsoluteEngine::GameObject* other) {
    if (!isActive_ || !other) return;

    // ロックオン弾はロック対象にだけ、突風は 1 発につき 1 回だけ当たる(PlayerShotHit)
    if ((other->GetName().find("PlayerBullet") != std::string::npos || other->GetTag() == "PlayerBullet") &&
        PlayerShotHit::TryHit(*other, GetOwner())) {
        const Vector3 hitPosition = other->GetTransform().translate;
        TakeDamage(1, &hitPosition);
    }
}
