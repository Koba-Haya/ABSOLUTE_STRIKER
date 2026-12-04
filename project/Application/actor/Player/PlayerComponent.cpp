#include "PlayerComponent.h"
#include "Input.h"
#include "GameCamera.h"
#include <algorithm>
#include <cmath>
#include <random>
#include "AbsoluteEngine/scene/IPlayState.h"
#include "AbsoluteEngine/scene/ISceneQuery.h"
#include "AbsoluteEngine/scene/IScreenView.h"
#include "AbsoluteEngine/scene/ISpawner.h"
#include "AbsoluteEngine/scene/ModelComponent.h"
#include "AbsoluteEngine/scene/RigidbodyComponent.h"
#include "AbsoluteEngine/resources/AssetManager.h"
#include "ModelResource.h"
#include "ParticleManager.h"
#include "ReticleAim.h"
#include "Application/ScreenSize.h"
#include "../Bullet/BulletFactory.h"
#include "../Bullet/BulletBuilder.h"
#include "../Bullet/BulletCatalog.h"
#include "../Bullet/BulletComponent.h"
#include "Logger.h"
#include "../Bullet/BulletTag.h"
#include "../Enemy/BossOrbTags.h"
#include "PlayerModelDefs.h"

// 照準点（世界で狙う1点）：カメラからカーソルレイ上に kAimDistance 進んだ点
// カーソルに敵が重なっていないときの距離。重なっているときは、その敵の奥行きになる(ReticleAim::AimDistance)
static constexpr float kDefaultAimDistance = 80.0f; // カメラから照準点までの距離（m）
// 敵の奥行きに合わせる範囲。手前は自機より少し奥まで(自機より手前へは撃てない)、奥は通常弾が寿命内に届く程度まで
static constexpr float kMinAimDepthBeyondPlayer = 4.0f;
static constexpr float kMaxAimDistance = 150.0f;

// 3重レティクルの位置：発射基点から照準点へ向かう線を、この割合で分割した点に置く
// （0 = 発射基点、1 = 照準点）。遠レティクルは照準点そのものになる。
static constexpr float kNearReticleRatio = 0.17f; // 近レティクル
static constexpr float kMidReticleRatio  = 0.5f;  // 中レティクル
static constexpr float kFarReticleRatio  = 1.0f;  // 遠レティクル（弾道の照準）

// バンク角の最大値・補間速度（スターフォックス64風：素早く傾き、素早く戻る）
static constexpr float kMaxBankRoll  = 0.6f;  // 最大ロール角（ラジアン）：機敏な動きに合わせて強調
static constexpr float kMaxBankPitch = 0.15f; // 最大ピッチ追加角（ラジアン）
static constexpr float kBankSpeed    = 8.0f;  // バンク補間速度：素早く傾き、素早く戻るように倍速

// 回避行動（バレルロール）のパラメータ
static constexpr float kDodgeDuration     = 0.35f;  // 無敵＋ロール演出の時間（秒）
static constexpr float kDodgeCooldown     = 0.8f;   // 再発動までのクールダウン（秒）
static constexpr float kMinDodgeCooldown  = 0.2f;   // 強化で短くしても、これより短くならない（秒）
static constexpr float kDodgeCursorOffset = 220.0f; // 回避時にカーソルを瞬間移動させる距離（ピクセル）
static constexpr float kTwoPi             = 6.28318530718f;

// 通常弾
static constexpr float kNormalBulletSpeed    = 50.0f;  // 弾速（m/秒）
static constexpr float kMinAimDistance       = 0.001f; // 照準方向を求められる最小距離
static constexpr float kNormalShootInterval  = 0.15f;  // 連射間隔（秒）
static constexpr float kMinFireIntervalScale = 0.5f;   // 強化で連射を速くしても、間隔の倍率は、これより小さくならない

// ホーミング弾
static constexpr float kHomingBulletRadius   = 1.0f;   // コライダー半径
static constexpr float kHomingBulletDuration = 0.6f;   // 着弾までの時間（秒）
static constexpr float kHomingSideOffsetMax  = 6.0f;   // ベジェ制御点の横ブレ幅（±）
static constexpr float kHomingUpOffsetMin    = 5.0f;   // ベジェ制御点の上方向オフセット（最小）
static constexpr float kHomingUpOffsetMax    = 10.0f;  // 同（最大）

