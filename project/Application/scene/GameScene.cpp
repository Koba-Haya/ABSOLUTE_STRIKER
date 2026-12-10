#define NOMINMAX
#include "GameScene.h"
#include "CloudLookDebugUi.h"
#include "GustDebugUi.h"
#include "Application/cloud/GustCloudClearing.h"
#include "Renderer.h"
#include "DirectXCommon.h"
#include "DirectXResourceUtils.h"
#include "ModelManager.h"
#include "ParticleManager.h"
#include "Input.h"
#include "ScopedCameraOverride.h"
#include "../camera/RailCameraComponent.h"
#include "Spline.h"
#include "Method.h"
#include "GameObject.h"
#include <algorithm>
#include <cmath>
#include <optional>
#include "Logger.h"
#include "CpuTimer.h"
#include "GameAssetPreloader.h"

#ifdef USE_IMGUI
#include <imgui.h>
#endif
#include "AbsoluteEngine/scene/ComponentFactory.h"
#include "AbsoluteEngine/scene/timeline/TimelineEventFactory.h"
#include "AbsoluteEngine/editor/EditorUIManager.h"
#include "../actor/Enemy/StraightMoveComponent.h"
#include "../actor/Enemy/RailAnchorComponent.h"
#include "../actor/Enemy/AimedShootComponent.h"
#include "../actor/Enemy/EnemyComponent.h"
#include "../actor/Enemy/EnemyModelAnimatorComponent.h"
#include "../actor/Enemy/TelegraphComponent.h"
#include "../actor/Enemy/EnemyShootComponent.h"
#include "../actor/Enemy/BossComponent.h"
#include "../actor/Enemy/BossOrbTags.h"
#include "../actor/Bullet/BulletFactory.h"
#include "../actor/Bullet/BulletCatalog.h"
#include "AbsoluteEngine/scene/ServiceTable.h"
#include "../actor/Enemy/FormationSpawnEvent.h"
#include "../actor/Enemy/TurretShootComponent.h"
#include "../actor/Enemy/ChargeOnApproachComponent.h"
#include "../actor/Enemy/RamAttackComponent.h"
#include "../actor/Player/PlayerInput.h"
#include "../stage/StageCatalog.h"
#include "../stage/StageProgress.h"
#include "../result/RatingCatalog.h"
#include "../item/ItemCatalog.h"
#include "../item/PlayerUpgradeState.h"
#include "../result/RunEvaluator.h"
#include "../stage/StageLaunchParams.h"
#include "../ScreenSize.h"
#include "CloudSeaDebugUi.h"
#include "VolumeCloudDebugUi.h"
#include "CloudImpactDebugUi.h"
#include "ScaleDustDebugUi.h"
#include "GameIntroDirector.h"
#include "opening/StageStartPose.h"
#include "StageNamePath.h"
#include "StageImpactEffects.h"
#include "SpeedStreaks.h"
#include "SceneManager.h"
#include "SceneIds.h"
#include "ExhibitionMode.h"
#include "../exhibition/ExhibitionController.h"
#include "../exhibition/ExhibitionHint.h"
#include "../exhibition/ExhibitionSession.h"
#include "StageStartDemoMode.h"
#include "gameflow/InProgressState.h"
#include "AbsoluteEngine/resources/AssetManager.h"
#include "AbsoluteEngine/scene/SceneSerializer.h"
#include "AbsoluteEngine/scene/ModelComponent.h"
#include "AnimationManager.h"
#include "ModelResource.h"
#include "../actor/Player/PlayerModelDefs.h"
#include "AbsoluteEngine/scene/DissolveComponent.h"
#include "Input.h"
#include "AbsoluteEngine/scene/LightNodeComponent.h"
#include "AbsoluteEngine/scene/ColliderComponent.h"
#include "graphics/particle/EffectManager.h"
#include "component/ExplosionLightComponent.h"
#include "Application/hud/LockMarkSources.h"
#include "Application/occlusion/OcclusionWorld.h"

namespace {
// 部品を作る関数の中で、型で引く表(ServiceTable)から、型 T で登録された物(弾の定義の表、敵の弾の置き場所など)を取り出す。
// 登録されていない(GameScene 以外のシーンで、弾を撃つ部品(自機、ボス、敵の射撃部品)を作ろうとした)ときは、理由をログに出して nullptr。
// serviceName / componentName: ログに出す、探した物の名前と、作ろうとした部品の名前
template <typename T>
T *FindService(const AbsoluteEngine::ComponentDeps &deps, const char *serviceName, const char *componentName) {
  T *service = deps.services->Find<T>();
  if (!service) {
    Logger::GetInstance().Log("[GameScene] %s is not registered in this scene. cannot create %s", serviceName, componentName);
  }
  return service;
}

// 弾の定義の表を取り出す(上の FindService の、よく使う形)
const BulletCatalog *FindBulletCatalog(const AbsoluteEngine::ComponentDeps &deps, const char *componentName) {
  return FindService<const BulletCatalog>(deps, "BulletCatalog", componentName);
}

// ボスの調整値の一覧を取り出す
const BossBalanceCatalog *FindBossBalanceCatalog(const AbsoluteEngine::ComponentDeps &deps, const char *componentName) {
  return FindService<const BossBalanceCatalog>(deps, "BossBalanceCatalog", componentName);
}

// 自機の調整値を取り出す
const PlayerParams *FindPlayerParams(const AbsoluteEngine::ComponentDeps &deps, const char *componentName) {
  return FindService<const PlayerParams>(deps, "PlayerParams", componentName);
}

// 敵の弾の、種類ごとの置き場所を取り出す
EnemyBulletPools *FindEnemyBulletPools(const AbsoluteEngine::ComponentDeps &deps, const char *componentName) {
  return FindService<EnemyBulletPools>(deps, "EnemyBulletPools", componentName);
}

// ゲームのカメラの投影(画角・ニア・ファー)
constexpr float kGameCameraFovY = 0.45f;
constexpr float kGameCameraNear = 0.1f;
constexpr float kGameCameraFar = 1000.0f;
// ステージ名の板のモデル(板に貼る画像は、ステージの定義(StageDefinition::stageNameTexture)が持つ)
constexpr const char *kStageNameModelPath = "resources/app/stage/stage_name_board.obj";
// 保存データ(プレハブ)から作るボスの部品に使う、ボスの種類。保存データには種類の情報がないため、既定を決めておく
constexpr BossKind kDefaultBossKind = BossKind::Beetle;
// 雲の文字のパフの画像(タイトルの雲の粒と同じ)
constexpr const char *kPuffTexturePath = "resources/app/title/puff.png";
// 板が割れるときの衝撃点(板の中の座標。板の中心が (0, 0)。横が -1 〜 1、縦が -0.25 〜 0.25)。
// 自機がここを突き破る。画像の「STAGE 1」の文字の中心あたり(y は画像の上から約 1/4)
constexpr Vector2 kStageNameImpactPoint{0.0f, 0.12f};

// 開幕の演出が終わったときの、ステージ名の板の透明度(消す)。段階ごとの透明度は、開幕の演出の状態クラスが決める
constexpr float kStageNameHiddenAlpha = 0.0f;

// 0 〜 1 を、始まりと終わりがなめらかな S 字(smoothstep)に変える(板が弧を描くときの、動き出しと着地をなめらかにする)
float SmoothStep01(float t) {
  const float c = std::clamp(t, 0.0f, 1.0f);
  return c * c * (3.0f - 2.0f * c);
}

// 速度線の板のモデル(タイトルの気流の筋と同じ)
constexpr const char *kSpeedStreakModelPath = "resources/app/title/streak.obj";
// 衝撃のフラッシュの板のモデル
constexpr const char *kImpactFlashModelPath = "resources/app/title/flash.obj";

// 板が突き破られる位置を決めるとき、「戻る」の始まりから板を割るまでに進む距離を、何個に区切って足し合わせるか
constexpr int kBreakTravelSamples = 64;
// 俯瞰の度合いの最大(俯瞰を保つ段階のカメラのずれ。板の弧の始点を、前もって求めるのに使う)
constexpr float kStageStartFullBlend = 1.0f;

// 描画の間だけ、カメラに俯瞰のずれを重ね、スコープを抜けたら元の位置・向き・画角へ戻す(差し替えの仕組みは ScopedCameraOverride)。
// ゲームの進行(自機の位置、敵、弾)に使うカメラの位置は変えず、見せるだけのずれにする
class ScopedStageStartCameraOffset {
public:
  // camera: ずらすカメラ(nullptr ならずらさない)。pose: ずれの大きさ
  ScopedStageStartCameraOffset(GameCamera *camera, const StageStartPose &pose) : override_(MakeOverride_(camera, pose)) {}

private:
  static ScopedCameraOverride MakeOverride_(GameCamera *camera, const StageStartPose &pose) {
    // 俯瞰のずれを重ねた位置・注視点(位置が上がるだけで注視点は上げないので、見下ろす向きになり、自機の先まで見える)
    Vector3 offsetEye{0.0f, 0.0f, 0.0f};
    Vector3 offsetTarget{0.0f, 0.0f, 1.0f};
    if (camera != nullptr) {
      StageStartMath::ApplyPose(pose, camera->GetEye(), camera->GetTarget(), offsetEye, offsetTarget);
    }
    return ScopedCameraOverride(camera, offsetEye, offsetTarget, kGameCameraFovY * pose.fovScale, kGameCameraFovY, kGameCameraNear,
                                kGameCameraFar);
  }

  ScopedCameraOverride override_;
};
// 調整 UI のスライダーの範囲(新方式の空)
constexpr float kSeaSkySunAzimuthRange = 180.0f;
constexpr float kSeaSkySunElevationMin = 5.0f;
constexpr float kSeaSkySunElevationMax = 80.0f;
constexpr float kSeaSkyFloorHeightMin = -200.0f;
constexpr float kSeaSkyFloorHeightMax = -30.0f;

// 自機のモデル(蝶。ボーン付きで、羽ばたきなどのアニメーションが入っている)と、その大きさ。翼幅(モデルの x 方向の幅)がこの値になるよう拡大する(ワールドの単位)
constexpr const char *kPlayerModelPath = GameAssetPaths::kPlayerModel;
constexpr float kPlayerWingspan = 3.7f;

// ボスのモデルへ掛ける環境光の反射の強さ。1.0 だと、空を映す鏡のようになり、テクスチャの色(外殻の赤、羽根の茶)が見えなくなるため、
// 自機(蝶)と同じ 0 にする(テクスチャの色をそのまま出す)。光沢が欲しくなったら、小さい値(0.1 前後)から足す
constexpr float kBossEnvironmentCoefficient = 0.0f;

// 死亡演出のスキップに使う入力(発射ボタン(Space・パッド A・マウス左)とは別のキーにして、連打による誤スキップを避ける)。
// キーボードは主列の 0。パッドは Start
constexpr BYTE kDeathSkipKey = DIK_0;
constexpr WORD kDeathSkipPadButton = XINPUT_GAMEPAD_START;

// ボス撃破演出のスキップに使う入力(死亡演出のスキップと同じキー。2 つの演出は同時に起きないので、衝突しない)
constexpr BYTE kClearSkipKey = kDeathSkipKey;
constexpr WORD kClearSkipPadButton = kDeathSkipPadButton;

// 死亡演出の間、敵(全部)を画面から消すまでの時間(秒)。死亡の瞬間から、この時間をかけて縮んで見えなくなる。
// 描かないだけで、敵は存在し続ける(撃破扱いにならず、スコア・編隊のカウント・撃破の演出に影響しない)
constexpr float kDeathHideEnemyFadeSeconds = 0.2f;

// 開発用のショートカット(8: ボス戦へ飛ぶ、7: ボスを倒す、B: 骨の表示)を使えるビルドか。
// エディタ付きのビルド(Debug / Development。USE_IMGUI が定義される)だけ true にする。Release(提出・展示)では、常に無効
// (来た人がキーを押しても何も起きないように。フラグの切り替え忘れも、起きない)。展示モードの間も、この値によらず無効
#ifdef USE_IMGUI
constexpr bool kDebugShortcutsAvailable = true;
#else
constexpr bool kDebugShortcutsAvailable = false;
#endif

// 開発用: ボス戦まで飛ばすショートカット。撃破演出の確認や録画のため、道中を待たずにボス戦へ入る。
// キーは主列の 8(0 は演出のスキップ、B は骨の表示に使用済み)
constexpr bool kDebugSkipToBossEnabled = kDebugShortcutsAvailable;
constexpr BYTE kDebugSkipToBossKey = DIK_8;

// 開発用: ボスを一撃で倒すショートカット。撃破演出の確認や録画のため。
// キーは主列の 7(0 はスキップ、8 はボス戦へ飛ぶに使用済み)
constexpr bool kDebugKillBossEnabled = kDebugShortcutsAvailable;
constexpr BYTE kDebugKillBossKey = DIK_7;

// 開発用: ボスの HP を、次のフェーズの境目まで減らすショートカット。シールドの確認のため(境目を切ると、シールドが始まる。シールドの最中に押すと、耐久が 3 減る)。
// キーは主列の 6(0 はスキップ、7 は撃破、8 はボス戦へ飛ぶに使用済み)
constexpr BYTE kDebugBossPhaseKey = DIK_6;

// 開発用: 自機を一撃で倒すショートカット。死亡演出の間に、ボスの弾や誘導弾の玉が残らないことの確認のため(ボス戦の最中だけ)。
// キーは主列の 5(0 はスキップ、6 はボスの HP、7 は撃破、8 はボス戦へ飛ぶに使用済み)
constexpr BYTE kDebugKillPlayerKey = DIK_5;

// 開発用: 出ているボスの誘導弾の玉(待機中も飛行中も)を、自機のロックオン弾で撃つショートカット。撃ち落としの確認のため(ボス戦の最中だけ)。
// 本物のロックオン(カーソルの位置と長押し)を使わずに、同じ弾(CreatePlayerHoming)を、玉を狙って出す。
// キーは主列の 4。弾の飛行の時間と当たり判定の半径は、自機の通常のロックオン弾と同じ値にしてある
constexpr BYTE kDebugShootOrbsKey = DIK_4;
constexpr float kDebugOrbShotDuration = 0.6f;
constexpr float kDebugOrbShotRadius = 1.0f;
// シールドの最中に 6 キーを押したときの、シールドへのダメージと、波紋を出す位置(ボスの位置からのずれ)
constexpr int kDebugShieldDamage = 3;
constexpr float kDebugShieldHitOffsetY = 4.0f;
constexpr float kDebugShieldHitOffsetZ = -6.0f;
constexpr const char *kActionDemoDataName = "Demo";
} // namespace

const StageDefinition &GameScene::ResolveStage_() const {
  const StageCatalog &catalog = gameData_.GetStageCatalog();
  if (const auto *params = TryGetLaunchPayload<StageLaunchParams>()) {
    if (const StageDefinition *stage = catalog.Find(params->stageId)) {
      return *stage;
    }
  }
  return catalog.GetDefault();
}

std::string GameScene::GetDataName() const {
  // 展示のアクションのデモは、専用の配置(editor/scenes/Demo.json と Demo_timeline.json)を使う
  return isActionDemo_ ? std::string(kActionDemoDataName) : ResolveStage_().dataName;
}

GameScene::GameScene(ExhibitionSession &exhibition, ExhibitionHint &exhibitionHint, GameData &gameData)
    : exhibition_(exhibition), exhibitionHint_(exhibitionHint), gameData_(gameData),
      itemSystem_(gameData.GetItemCatalog(), gameData.GetInheritanceState(), gameData.GetPlayerUpgradeState()),
      enemyDefeatRewards_(hitEffects_, itemSystem_, scoreTracker_, runStats_, GetSpawner(), GetSceneQuery()),
      isActionDemo_(exhibition.IsEnabled() && ExhibitionMode::kContent == ExhibitionMode::Content::ActionDemo) {
  // 弾を撃つ部品(自機、敵の射撃部品)は、弾の定義の表を、生成の関数の中で、この表から受け取る。
  // 読み取り専用(const)で登録する。GameData はアプリの寿命なので、このシーンより長く生きる
  GetServiceTable().Register<const BulletCatalog>(gameData_.GetBulletCatalog());
  GetServiceTable().Register<const BossBalanceCatalog>(gameData_.GetBossBalanceCatalog());
  GetServiceTable().Register<const PlayerParams>(gameData_.GetPlayerParams());
  // 敵の弾の置き場所は、借りるたびに中身が変わるので、書き換えできる形で登録する。このシーンのメンバなので、シーンと同じ寿命
  GetServiceTable().Register<EnemyBulletPools>(enemyBulletPools_);
}

void GameScene::Initialize(const SceneServices &services) {
  // 読み込みの各ブロックの時間を測る(タイトルからの遷移で止まる原因の調査用)。
  // 全体の時間は、関数を抜けるときにログへ出る
  CpuTimer::Scope totalScope("GameScene.Initialize(total)");

  // 遊ぶステージを記録する。荷物があるのに ID が一覧に無いときは、先頭のステージで進むので、気づけるよう警告を出す
  {
    const StageDefinition &stage = ResolveStage_();
    const auto *params = TryGetLaunchPayload<StageLaunchParams>();
    if (params != nullptr && gameData_.GetStageCatalog().Find(params->stageId) == nullptr) {
      Logger::GetInstance().Log("[Stage] unknown stage id '%s' in launch payload; falling back to '%s'",
                                params->stageId.c_str(), stage.id.c_str());
    }
    Logger::GetInstance().Log("[Stage] start: id=%s dataName=%s (payload=%s)", stage.id.c_str(), stage.dataName.c_str(),
                              params != nullptr ? "yes" : "none");
    // このステージのボスのモデルを、先に読み込んで持っておく(ボス戦の出現の瞬間に、ディスクから読んで画面が止まるのを避ける。
    // ModelManager のキャッシュは弱い参照なので、ここで強い参照を持ち続ける)
    {
      auto *assets = AbsoluteEngine::AssetManager::GetInstance();
      const BossModelSpec &bossSpec = GetBossModelSpec(stage.boss);
      bossModelHolds_.clear();
      bossModelHolds_.push_back(assets->Load<ModelResource>(bossSpec.modelPath));
      if (bossSpec.dissolveMaskPath) {
        bossMaskHold_ = assets->Load<TextureResource>(bossSpec.dissolveMaskPath);
      }
      // 撃破演出の爆破の球のモデルも、先に読み込む(撃破の最中に、読み込みで画面が止まらないようにする)
      bossDefeatVisual_.Initialize();
      nextIsland_.Initialize(NextIslandDefaults::kModelPath);
      // 撃破演出の欠片のモデルと、その付属データ(読めなければ、欠片なしとして、外殻のディゾルブで消える)
      bossShardInfo_ = BossShardInfo();
      if (bossSpec.shardsModelPath && bossSpec.shardsInfoPath) {
        bossModelHolds_.push_back(assets->Load<ModelResource>(bossSpec.shardsModelPath));
        bossShardInfo_.Load(bossSpec.shardsInfoPath);
      }
    }
  }

  BaseScene::Initialize(services);

  // 実行中に出てきた敵(タイムライン、編隊、島のタレットなど)を、報酬の係に見張らせる(倒れたことの受け取りを登録する)。
  // 最初のオブジェクトを出す前に登録する
  SetObjectSpawnedCallback([this](const std::shared_ptr<AbsoluteEngine::GameObject>& obj) { enemyDefeatRewards_.Track(obj); });

  auto* am = AbsoluteEngine::AssetManager::GetInstance();

  {
    CpuTimer::Scope scope("GameScene.hitEffects");
    hitEffects_.Initialize();
  }

  {
    CpuTimer::Scope scope("GameScene.noise0.png");
    // ディゾルブのマスクテクスチャのロード
    texNoise0_ = am->Load<TextureResource>(GameAssetPaths::kDissolveNoise);
    // ディゾルブのマスクテクスチャをレンダラーにセット
    if (texNoise0_) {
        Renderer::GetInstance()->SetDissolveMaskTexture(texNoise0_);
    }
  }

  {
    CpuTimer::Scope scope("GameScene.skybox(dds)");
    skybox_.Initialize(GameAssetPaths::kSkyboxDds);
  }

  {
    CpuTimer::Scope scope("GameScene.particleGroups");
    // パーティクルグループの初期化（連射ヒット時のアサートクラッシュ防止）
    ParticleManager::GetInstance()->CreateParticleGroup(GameParticleGroups::kDefaultName, GameAssetPaths::kDefaultParticleTexture, GameParticleGroups::kDefaultMax);
    ParticleManager::GetInstance()->CreateParticleGroup(GameParticleGroups::kExplosionName, GameAssetPaths::kExplosionParticleTexture, GameParticleGroups::kExplosionMax);
  }

  // レールカメラの初期化
  auto camera = std::make_unique<GameCamera>();
  camera->Initialize();
  camera->SetPerspective(kGameCameraFovY, Renderer::GetInstance()->GetAspectRatio(), kGameCameraNear, kGameCameraFar);
  SetMainCamera(std::move(camera)); // 持ち主をシーンへ移す(以降、camera は空なので使わない)

  // デバッグカメラ初期化（EditorCameraを、右ドラッグ不要で常時動ける自由視点モードで使う）
  debugCamera_ = std::make_unique<AbsoluteEngine::EditorCamera>();
  debugCamera_->Initialize();
  debugCamera_->SetPerspective(kGameCameraFovY, Renderer::GetInstance()->GetAspectRatio(), kGameCameraNear, kGameCameraFar);
  debugCamera_->SetRequireMouseForMovement(false);
  debugCamera_->SetKeyboardRotationEnabled(true);
  debugCamera_->SetMovementSpeeds(0.5f, 0.02f, 0.005f);

  AbsoluteEngine::ComponentFactory::GetInstance().RegisterWithServices("RailCameraComponent", [](const AbsoluteEngine::ComponentDeps& deps) {
      return std::make_unique<RailCameraComponent>(*deps.cameraRig, *deps.playState, *deps.sceneQuery);
  });
  // コンポーネントファクトリの登録
  AbsoluteEngine::ComponentFactory::GetInstance().RegisterWithServices("PlayerComponent", [](const AbsoluteEngine::ComponentDeps& deps) -> std::unique_ptr<AbsoluteEngine::IComponent> {
      const PlayerParams* params = FindPlayerParams(deps, "PlayerComponent");
      if (!params) return nullptr;
      auto comp = std::make_unique<PlayerComponent>(*deps.spawner, *deps.screen, *deps.sceneQuery, *deps.playState, *deps.input, *params);
      comp->Initialize();
      return comp;
  });
  AbsoluteEngine::ComponentFactory::GetInstance().Register("BulletComponent", []() { return std::make_unique<BulletComponent>(); });
  AbsoluteEngine::ComponentFactory::GetInstance().Register("StraightMoveComponent", []() { return std::make_unique<StraightMoveComponent>(); });
  AbsoluteEngine::ComponentFactory::GetInstance().Register("EnemyComponent", []() { return std::make_unique<EnemyComponent>(); });
  AbsoluteEngine::ComponentFactory::GetInstance().Register("EnemyModelAnimatorComponent", []() { return std::make_unique<EnemyModelAnimatorComponent>(); });
  AbsoluteEngine::ComponentFactory::GetInstance().RegisterWithServices("TelegraphComponent", [](const AbsoluteEngine::ComponentDeps& deps) {
      return std::make_unique<TelegraphComponent>(*deps.spawner, *deps.screen);
  });
  AbsoluteEngine::ComponentFactory::GetInstance().RegisterWithServices("EnemyShootComponent", [](const AbsoluteEngine::ComponentDeps& deps) -> std::unique_ptr<AbsoluteEngine::IComponent> {
      const BulletCatalog* bullets = FindBulletCatalog(deps, "EnemyShootComponent");
      EnemyBulletPools* pools = FindEnemyBulletPools(deps, "EnemyShootComponent");
      if (!bullets || !pools) return nullptr;
      return std::make_unique<EnemyShootComponent>(*deps.spawner, *deps.screen, *deps.sceneQuery, *bullets, *pools);
  });
  AbsoluteEngine::ComponentFactory::GetInstance().RegisterWithServices("RailAnchorComponent", [](const AbsoluteEngine::ComponentDeps& deps) {
      return std::make_unique<RailAnchorComponent>(*deps.sceneQuery);
  });
  AbsoluteEngine::ComponentFactory::GetInstance().RegisterWithServices("AimedShootComponent", [](const AbsoluteEngine::ComponentDeps& deps) -> std::unique_ptr<AbsoluteEngine::IComponent> {
      const BulletCatalog* bullets = FindBulletCatalog(deps, "AimedShootComponent");
      EnemyBulletPools* pools = FindEnemyBulletPools(deps, "AimedShootComponent");
      if (!bullets || !pools) return nullptr;
      return std::make_unique<AimedShootComponent>(*deps.spawner, *deps.screen, *deps.sceneQuery, *deps.serialNumbers, *bullets, *pools);
  });
  AbsoluteEngine::ComponentFactory::GetInstance().RegisterWithServices("BossComponent", [](const AbsoluteEngine::ComponentDeps& deps) -> std::unique_ptr<AbsoluteEngine::IComponent> {
      const BulletCatalog* bullets = FindBulletCatalog(deps, "BossComponent");
      const BossBalanceCatalog* balances = FindBossBalanceCatalog(deps, "BossComponent");
      if (!bullets || !balances) return nullptr;
      // 保存データから読む部品には、ボスの種類の情報がない。既定の種類(甲虫)の調整値で作る(ゲーム中のボスは、ステージの種類で作る)
      return std::make_unique<BossComponent>(*deps.spawner, *deps.screen, *deps.sceneQuery, *bullets, balances->Get(kDefaultBossKind));
  });
  AbsoluteEngine::ComponentFactory::GetInstance().RegisterWithServices("TurretShootComponent", [](const AbsoluteEngine::ComponentDeps& deps) -> std::unique_ptr<AbsoluteEngine::IComponent> {
      const BulletCatalog* bullets = FindBulletCatalog(deps, "TurretShootComponent");
      EnemyBulletPools* pools = FindEnemyBulletPools(deps, "TurretShootComponent");
      if (!bullets || !pools) return nullptr;
      return std::make_unique<TurretShootComponent>(*deps.spawner, *deps.screen, *deps.sceneQuery, *bullets, *pools);
  });
  AbsoluteEngine::ComponentFactory::GetInstance().RegisterWithServices("ChargeOnApproachComponent", [](const AbsoluteEngine::ComponentDeps& deps) {
      return std::make_unique<ChargeOnApproachComponent>(*deps.screen, *deps.sceneQuery);
  });
  AbsoluteEngine::ComponentFactory::GetInstance().Register("RamAttackComponent", []() { return std::make_unique<RamAttackComponent>(); });

  // タイムラインイベントファクトリの登録（編隊敵: FormationSpawnEventはApplication層の
  // イベント種別のため、エンジン組み込みのSpawnEventとは別にここで実行時登録する）
  AbsoluteEngine::TimelineEventFactory::GetInstance().Register("FormationSpawnEvent", []() {
      return std::make_unique<FormationSpawnEvent>();
  });

  // オートロード：保存されたシーンを読み込む
  {
    CpuTimer::Scope scope("GameScene.LoadEditorScene");
    LoadEditorScene();
  }

  // -----------------------------------------------------------------------
  // エディタで配置した敵(JSON から読み込んだ敵)を、報酬の係に見張らせる。
  // 出す経路(Spawn)で出た敵は、出たときに登録されるが、読み込んだ敵には、その処理が走らないため、ここで補う。
  // -----------------------------------------------------------------------
  for (const auto& obj : GetRootObjects()) {
      enemyDefeatRewards_.Track(obj);
  }

  // シーン開始直後の初期視点がワープしないように1度更新して位置を確定させる
  GetMainCamera()->Update(*GetInput());

  // プレイヤーを探す（ロードされたデータにあるか）
  playerObj_ = FindPlayerObject_();

  // プレイヤー周りの準備(竜モデルの読み込みを含む)の時間を測る。
  // Scope を optional に入れて、この区間の終わりで明示的に閉じる
  std::optional<CpuTimer::Scope> playerScope;
  playerScope.emplace("GameScene.playerSetup(model+Fit)");
  // プレイヤーがいなければ生成
  if (!playerObj_) {
      playerObj_ = std::make_shared<AbsoluteEngine::GameObject>("Player");
      auto playerModelComp = std::make_unique<AbsoluteEngine::ModelComponent>();
      playerModelComp->LoadModel("resources/app/player/player.obj");
      playerObj_->AddComponent(std::move(playerModelComp));
      AddRootObject(playerObj_);
  }
  
  // PlayerComponent がアタッチされているか確認し、無ければ追加・初期化
  auto playerComp = playerObj_->GetComponent<PlayerComponent>();
  if (!playerComp) {
      auto pComp = std::make_unique<PlayerComponent>(GetSpawner(), GetScreenView(), GetSceneQuery(), GetPlayState(), *GetInput(), gameData_.GetPlayerParams());
      pComp->Initialize();
      playerObj_->AddComponent(std::move(pComp));
  } else {
      playerComp->Initialize();
  }
  // 展示: 1 周ごとに、島の解放、ベスト記録、継承を初期へ戻す(毎周、解放の演出と、継承の選択を見せるため。仮の状態なので、保存はされない)。
  // 強化の状態の初期化(下の BeginStage)が、継承を読むので、その前に行う
  if (exhibition_.IsEnabled()) {
      ExhibitionController::ResetLoopState(gameData_);
  }
  // ドロップアイテムの強化の状態を、ステージの開始に合わせて初期化する(持ち越す設定なら、前のステージの値を戻す)
  itemSystem_.BeginStage(playerObj_);
  // 展示: 継承の選択に候補を出すため、強化を、最初からいくつか持たせる(BeginStage のあとに行う。BeginStage が、今回取った分を 0 に戻すため)
  if (exhibition_.IsEnabled()) {
      for (const ExhibitionMode::InitialUpgrade &upgrade : ExhibitionMode::kInitialUpgrades) {
          itemSystem_.GrantEarned(upgrade.kind, upgrade.count);
      }
  }

  // 自機のモデルを、蝶に差し替え、見た目を設定する(Stop による復元のあとにも、同じ設定をやり直す)
  SetupPlayerVisuals_();
  // 崩壊で翅が裂けて飛び散る破片。分け方と描画用のモデルは重いので、シーンの開始時に作る(翅の描画から消した三角形も、ここで元に戻る)。
  // 自機のモデルは、データを読むためだけに渡す(保存されない。解放のたびに、そのときの自機のモデルが渡される)
  {
      auto* assets = AbsoluteEngine::AssetManager::GetInstance();
      wingShatter_.Initialize(playerObj_->GetComponent<AbsoluteEngine::ModelComponent>(), assets->Load<TextureResource>(GameAssetPaths::kPlayerAtlas),
                              assets->Load<TextureResource>(GameAssetPaths::kPlayerDissolveMask));
  }

  playerScope.reset(); // プレイヤー周りの区間の終わり

  {
    CpuTimer::Scope scope("GameScene.InitializePostProcess");
    Renderer::GetInstance()->InitializePostProcess(1280, 720);
  }

  // デフォルトのライトを探す
  bool hasLight = false;
  for (const auto& obj : GetRootObjects()) {
      if (obj && obj->GetComponent<AbsoluteEngine::LightNodeComponent>()) {
          hasLight = true;
          break;
      }
  }
  if (!hasLight) {
      auto initialDirLight = std::make_shared<AbsoluteEngine::GameObject>("Directional Light");
      initialDirLight->SetRotation({ 0.5f, 0.5f, 0.0f });
      AbsoluteEngine::LightNodeComponent::Settings lightSettings;
      lightSettings.type = AbsoluteEngine::LightNodeComponent::Type::Directional;
      lightSettings.color = { 1.0f, 1.0f, 1.0f };
      lightSettings.intensity = 1.0f;
      initialDirLight->AddComponent(std::make_unique<AbsoluteEngine::LightNodeComponent>(lightSettings));
      AddRootObject(initialDirLight);
  }

  // レールカメラを探す
  bool hasRailCamera = false;
  for (const auto& obj : GetRootObjects()) {
      if (obj && obj->GetComponent<RailCameraComponent>()) {
          hasRailCamera = true;
          break;
      }
  }
  if (!hasRailCamera) {
      auto railCamObj = std::make_shared<AbsoluteEngine::GameObject>("RailCamera");
      auto rComp = std::make_unique<RailCameraComponent>(GetCameraRig(), GetPlayState(), GetSceneQuery());
      railCamObj->AddComponent(std::move(rComp));
      AddRootObject(railCamObj);
  }

  {
    CpuTimer::Scope scope("GameScene.HUD");
    // HUDの初期化
    gameHUD_ = std::make_unique<GameHUD>();
    gameHUD_->Initialize();
    hudStatus_.Initialize();
  }

  // -----------------------------------------------------------------------
  // タイムラインマネージャーにRailCameraComponentを登録する
  // LoadEditorScene() 後に rootObjects_ を走査して RailCameraComponent を探し、
  // BaseScene 経由でタイムラインと紐付ける
  // -----------------------------------------------------------------------
  // アクションのデモは、段ごとに進む速さを変えるので、紐付けない(紐付けると、レールの位置が「経過時間 x 今の速さ」で
  // 決まり、速さを落とすとカメラが戻る)。紐付けなければ、レールは今の速さで少しずつ進む
  for (const auto& obj : GetRootObjects()) {
      if (!obj || isActionDemo_) continue;
      auto* railComp = obj->GetComponent<RailCameraComponent>();
      if (railComp) {
          SetTimelineCamera(railComp);
          break; // レールカメラは1つだけなので最初に見つかったものを使う
      }
  }
  // SpawnEventの自動配置距離: このゲームではプレイヤーはカメラから約22ユニット前方、
  // 遠レティクルはさらに約60ユニット先にあるため、その付近に出現するよう80ユニットにする
  SetTimelineSpawnAheadDistance(80.0f);
  // タイムラインが終端に着いたら、先頭へ戻らず終端で止める。
  // 戻ると、カメラの進行度が 0 になり、ボス戦の間レールが始点から再走してしまう
  SetTimelineHoldAtEnd(true);
  // タイムラインデータを読み込む（ファイルが無ければ空の状態で開始）
  {
    CpuTimer::Scope scope("GameScene.LoadTimeline");
    LoadTimeline();
  }

#ifndef USE_IMGUI
  // ImGuiが無いビルド（Release）ではPlayボタンを押す手段が無いため、
  // タイトルからゲームシーンに来た時点で自動的にPlayモードへ入る。
  BackupScene();
  SetPlayMode(PlayMode::Play);
  PlayTimeline();
#endif

  // ステージ名の板(失敗しても、板が出ないだけで、ゲームは進められる)。
  // 見せ方を選んで、壊れるときの準備(雲なら、画像の読み取りとパフの配置。破片なら、ボロノイ分割)まで済ませる。
  // 重い処理なので、画面遷移の覆いの中(シーンを作るとき)に行い、演出が始まる瞬間に止まらないようにする
  stageNameBoard_.Initialize(kStageNameModelPath, ResolveStage_().stageNameTexture.c_str(), kPuffTexturePath);
  stageNameBoard_.SetStyle(stageNameStyle_, stageCloudSettings_, stageSubtitleCloudSettings_);
  // 雲の文字が壊れたあとの霧のグループ(柔らかい縁で重なるので、「柔らかいアルファ」にして、加算ではなく、アルファブレンドで描く)
  ParticleManager::GetInstance()->CreateParticleGroup(kStageCloudMistGroup, kPuffTexturePath, kStageCloudMistMaxInstances, true);
  stageNameBoard_.BuildFracture(kStageNameImpactPoint, stageNameBoardSettings_, stageNameFractureSettings_, stageNameFragmentSettings_);
  stageImpact_.Initialize(kImpactFlashModelPath);
  speedStreaks_.Initialize(kSpeedStreakModelPath);

  // 浮島。レールの形から配置を決めるので、レールカメラを読み込んだあとに行う(失敗しても、島が出ないだけで、ゲームは進められる)
  if (const auto *rail = FindRailCamera_()) {
    stageIslands_.Initialize(*rail, volumeCloudSea_.layerTop);
    // 地形の雲を、データのとおりにレールに沿って置く
    const CloudCatalog &clouds = gameData_.GetCloudCatalog();
    stageClouds_.Initialize(clouds, isActionDemo_ ? clouds.GetDemoPlacements() : clouds.GetPlacements(), *rail);
  }
  // 島を遮蔽物として登録する(前のシーンの登録は消す)。島が 1 つも無ければ、空のまとまりが登録されるだけで、何も遮らない
  OcclusionWorld::GetInstance().Clear();
  stageIslands_.BuildOccluders(islandOccluders_);
  OcclusionWorld::GetInstance().Register(&islandOccluders_);
  OcclusionWorld::GetInstance().Register(&cloudOccluders_);

  // ゲームの進行を、道中から始める(次の状態は、状態クラスが決める)
  flow_.Start(std::make_unique<InProgressState>(), *this);

  // 画面遷移の覆いの中で始まった場合は、晴れる間の助走(イントロ)を始める。アクションのデモは、開幕の演出なしで、すぐ操作を見せる
  if (isActionDemo_) {
    actionDemo_.Reset();
    actionDemoRestartRequested_ = false;
  } else {
    BeginIntro_();
  }
}