// 通常弾の定義の id(bullets.json)。見た目と当たり判定の大きさは、定義で決まる
static constexpr const char* kNormalBulletId = "PlayerBullet";

PlayerComponent::PlayerComponent(AbsoluteEngine::ISpawner& spawner, AbsoluteEngine::IScreenView& screen, AbsoluteEngine::ISceneQuery& query,
                                 AbsoluteEngine::IPlayState& playState, Input& input, const BulletCatalog& bullets)
    : spawner_(spawner), screen_(screen), query_(query), playState_(playState), input_(input),
      normalBulletDef_(bullets.Find(kNormalBulletId)) {
  if (!normalBulletDef_) {
    // bullets.json から PlayerBullet が消された。撃てないことが分かるよう、理由を出す
    Logger::GetInstance().Log("[PlayerComponent] bullet \"%s\" is not defined in bullets.json. normal shots are disabled", kNormalBulletId);
    return;
  }
  // 最初の連射で、弾を作る処理が重なって止まらないよう、前もって作っておく
  BulletBuilder::Prewarm(normalBulletPool_, *normalBulletDef_, BulletTag::kPlayer);
}

void PlayerComponent::Initialize() {
  cursorPos_ = { ScreenSize::kCenterX, ScreenSize::kCenterY };
  localPos_  = { 0.0f, -0.5f };
  hp_        = maxHp_;
  bankRoll_  = 0.0f;
  bankPitch_ = 0.0f;
  dodgeTimer_ = 0.0f;
  dodgeCooldownTimer_ = 0.0f;
  dodgeRollSign_ = 1.0f;
  dying_ = false;
  animator_.Reset();

}

void PlayerComponent::Update(float deltaTime) {
  if (!GetOwner()) return;

  // 蝶のアニメーションの切り替え(被弾のよろめきと、羽ばたきへの復帰)。入力やカメラの有無に関係なく進める
  animator_.Update(GetOwner()->GetComponent<AbsoluteEngine::ModelComponent>());

  // 死亡演出中は、位置と向きを PlayerDeathDirector が決めるので、追従・発射・ロックオンを行わない
  if (dying_) return;
  if (!screen_.HasCamera()) return;

  // 自機の RigidbodyComponent が存在する場合は重力を無効化する
  // （物理演算によって自機が落下するバグの解消）
  if (auto rb = GetOwner()->GetComponent<AbsoluteEngine::RigidbodyComponent>()) {
      rb->SetUseGravity(false);
      rb->SetKinematic(true); // 物理演算の一切を無効化して完全手動制御にする
  }

  const bool isPlaying = playState_.GetPlayMode() == PlayMode::Play;

  // マウスはPlayモードでカーソルを閉じ込めている間だけ照準に使う
  // 操作のロック中(ステージ開始演出、展示中)は、キーボード・パッド・マウスのどれも受け付けない(何も操作していない状態にする)
  const bool ignoreInput = inputLocked_;
  const PlayerInputState in = ignoreInput ? PlayerInputState{} : PlayerInput::Poll(input_, isPlaying && mouseAimEnabled_);

  MoveCursor_(in, deltaTime);

  // バンク角・回避方向に使う「今フレームの移動入力」。
  // マウス移動量は速度に換算し、キー/パッドと同じ -1〜1 の範囲に丸める。
  Vector2 moveDir = in.moveDir;
  if (deltaTime > 0.0f) {
      const float mouseToDir = 1.0f / (cursorSpeed_ * deltaTime);
      moveDir.x = std::clamp(moveDir.x + in.mouseDelta.x * mouseToDir, -1.0f, 1.0f);
      moveDir.y = std::clamp(moveDir.y + in.mouseDelta.y * mouseToDir, -1.0f, 1.0f);
  }

  UpdateBank_(moveDir, deltaTime);
  const float dodgeRollOffset = UpdateDodge_(in, moveDir, deltaTime, isPlaying);

  // カーソル方向の射線を1回だけ求め、自機の追従目標・弾道・レティクルで共用する
  const Vector3 cursorRayDir = ReticleAim::CursorRayDirection(screen_, cursorPos_);
  camDirCached_ = cursorRayDir; // 弾の発射方向に直接使う（t.translateのLerp遅れの影響を受けない）

  UpdateBodyTransform_(cursorRayDir, dodgeRollOffset, deltaTime);

  // 発射基点は1フレーム内で1回だけ求め、レティクル配置と弾の発射で同じ値を使う
  const Vector3 muzzlePos = GetMuzzlePosition_();
  const float aimDistance = ReticleAim::AimDistance(query_, screen_.GetEye(), cursorRayDir, kDefaultAimDistance,
                                                    cameraDistance_ + kMinAimDepthBeyondPlayer, kMaxAimDistance);
  UpdateReticles_(cursorRayDir, muzzlePos, aimDistance);

  // ロックオン・弾発射はPlayMode::Playのときのみ処理する
  // （タイムラインのエディットモードプレビュー（レールカメラのシーク同期）でも
  //   このUpdate()は位置合わせのために呼ばれるため、ここをガードしないと
  //   Playモードにしていないのにクリック/スペース入力で実弾発射が走ってしまう）
  if (!isPlaying) return;

  lockon_.Update(deltaTime, in.fireHeld, screen_, query_, cursorPos_);

  if (shootCooldown_ > 0.0f) {
      shootCooldown_ -= deltaTime;
  }

  UpdateFire_(in, muzzlePos);
}