void GameScene::Finalize() {
  OcclusionWorld::GetInstance().Unregister(&islandOccluders_); // このシーンが消えたあと、遮蔽物を指すポインタを残さない
  OcclusionWorld::GetInstance().Unregister(&cloudOccluders_);
  mouseCapture_.Apply(false); // 隠していたOSマウスカーソルを必ず元に戻す
  // 破片のために潰した翅の三角形を元へ戻す(蝶のモデルは、次のゲームでも共有される)
  wingShatter_.Reset();
  bossModelHolds_.clear(); // 先読みしたボスの資産の参照を手放す
  bossMaskHold_.reset();
  playerDeathDust_.Shutdown(); // 借りているエミッタと粒の力を返す
  bossDefeatVisual_.Shutdown(); // ボス撃破の粒に掛けた力(溜める力、解き放つ力)を外す
  postEffects_.Reset(); // 共有の Renderer に残るポストエフェクト(HP 1 の赤い枠など)を、次のシーンへ持ち越さない
}

void GameScene::BeginIntro_() {
  // 覆いの中で始まったときだけ行う(編集中の再読み込みなど、遷移なしで始まったときは、開幕の演出なしで、通常どおり始める)
  if (!IsSceneTransitioning() || GetMainCamera() == nullptr) {
    return;
  }

  // 自機の位置は、通常は更新の中でカメラの前へ置かれる。イントロ中は更新しないので、時間 0 で 1 度だけ更新して置く
  playerObj_ = FindPlayerObject_();
  if (playerObj_) {
    playerObj_->Update(0.0f);
    introBasePlayerPosition_ = playerObj_->GetTransform().translate;
    introBasePlayerRotation_ = playerObj_->GetTransform().rotate;
  }
  introBaseEye_ = GetMainCamera()->GetEye();
  introBaseTarget_ = GetMainCamera()->GetTarget();

  introRailSpeed_ = 0.0f;
  if (const auto *rail = FindRailCamera_()) {
    introRailSpeed_ = rail->GetSpeed();
  }

  // 開幕の演出を、イントロから始める(以降の段階は、状態クラスが決める)
  opening_.Start(stageStartSettings_);
}

bool GameScene::IsTransitionRevealing() const {
  return IsSceneTransitioning();
}

RailCameraComponent *GameScene::FindRailCamera_() const {
  for (const auto &obj : GetRootObjects()) {
    if (auto *rail = obj ? obj->GetComponent<RailCameraComponent>() : nullptr) {
      return rail;
    }
  }
  return nullptr;
}

void GameScene::ApplyIntroPose() {
  // 覆いが晴れ終わったかの判定と、イントロを終えるのは、IntroState が行う
  const GameIntroPose pose = GameIntroDirector::Evaluate(
      GetTransitionRevealProgress(), introRailSpeed_, GetTransitionRevealSeconds());

  // 進行方向(カメラの向き)の後ろへ戻した位置へ、カメラと自機を同じだけずらす。
  // 一緒に動かすので、画面の中の自機の位置は変わらず、背景(雲海・グリッド)だけが流れて見える
  Vector3 forward{introBaseTarget_.x - introBaseEye_.x, introBaseTarget_.y - introBaseEye_.y, introBaseTarget_.z - introBaseEye_.z};
  forward = Normalize(forward);
  // 進行方向の後ろへ戻し、さらに下へ下げる(雲の層の中から昇り始める)
  const Vector3 shift{-forward.x * pose.backOffset, -forward.y * pose.backOffset - pose.riseOffset, -forward.z * pose.backOffset};

  auto *camera = GetMainCamera();
  camera->SetEye({introBaseEye_.x + shift.x, introBaseEye_.y + shift.y, introBaseEye_.z + shift.z});
  camera->SetTarget({introBaseTarget_.x + shift.x, introBaseTarget_.y + shift.y, introBaseTarget_.z + shift.z});
  camera->SetPerspective(kGameCameraFovY * pose.fovScale, Renderer::GetInstance()->GetAspectRatio(), kGameCameraNear, kGameCameraFar);

  if (playerObj_) {
    playerObj_->SetPosition({introBasePlayerPosition_.x + shift.x, introBasePlayerPosition_.y + shift.y,
                             introBasePlayerPosition_.z + shift.z});
    // 昇りの機首上げ(X まわりの負の回転で、機首が上を向く)
    Vector3 rotation = introBasePlayerRotation_;
    rotation.x -= pose.pitchUp;
    playerObj_->SetRotation(rotation);
  }
  // 自機のアニメーションは、世界が止まっている段階の共通の処理として、Update が進める
}

void GameScene::UpdatePlayerModelOnly_(float deltaTime) {
  if (!playerObj_) {
    return;
  }
  if (auto *modelComp = playerObj_->GetComponent<AbsoluteEngine::ModelComponent>()) {
    modelComp->Update(deltaTime);
  }
}

void GameScene::ShowStageNameInFrontOfView(const StageStartPose &pose, float alpha) {
  stageNameBoard_.SetAlpha(alpha);
  // 割れるまでは、板を段階に合わせた位置へ動かす(割れたあとの破片は、割れた位置から、自分の動きで飛ぶ)
  if (!stageNameBoard_.IsBroken()) {
    stageNameBoard_.Place(CalcStageNameFrontPosition_(pose), stageNameForward_, stageNameBoardSettings_);
  }
}

void GameScene::MoveStageNameAlongArc(float returnElapsedSeconds, float alpha) {
  stageNameBoard_.SetAlpha(alpha);
  if (!stageNameBoard_.IsBroken()) {
    stageNameBoard_.Place(CalcStageNameArcPosition_(returnElapsedSeconds), stageNameForward_, stageNameBoardSettings_);
  }
}

void GameScene::BreakStageName() {
  // 割れる瞬間(自機が板に触れた瞬間)に、操作のロックを解く。板が読み込めず、すでに割れた扱いのときは、何もしない
  if (stageNameBoard_.IsBroken()) {
    return;
  }
  stageNameBoard_.Break();
  // 突き破った瞬間の衝撃(白いフラッシュ)
  stageImpact_.Trigger(stageImpactSettings_);
  SetPlayerInputLocked_(StageStartDemoMode::kEnabled);
}

void GameScene::FinishOpening() {
  // 板を消す。割れていなければ(板が読み込めなかったときなど)、竜が触れる位置へ置いて終える
  stageNameBoard_.SetAlpha(kStageNameHiddenAlpha);
  if (!stageNameBoard_.IsBroken()) {
    stageNameBoard_.Place(stageNameAnchor_, stageNameForward_, stageNameBoardSettings_);
  }
  // 演出が終わったら、割れていなくても、必ず操作を戻す
  SetPlayerInputLocked_(StageStartDemoMode::kEnabled);
}

void GameScene::PlaceStageNameBoard_() {
  // 自機は、カメラの正面 d ユニットの位置にいる(カーソルが中央のとき)。d は、スタート位置のカメラと自機から求める
  const Vector3 baseForward = Normalize({introBaseTarget_.x - introBaseEye_.x, introBaseTarget_.y - introBaseEye_.y,
                                         introBaseTarget_.z - introBaseEye_.z});
  const Vector3 toPlayer{introBasePlayerPosition_.x - introBaseEye_.x, introBasePlayerPosition_.y - introBaseEye_.y,
                         introBasePlayerPosition_.z - introBaseEye_.z};
  const float playerDistance = Dot(toPlayer, baseForward);

  // 自機が板に触れる時刻(「戻る」段階の始まりから breakSeconds 後)のレール上の位置と向き。
  // 世界は「戻る」段階の始まりから動くので、そのぶんだけレールの進行度が進んだ位置になる
  Vector3 cameraPosition = introBaseEye_;
  Vector3 forward = baseForward;
  if (const auto *rail = FindRailCamera_(); rail != nullptr && rail->GetTotalLength() > 0.0f) {
    // 突き破るまでに進む距離: 世界は、ブースト(加速)で速くなりながら進むので、細かく区切って、速さを足し合わせて求める
    const float sampleSeconds = stageStartSettings_.breakSeconds / static_cast<float>(kBreakTravelSamples);
    float travel = 0.0f;
    for (int i = 0; i < kBreakTravelSamples; ++i) {
      const float returnSeconds = (static_cast<float>(i) + 0.5f) * sampleSeconds;
      travel += rail->GetSpeed() * WorldSpeedScale_(StageStartMath::BoostAt(stageStartSettings_, returnSeconds)) * sampleSeconds;
    }
    const float progress = rail->GetProgress() + travel / rail->GetTotalLength();
    rail->GetPointAndForward(progress, cameraPosition, forward);
  }

  // その時刻の自機の位置(カメラの正面)から、機首の分だけ前が、板に触れる位置
  const float contactDistance = playerDistance + stageNameBoardSettings_.contactOffset;
  stageNameAnchor_ = {cameraPosition.x + forward.x * contactDistance, cameraPosition.y + forward.y * contactDistance,
                      cameraPosition.z + forward.z * contactDistance};
  stageNameForward_ = forward;

  // 俯瞰を保つ間の位置: 俯瞰のカメラが、最終的にある位置の正面(画面の上寄り)。ここから弧を描いて、上の位置へ着く
  Vector3 holdEye{0.0f, 0.0f, 0.0f};
  Vector3 holdTarget{0.0f, 0.0f, 1.0f};
  StageStartMath::ApplyPose(StageStartMath::MakePose(stageStartSettings_, kStageStartFullBlend), introBaseEye_, introBaseTarget_, holdEye,
                            holdTarget);
  stageNameHoldPosition_ = StageNamePath::InFrontOfCamera(holdEye, holdTarget, stageNameBoardSettings_.holdDistance,
                                                          stageNameBoardSettings_.holdAngle);

  // 最初の位置: 俯瞰へ引き始める瞬間(ずれなし)のカメラの正面
  stageNameBoard_.Place(CalcStageNameFrontPosition_(StageStartPose{}), stageNameForward_, stageNameBoardSettings_);
}

float GameScene::WorldSpeedScale_(float boost) const {
  return 1.0f + (stageStartSettings_.boostSpeedScale - 1.0f) * boost;
}

int GameScene::CalcWorldSteps_() {
  // 速さの倍率を足し合わせ、整数の部分だけ今フレームの更新回数にして、小数の部分は次のフレームへ持ち越す。
  // 倍率が 1 のときは、毎フレームちょうど 1 回になる。2.5 のときは、2 回と 3 回が交互に来て、平均 2.5 回になる
  worldStepAccumulator_ += WorldSpeedScale_(opening_.GetBoost());
  const int steps = static_cast<int>(std::floor(worldStepAccumulator_));
  worldStepAccumulator_ -= static_cast<float>(steps);
  return steps;
}

StageStartPose GameScene::GetStageStartViewPose_() const {
  // 俯瞰のカメラのずれに、ブーストによる画角の広がりを重ねる(速く進むほど、画角が広がって、速さが強く見える)
  StageStartPose pose = opening_.GetPose();
  pose.fovScale *= 1.0f + (stageStartSettings_.boostFovScale - 1.0f) * opening_.GetBoost();
  return pose;
}

Vector3 GameScene::CalcStageNameFrontPosition_(const StageStartPose &pose) const {
  // 俯瞰へ引く間は、引いていくカメラ(スタート位置のカメラに、今のずれを重ねたもの)の正面に、貼り付いたように付いてくる。
  // 俯瞰を保つ間は、カメラが止まるので、ワールドの同じ位置に留まる
  Vector3 eye{0.0f, 0.0f, 0.0f};
  Vector3 target{0.0f, 0.0f, 1.0f};
  StageStartMath::ApplyPose(pose, introBaseEye_, introBaseTarget_, eye, target);
  return StageNamePath::InFrontOfCamera(eye, target, stageNameBoardSettings_.holdDistance, stageNameBoardSettings_.holdAngle);
}

Vector3 GameScene::CalcStageNameArcPosition_(float returnElapsedSeconds) const {
  // 竜の上を弧を描いて飛び越え、竜が触れる位置(前)へ降りる。竜が触れる時刻より前に着く
  const float duration = std::min(stageNameBoardSettings_.arcSeconds, stageStartSettings_.breakSeconds);
  const float u = duration > 0.0f ? returnElapsedSeconds / duration : 1.0f;
  const float s = SmoothStep01(u);

  // 始点から終点への直線(弦)の上の点に、弧の高さを足す
  const Vector3 chord = StageNamePath::ChordPoint(stageNameHoldPosition_, stageNameAnchor_, s);
  float lift = StageNamePath::ArcLift(stageNameBoardSettings_.arcHeight, s);

  // 板の上端が画面の上端を超えないよう、持ち上げる高さを抑える。
  // カメラは、戻る間に下がり、画角も変わるので、固定の高さでは画面の外へ出てしまう。
  // 画面に映るカメラ(今のカメラに、今の俯瞰のずれを重ねたもの)で、毎フレーム確かめる
  if (const auto *camera = GetMainCamera()) {
    const StageStartPose pose = GetStageStartViewPose_();
    Vector3 viewEye{0.0f, 0.0f, 0.0f};
    Vector3 viewTarget{0.0f, 0.0f, 1.0f};
    StageStartMath::ApplyPose(pose, camera->GetEye(), camera->GetTarget(), viewEye, viewTarget);
    const float maxLift = StageNamePath::MaxLiftInView(chord, stageNameBoard_.HeightAboveImpact(stageNameBoardSettings_), viewEye,
                                                       viewTarget, kGameCameraFovY * pose.fovScale, stageNameBoardSettings_.screenLimit);
    lift = std::min(lift, maxLift);
  }
  return {chord.x, chord.y + lift, chord.z};
}

void GameScene::SetPlayerInputLocked_(bool locked) {
  if (!playerObj_) {
    return;
  }
  if (auto *player = playerObj_->GetComponent<PlayerComponent>()) {
    // 展示中は、操作を一切受け付けない(ロックの解除を求められても、ロックしたままにする)
    player->SetInputLocked(locked || exhibition_.IsEnabled());
  }
}

void GameScene::FinishIntro() {
  if (auto *camera = GetMainCamera()) {
    camera->SetEye(introBaseEye_);
    camera->SetTarget(introBaseTarget_);
    camera->SetPerspective(kGameCameraFovY, Renderer::GetInstance()->GetAspectRatio(), kGameCameraNear, kGameCameraFar);
  }
  if (playerObj_) {
    playerObj_->SetPosition(introBasePlayerPosition_);
    playerObj_->SetRotation(introBasePlayerRotation_);
  }

  // このあと、IntroState が、俯瞰へ引く段階(PullBackState)へ進める。俯瞰のずれの基準は、いま戻したスタート位置

  // ステージ名の板を、自機が衝撃点を通る位置へ置く(割れ方の準備は、重いので、シーンを作るときに済ませてある)
  PlaceStageNameBoard_();

  // 板を割る(自機が板に触れる)までは、操作を受け付けない。自機が演出どおりに板へ向かって飛ぶようにする
  SetPlayerInputLocked_(true);
}

// -----------------------------------------------------------------------
// GetEditorViewCamera オーバーライド
// Draw() のカメラ選択分岐（isDebugCamera_ / GetPlayMode() による切り替え）と完全に一致させる。
// ここがズレると、Viewportに表示されている絵と、ギズモ・クリック判定の座標系が
// 食い違い、「実際のゲームカメラとは関係ない視点」に見えるバグになる。
// -----------------------------------------------------------------------
const Camera* GameScene::GetEditorViewCamera() const {
    if (isDebugCamera_) {
        if (GetPlayMode() == PlayMode::Edit && GetEditorCamera()) {
            return GetEditorCamera();
        }
        return debugCamera_.get();
    }
    return GetMainCamera();
}

// 自機のオブジェクトへ、実行時の見た目の設定を行う。
// resources/editor/scenes/Game.json 上が別のモデルを指していても、実行時に必ず蝶にする。
// 大きさ(翼幅)と中心は、モデルの頂点から求める(モデルを替えても大きさがそろう)。
// Initialize と、エディタの Stop による復元(RestoreScene)の両方から呼ぶ。復元で作り直された自機は、JSON から作られ、
// JSON には、モデルのパスなどしか保存されないので、ここでの設定をやり直さないと、翼幅や照明、羽ばたきが失われる
void GameScene::SetupPlayerVisuals_() {
  if (!playerObj_) return;

  auto* playerModelComp = playerObj_->GetComponent<AbsoluteEngine::ModelComponent>();
  if (!playerModelComp) {
      auto newModelComp = std::make_unique<AbsoluteEngine::ModelComponent>();
      playerObj_->AddComponent(std::move(newModelComp));
      playerModelComp = playerObj_->GetComponent<AbsoluteEngine::ModelComponent>();
  }
  // JSON がすでに同じモデルを指しているときは、読み込み直さない。
  // 読み込み直すと、直前のインスタンスを同じフレームの更新で破棄してしまい、アップロード中のテクスチャが先に消える
  if (playerModelComp->GetModelPath() != kPlayerModelPath) {
      playerModelComp->LoadModel(kPlayerModelPath);
  }
  playerModelComp->FitToWingspan(kPlayerWingspan);
  // 死亡の崩壊(ディゾルブ)に使う、蝶専用のマスクと、ディゾルブの制御用のコンポーネント(普通は無効。死亡演出が制御する)
  playerModelComp->LoadDissolveMask(GameAssetPaths::kPlayerDissolveMask);
  // 蝶の翅は薄く、両面が見える。Lambert のままだと、光の当たらない側(裏面、影の側)が真っ黒になるので、環境光つきの薄い面にする
  playerModelComp->SetLightingMode(ModelLightingMode::kThinSurface);
  if (!playerObj_->GetComponent<AbsoluteEngine::DissolveComponent>()) {
      playerObj_->AddComponent(std::make_unique<AbsoluteEngine::DissolveComponent>());
  }
  // 通常は羽ばたいている。アニメーションの切り替え(被弾など)は PlayerComponent 側で行う
  playerModelComp->PlayAnimation(PlayerAnimation::kFlap, true);
}

// エディタの Stop で、全オブジェクトが JSON から作り直されたあと、自機へ、実行時の設定をやり直す。
// 作り直す前の自機は解放されているので、保存していた参照(強化の反映先)も覚え直す
void GameScene::RestoreScene() {
  BaseScene::RestoreScene();

  // Stop は「最初から」へ戻す操作(オブジェクトは Play を押した時点へ、タイムラインは 0 秒へ戻る)なので、
  // GameScene が持つ 1 回のプレイの状態(進行、演出、スコア)も、最初へ戻す
  ResetRun_();

  playerObj_ = FindPlayerObject_();
  if (!playerObj_) return;

  SetupPlayerVisuals_();
  // 強化の状態(PlayerUpgradeState)は、シーンの JSON には保存されない。新しい自機へ、いまの強化を反映し直す
  itemSystem_.RebindPlayer(playerObj_);
}

void GameScene::ResetRun_() {
  // ゲームの進行: 道中から始め直す(ボス戦や演出の途中で Stop しても、次の Play は道中から)
  flow_.Start(std::make_unique<InProgressState>(), *this);

  // 開幕の演出(イントロ、スタート演出)の途中で止めたときに、次の Play で、世界が止まったままにならないようにする
  opening_.Stop();
  worldStepAccumulator_ = 0.0f;

  // 死亡演出と、それに付いて動くもの(カメラ、雲の着地の反応、翅の破片)
  deathDirector_.Reset();
  deathCamera_.Reset();
  cloudImpact_.Reset();
  wingShatter_.Reset(); // 死亡演出で消した翅の三角形(共有のモデルに残っている)を元に戻す

  // 撃破演出と、それに付いて動くもの(ボスの見た目、次の島)
  clearDirector_.Reset();
  bossDefeatVisual_.Reset();
  nextIsland_.Reset();

  // 演出が変えた、世界の時間の速さ(ヒットストップ、スロー)と、画面の効果(HP 1 の赤い枠、ボス出現のぼかし)
  SetWorldTimeScale(1.0f);
  postEffects_.Reset();

  // スコアと成績と、ボスを倒したときに決めた結果
  scoreTracker_ = ScoreTracker{};
  runStats_.Reset();
  clearResult_.reset();

  // 展示とスタート演出のデモの自動進行の、数えている時間と印
  exhibitionHoldTimer_ = 0.0f;
  exhibitionBossKilled_ = false;
  stageStartDemoTimer_ = 0.0f;
  stageStartDemoReturnRequested_ = false;
}

std::shared_ptr<AbsoluteEngine::GameObject> GameScene::FindPlayerObject_() const {
  for (const auto& obj : GetRootObjects()) {
      if (!obj) continue;
      if (obj->GetName() == "Player" || obj->GetName() == "player" || obj->GetComponent<PlayerComponent>()) {
          return obj;
      }
  }
  return nullptr;
}

Camera* GameScene::GetGameplayCamera_() const {
  return isDebugCamera_
      ? static_cast<Camera*>(debugCamera_.get())
      : static_cast<Camera*>(GetMainCamera());
}

void GameScene::UpdatePostEffects_(float deltaTime) {
  PostEffectDirector::FrameState state;
  state.isBossPhase = flow_.IsBossBattle();
  // ボス撃破の演出中は、HP 1 の赤い枠などが演出の見栄えを損なうので、ポストエフェクトを止める(止めるかは、状態が決める)
  state.suppressAll = flow_.SuppressesPostEffects();
  // ステージ開始演出の加速(ブースト)の間、画面にブラーを掛ける。ブラーの中心は、画面の中心(自機のいる辺り)
  state.speedBlur = opening_.GetBoost();
  if (playerObj_) {
      if (auto* pComp = playerObj_->GetComponent<PlayerComponent>()) {
          state.hasPlayer     = true;
          state.playerHp      = pComp->GetHp();
      }
  }
  postEffects_.Update(deltaTime, state);
}

void GameScene::UpdateMouseCapture_() {
  // 展示中は、カーソルを隠さず、閉じ込めもしない(マウス操作を受け付けない)
  if (exhibition_.IsEnabled()) {
      mouseCapture_.Apply(false);
      SyncMouseAimToPlayer_();
      return;
  }

  // Development では ImGui のエディタを操作する必要があるため、Escでいつでも解除/再開できる
  if (GetInput() && GetInput()->TriggerKey(DIK_ESCAPE)) {
      mouseCaptureSuspended_ = !mouseCaptureSuspended_;
  }

  const bool isInGame = GetPlayMode() == PlayMode::Play && !isDebugCamera_ && flow_.IsPlayable();
  mouseCapture_.Apply(isInGame && !mouseCaptureSuspended_);
  SyncMouseAimToPlayer_();
}

void GameScene::SyncMouseAimToPlayer_() {
  // カーソルを閉じ込めている間だけ、自機がマウスで照準を動かす
  if (!playerObj_) return;
  if (auto *player = playerObj_->GetComponent<PlayerComponent>()) {
      player->SetMouseAimEnabled(mouseCapture_.IsActive());
  }
}

void GameScene::RemoveExpiredObjects_() {
  // プレイヤーより十分後方に離れた敵を削除する。
  // 【バグ修正】敵は撃破以外で消える手段が無く、自機が通り過ぎた後もずっと
  // 生き残ってカメラ視錐台に入り続け、タレット等が背後から撃ち続けていた。
  constexpr float kEnemyDespawnBehindDistance = 15.0f;
  const Vector3 playerPos = playerObj_ ? playerObj_->GetTransform().translate : Vector3{ 0.0f, 0.0f, 0.0f };
  const Vector3 forward   = GetMainCamera()->GetForward();

  auto isExpired = [&](const std::shared_ptr<AbsoluteEngine::GameObject>& obj) {
      if (!obj) return false;

      // 寿命切れの爆発ライト
      if (auto* light = obj->GetComponent<ExplosionLightComponent>()) {
          if (light->IsDead()) return true;
      }

      if (playerObj_ && obj->GetTag() == "Enemy") {
          const Vector3& enemyPos = obj->GetTransform().translate;
          const Vector3 toEnemy = { enemyPos.x - playerPos.x, enemyPos.y - playerPos.y, enemyPos.z - playerPos.z };
          const float behindDistance = -Dot(toEnemy, forward);
          return behindDistance > kEnemyDespawnBehindDistance;
      }
      return false;
  };
  RemoveRootObjectsIf(isExpired);
}

bool GameScene::IsPlayerDead() const {
  if (!playerObj_) return false;
  const auto* pComp = playerObj_->GetComponent<PlayerComponent>();
  return pComp && pComp->IsDead();
}

bool GameScene::HasRouteReachedEnd() const {
  return HasTimelineReachedEnd();
}

bool GameScene::IsBossDefeated() const {
  // 撃破されたボスは、撃破演出が姿を使うので、消さずに残る(BossComponent::IsActive が false)。
  // そのため、「ボスがいない」だけでなく「全員が撃破済み」も撃破とみなす
  for (const auto& obj : GetRootObjects()) {
    const auto* boss = obj ? obj->GetComponent<BossComponent>() : nullptr;
    if (boss && boss->IsActive()) {
      return false;
    }
  }
  return true;
}