void PlayerComponent::MoveCursor_(const PlayerInputState& in, float deltaTime) {
  const float step = cursorSpeed_ * deltaTime;
  cursorPos_.x += in.moveDir.x * step + in.mouseDelta.x;
  cursorPos_.y += in.moveDir.y * step + in.mouseDelta.y;

  // カーソルのクランプ（画面全体を可動域とし、端まで届くように設定）
  cursorPos_.x = std::clamp(cursorPos_.x, 0.0f, ScreenSize::kWidth);
  cursorPos_.y = std::clamp(cursorPos_.y, 0.0f, ScreenSize::kHeight);
}

// 左右移動でロール、上下移動でピッチ上乗せ。原作ライクな機体傾きを実現。
void PlayerComponent::UpdateBank_(const Vector2& moveDir, float deltaTime) {
  const float targetRoll  = -moveDir.x * kMaxBankRoll;  // 右移動で右傾き（マイナス）
  const float targetPitch =  moveDir.y * kMaxBankPitch; // 上移動でピッチ下（前傾き）

  bankRoll_  += (targetRoll  - bankRoll_)  * kBankSpeed * deltaTime;
  bankPitch_ += (targetPitch - bankPitch_) * kBankSpeed * deltaTime;
}

// スターフォックス64風に、入力方向へカーソルを瞬間的にずらしつつ機体を
// 1回転（0→2π）させる。ロール角は2πでちょうど元の姿勢に戻るため、
// 演出が終わった瞬間に見た目上の違和感なく通常制御へ復帰する。
// 発動中（dodgeTimer_ > 0）は IsInvincible() が true になり、
// OnCollision 側の被ダメージ判定を無効化する。
float PlayerComponent::UpdateDodge_(const PlayerInputState& in, const Vector2& moveDir,
                                    float deltaTime, bool isPlaying) {
  if (dodgeCooldownTimer_ > 0.0f) dodgeCooldownTimer_ -= deltaTime;
  if (dodgeTimer_ > 0.0f) dodgeTimer_ -= deltaTime;

  if (isPlaying && in.dodgePressed && dodgeTimer_ <= 0.0f && dodgeCooldownTimer_ <= 0.0f) {
      float dodgeDirX = moveDir.x;
      float dodgeDirY = moveDir.y;
      const float dodgeDirLen = std::sqrt(dodgeDirX * dodgeDirX + dodgeDirY * dodgeDirY);
      if (dodgeDirLen > 0.0001f) {
          // 方向入力があればその方向へカーソルを瞬間移動させる
          dodgeDirX /= dodgeDirLen;
          dodgeDirY /= dodgeDirLen;
          cursorPos_.x = std::clamp(cursorPos_.x + dodgeDirX * kDodgeCursorOffset, 0.0f, ScreenSize::kWidth);
          cursorPos_.y = std::clamp(cursorPos_.y + dodgeDirY * kDodgeCursorOffset, 0.0f, ScreenSize::kHeight);
      } else {
          // 無入力時はその場でロールするだけ（位置は変えない）
          dodgeDirX = 1.0f;
      }

      dodgeRollSign_ = (dodgeDirX < 0.0f) ? -1.0f : 1.0f;
      dodgeTimer_ = kDodgeDuration;
      dodgeCooldownTimer_ = (std::max)(kMinDodgeCooldown, kDodgeCooldown - dodgeCooldownReduction_);

      // 回避エフェクト（発光パーティクル）
      static std::mt19937 dodgeRng(std::random_device{}());
      std::uniform_real_distribution<float> dodgeDist(-2.0f, 2.0f);
      for (int i = 0; i < 10; ++i) {
          Vector3 vel = { dodgeDist(dodgeRng), dodgeDist(dodgeRng), dodgeDist(dodgeRng) };
          ParticleManager::GetInstance()->Emit(
              "default", GetOwner()->GetTransform().translate, vel,
              Vector3{ 0.4f, 0.4f, 0.4f }, Vector3{ 0, 0, 0 }, 0.25f,
              Vector4{ 0.4f, 0.8f, 1.0f, 1.0f });
      }
  }

  if (dodgeTimer_ <= 0.0f) return 0.0f;
  const float dodgeProgress = 1.0f - (dodgeTimer_ / kDodgeDuration);
  return dodgeRollSign_ * kTwoPi * dodgeProgress;
}