void GameScene::SpawnBoss() {
  Logger::GetInstance().Log("[Boss] spawned"); // ボス戦の開始(自動撮影が、ログを見て、次の操作を始める目印)
  // ボス出現演出（PostEffect加点要素: GaussianFilter）
  postEffects_.OnBossIntro();

  auto bossObj = std::make_shared<AbsoluteEngine::GameObject>("Boss");
  Vector3 forward = GetMainCamera()->GetForward();
  // 初期出現位置。以降はBossComponent::UpdateMovement()が毎フレーム
  // カメラの前方に追従＋左右上下の揺れを加えて上書きするため、
  // ここは最初の1フレーム分の暫定位置（BossComponent と同じ距離 BossPlacement::kHoverDistanceFromCamera を使う）。
  const Vector3 cameraEye = GetMainCamera()->GetEye();
  bossObj->SetPosition({
      cameraEye.x + forward.x * BossPlacement::kHoverDistanceFromCamera,
      cameraEye.y + forward.y * BossPlacement::kHoverDistanceFromCamera,
      cameraEye.z + forward.z * BossPlacement::kHoverDistanceFromCamera
  });
  // このステージのボスの種類(stages.json の "boss")から、モデル・大きさ・当たり判定の半径を決める
  const BossModelSpec &bossSpec = GetBossModelSpec(ResolveStage_().boss);
  bossObj->SetScale({bossSpec.scale, bossSpec.scale, bossSpec.scale});
  auto bossModelComp = std::make_unique<AbsoluteEngine::ModelComponent>();
  bossModelComp->LoadModel(bossSpec.modelPath);
  bossModelComp->SetEnvironmentCoefficient(kBossEnvironmentCoefficient);
  // 撃破演出の、外殻のひびと剥がれ(ディゾルブ)。専用のマスクがあれば使う(無ければ、共有のノイズのマスク)。普通は無効で、撃破演出が制御する
  if (bossSpec.dissolveMaskPath) {
    bossModelComp->LoadDissolveMask(bossSpec.dissolveMaskPath);
  }
  bossObj->AddComponent(std::move(bossModelComp));
  bossObj->AddComponent(std::make_unique<AbsoluteEngine::DissolveComponent>());
  // 攻撃パターンはBossComponent自身が専用ロジックで管理する（汎用EnemyShootComponentには依存しない）
  auto bossComp = std::make_unique<BossComponent>(GetSpawner(), GetScreenView(), GetSceneQuery(), gameData_.GetBulletCatalog(),
                                                  gameData_.GetBossBalanceCatalog().Get(ResolveStage_().boss));
  bossComp->SetCollisionRadius(bossSpec.colliderRadius);
  bossComp->SetAttackClips(bossSpec.attackClips); // 攻撃の段(予告、溜め、発射)ごとのアニメーション。モデルごとに違う

  bossObj->AddComponent(std::move(bossComp));

  AbsoluteEngine::ColliderComponent::Settings colliderSettings;
  colliderSettings.type = AbsoluteEngine::ColliderComponent::Type::Sphere;
  colliderSettings.radius = bossSpec.colliderRadius; // ボスなので大きめに
  bossObj->AddComponent(std::make_unique<AbsoluteEngine::ColliderComponent>(colliderSettings));
  bossObj->SetTag("Boss");

  AddRootObject(bossObj);
}

void GameScene::KillBossForDebug_() {
  // HP を 0 にする本物の撃破の経路。倒れると、ボス戦の状態(BossBattleState)が撃破演出(ClearingState)へ進める
  for (const auto& obj : GetRootObjects()) {
    if (auto* boss = obj ? obj->GetComponent<BossComponent>() : nullptr) {
      boss->TakeDamage(boss->GetMaxHp());
    }
  }
}

void GameScene::DamageBossToNextPhaseForDebug_() {
  // 本物の被弾の経路(TakeDamage)で、HP を、次のフェーズに入る境目まで減らす。境目を切るので、次のフレームで、シールドが始まる。
  // シールドの最中に押すと、シールドの耐久を、全部減らす(シールドが砕ける成功の流れの確認用)。
  // 最後のフェーズでは、境目が 0(撃破)になるので、何もしない(撃破は 7 キー)
  for (const auto& obj : GetRootObjects()) {
    if (auto* boss = obj ? obj->GetComponent<BossComponent>() : nullptr) {
      if (boss->GetShieldView().stage != BossShieldStage::None) {
        // シールドの耐久を減らす(波紋も出る)。続けて押すと、傷みが増えて、耐久が 0 になると砕ける
        const Vector3 bossPosition = obj->GetTransform().translate;
        const Vector3 hitPosition = { bossPosition.x, bossPosition.y + kDebugShieldHitOffsetY, bossPosition.z + kDebugShieldHitOffsetZ };
        boss->TakeDamage(kDebugShieldDamage, &hitPosition);
        continue;
      }
      const int boundary = boss->GetNextPhaseBoundaryHp();
      if (boundary > 0 && boss->GetHp() > boundary) {
        boss->TakeDamage(boss->GetHp() - boundary);
      }
    }
  }
}

void GameScene::CheckKillBossShortcut_() {
  if (!kDebugKillBossEnabled || exhibition_.IsEnabled() || !GetInput()) {
    return;
  }
  // ボス戦の最中だけ受け付ける(道中や、演出・終了の要求の最中は何もしない。二重に倒さない)
  if (!flow_.IsBossBattle()) {
    return;
  }
  if (GetInput()->TriggerKey(kDebugKillBossKey)) {
    KillBossForDebug_();
  } else if (GetInput()->TriggerKey(kDebugBossPhaseKey)) {
    DamageBossToNextPhaseForDebug_();
  } else if (GetInput()->TriggerKey(kDebugKillPlayerKey)) {
    KillPlayerForDebug_();
  } else if (GetInput()->TriggerKey(kDebugShootOrbsKey)) {
    ShootOrbsForDebug_();
  }
}

void GameScene::ShootOrbsForDebug_() {
  if (!playerObj_) return;
  const Vector3 start = playerObj_->GetTransform().translate;
  for (const auto& obj : GetRootObjects()) {
    if (!obj || obj->GetTag() != BossOrbTags::kOrb) continue;
    const Vector3 target = obj->GetTransform().translate;
    HomingBulletSpec spec;
    spec.startPos = start;
    spec.controlPos = { (start.x + target.x) * 0.5f, (start.y + target.y) * 0.5f, (start.z + target.z) * 0.5f };
    spec.duration = kDebugOrbShotDuration;
    spec.radius = kDebugOrbShotRadius;
    spec.target = obj;
    GetSpawner().Spawn(BulletFactory::CreatePlayerHoming(spec, GetSpawner()));
  }
}

void GameScene::KillPlayerForDebug_() {
  if (!playerObj_) return;
  auto* player = playerObj_->GetComponent<PlayerComponent>();
  if (!player || player->IsDead()) return;
  player->TakeDamage(player->GetMaxHp()); // 通常の被弾と同じ経路で、HP を 0 にする(死亡演出が始まる)
}

void GameScene::CheckSkipToBossShortcut_() {
  if (!kDebugSkipToBossEnabled || exhibition_.IsEnabled() || !GetInput()) {
    return;
  }
  // 道中だけ受け付ける(すでにボス戦、演出、終了の要求の最中は何もしない)。スタート演出の最中は、世界の準備が整っていないので受け付けない
  if (!flow_.IsAdvancingRoute() || opening_.IsActive()) {
    return;
  }
  if (GetInput()->TriggerKey(kDebugSkipToBossKey)) {
    SkipToBoss_();
  }
}

void GameScene::SkipToBoss_() {
  // タイムラインを終端へ飛ばす。次の更新で「終点に到達した」合図(HasTimelineReachedEnd)が立ち、道中の状態が、本物のボス戦への移行を行う。
  // 出ていた敵は、終端での巻き戻しで片づく
  SeekTimelineToEnd();
}

void GameScene::UpdateExhibitionFlow_(float deltaTime) {
  // 死亡演出の最中や、終了の要求を出している間は何もしない(二重に死なせない)
  if (!flow_.IsPlayable()) {
    return;
  }
  // 開幕の演出の最中は数えない(終わってから数える)
  if (opening_.IsActive()) {
    return;
  }
  exhibitionHoldTimer_ += deltaTime;
  if (flow_.IsAdvancingRoute()) {
    // 道中: 少しだけ見せてから、ボス戦へ飛ぶ(次の更新で、本物のボス戦への移行が走る)
    if (exhibitionHoldTimer_ >= ExhibitionMode::kGameHoldSec) {
      exhibitionHoldTimer_ = 0.0f;
      SkipToBoss_();
    }
  } else if (!exhibitionBossKilled_ && exhibitionHoldTimer_ >= ExhibitionMode::kBossHoldSec) {
    // ボス戦: すぐ倒す。本物の撃破の経路(HP を 0 にする)を通すので、撃破演出、島の解放、クリア画面への遷移が、本番と同じに進む
    exhibitionBossKilled_ = true;
    KillBossForDebug_();
  }
}

void GameScene::UpdateActionDemo_(float deltaTime) {
  PlayerComponent *player = playerObj_ ? playerObj_->GetComponent<PlayerComponent>() : nullptr;
  RailCameraComponent *rail = FindRailCamera_();
  // TAB で展示を終える遷移の間は、進めない
  if (!player || !rail || !exhibition_.IsEnabled()) {
    return;
  }
  player->SetInputSource(&actionDemo_);
  player->SetInvulnerable(true); // 途中でゲームオーバーにならないようにする
  actionDemo_.Update(deltaTime * GetWorldTimeScale(), GetComponentDeps(), *rail, stageClouds_);
  if (actionDemo_.IsFinished() && !actionDemoRestartRequested_ && !IsSceneTransitioning()) {
    actionDemoRestartRequested_ = true;
    RequestSceneChange(SceneId::Game, StageLaunchParams{ResolveStage_().id});
  }
}

void GameScene::UpdateStageStartDemoFlow_(float deltaTime) {
  // 演出の最中は数えない。終了の要求を出している間も何もしない(二重に要求しない)
  if (opening_.IsActive() || stageStartDemoReturnRequested_) {
    return;
  }
  if (!flow_.IsPlayable()) {
    return;
  }
  // 演出が終わってからの時間を数え、一定時間たったらタイトルへ戻る
  stageStartDemoTimer_ += deltaTime;
  if (stageStartDemoTimer_ < StageStartDemoMode::kReturnToTitleDelaySec) {
    return;
  }
  stageStartDemoReturnRequested_ = true;
  RequestSceneChange(SceneId::Title);
}

void GameScene::RequestResultScene_(const std::string &sceneId) {
  StageLaunchParams params{ResolveStage_().id};
  // クリアのときは、今回のプレイの結果(評価)を、クリア画面へ渡す
  if (sceneId == SceneId::Clear) {
    params.result = clearResult_;
  }
  RequestSceneChange(sceneId, params);
}


void GameScene::RequestGameOverScene() {
  RequestResultScene_(SceneId::GameOver);
}

void GameScene::RequestClearScene() {
  RequestResultScene_(SceneId::Clear);
}

void GameScene::BeginDeathDirection() {
  PlayerDeathStart start;
  float railSpeed = 0.0f;
  if (const auto* rail = FindRailCamera_()) {
      railSpeed = rail->GetSpeed();
  }
  if (playerObj_) {
      start.position = playerObj_->GetTransform().translate;
      start.rotate = playerObj_->GetTransform().rotate;
      if (auto* pComp = playerObj_->GetComponent<PlayerComponent>()) {
          pComp->SetDying(true); // 追従・発射・ロックオンを止める(アニメーションの切り替えだけ進む)
      }
  }
  if (auto* camera = GetMainCamera()) {
      start.forward = Normalize(camera->GetForward());
  }
  start.railSpeed = railSpeed;

  // 落下は、雲の上面(いまのシーンの雲海の層の上面)へ着く時刻から逆算する
  PlayerDeathSettings settings = deathSettings_;
  settings.landingHeight = volumeCloudSea_.layerTop;
  deathDirector_.Begin(settings, start);

  // 死亡カメラ: 各キーフレームの時刻は、サブフェーズの終わりに合わせる(演出の長さを変えても、カメラが追従する)
  if (auto* camera = GetMainCamera()) {
      const std::array<float, DeathCameraDefaults::kKeyCount> keyTimes{
          0.0f,
          deathDirector_.GetPhaseEndTime(PlayerDeathPhase::HitStop),
          deathDirector_.GetPhaseEndTime(PlayerDeathPhase::Crumble),
          deathDirector_.GetPhaseEndTime(PlayerDeathPhase::Fall),
          deathDirector_.GetPhaseEndTime(PlayerDeathPhase::Impact),
          deathDirector_.GetPhaseEndTime(PlayerDeathPhase::Impact) + deathCameraSettings_.coverHoldSeconds};
      deathCamera_.Begin(deathCameraSettings_, camera->GetEye(), camera->GetTarget(), start.position, keyTimes);
  }
}

void GameScene::UpdateDying_(float deltaTime) {
  // スキップ: 0 キーかパッドの Start。展示中は受け付けない
  bool skipRequested = false;
  if (GetInput()) {
      skipRequested = GetInput()->TriggerKey(kDeathSkipKey) || GetInput()->WasPadPressed(kDeathSkipPadButton);
  }
  deathDirector_.Update(deltaTime, !exhibition_.IsEnabled(), skipRequested);

  // 世界の時間の速さは、演出クラスが決める(ヒットストップで 0、そのあとスローモーション)
  SetWorldTimeScale(deathDirector_.GetWorldTimeScale());

  // 着地の瞬間(Impact に入ったとき)に、雲が反応する。蝶の位置が着地点(スキップで Impact を飛ばしたときは起こさない)
  if (deathDirector_.GetPhase() == PlayerDeathPhase::Impact && !cloudImpact_.IsActive()) {
      cloudImpact_.Trigger(deathDirector_.GetPlayerPose().position);
  }

  // 崩壊が始まる瞬間に、蝶をきりもみへ切り替える(スキップで飛んだときも 1 回出る)
  if (deathDirector_.ConsumeCrumbleStart() && playerObj_) {
      if (auto* pComp = playerObj_->GetComponent<PlayerComponent>()) {
          pComp->PlayDeathTumble();
      }
  }

  // Cover へ入ったかの判定と、ゲームオーバーへの遷移の要求は、DyingState が行う(ConsumeDeathCover)。
  // 演出クラスは、遷移を要求したあとも、画面が覆われる間、ここで進み続ける
}

bool GameScene::ConsumeDeathCover() {
  // 合図は、デバッグの設定に関係なく消費する(以前と同じ)。
  // デバッグで、遷移を要求せずに演出を保つ設定のときは、Cover に入っても false を返す(ゲームオーバーへ進まない)
  return deathDirector_.ConsumeCoverStart() && !debugHoldAtCover_;
}

void GameScene::RemoveBulletsDuringCutscene_() {
  for (const auto& obj : GetRootObjects()) {
      if (!obj) continue;
      const std::string& tag = obj->GetTag();
      // ボスの誘導弾の玉(待機中も飛行中も)と、玉が消えたあとに残る尾も、弾と同じように消す。
      // これを入れ忘れると、死亡演出や撃破演出の間も、玉が飛び続け、光の帯が残って見える
      if (tag == "PlayerBullet" || tag == "EnemyBullet" || tag == BossOrbTags::kOrb || tag == BossOrbTags::kTrail) {
          obj->Destroy(); // 次の更新の終わりに、シーンから取り除かれる(それまでに描かれない: 更新は描画の前)
      }
  }
}

float GameScene::GetEnemyDrawScaleDuringDeath_(const AbsoluteEngine::GameObject& obj) const {
  if (!deathDirector_.IsActive()) return 1.0f;
  const std::string& tag = obj.GetTag();
  if (tag != "Enemy" && tag != "Boss") return 1.0f;

  // 死亡の瞬間からの実時間で、1 -> 0 へ縮める(状態を持たないので、リトライのあとに残らない)
  const float t = std::clamp(deathDirector_.GetElapsed() / kDeathHideEnemyFadeSeconds, 0.0f, 1.0f);
  return 1.0f - t;
}

void GameScene::ApplyDeathPose_() {
  if (!playerObj_ || !deathDirector_.IsActive()) return;
  const PlayerDeathPose pose = deathDirector_.GetPlayerPose();
  playerObj_->SetPosition(pose.position);
  playerObj_->SetRotation(pose.rotate);

  // 蝶の朽ち方(ディゾルブ)。ModelComponent が、毎フレームこの値を描画に渡す
  if (auto* dissolve = playerObj_->GetComponent<AbsoluteEngine::DissolveComponent>()) {
      const PlayerDeathDissolve state = deathDirector_.GetDissolve();
      AbsoluteEngine::DissolveComponent::Settings settings = dissolve->GetSettings();
      settings.enable = state.enabled;
      settings.threshold = state.threshold;
      settings.edgeRange = state.edgeRange;
      settings.edgeColor = state.edgeColor;
      settings.emberAmount = state.emberAmount;
      dissolve->SetSettings(settings);
  }
}

void GameScene::BeginClearDirection() {
  // 演出の間、操作を受け付けず、ダメージも受けない(残った敵や、消し損ねた弾で死なないため)
  SetPlayerInputLocked_(true);
  if (playerObj_) {
      if (auto* pComp = playerObj_->GetComponent<PlayerComponent>()) {
          pComp->SetInvulnerable(true);
      }
  }
  // 次の島を解放するときだけ、Flow を延ばして(粒が島へ飛び、カメラが追う)、Release を足す(島の解放)。しないときは、今までの長さ
  // 計測した成績の数字を、ログに出す(リザルトの評価を作るまでの、確認用)
  {
      const RunStats &stats = runStats_.GetStats();
      Logger::GetInstance().Log(
          "[RunStats] score=%d kills=%d | spawned=%d killed=%d selfDestruct=%d | formations=%d/%d | damage=%d hits=%d bossHits=%d | "
          "time=%.1fs | maxLock=%d maxKillsInWindow=%d",
          scoreTracker_.GetScore(), scoreTracker_.GetKillCount(), stats.enemiesSpawned, stats.enemiesKilled, stats.enemiesSelfDestructed,
          stats.formationsCleared, stats.formationsSpawned, stats.damageTaken, stats.hitCount, stats.bossHitCount, stats.playSeconds,
          stats.maxLockCount, stats.maxKillsInWindow);
  }
  // 今回のプレイを評価して、結果を決める(クリア画面へ渡す。内訳をログに出す)
  {
      int playerMaxHp = 0;
      if (playerObj_) {
          if (const auto* pComp = playerObj_->GetComponent<PlayerComponent>()) {
              playerMaxHp = pComp->GetMaxHp();
          }
      }
      if (exhibition_.IsEnabled()) {
          // 展示: ボス戦だけを通すので、実際の成績は低い。固定の成績(ランダムなランク)を、本物の評価に通して使う
          clearResult_ = exhibition_.MakeResult(ResolveStage_().scoreTarget, playerMaxHp, gameData_.GetRatingCatalog().GetSettings());
      } else {
          clearResult_ = RunEvaluator::Evaluate(runStats_.GetStats(), scoreTracker_.GetScore(), scoreTracker_.GetKillCount(),
                                                ResolveStage_().scoreTarget, playerMaxHp, gameData_.GetRatingCatalog().GetSettings());
      }
      const RunResult& r = *clearResult_;
      Logger::GetInstance().Log("[Rating] rank=%s total=%.1f | score=%.1f kill=%.1f damage=%.1f formation=%.1f multiLock=%.1f bossNoDamage=%.1f",
                                RankToString(r.rank), r.totalPoints, r.scoreEntry.points, r.killEntry.points, r.damageEntry.points,
                                r.formationEntry.points, r.multiLockEntry.points, r.bossNoDamageEntry.points);
  }
  const StageDefinition *nextLockedStage = FindNextLockedStage_();
  const bool releaseNextIsland = nextLockedStage != nullptr;
  ClearSettings clearSettings = clearSettings_;
  if (releaseNextIsland) {
      clearSettings.flowSeconds = ClearDefaults::kReleaseFlowSeconds;
      clearSettings.releaseSeconds = ClearDefaults::kReleaseSeconds;
  } else {
      clearSettings.releaseSeconds = 0.0f;
  }
  nextIsland_.Reset();
  clearDirector_.Begin(clearSettings);
  // 次のステージを解放して、保存する(演出の途中でスキップされても、解放は取りこぼさない)。
  // ステージ選択で、鍵が外れる演出が、この解放のあと 1 回だけ出る
  if (nextLockedStage != nullptr) {
      gameData_.GetStageProgress().Unlock(nextLockedStage->id);
  }

  // ボスの見た目の演出(外殻のひびと剥がれ)を始める。撃破されたボスは、消さずに残っている
  for (const auto& rootObj : GetRootObjects()) {
      const auto* boss = rootObj ? rootObj->GetComponent<BossComponent>() : nullptr;
      if (boss) {
          // 欠片のオブジェクトを足すと、ルートの一覧が変わる(参照が無効になりうる)ので、ボスの参照を先に手元へ複製しておく
          const std::shared_ptr<AbsoluteEngine::GameObject> bossObj = rootObj;
          const BossModelSpec& bossSpec = GetBossModelSpec(ResolveStage_().boss);
          const std::shared_ptr<AbsoluteEngine::GameObject> shards =
              bossSpec.shardsModelPath ? CreateBossShards_(bossObj, bossSpec) : nullptr;
          // 粒を球の中に溜める時間の計算に使う、Peel と Burst の長さを、撃破演出の設定と合わせる
          BossDefeatSettings defeatSettings;
          defeatSettings.peelSeconds = clearSettings.peelSeconds;
          defeatSettings.burstSeconds = clearSettings.burstSeconds;
          defeatSettings.flowSeconds = clearSettings.flowSeconds;
          bossDefeatVisual_.Begin(bossObj, shards, bossShardInfo_, bossSpec.crackEndThreshold,
                                  bossSpec.crackShape, defeatSettings);
          // 次の島を解放するときは、仮の島を置いて、粒の目的地にする
          Vector3 bossCenter{0.0f, 0.0f, 0.0f};
          if (releaseNextIsland && GetMainCamera() != nullptr && bossDefeatVisual_.GetBurstCenter(bossCenter)) {
              nextIsland_.Begin(bossCenter, GetMainCamera()->GetEye(), GetMainCamera()->GetTarget(), NextIslandSettings{});
              bossDefeatVisual_.SetFlightTarget(nextIsland_.GetTargetPoint());
          }
          break;
      }
  }
}

const StageDefinition *GameScene::FindNextLockedStage_() const {
  const StageDefinition &current = ResolveStage_();
  // 演出の中心(ひび割れの形)が無いボスは、粒の出る場所と、島へ飛ぶ流れが作れないので、解放の演出は出さない
  if (GetBossModelSpec(current.boss).crackShape.cellSize <= 0.0f) return nullptr;
  const auto &stages = gameData_.GetStageCatalog().GetStages();
  for (size_t i = 0; i + 1 < stages.size(); ++i) {
      if (stages[i].id == current.id) {
          const StageDefinition &next = stages[i + 1];
          // 次のステージが、まだロックされている(定義でも、保存でも)なら、解放する
          return gameData_.GetStageProgress().IsUnlocked(next) ? nullptr : &next;
      }
  }
  return nullptr; // 最終ステージ(次が無い)、または一覧に無い
}

std::shared_ptr<AbsoluteEngine::GameObject> GameScene::CreateBossShards_(const std::shared_ptr<AbsoluteEngine::GameObject>& boss,
                                                                          const BossModelSpec& bossSpec) {
  // 欠片のモデルは、ボスの外殻と同じ位置・向き・大きさで置く(割る前と、組み立てた欠片が、同じ見た目になるように)。
  // 動き(骨の書き換え)は BossShatter が行うので、ここでは、置くだけ。アニメーションは再生しない
  auto shardsObj = std::make_shared<AbsoluteEngine::GameObject>("BossShards");
  shardsObj->SetTransform(boss->GetTransform());
  auto modelComp = std::make_unique<AbsoluteEngine::ModelComponent>();
  modelComp->LoadModel(bossSpec.shardsModelPath);
  modelComp->SetEnvironmentCoefficient(kBossEnvironmentCoefficient);
  shardsObj->AddComponent(std::move(modelComp));
  AddRootObject(shardsObj);
  return shardsObj;
}

void GameScene::UpdateClearing_(float deltaTime) {
  // スキップ: 0 キーかパッドの Start。展示中は受け付けない
  bool skipRequested = false;
  if (GetInput()) {
      skipRequested = GetInput()->TriggerKey(kClearSkipKey) || GetInput()->WasPadPressed(kClearSkipPadButton);
  }
  clearDirector_.Update(deltaTime, !exhibition_.IsEnabled(), skipRequested);

  // 世界の時間の速さは、演出クラスが決める(ヒットストップで 0、そのあとスローモーション、最後に通常へ戻る)
  SetWorldTimeScale(clearDirector_.GetWorldTimeScale());

  // ボスの見た目(ひび、剥がれ、コアの光)を、いまのサブフェーズの進み具合に合わせる
  bossDefeatVisual_.Update(clearDirector_.GetPhase(), clearDirector_.GetPhaseProgress(), deltaTime);
  nextIsland_.Update(clearDirector_.GetPhase(), clearDirector_.GetPhaseProgress());

  // Cover へ入ったかの判定と、クリアへの遷移の要求は、ClearingState が行う(ConsumeClearCover)
}

bool GameScene::ConsumeClearCover() {
  return clearDirector_.ConsumeCoverStart();
}

void GameScene::UpdateHud_() {
  if (!gameHUD_) return;

  Camera* hudCam = GetGameplayCamera_();
  auto* pComp = playerObj_ ? playerObj_->GetComponent<PlayerComponent>() : nullptr;

  // HUD の文字に出す値(スコア、撃破数、目的、バーの割合)
  HudStatus status;
  status.score = scoreTracker_.GetScore();
  status.kills = scoreTracker_.GetKillCount();
  const bool bossBattle = flow_.IsBossBattle();
  status.objective = bossBattle ? HudObjective::DefeatBoss : HudObjective::Advance;
  if (bossBattle) {
    // ボス戦は、バーを進行度からボスの体力へ切り替える(出現した直後でまだ見つからないときは満タン)
    status.gauge = HudGauge::BossHp;
    status.gaugeRatio = 1.0f;
    for (const auto &obj : GetRootObjects()) {
      const auto *boss = obj ? obj->GetComponent<BossComponent>() : nullptr;
      if (boss && boss->GetMaxHp() > 0) {
        status.gaugeRatio = static_cast<float>(boss->GetHp()) / static_cast<float>(boss->GetMaxHp());
        break;
      }
    }
  } else if (const auto *rail = FindRailCamera_()) {
    status.gaugeRatio = rail->GetProgress();
  }
  // HP は「現在 / 最大」の割合で渡す(最大 HP がいくつでも、バーは同じ作りで描ける)
  if (pComp && pComp->GetMaxHp() > 0) {
    status.hpRatio = std::clamp(static_cast<float>(pComp->GetHp()) / static_cast<float>(pComp->GetMaxHp()), 0.0f, 1.0f);
  } else {
    status.hpRatio = 0.0f;
  }
  // ロックオンの表示に出す値(輪の半径は、判定と同じ定数)。捕まえている敵の画面座標は、HUD の更新にも使うので 1 回だけ求める
  status.lockRadius = gameData_.GetPlayerParams().lockOn.radiusPixels;
  if (pComp) {
    const LockOnSystem &lockOn = pComp->GetLockOn();
    status.lockRadius = lockOn.GetLockRadius(); // 強化で広がった値
    status.lockingMode = lockOn.IsLockingMode();
    status.cursorPos = pComp->GetCursorPos();
    status.lockMarks = CollectLockMarkSources(lockOn, GetSceneQuery(), GetScreenView());
    status.lockedCount = lockOn.GetLockedCount();
    status.lockMax = lockOn.GetMaxLockTargets();
  }
  hudStatus_.SetStatus(status);

  if (!pComp) {
      gameHUD_->Update(nullptr, ReticleState{}); // 自機がいない間は、レティクルを出さない
      return;
  }

  ReticleState reticle;
  reticle.lockingMode = pComp->GetLockOn().IsLockingMode();
  reticle.targetRadius = pComp->GetAimTargetScreenRadius();
  reticle.shotCount = pComp->GetShotCount();
  reticle.reload = pComp->GetReloadRatio();
  reticle.guideWorldPos = pComp->GetGuideReticleWorldPos();
  reticle.aimWorldPos = pComp->GetAimReticleWorldPos();
  gameHUD_->Update(hudCam, reticle);
}