// カーソルが画面上で指している3D位置を、カメラ正面 cameraDistance_ の平面上に
// 射影した Right/Up 成分を目標にして、Lerp で滑らかに追従する。
// これによりカーソルが画面端にあれば自機も画面端まで移動でき、
// cameraDistance_ を変更しても可動域が自動的に一致し続ける。
void PlayerComponent::UpdateBodyTransform_(const Vector3& cursorRayDir,
                                           float dodgeRollOffset, float deltaTime) {
  const Vector3 eye     = screen_.GetEye();
  const Vector3 forward = screen_.GetForward();
  const Vector3 right   = screen_.GetRight();
  const Vector3 up      = screen_.GetActualUp();

  // 平面の中心（カメラ正面）と、カーソルのレイが指す点
  const Vector3 basePos = {
      eye.x + forward.x * cameraDistance_,
      eye.y + forward.y * cameraDistance_,
      eye.z + forward.z * cameraDistance_
  };
  const Vector3 targetWorldPos = {
      eye.x + cursorRayDir.x * cameraDistance_,
      eye.y + cursorRayDir.y * cameraDistance_,
      eye.z + cursorRayDir.z * cameraDistance_
  };
  const Vector3 delta = {
      targetWorldPos.x - basePos.x,
      targetWorldPos.y - basePos.y,
      targetWorldPos.z - basePos.z
  };
  const float localTargetX = Dot(delta, right);
  const float localTargetY = Dot(delta, up);

  localPos_.x += (localTargetX - localPos_.x) * moveSpeed_ * deltaTime;
  localPos_.y += (localTargetY - localPos_.y) * moveSpeed_ * deltaTime;

  // ワールド座標: Eye + Forward*Dist + Right*localX + Up*localY
  GetOwner()->SetPosition({
      basePos.x + right.x * localPos_.x + up.x * localPos_.y,
      basePos.y + right.y * localPos_.x + up.y * localPos_.y,
      basePos.z + right.z * localPos_.x + up.z * localPos_.y
  });

  // 回転：カメラ向き（ヨー・ピッチ）＋バンク角（ロール・ピッチ追加）
  const float yaw   = std::atan2(forward.x, forward.z);
  const float xzLen = std::sqrt(forward.x * forward.x + forward.z * forward.z);
  const float pitch = std::atan2(-forward.y, xzLen);
  GetOwner()->SetRotation({ pitch + bankPitch_, yaw, bankRoll_ + dodgeRollOffset });
}