void GameScene::Update() {
  const float deltaTime = 1.0f / 60.0f;
  time_ += deltaTime;

  // ステージ名の破片の動き。ステージ開始演出が終わったあとも、飛んでいる間は動かし続ける
  stageNameBoard_.Update(deltaTime);
  stageImpact_.Update(deltaTime);
  cloudImpact_.Update(deltaTime); // 雲の着地の反応(死亡演出の外から起こしても、ここで進む)

  playerObj_ = FindPlayerObject_();

  // 開幕の演出(イントロ -> 俯瞰へ引く -> 保つ -> 戻りながら板を突き破る)。段階の切り替えと、段階ごとの見た目は、状態クラスが決める。
  // 世界が止まる段階(イントロ、俯瞰へ引く・保つ)では、自機のアニメーションだけを進めて、世界の更新はしない。
  // 「戻る」段階からは、世界(レール・敵・自機)を動かすので、通常の更新へ進む(自機のアニメーションも、通常の更新が進める)
  if (opening_.IsActive()) {
      opening_.Update(*this, deltaTime);
      if (opening_.IsActive() && !opening_.IsWorldRunning()) {
          UpdatePlayerModelOnly_(deltaTime);
          return;
      }
  }

  // 死亡演出(実時間)。世界の時間の速さを、ここで決めてから、世界を更新する
  if (deathDirector_.IsActive()) {
      UpdateDying_(deltaTime);
  }
  // ボス撃破演出(実時間)。死亡演出と同様に、世界の時間の速さをここで決める
  if (clearDirector_.IsActive()) {
      UpdateClearing_(deltaTime);
  }

  // ポストエフェクトの調停（Editモードでもタイマーは進める）
  UpdatePostEffects_(deltaTime);

  // ステージ開始演出の加速の間は、世界の更新(タイムライン、敵、自機、当たり判定)を、1 フレームに複数回回して速くする。
  // 通常は 1 回。エディット中は、速くしない
  const int worldSteps = GetPlayMode() == PlayMode::Play ? CalcWorldSteps_() : 1;
  // 展示のアクションのデモは、自機を更新する前に、このフレームの操作を作る
  if (isActionDemo_ && GetPlayMode() == PlayMode::Play) {
      UpdateActionDemo_(deltaTime);
  }
  for (int i = 0; i < worldSteps; ++i) {
      UpdateWorld();
  }
  // 突風が通った所の雲を晴らす
  GustCloudClearing::Apply(GetRootObjects(), stageClouds_);

  UpdateMouseCapture_();

  if (GetPlayMode() == PlayMode::Play) {
#ifdef USE_IMGUI
      bool isDragging = ImGui::GetDragDropPayload() != nullptr;
#else
      bool isDragging = false;
#endif

      if (isDebugCamera_) {
          if (!isDragging) debugCamera_->Update(*GetInput());
      } else {
          // ゲーム（レール）カメラ進行
          CameraContext ctx{};
          ctx.deltaTime = deltaTime;
          GetMainCamera()->SetContext(ctx);
          if (!isDragging && flow_.IsAdvancingRoute()) GetMainCamera()->Update(*GetInput());
      }

      // 骨のデバッグ表示トグル（Bキー）
      if (kDebugShortcutsAvailable && !exhibition_.IsEnabled() && GetInput() && GetInput()->TriggerKey(DIK_B)) {
          showDebugSkeleton_ = !showDebugSkeleton_;
      }

      // ヒットエフェクトは、倒れた敵からの知らせ(Observer)を受けた報酬の係(EnemyDefeatRewards)が出すため、ここで敵を調べる必要はない。

      RemoveExpiredObjects_();

      // 島のタレット: 自機(カメラ)がタレットの島へ近づいたら、島の上へ出す(アクションのデモでは出さない)
      if (const auto *rail = FindRailCamera_(); rail && !isActionDemo_) {
          islandTurrets_.Update(GetComponentDeps(), stageIslands_, rail->GetProgress() * rail->GetTotalLength());
      }

      // パーティクルの更新（爆発エフェクト等）
      // 世界の時間の速さに合わせる(ヒットストップで止まり、スローモーションで遅くなる)
      const float worldDeltaTime = deltaTime * GetWorldTimeScale();
      // 地形の雲を抜けるときのレンズの水滴。水滴はレンズに付くので、自機ではなくカメラの位置の雲で決める
      if (const auto *lens = GetMainCamera()) {
          cloudLensWetness_.Update(worldDeltaTime, stageClouds_.RemainingAt(lens->GetEye()));
      }
      ParticleManager::GetInstance()->Update(worldDeltaTime);

      // 強化を取ったことを知らせる文字を動かす
      itemSystem_.Update(deltaTime);

      // リザルトの評価のための計測(時間、被ダメージ、同時ロック数)。数えるのは、通常の進行とボス戦の間だけ
      if (playerObj_) {
          if (const auto* playerComp = playerObj_->GetComponent<PlayerComponent>()) {
              runStats_.Update(worldDeltaTime, flow_.IsPlayable(), flow_.IsBossBattle(), playerComp->GetHp(),
                               playerComp->GetLockOn().GetLockedCount());
          }
      }

      // EffectManagerの更新（RingEffectなど）
      EffectManager::GetInstance()->Update(worldDeltaTime, GetGameplayCamera_());

      if (StageStartDemoMode::kEnabled) {
          UpdateStageStartDemoFlow_(deltaTime);
      } else if (exhibition_.IsEnabled()) {
          if (!isActionDemo_) {
              UpdateExhibitionFlow_(deltaTime);
          }
      } else {
          CheckSkipToBossShortcut_();
          CheckKillBossShortcut_();
      }
      // ゲームの進行を 1 回進める。道中 -> ボス戦(終点に到達)、死亡演出(自機の HP が 0)、撃破演出(ボスを撃破)、
      // 演出が画面を覆ったときの結果画面への要求は、すべて状態クラスが判断する。
      // 上のショートカットや展示の自動進行の結果(HP が 0 になった等)を、同じフレームで拾うため、それらのあとに呼ぶ
      flow_.Update(*this);
      ApplyDeathPose_();
      // 崩壊の破片(解放、移動)。蝶の今のポーズ・位置を使うので、位置を決めたあとに進める
      if (deathDirector_.IsActive()) {
          const AbsoluteEngine::ModelComponent* playerModel = playerObj_ ? playerObj_->GetComponent<AbsoluteEngine::ModelComponent>() : nullptr;
          wingShatter_.Update(deltaTime, deathDirector_.GetCrumbleProgress(), deathDirector_.GetPlayerVelocity(), playerModel);
          // 死亡カメラ(蝶の位置を追う)と、弾の停止(世界の更新で出た弾は、描かれる前にここで消す)
          if (playerObj_) {
              // 注視点は、本体と、解放された破片の重心との中間(破片が散っても、主役を見失わない)。
              // 破片が離れるほど、カメラを引いて、両方を画面に収める
              const Vector3 body = playerObj_->GetTransform().translate;
              Vector3 focus = body;
              float spread = 0.0f;
              Vector3 shards{0.0f, 0.0f, 0.0f};
              if (wingShatter_.GetReleasedCentroid(shards)) {
                  focus = {(body.x + shards.x) * 0.5f, (body.y + shards.y) * 0.5f, (body.z + shards.z) * 0.5f};
                  spread = std::sqrt((body.x - shards.x) * (body.x - shards.x) + (body.y - shards.y) * (body.y - shards.y) +
                                     (body.z - shards.z) * (body.z - shards.z));
              }
              deathCamera_.Update(deltaTime, focus, spread);
          }
          RemoveBulletsDuringCutscene_();
      }
      // 撃破演出の間も、弾は残さない(ボスの弾、残った敵の弾が、演出の中で飛んでこないように)
      if (clearDirector_.IsActive()) {
          RemoveBulletsDuringCutscene_();
      }
      // 崩壊の鱗粉。死亡演出が始まっていないフレームも呼ぶ(出ている粒を動かし続け、シーンの開始時に前の粒を消すため)
      playerDeathDust_.Update(deathDirector_.IsActive(), deathDirector_.GetDissolve(), wingShatter_,
                              playerObj_ ? playerObj_->GetTransform().translate : Vector3{0.0f, 0.0f, 0.0f},
                              deathDirector_.GetPlayerVelocity());
      UpdateHud_();
  }

  // シーンの自動セーブ（Editモード専用。Play中に動的スポーンされた敵/弾/ボスを含む
  // 現在の rootObjects_ をそのまま保存してしまうとレベルデータが壊れるため、
  // 実プレイ中（常にPlayMode::Play）は絶対に走らせない）
  if (GetPlayMode() == PlayMode::Edit) {
      bool shouldSave = false;
      for (const auto& obj : GetRootObjects()) {
          if (auto rComp = obj->GetComponent<RailCameraComponent>()) {
              if (rComp->ConsumeModifiedFlag()) {
                  shouldSave = true;
              }
          }
      }
      if (shouldSave) {
          SaveEditorScene();
      }
  }
}

void GameScene::Draw() {
  auto *renderer = Renderer::GetInstance();
  renderer->BeginRenderScene();

  // 俯瞰へ引く・保つ・戻る段階の間は、俯瞰のカメラのずれを、描画の間だけ重ねる(この関数を抜けるとき、元のカメラへ戻る)。
  // イントロはカメラを実際に動かすので、重ねない(重ねるかは、状態が答える)。デバッグカメラで見ているときは、ずらさない
  const ScopedStageStartCameraOffset stageStartView(opening_.AppliesViewOffset() && !isDebugCamera_ ? GetMainCamera() : nullptr,
                                                    GetStageStartViewPose_());

  // 死亡演出のカメラ(蝶を中心にした回り込み・急降下)。描画の間だけ差し替える。デバッグカメラのときは、差し替えない
  std::optional<ScopedCameraOverride> deathView;
  if (deathCamera_.IsActive() && !isDebugCamera_ && GetMainCamera() != nullptr) {
      const DeathCameraPose& pose = deathCamera_.GetPose();
      deathView.emplace(GetMainCamera(), pose.eye, pose.target, kGameCameraFovY * pose.fovScale, kGameCameraFovY, kGameCameraNear,
                        kGameCameraFar);
  }

  // ボス撃破のカメラワーク(ボスを斜めに周回する)。描画の間だけ、カメラを差し替える(死亡演出のカメラと同じ仕組み。ゲームの進行は変えない)
  std::optional<ScopedCameraOverride> clearView;
  Vector3 clearCameraCenter{0.0f, 0.0f, 0.0f};
  if (BossDefeatCamera::IsActive(clearDirector_) && !isDebugCamera_ && GetMainCamera() != nullptr &&
      bossDefeatVisual_.GetBurstCenter(clearCameraCenter)) {
      // 次の島を解放するときは、粒の後ろから追って、島の手前で止まる(追わないときは、Flow で、レールの位置へ戻る)
      BossDefeatChase chase;
      chase.viewCenter = nextIsland_.GetViewCenter();
      chase.boundRadius = nextIsland_.GetBoundRadius();
      bossDefeatCameraSettings_.viewFovY = kGameCameraFovY; // 島を枠に収める距離の計算に、実際の画角を使う
      const BossDefeatCameraPose pose =
          BossDefeatCamera::Compute(clearDirector_, GetMainCamera()->GetEye(), GetMainCamera()->GetTarget(), clearCameraCenter,
                                    nextIsland_.IsActive() ? &chase : nullptr, bossDefeatCameraSettings_);
      clearView.emplace(GetMainCamera(), pose.eye, pose.target, kGameCameraFovY * pose.fovScale, kGameCameraFovY, kGameCameraNear,
                        kGameCameraFar);
  }

  const Camera* activeCamera = nullptr;
  if (isDebugCamera_) {
      // Debug Camera ON: エディット中はEditorCamera、プレイ中はDebugCameraを使用する
      if (GetPlayMode() == PlayMode::Edit && GetEditorCamera()) {
          renderer->SetCamera(*GetEditorCamera());
          activeCamera = GetEditorCamera();
      } else {
          renderer->SetCamera(*debugCamera_);
          activeCamera = debugCamera_.get();
      }
  } else {
      // Debug Camera OFF: エディット/プレイ共通で GetMainCamera() を標準描画に使用する（タスクD）
      renderer->SetCamera(*GetMainCamera());
      activeCamera = GetMainCamera();
  }

  renderer->SetEnvironmentMap(skybox_.GetTexture());
  renderer->SetRandomParam(time_);

  // --- ライトの適用 ---
  ApplyEditorLightsToRenderer(renderer);

  // オブジェクトの描画
  // 背景: 手続き生成の雲海。比較用に、従来のスカイボックスへ切り替えられる
  const bool newMethod = seaCloudMode_ == SeaCloudMode::NewMethod;
  if (useCloudSea_) {
      if (newMethod) {
          renderer->DrawSeaSky(seaSky_); // 新方式: 空だけ(雲は、下のボリューム雲の層が描く)
      } else {
          renderer->DrawCloudSea(cloudSea_); // 旧方式: 空と雲
      }
  } else {
      skybox_.Draw();
  }

  // ボリューム雲。実際の描画は、物体を描き終えたあと(EndRenderScene)に行われる。毎フレーム依頼する。
  // 重なるときは奥から手前の順に追加する: 雲海の層(下)→ 地形の雲。太陽の向きは背景と同じにして、光の向きをそろえる
  const Vector3 sunDirection = newMethod ? seaSky_.SunDirection() : cloudSea_.SunDirection();
  if (newMethod) {
      cloudImpact_.ApplyToSea(volumeCloudSea_); // 着地の反応(続いていなければ強さ 0 で、何も起きない)
      renderer->AddVolumeCloud(volumeCloudSea_, sunDirection, time_);
  }
  stageClouds_.Draw(renderer, sunDirection, time_);
  VolumeCloudSettings impactPuff;
  if (cloudImpact_.BuildPuff(impactPuff)) {
      renderer->AddVolumeCloud(impactPuff, sunDirection, time_); // 着地点に湧く雲の塊(手前の雲として、最後に追加する)
  }

  // 浮島。雲の依頼のあと、物体の描画の前(雲の合成が深度を見るので、島の下側は雲に埋まる)。
  // 描く範囲は、自機(カメラ)のいるレール上の距離で決まる
  if (const auto *rail = FindRailCamera_()) {
      stageIslands_.Draw(renderer, rail->GetProgress() * rail->GetTotalLength());
  }
  // 撃破演出の、粒が飛んでいく先の仮の島(解放するときだけ。ステージの島と同じ位置で描く)
  nextIsland_.Draw(renderer);

  // エディタ上で配置したオブジェクト群の描画
  for (auto& obj : GetRootObjects()) {
      if (!obj) continue;

      // 死亡演出の間は、敵を縮めて消す。縮めるのは描く間だけで、描いたあとに元の大きさへ戻す(当たり判定や撃破には影響しない)
      const float deathScale = GetEnemyDrawScaleDuringDeath_(*obj);
      if (deathScale <= 0.0f) continue;
      if (deathScale >= 1.0f) {
          obj->Draw();
          continue;
      }
      const Vector3 originalScale = obj->GetTransform().scale;
      obj->SetScale({originalScale.x * deathScale, originalScale.y * deathScale, originalScale.z * deathScale});
      obj->Draw();
      obj->SetScale(originalScale);
  }

  // ボス撃破の光線(ひびの線から放射状に伸びる光の帯)。物体を描いたあとに描く
  bossDefeatVisual_.Draw();
  // 次の島の解放の、光の柱と輪(半透明なので、島や物体を描いたあと)
  nextIsland_.DrawEffects(renderer);

  // 崩壊の破片(蝶と同じテクスチャ・マスク・しきい値で、縁から朽ちながら飛ぶ)
  wingShatter_.Draw(deathDirector_.GetDissolve());

  // ステージ名の板(ステージ開始演出の間だけ、透明度が 0 より大きくなる)
  stageNameBoard_.Draw(renderer);
  if (showDebugFracture_) {
      stageNameBoard_.DrawDebugCells(renderer);
  }


  // EffectManager（RingEffect等）の描画
  EffectManager::GetInstance()->Draw();

  // パーティクルの描画（爆発エフェクト等）。「柔らかいアルファ」のグループ(雲の文字の霧)は、加算ではなく、アルファブレンドで別に描く。
  // 霧は、深度テストありで描く(竜や板より奥にある粒は、隠れる)
  ParticleManager::GetInstance()->Draw(BlendMode::Add, false, ParticleDrawFilter::NormalOnly);
  ParticleManager::GetInstance()->Draw(BlendMode::Alpha, true, ParticleDrawFilter::SoftAlphaOnly);

  // GPU Particleの描画（崩壊の鱗粉）。雲の合成のあとに描く(雲海の中・手前の粒が、雲に隠されないため)。
  // 熾火の橙から灰へ冷める粒なので、加算ではなくアルファブレンド(灰が暗く見える)
  // ボス撃破の演出の間だけは、雲の合成の前に、深度ありで描く。爆破の球(深度を書く)の中に溜まった粒が、球の手前に出ず、球に隠れるようにするため
  // (雲の合成のあとは深度が無いので、粒は、いつも手前に描かれる。この描き方では、粒に雲のもやがかかる)
  if (clearDirector_.IsActive()) {
    Renderer::GetInstance()->DrawGPUParticles(BlendMode::Alpha, true);
  } else {
    Renderer::GetInstance()->DrawGPUParticlesAfterClouds(BlendMode::Alpha);
  }

  // ステージ開始演出の速度線(ブーストの強さで濃くなる)と、突き破った瞬間の白いフラッシュ。
  // どちらも、描画するカメラ(上でずらしたあとのもの)に合わせて描く。フラッシュは、カメラのすぐ前の板なので、最後に描く
  if (!isDebugCamera_) {
      if (const auto *camera = GetMainCamera()) {
          const Vector3 flowAxis = Normalize({introBaseTarget_.x - introBaseEye_.x, introBaseTarget_.y - introBaseEye_.y,
                                              introBaseTarget_.z - introBaseEye_.z});
          speedStreaks_.Draw(renderer, camera->GetEye(), flowAxis, opening_.GetBoost(), speedStreakSettings_);
          stageImpact_.DrawFlash(renderer, camera->GetEye(), camera->GetTarget());
          bossDefeatVisual_.DrawFlash(camera->GetEye(), camera->GetTarget());
      }
  }

  // --- デバッグラインの描画 ---
  if (showDebugRail_) {
      for (const auto& obj : GetRootObjects()) {
          if (auto* rComp = obj->GetComponent<RailCameraComponent>()) {
              rComp->DrawDebugLine(renderer);
              break;
          }
      }
  }

  // グリッドの描画（デバッグ用。雲海の背景では、雲の層の中から昇る間に空へ線として見えてしまうので、既定では描かない）
  if (showDebugGrid_) {
      renderer->DrawGrid(500.0f, 50, Vector4{0.2f, 0.4f, 0.8f, 0.5f});
  }

  // 骨のデバッグ表示（Bキートグル）
  if (showDebugSkeleton_ && playerObj_) {
      if (auto* modelComp = playerObj_->GetComponent<AbsoluteEngine::ModelComponent>()) {
          if (auto* instance = modelComp->GetModelInstance()) {
              instance->DrawSkeleton();
          }
      }
  }

  renderer->RenderPrimitives();

  // 雲の手前に見せたい演出(ボスの弾、攻撃の予告の輪など)。雲を先に合成して、そのあとに描く(雲に隠れない。以降の描画先は色だけ)。
  // 描く物: コンポーネントの DrawAfterClouds と、「雲のあとに描く」印のある粒のグループ
  renderer->FlushVolumeClouds();
  for (auto& obj : GetRootObjects()) {
      if (obj) obj->DrawAfterClouds();
  }
  ParticleManager::GetInstance()->Draw(BlendMode::Alpha, false, ParticleDrawFilter::AfterCloudsOnly);

  // HUD等の2Dスプライト描画(開幕の演出の間は、俯瞰のカメラとレティクルの位置が合わないので、出さない。
  // 画面遷移の覆いが晴れる助走(イントロ)の間も、開幕の演出の一部なので、同じく出さない)
  // ボス撃破の演出の間(clearDirector_)も、出さない(演出の邪魔になるため。スコア、進行バー、レティクルのすべて)
  if (GetPlayMode() == PlayMode::Play && gameHUD_ && !opening_.IsActive() && !deathDirector_.IsActive() &&
      !clearDirector_.IsActive()) {
      // 雲は通常 EndRenderScene で描かれるため、先に描いた HUD が雲に隠れてしまう。
      // HUD を描く前に雲を合成しておく(GameOverBackdrop::ResolveClouds と同じ方法)。以降の 2D は、深度なしのパイプラインで描かれる
      renderer->FlushVolumeClouds();
      // 雲を抜けた水滴は、HUD より先に重ねる(HUD は歪ませない)。デバッグカメラは、水滴を判定したレンズと別なので出さない
      if (!isDebugCamera_) {
          cloudLensWetness_.Draw(renderer);
      }
      gameHUD_->Draw();
      hudStatus_.Draw();
      itemSystem_.Draw();
  }

  // 展示モードの切り替えの案内。HUD を出さない間(演出の最中など)も、常に出す。
  // 雲を先に合成しておく(雲が、案内を隠さないように。HUD と同じ方法。すでに合成済みなら、何も起きない)
  renderer->FlushVolumeClouds();
  exhibitionHint_.Draw(exhibition_.IsEnabled());

  Matrix4x4 projInverse;
  if (isDebugCamera_) {
      // Debug Camera ON: エディット中はEditorCamera、プレイ中はDebugCameraのプロジェクション逆行列を使用
      if (GetPlayMode() == PlayMode::Edit && GetEditorCamera()) projInverse = Inverse(GetEditorCamera()->GetProjectionMatrix());
      else projInverse = Inverse(debugCamera_->GetProjectionMatrix());
  } else {
      // Debug Camera OFF: GetMainCamera() のプロジェクション逆行列を使用（タスクD）
      projInverse = Inverse(GetMainCamera()->GetProjectionMatrix());
  }

  renderer->EndRenderScene(projInverse);
}