// 「照準点」を1つだけ決め、レティクルと弾の両方をそこから派生させる。
//   照準点 A = カメラ位置 + カーソルレイ * aimDistance（カーソルのレイ上なので、画面上で必ずカーソル位置に見える）
//   レティクル = 発射基点 M と A を結ぶ線上の点（遠レティクル = A）
// 弾も M から A へ飛ぶため、近・中・遠のどのレティクルも弾道上にあり、
// 自機の追従遅れや画面端でもレティクルと弾の方向が一致する。
// 画面上の視差（近・中・遠が一列に並ぶ見た目）は HUD 側の WorldToScreen（透視変換）が処理する。
void PlayerComponent::UpdateReticles_(const Vector3& cursorRayDir,
                                      const Vector3& muzzlePos, float aimDistance) {
  const Vector3 eye = screen_.GetEye();
  const Vector3 aimPoint = {
      eye.x + cursorRayDir.x * aimDistance,
      eye.y + cursorRayDir.y * aimDistance,
      eye.z + cursorRayDir.z * aimDistance
  };
  auto place = [&](float ratio) -> Vector3 {
      return {
          muzzlePos.x + (aimPoint.x - muzzlePos.x) * ratio,
          muzzlePos.y + (aimPoint.y - muzzlePos.y) * ratio,
          muzzlePos.z + (aimPoint.z - muzzlePos.z) * ratio
      };
  };
  nearReticleWorldPos_ = place(kNearReticleRatio);
  midReticleWorldPos_  = place(kMidReticleRatio);
  farReticleWorldPos_  = place(kFarReticleRatio);
}

Vector3 PlayerComponent::GetMuzzlePosition_() const {
  // 自機の中心を既定値にして、モデルに muzzle ボーン(頭の先)があれば、その「今の」ワールド位置にする
  Vector3 muzzlePos = GetOwner()->GetTransform().translate;
  if (auto* modelComp = GetOwner()->GetComponent<AbsoluteEngine::ModelComponent>()) {
      modelComp->TryGetBoneWorldPosition(PlayerModel::kMuzzleBone, muzzlePos);
  }
  return muzzlePos;
}

void PlayerComponent::UpdateFire_(const PlayerInputState& in, const Vector3& muzzlePos) {
  if (!in.fireReleased) return;

  EmitMuzzleFlash_(muzzlePos);

  if (lockon_.IsLockingMode()) {
      // ロックオンモード → ホーミング弾（ベジェ曲線）を全ターゲットに発射
      FireHomingBullets_(muzzlePos);
  } else {
      FireNormalBullet_(muzzlePos);
  }
  lockon_.Initialize();
}

// 発射位置(頭の先)からのマズルフラッシュ（パーティクル）
void PlayerComponent::EmitMuzzleFlash_(const Vector3& muzzlePos) const {
  static std::mt19937 muzzleRng(std::random_device{}());
  std::uniform_real_distribution<float> muzzleDist(-1.0f, 1.0f);
  for (int i = 0; i < 6; ++i) {
      Vector3 vel = {
          muzzleDist(muzzleRng) * 3.0f,
          muzzleDist(muzzleRng) * 3.0f,
          muzzleDist(muzzleRng) * 3.0f
      };
      // レールシューティングでカメラが自機から離れているため、
      // 元の scale 0.3 / lifeTime 0.15 だと画面上でほぼ視認できなかった。
      // 視認性を上げるためスケールと寿命を引き上げる。
      ParticleManager::GetInstance()->Emit(
          "default", muzzlePos, vel,
          Vector3{ 0.6f, 0.6f, 0.6f }, Vector3{ 0, 0, 0 }, 0.3f,
          Vector4{ 1.0f, 0.9f, 0.4f, 1.0f });
  }
}

void PlayerComponent::FireHomingBullets_(const Vector3& muzzlePos) {
  const auto& targets = lockon_.GetLockedTargets();
  if (targets.empty()) return;

  static std::mt19937 rng(std::random_device{}());
  std::uniform_real_distribution<float> sideDist(-kHomingSideOffsetMax, kHomingSideOffsetMax);
  std::uniform_real_distribution<float> upDist(kHomingUpOffsetMin, kHomingUpOffsetMax);

  const Vector3 right = screen_.GetRight();

  for (const auto& weakTarget : targets) {
      auto target = weakTarget.lock();
      if (!target) continue;

      const Vector3 p2Initial = target->GetTransform().translate;
      const Vector3 midPoint  = { (muzzlePos.x + p2Initial.x) * 0.5f, (muzzlePos.y + p2Initial.y) * 0.5f, (muzzlePos.z + p2Initial.z) * 0.5f };

      const float sideOffset = sideDist(rng);
      const float upOffset   = upDist(rng);

      HomingBulletSpec spec;
      spec.startPos   = muzzlePos;
      spec.controlPos = {
          midPoint.x + right.x * sideOffset,
          midPoint.y + upOffset,
          midPoint.z + right.z * sideOffset
      };
      spec.duration = kHomingBulletDuration;
      spec.radius   = kHomingBulletRadius;
      spec.target   = weakTarget;
      spawner_.Spawn(BulletFactory::CreatePlayerHoming(spec, spawner_));
  }
}