void GameScene::DrawEditorUI() {
    BaseScene::DrawEditorUI(); // ツールバー等の描画

#ifdef USE_IMGUI
    // -----------------------------------------------------------------------
    // Debug Camera トグルはTimeline Editor内に一本化した（GetDebugCameraFlag経由）
    // ここにあった専用ツールバーウィンドウは廃止
    // -----------------------------------------------------------------------

    ImGui::Begin("GameScene Controls##LeftPanel");
    ImGui::Text("FPS: %.1f", ImGui::GetIO().Framerate);
    ImGui::Separator();

    if (playerObj_) {
        if (auto *player = playerObj_->GetComponent<PlayerComponent>()) {
            GustDebugUi::Draw(*player, stageClouds_);
        }
    }
    CloudLookDebugUi::Draw(stageClouds_, cloudOccluders_);

    if (ImGui::CollapsingHeader("Death Director")) {
        // 死亡演出の確認用。設定は、次に死んだとき(Begin)に反映される。「Hold at Cover」を入れると、遷移を要求せず、演出をその場で保つ
        ImGui::Text("Phase: %d  Elapsed: %.2f s  World time scale: %.2f", static_cast<int>(deathDirector_.GetPhase()),
                    deathDirector_.GetElapsed(), GetWorldTimeScale());
        if (ImGui::Button("Kill player")) KillPlayerForDebug_();
        ImGui::Checkbox("Hold at Cover (no scene change)", &debugHoldAtCover_);
        ImGui::Checkbox("Hold player position (debug)", &deathSettings_.debugHoldPlayerPosition);
        ImGui::Text("Landing height (cloud top): %.1f", volumeCloudSea_.layerTop);
        ImGui::SeparatorText("Timing");
        ImGui::SliderFloat("Hit stop (s)", &deathSettings_.hitStopSeconds, 0.0f, 0.5f);
        ImGui::SliderFloat("Crumble (s)", &deathSettings_.crumbleSeconds, 0.2f, 3.0f);
        ImGui::SliderFloat("Fall (s)", &deathSettings_.fallSeconds, 0.2f, 4.0f);
        ImGui::SliderFloat("Impact (s)", &deathSettings_.impactSeconds, 0.1f, 2.0f);
        ImGui::SliderFloat("Slow motion scale", &deathSettings_.slowMotionScale, 0.0f, 1.0f);
        ImGui::SliderFloat("Slow motion ramp (s)", &deathSettings_.slowMotionRampSeconds, 0.0f, 1.0f);
        ImGui::SliderFloat("Sink decay (1/s)", &deathSettings_.sinkDecayPerSecond, 0.0f, 6.0f);
        ImGui::SeparatorText("Dissolve ember edge");
        ImGui::SliderFloat("Ember amount", &deathSettings_.dissolveEmberAmount, 0.0f, 1.0f);
        ImGui::SliderFloat("Edge range", &deathSettings_.dissolveEdgeRange, 0.02f, 0.4f);
        ImGui::ColorEdit3("Edge (hot) color", &deathSettings_.dissolveEdgeColor.x);
        ImGui::SeparatorText("Camera keys (0 = start, 1 = hit stop end, 2 = crumble end, 3 = fall end, 4 = impact end, 5 = cover)");
        ImGui::SliderFloat("Cover hold (s)", &deathCameraSettings_.coverHoldSeconds, 0.0f, 4.0f);
        ImGui::SliderFloat("Follow sharpness", &deathCameraSettings_.followSharpness, 1.0f, 20.0f);
        for (int i = 1; i < DeathCameraDefaults::kKeyCount; ++i) {
            DeathCameraDefaults::Key& key = deathCameraSettings_.keys[i];
            ImGui::PushID(i);
            ImGui::Text("Key %d", i);
            ImGui::SliderFloat("azimuth", &key.azimuthDelta, -3.2f, 3.2f);
            ImGui::SliderFloat("elevation", &key.elevation, 0.0f, DeathCameraDefaults::kMaxElevation);
            ImGui::SliderFloat("distance", &key.distance, 0.5f, 40.0f);
            ImGui::SliderFloat("fov scale", &key.fovScale, 0.3f, 2.0f);
            ImGui::PopID();
        }
        if (ImGui::Button("Reset death settings")) {
            deathSettings_ = PlayerDeathSettings{};
            deathCameraSettings_ = DeathCameraSettings{};
        }
        ImGui::Separator();
    }

    if (ImGui::CollapsingHeader("Scale Dust (death)")) {
        ScaleDustDebugUi::Draw(playerDeathDust_);
        ImGui::Separator();
    }

    if (ImGui::CollapsingHeader("Cloud Impact")) {
        // 雲海への着地の反応の確認用。ボタンで、死亡演出なしに反応だけを起こせる
        const Vector3 defaultLanding = playerObj_ ? playerObj_->GetTransform().translate : Vector3{0.0f, 0.0f, 0.0f};
        cloudImpactDebugUi_.Draw(cloudImpact_, defaultLanding);
        ImGui::Separator();
    }

    if (ImGui::CollapsingHeader("Cloud Sea")) {
        ImGui::Checkbox("Use Cloud Sea (off = Skybox)", &useCloudSea_);
        int seaMode = static_cast<int>(seaCloudMode_);
        ImGui::RadioButton("Sea clouds: new method (volume layer)", &seaMode, static_cast<int>(SeaCloudMode::NewMethod));
        ImGui::RadioButton("Sea clouds: old method (height field)", &seaMode, static_cast<int>(SeaCloudMode::OldMethod));
        seaCloudMode_ = static_cast<SeaCloudMode>(seaMode);
        if (seaCloudMode_ == SeaCloudMode::NewMethod) {
            // 新方式: 空(背景)の設定。雲の設定は、下の「Volume Cloud」で調整する
            ImGui::SeparatorText("Sea Sky");
            ImGui::SliderFloat("Sun Azimuth", &seaSky_.sunAzimuthDeg, -kSeaSkySunAzimuthRange, kSeaSkySunAzimuthRange, "%.0f");
            ImGui::SliderFloat("Sun Elevation", &seaSky_.sunElevationDeg, kSeaSkySunElevationMin, kSeaSkySunElevationMax, "%.0f");
            ImGui::SliderFloat("Gap Darkness", &seaSky_.gapDarkness, 0.0f, 1.0f, "%.2f");
            ImGui::SliderFloat("Floor Height", &seaSky_.floorHeight, kSeaSkyFloorHeightMin, kSeaSkyFloorHeightMax, "%.0f");
        } else {
            CloudSeaDebugUi::Draw(cloudSea_);
        }
        ImGui::Separator();
    }

    if (ImGui::CollapsingHeader("Volume Cloud")) {
        // 調整する雲。新方式のときは、雲海の層と地形の雲を選べる(旧方式のときは、地形の雲だけ)
        const bool canEditSea = seaCloudMode_ == SeaCloudMode::NewMethod;
        if (canEditSea) {
            int editTarget = volumeCloudEditSea_ ? 0 : 1;
            ImGui::RadioButton("Edit: sea layer", &editTarget, 0);
            ImGui::SameLine();
            ImGui::RadioButton("Edit: cloud objects", &editTarget, 1);
            volumeCloudEditSea_ = editTarget == 0;
        }
        // 地形の雲の見た目は、コピーを編集して戻す
        const bool editSea = canEditSea && volumeCloudEditSea_;
        VolumeCloudSettings cloudLook = stageClouds_.GetLook();
        VolumeCloudSettings &editing = editSea ? volumeCloudSea_ : cloudLook;
        VolumeCloudDebugUi::Draw(editing);
        // 品質の自動調整の設定は、コピーを編集して、Renderer へ戻す
        VolumeCloudQualityConfig qualityConfig = Renderer::GetInstance()->GetVolumeCloudQuality().GetConfig();
        VolumeCloudDebugUi::DrawQuality(Renderer::GetInstance()->GetVolumeCloudQuality(), editing, qualityConfig);
        Renderer::GetInstance()->SetVolumeCloudQualityConfig(qualityConfig);
        stageClouds_.SetLook(cloudLook);
        if (const auto *camera = GetMainCamera()) {
            cloudObjectDebugUi_.Draw(stageClouds_, cloudOccluders_, camera->GetEye(), camera->GetTarget());
        }
        ImGui::Separator();
    }
    
    int hp = 0;
    int maxHp = 0;
    // 自機の部品は、型で直接取り出す(型名の文字列での比較とキャストを、呼ぶ側で書かない)
    if (playerObj_) {
        if (const auto* pComp = playerObj_->GetComponent<PlayerComponent>()) {
            hp = pComp->GetHp();
            maxHp = pComp->GetMaxHp();
        }
    }
    ImGui::Text("Player HP: %d / %d", hp, maxHp);

    ImGui::Text("Score: %d  (Kills: %d)", scoreTracker_.GetScore(), scoreTracker_.GetKillCount());
    // 強化(開発用): 積み数を表示し、ボタンで取ったことにする(効き目を、すぐ確かめるため)
    for (const ItemDefinition& def : gameData_.GetItemCatalog().GetItems()) {
        const PlayerUpgradeState& upgradeState = gameData_.GetPlayerUpgradeState();
        const int maxStacks = gameData_.GetItemCatalog().GetUpgradeSettings().Get(def.effect).maxStacks;
        ImGui::Text("Upgrade %s: earned %d + inherited %.1f  (max %d)", def.id.c_str(), upgradeState.GetEarned(def.effect),
                    upgradeState.GetInherited(def.effect), maxStacks);
        ImGui::SameLine();
        if (ImGui::SmallButton(("Grant##" + def.id).c_str())) {
            itemSystem_.DebugGrant(def);
        }
    }
    {
        const RunStats& stats = runStats_.GetStats();
        ImGui::Text("Run: spawned %d  killed %d  selfDestruct %d", stats.enemiesSpawned, stats.enemiesKilled, stats.enemiesSelfDestructed);
        ImGui::Text("Run: formations %d / %d  maxLock %d  multiKill %d", stats.formationsCleared, stats.formationsSpawned, stats.maxLockCount, stats.maxKillsInWindow);
        ImGui::Text("Run: damage %d  hits %d  bossHits %d  time %.1fs", stats.damageTaken, stats.hitCount, stats.bossHitCount, stats.playSeconds);
    }

    // ボスHP（ボス出現中のみ表示。フェーズも併記して状況が伝わるようにする）
    if (flow_.IsBossBattle()) {
        for (const auto& obj : GetRootObjects()) {
            if (!obj) continue;
            if (auto* bComp = obj->GetComponent<BossComponent>()) {
                // フェーズの表示番号は、enum の値(Phase1 = 0)に 1 を足したもの(文字の表は要らない)
                const int phaseNumber = static_cast<int>(bComp->GetPhase()) + 1;
                ImGui::TextColored(ImVec4(0.8f, 0.3f, 1.0f, 1.0f), "BOSS HP: %d / %d  (Phase %d)",
                    bComp->GetHp(), bComp->GetMaxHp(), phaseNumber);
                break;
            }
        }
    }

    ImGui::SeparatorText("Camera Controls");
    Vector3 eye = GetMainCamera()->GetEye();
    Vector3 target = GetMainCamera()->GetTarget();
    ImGui::Text("Camera Eye: (%.2f, %.2f, %.2f)", eye.x, eye.y, eye.z);
    ImGui::Text("Camera Target: (%.2f, %.2f, %.2f)", target.x, target.y, target.z);
    
    if (showDebugRail_) {
        RailCameraComponent* rComp = nullptr;
        for (const auto& obj : GetRootObjects()) {
            if (auto comp = obj->GetComponent<RailCameraComponent>()) {
                rComp = comp;
                break;
            }
        }
        if (rComp) {
            ImGui::Text("Rail Progress: %.1f %%", rComp->GetProgress() * 100.0f);
        }
    }

    // Debug Cameraのトグルボタン自体はTimeline Editorに一本化したため、ここでは状態表示のみ行う
    if (isDebugCamera_) {
        ImGui::TextDisabled("Debug Camera: ON (Timeline Editorで切替)");
        Vector3 camPos = debugCamera_->GetTranslate();
        if (ImGui::DragFloat3("Debug Camera Pos", &camPos.x, 0.1f)) {
            debugCamera_->SetTranslate(camPos);
        }
        Vector3 camRot = debugCamera_->GetRotation();
        if (ImGui::DragFloat3("Debug Camera Rot", &camRot.x, 0.05f)) {
            debugCamera_->SetRotation(camRot);
        }
    }
    ImGui::Checkbox("Show Rail Debug Line", &showDebugRail_);
    ImGui::Checkbox("Show Debug Grid", &showDebugGrid_);
    if (ImGui::Button("Reset Rail Camera")) {
        for (const auto& obj : GetRootObjects()) {
            if (auto rComp = obj->GetComponent<RailCameraComponent>()) {
                rComp->ResetProgress();
                break;
            }
        }
        CameraContext ctx{};
        ctx.deltaTime = 1.0f / 60.0f;
        GetMainCamera()->SetContext(ctx);
        if (GetInput()) GetMainCamera()->Update(*GetInput());
    }

    ImGui::End();
#endif
}