// 通常弾：発射基点から「遠レティクル（= 照準点）」へ向けて発射する。
// 遠レティクルは UpdateReticles_ で発射基点と同じ値から求めているため、
// 近・中レティクルも必ずこの弾道上に載る。
void PlayerComponent::FireNormalBullet_(const Vector3& muzzlePos) {
  if (shootCooldown_ > 0.0f) return;
  shootCooldown_ = kNormalShootInterval * fireIntervalScale_;

  Vector3 aimDir = {
      farReticleWorldPos_.x - muzzlePos.x,
      farReticleWorldPos_.y - muzzlePos.y,
      farReticleWorldPos_.z - muzzlePos.z
  };
  const float aimLen = std::sqrt(aimDir.x * aimDir.x + aimDir.y * aimDir.y + aimDir.z * aimDir.z);
  if (aimLen > kMinAimDistance) {
      aimDir = { aimDir.x / aimLen, aimDir.y / aimLen, aimDir.z / aimLen };
  } else {
      // 基点とレティクルがほぼ同位置で方向が定まらない場合は、カーソル方向で代用する
      aimDir = camDirCached_;
  }

  if (!normalBulletDef_) return;

  // 置き場所から借りる(空きが無ければ、定義から新しく組み立てる)。今回の位置と速度を入れてから出す
  const Vector3 velocity = { aimDir.x * kNormalBulletSpeed, aimDir.y * kNormalBulletSpeed, aimDir.z * kNormalBulletSpeed };
  auto bullet = BulletBuilder::AcquireOrBuild(normalBulletPool_, *normalBulletDef_, BulletTag::kPlayer);
  BulletBuilder::Launch(*bullet, muzzlePos, velocity);
  // カメラと一緒に進ませて、画面上でレティクルの方向へ飛んで見えるようにする
  if (auto* motion = bullet->GetComponent<BulletComponent>()) {
      motion->FollowView(screen_);
  }
  spawner_.Spawn(bullet);
}


void PlayerComponent::SetMaxHp(int maxHp) {
  maxHp = (std::max)(maxHp, 1);
  // 増えたときは、増えた分だけ HP も回復する(取った強化が、すぐ効いて見える)。減ったときは、最大 HP を超えないようにするだけ
  if (maxHp > maxHp_) {
    hp_ += maxHp - maxHp_;
  }
  maxHp_ = maxHp;
  hp_ = (std::min)(hp_, maxHp_);
}

void PlayerComponent::SetFireIntervalScale(float scale) {
  fireIntervalScale_ = (std::max)(scale, kMinFireIntervalScale);
}

void PlayerComponent::TakeDamage(int damage) {
  if (IsDead()) return; // すでに死んでいる。重ねてダメージを受けない
  if (invulnerable_) return; // 演出中の無敵(ボス撃破の演出)
  hp_ -= damage;
  if (damage > 0) animator_.NotifyHit(); // 被弾のよろめきを再生させる(切り替えは次の Update)
  if (hp_ < 0) hp_ = 0;
}

bool PlayerComponent::IsDead() const {
  return hp_ <= 0;
}

namespace {
// 自機に当たるとダメージを受ける相手のタグ(GameObject::GetTag の値)。敵の体とボスの体は、プレハブと GameScene が付ける値
constexpr const char* kEnemyBodyTag = "Enemy";
constexpr const char* kBossBodyTag = "Boss";

// 相手が、当たるとダメージを受ける物か(敵の体、ボスの体、敵の弾(ボス弾を含む)、ボスの誘導弾の玉)。
// 名前ではなくタグで見分ける(名前は、エディタの表示や弾の種類の id に使うもので、変わりうるため)
bool IsHarmfulTag(const std::string& tag) {
    return tag == kEnemyBodyTag || tag == kBossBodyTag || tag == BulletTag::kEnemy || tag == BossOrbTags::kOrb;
}
} // namespace

void PlayerComponent::OnCollision(AbsoluteEngine::GameObject* other) {
    if (IsDead() || IsInvincible()) return;

    if (IsHarmfulTag(other->GetTag())) {
        TakeDamage(1);
    }
}
