#pragma once
#include "BaseScene.h"
#include "GameCamera.h"
#include "Skybox.h"
#include "AbsoluteEngine/editor/EditorCamera.h"
#include "ModelInstance.h"
#include "ModelResource.h"
#include "Renderer.h"
#include "../actor/Player/PlayerComponent.h"
#include "../actor/Bullet/BulletComponent.h"
#include "../actor/Enemy/EnemyShootComponent.h"
#include "../actor/Enemy/EnemyBulletPools.h"
#include "EnemyDefeatRewards.h"
#include "../hud/GameHUD.h"
#include "../hud/HudStatusView.h"
#include "AbsoluteEngine/resources/AssetManager.h"
#include "TextureResource.h"
#include "Animation.h"
#include "HitEffectSpawner.h"
#include "../GameData.h"
#include "../actor/Player/PlayerInput.h"
#include "../item/ItemSystem.h"
#include "PostEffectDirector.h"
#include "PlayerDeathDirector.h"
#include "BossDefeatCamera.h"
#include "BossDefeatVisual.h"
#include "NextIslandView.h"
#include "ClearDirector.h"
#include "CloudImpact.h"
#include "CloudImpactDebugUi.h"
#include "DeathCameraDirector.h"
#include "../actor/Player/WingShatter.h"
#include "PlayerDeathDust.h"
#include "ScoreTracker.h"
#include "../result/RunStatsTracker.h"
#include "../result/RunResult.h"
#include "opening/OpeningSequence.h"
#include "opening/IOpeningActions.h"
#include "StageNameBoard.h"
#include "StageImpactEffects.h"
#include "SpeedStreaks.h"
#include "StageIslands.h"
#include "CloudObjectDebugUi.h"
#include "Application/cloud/StageClouds.h"
#include "Application/exhibition/ActionDemoDirector.h"
#include "Application/cloud/CloudLensWetness.h"
#include "Application/occlusion/CloudOccluders.h"
#include "IslandTurretSpawner.h"
#include "gameflow/GameFlow.h"
#include "gameflow/IGameFlowActions.h"
#include <memory>
#include <vector>
#include <string>

class RailCameraComponent;
struct StageDefinition;
struct BossModelSpec;
class ModelResource;
class TextureResource;

class ExhibitionHint;
class GameData;
class ExhibitionSession;

// IGameFlowActions / IOpeningActions は private で継承する: ゲームの進行の状態クラス(gameflow/)と、開幕の演出の状態クラス(opening/)へ渡す窓口を、
// このクラスが実装する。private にしたので、窓口として渡せるのは GameScene 自身だけ(外から GameScene を窓口として扱えない)。
// ボスの BossComponent が IBossActions を private で継承しているのと同じ形
class GameScene final : public BaseScene, private IGameFlowActions, private IOpeningActions {
public:
  // exhibition: 展示モードの状態(展示用の結果づくりで、状態が変わるので、const ではない。所有しない。シーンより長く生きること)
  // exhibitionHint: 展示モードの切り替えの案内(描画に使う。所有しない)
  // gameData: ゲームのデータ(定義の表と、進行・継承の保存データ。所有しない。シーンより長く生きること)
  // 部品の生成で使う定義の表(弾の定義)は、ここで、型で引く表(ServiceTable)へ登録する(最初の部品が作られる Initialize より前にするため)
  GameScene(ExhibitionSession &exhibition, ExhibitionHint &exhibitionHint, GameData &gameData);
  ~GameScene() override = default;

  void Initialize(const SceneServices &services) override;
  void Finalize() override;
  void Update() override;
  void Draw() override;
  void DrawEditorUI() override;

protected:
  // Debug Camera トグルがONの間だけ editorCamera_ の入力操作を許可する（タスクD）
  bool IsEditorCameraOperationEnabled() const override { return isDebugCamera_; }

  // Timeline Editor内のDebug Cameraトグルボタンの、表示用の状態と切り替え
  std::optional<bool> GetDebugCameraState() const override { return isDebugCamera_; }
  void SetDebugCameraEnabled(bool enabled) override { isDebugCamera_ = enabled; }

  // Draw() の描画カメラ分岐と一致させる（ギズモ/マウスピッキングが実際の見た目とズレないように）
  const Camera* GetEditorViewCamera() const override;

  // エディタの Stop で、全オブジェクトが作り直されたあとに、自機へ実行時の設定をやり直す(基底の復元のあとに呼ばれる)。
  // 作り直された自機は、JSON から作られるので、Initialize で行った見た目の設定(翼幅、照明、羽ばたきなど)や、強化の反映が失われているため。
  // あわせて、1 回のプレイの状態(進行、演出、スコア)を最初へ戻す(ResetRun_)
  void RestoreScene() override;

  // シーンJSON とタイムラインJSON のファイル名の元になる名前。遊ぶステージの定義(StageDefinition::dataName)から決める。
  // 荷物なしで入ったときは、先頭のステージ(従来どおり "Game")になる
  std::string GetDataName() const override;

private:
  ExhibitionSession &exhibition_; // 展示モードの状態(所有しない)
  ExhibitionHint &exhibitionHint_; // 展示モードの切り替えの案内(所有しない)
  GameData &gameData_;             // ゲームのデータ(所有しない)
  // このシーンで遊ぶステージの定義を返す。荷物(StageLaunchParams)があればその ID のステージ、
  // 荷物が無い、または ID が一覧に無いときは、先頭のステージ。BaseScene::Initialize より前から呼ばれるので、毎回荷物から求める
  const StageDefinition &ResolveStage_() const;
  // ボスを倒したあと、次のステージの島を解放する演出(粒が次の島へ飛ぶ)で、解放するステージを返す。
  // 次のステージが存在し、まだロックされていて(StageProgress)、ボスが、ひび割れの形(演出の中心)を持つときだけ、そのステージ。
  // 解放済みのステージの再クリア、最終ステージ(次が無い)は nullptr(今までどおり、元の位置へ戻る)
  const StageDefinition *FindNextLockedStage_() const;


  // 1 回のプレイの状態(ゲームの進行、開幕の演出、死亡演出と撃破演出、世界の時間の速さ、ポストエフェクト、スコアと成績、
  // 展示の自動進行)を、最初へ戻す。エディタの Stop(RestoreScene)から呼ぶ。
  // 戻さないもの: 強化(PlayerUpgradeState。RestoreScene が新しい自機へ反映し直す)と、撃破演出の始まりで保存したステージの解放(保存データ)
  void ResetRun_();

  // --- Update の各段階 ---
  // プレイヤーの GameObject を探す（ロード時などでポインタが切り替わった場合に対応）
  std::shared_ptr<AbsoluteEngine::GameObject> FindPlayerObject_() const;
  // 自機のオブジェクトへ、実行時の見た目の設定(蝶のモデル、翼幅、ディゾルブ、照明モード、羽ばたき)を行う。
  // 自機が作り直されるたび(Initialize と、エディタの Stop による復元)に必要なので、1 か所にまとめている
  void SetupPlayerVisuals_();
  // ゲームプレイ中の描画カメラ（デバッグカメラ or レールカメラ）
  Camera* GetGameplayCamera_() const;
  // ワールド座標をスクリーン座標(UV 0〜1)に変換する
  // PostEffectDirector に渡す毎フレームの状態を集めて更新する
  void UpdatePostEffects_(float deltaTime);
  // Playモード中のみOSマウスカーソルを隠して閉じ込める（Escで一時解除）
  void UpdateMouseCapture_();
  // 寿命切れの爆発ライトと、プレイヤーより十分後方の敵を削除する
  void RemoveExpiredObjects_();

  // --- ゲームの進行の状態クラスへの窓口(IGameFlowActions の実装。意味は IGameFlowActions.h を参照) ---
  bool IsPlayerDead() const override;
  bool HasRouteReachedEnd() const override;
  bool IsBossDefeated() const override;
  void SpawnBoss() override;
  // 死亡演出を始める(DyingState に入ったとき)。入力・発射・ロックオンを止め、演出クラスに、死亡の瞬間の自機の状態を渡す
  void BeginDeathDirection() override;
  bool ConsumeDeathCover() override;
  // ボス撃破の演出を始める(ClearingState に入ったとき)。操作をロックして自機を無敵にし、演出クラスを始める。
  // ボスは消さない(撃破演出が、ボスの姿を使う)
  void BeginClearDirection() override;
  bool ConsumeClearCover() override;
  void RequestGameOverScene() override;
  void RequestClearScene() override;

  // クリア / ゲームオーバーのシーンへの切り替えを要求する。遊んでいるステージの荷物(StageLaunchParams)をつけるので、
  // 次のシーンは、同じステージのリトライと、ステージ選択へ戻ったときの選択位置を決められる
  void RequestResultScene_(const std::string &sceneId);
  // 死亡演出を 1 フレーム進める(実時間)。スキップの入力と、世界の時間の速さの反映を行う。
  // 画面が覆われたかの判定と、ゲームオーバーへの切り替えは、状態クラス(DyingState)が行う
  void UpdateDying_(float deltaTime);
  // 死亡演出が決めた位置・向きを、自機へ反映する
  void ApplyDeathPose_();
  // 演出(死亡演出、撃破演出)の間、飛んでいる弾(自機のも敵のも)をすべて消す。新しく出た弾も、描かれる前に消す(当たり判定も描画も止まる)
  void RemoveBulletsDuringCutscene_();
  // 撃破演出の、欠片のモデルのオブジェクトを作って、シーンへ足す(ボスと同じ位置・向き・大きさ)。戻り値は、作ったオブジェクト
  std::shared_ptr<AbsoluteEngine::GameObject> CreateBossShards_(const std::shared_ptr<AbsoluteEngine::GameObject>& boss,
                                                                 const BossModelSpec& bossSpec);
  // 撃破演出を 1 フレーム進める(実時間)。スキップの入力、世界の時間の速さの反映、ボスと次の島の見た目の更新を行う。
  // 画面が覆われたかの判定と、クリアへの切り替えは、状態クラス(ClearingState)が行う
  void UpdateClearing_(float deltaTime);
  // 死亡演出の間、敵(Enemy / Boss。距離に関係なく全部)を描く大きさの倍率を返す(1 = 通常、0 = 描かない)。
  // 死亡の瞬間から短い時間で 1 -> 0 へ縮める。敵以外と、死亡演出でないときは 1。蝶の崩壊を見やすくするため
  float GetEnemyDrawScaleDuringDeath_(const AbsoluteEngine::GameObject& obj) const;
  // 展示: スタート演出のあと、道中を飛ばしてボス戦へ入り、ボスをすぐ倒す(以降の撃破演出とクリア画面への遷移は、本番と同じ。操作は受け付けない)
  void UpdateExhibitionFlow_(float deltaTime);
  // 展示のアクションのデモ: 台本を進め、自機へ自動操作を差し込む。終わったら、同じ場面を最初からやり直す
  void UpdateActionDemo_(float deltaTime);
  // スタート演出のデモ: 演出が終わってから一定時間後に、タイトルへ戻る遷移を要求する(操作は受け付けない)
  void UpdateStageStartDemoFlow_(float deltaTime);
  // 開発用: 道中を飛ばして、ボス戦へ入るショートカット(撃破演出の確認や録画のため)
  void CheckSkipToBossShortcut_();
  // 道中を飛ばして、ボス戦へ入る(開発用のキー 8 と、展示モードの自動進行が使う)
  void SkipToBoss_();
  // 開発用: ボス戦の最中に、ボスを一撃で倒すショートカット(撃破演出の確認や録画のため)
  void CheckKillBossShortcut_();
  // 場にいるボスの HP を 0 にする(本物の撃破の経路。CheckKillBossShortcut_ と、展示の自動進行が使う)
  void KillBossForDebug_();
  // 開発用: ボスの HP を、次のフェーズの境目まで減らす(シールドの確認用。6 キー)
  void DamageBossToNextPhaseForDebug_();
  // 開発用: 自機の HP を 0 にする(死亡演出の確認用。5 キーと、Death Director の調整窓のボタン)。本物の被弾と同じ経路を通る
  void KillPlayerForDebug_();
  // 開発用: 出ているボスの誘導弾の玉を、ロックオン弾で撃つ(撃ち落としの確認用。4 キー)
  void ShootOrbsForDebug_();
  void UpdateHud_();
  // --- 開幕の演出(イントロ -> 俯瞰へ引く -> 保つ -> 戻りながら板を突き破る)。進み方は OpeningSequence と状態クラス(opening/)が決める ---
  // 覆いの中で始まったときだけ、開幕の演出を始める。助走の基準になる位置(カメラ・自機)をここで記録する
  void BeginIntro_();

  // --- 開幕の演出の状態クラスへの窓口(IOpeningActions の実装。意味は IOpeningActions.h を参照) ---
  bool IsTransitionRevealing() const override;
  // 覆いが晴れる進み具合に合わせて、カメラと自機を進行方向の後ろから進め、画角を落ち着かせる。
  // レール進行・敵・当たり判定は更新しない(晴れ終わるまで、ゲームの進行度は動かない)
  void ApplyIntroPose() override;
  // カメラと自機を、基準の位置と画角へ正確に戻し、ステージ名の板を置き、板を割るまで操作をロックする
  void FinishIntro() override;
  void ShowStageNameInFrontOfView(const StageStartPose &pose, float alpha) override;
  void MoveStageNameAlongArc(float returnElapsedSeconds, float alpha) override;
  void BreakStageName() override;
  void FinishOpening() override;

  // ステージ名の板の通り道を決め、最初の位置へ置く。
  // 通り道: 俯瞰のカメラの正面(画面の上寄り) -> 竜の上を弧を描いて飛び越える -> 竜が板を割る時刻に通る、レール上の位置の前
  void PlaceStageNameBoard_();
  // 俯瞰へ引く・保つ段階の、板の衝撃点の位置(ワールド)。スタート位置のカメラに pose のずれを重ねたカメラの正面(画面の上寄り)
  Vector3 CalcStageNameFrontPosition_(const StageStartPose &pose) const;
  // 戻る段階の、板の衝撃点の位置(ワールド)。竜の上を弧を描いて飛び越え、竜が触れる位置(前)へ降りる。
  // returnElapsedSeconds: 戻る段階の始まりからの経過(秒)
  Vector3 CalcStageNameArcPosition_(float returnElapsedSeconds) const;
  // レールカメラのコンポーネントを探す(無ければ nullptr)
  RailCameraComponent *FindRailCamera_() const;
  // ブースト量(0 〜 1)から、世界の速さの倍率(1 以上)を求める
  float WorldSpeedScale_(float boost) const;
  // 今フレームに世界の更新を回す回数。ブーストで速さの倍率が 1 を超える間は、複数回になる(小数の部分は次のフレームへ持ち越す)
  int CalcWorldSteps_();
  // 画面に映すカメラのずれ。俯瞰のずれに、ブーストによる画角の広がりを重ねたもの
  StageStartPose GetStageStartViewPose_() const;
  // 自機の操作をロック / 解除する(自機が見つからないときは何もしない)
  void SetPlayerInputLocked_(bool locked);
  // カーソルを閉じ込めているかを、自機のマウス照準の有効 / 無効へ伝える
  void SyncMouseAimToPlayer_();
  // 自機のモデルだけ更新する(アニメーションを進める)。入力・射撃を含む PlayerComponent は更新しない
  void UpdatePlayerModelOnly_(float deltaTime);

  // --- Draw の各段階 ---
  void DrawDebugRail_(Renderer* renderer) const;

private:
  std::unique_ptr<AbsoluteEngine::EditorCamera> debugCamera_;

  bool isDebugCamera_ = false;
  bool showDebugRail_ = false;
  bool showDebugGrid_ = false; // 地面のグリッド線(デバッグ用)
  const bool isActionDemo_;          // 展示のアクションのデモとして始めたシーンか(配置と進行が、通常と違う)
  ActionDemoDirector actionDemo_;    // デモの台本の進行と自動操作
  bool actionDemoRestartRequested_ = false;
  float exhibitionHoldTimer_ = 0.0f; // 展示: スタート演出が終わってからの経過(秒。ボス戦へ飛ぶと、0 から数え直す)
  bool exhibitionBossKilled_ = false; // 展示: ボスを倒す指示を出したか(1 回だけ)
  float stageStartDemoTimer_ = 0.0f; // スタート演出のデモ: 演出が終わってからの経過(秒)
  bool stageStartDemoReturnRequested_ = false; // スタート演出のデモ: タイトルへの遷移を要求済みなら true
  bool showDebugSkeleton_ = false; // Bキーでトグル：プレイヤーの骨をデバッグ表示
  MouseCapture mouseCapture_; // OS のマウスカーソルの非表示と、ウィンドウ内への閉じ込め
  bool mouseCaptureSuspended_ = false; // Escで一時的にマウスの閉じ込めを解除している間 true

  Skybox skybox_;
  // 背景の雲海の見た目(ImGui で調整できる)。useCloudSea_ が false のときは従来のスカイボックスを描く(比較用)。
  // skybox_ は、雲海のときも環境マップ(反射)として使い続ける
  CloudSeaSettings cloudSea_;
  bool useCloudSea_ = true;
  // 地形の雲(ステージに置いた、晴らせる雲の群れ)。配置と種類は resources/cloud の JSON
  StageClouds stageClouds_;
  CloudLensWetness cloudLensWetness_; // 地形の雲を抜けるときの、レンズの水滴
  CloudObjectDebugUi cloudObjectDebugUi_; // 雲に穴を開ける確認用の UI(指定中の位置と半径を保持する)
  // 雲海を、どちらの方式で描くか(比較用。既定は新方式)。
  //   OldMethod: 旧方式(高さの地図を探す簡易版。空と雲を CloudSea.hlsli が 1 つのシェーダーで描く。cloudSea_)
  //   NewMethod: 新方式。空は SeaSky.PS.hlsl(seaSky_)、雲はボリューム雲の「層」(volumeCloudSea_)。
  //              地形の雲(stageClouds_)は、この層の上に重ねて描く
  enum class SeaCloudMode : int { OldMethod = 0, NewMethod = 1 };
  SeaCloudMode seaCloudMode_ = SeaCloudMode::NewMethod;
  SeaSkySettings seaSky_;
  VolumeCloudSettings volumeCloudSea_ = MakeSeaLayerSettings();
  bool volumeCloudEditSea_ = true; // 調整 UI で、雲海の層(true)と地形の雲(false)のどちらを調整するか
  StageIslands stageIslands_;      // 雲海の上へ頭を出す浮島の群れ(レールに沿って置く。距離感と速度感を出す)
  IslandOccluders islandOccluders_; // 浮島の遮蔽物(円柱)。OcclusionWorld へ登録して、ロックオンと弾が問い合わせる
  CloudOccluders cloudOccluders_{stageClouds_}; // 地形の雲の遮蔽。島と同じく OcclusionWorld へ登録する
  IslandTurretSpawner islandTurrets_; // タレットの島の上へ、自機が近づいたらタレットを出す

  // アクター関連
  std::shared_ptr<AbsoluteEngine::GameObject> playerObj_;

  // ディゾルブのマスクテクスチャ
  std::shared_ptr<TextureResource> texNoise0_;

  HitEffectSpawner hitEffects_;    // 敵撃破時のヒットエフェクト
  PostEffectDirector postEffects_; // ポストエフェクト・カメラシェイクの発火とタイマー
  std::optional<RunResult> clearResult_;   // ボスを倒したときに決めた、今回のプレイの結果(クリア画面へ渡す)
  RunStatsTracker runStats_;       // リザルトの評価の元になる、成績の数字(出現・撃破、被ダメージ、時間など)
  ScoreTracker scoreTracker_;      // スコア・撃破数・編隊の残数
  ItemSystem itemSystem_;          // ドロップアイテム(敵を倒したときの出現、取得、強化)
  // 敵の弾の、種類ごとの置き場所(Object Pool)。敵は出入りが激しいので、敵より長く生きるシーンが持ち、同じ種類の敵の全員で共有する。
  // 敵の射撃部品へは、型で引く表(ServiceTable)を通して渡す。シーンの終わりには、オブジェクトの一覧(基底の BaseScene が持つ)より先に消える。
  // そのあとに手放された弾は、置き場所へ戻らずに普通に削除される(GameObjectPool がそう作られている)
  EnemyBulletPools enemyBulletPools_;
  // 敵が倒れたときの報酬の係(Observer)。敵が出たときに Track で登録する。
  // 上の hitEffects_ / itemSystem_ / scoreTracker_ / runStats_ の参照を持つので、それらより後に宣言する(先に作られ、後に消えるように)
  EnemyDefeatRewards enemyDefeatRewards_;

  float time_ = 0.0f;

  // 開幕の演出の進行(イントロ、俯瞰へ引く、保つ、戻る)。演出をしていないときは IsActive が false
  OpeningSequence opening_;

  // イントロの基準(スタート位置)
  Vector3 introBaseEye_{0.0f, 0.0f, 0.0f};    // 助走の基準(スタート位置)のカメラの位置
  Vector3 introBaseTarget_{0.0f, 0.0f, 1.0f}; // 同じく注視点
  Vector3 introBasePlayerPosition_{0.0f, 0.0f, 0.0f};
  Vector3 introBasePlayerRotation_{0.0f, 0.0f, 0.0f}; // 助走の基準の、自機の向き(昇りの機首上げの前の値)
  float introRailSpeed_ = 0.0f;               // 助走の速さに使う、レールの進む速さ

  // ステージ開始演出の設定と、ステージ名の板。カメラの基準は、上のイントロの基準(introBaseEye_ など)と共通
  StageStartSettings stageStartSettings_; // このステージの設定(ステージが増えたら、ステージごとの値へ差し替える)
  StageNameBoard stageNameBoard_;          // ステージ名の板(俯瞰の間、自機の前に出す)
  StageNameStyle stageNameStyle_ = StageNameStyle::Clouds; // ステージ名の見せ方(ステージごとの素材へ差し替える)
  StageCloudSettings stageCloudSettings_;         // 雲の見せ方の設定(メイン文字。パフの間隔・大きさ、光の筋の幅、霧になる速さなど)
  StageCloudSettings stageSubtitleCloudSettings_ = MakeSubtitleCloudSettings(); // 雲の見せ方の設定(サブタイトル。小さいパフ)
  StageNameBoardSettings stageNameBoardSettings_; // 板の配置の設定(これもステージごとの値へ差し替える)
  FractureSettings stageNameFractureSettings_;    // 板の割れ方の設定(種の数、衝撃点への集まり具合など)
  FragmentSettings stageNameFragmentSettings_;    // 破片の設定(厚み、飛ぶ速さ、回転、重力、寿命など)
  Vector3 stageNameHoldPosition_{0.0f, 0.0f, 0.0f}; // 俯瞰を保つ間の、板の位置(弧の始点)
  Vector3 stageNameAnchor_{0.0f, 0.0f, 0.0f};       // 竜が板に触れる位置(弧の終点。板が最後に留まる位置)
  Vector3 stageNameForward_{0.0f, 0.0f, 1.0f};      // 板が向く基準の進行方向(板は、この水平な向きの逆を向く)
  float worldStepAccumulator_ = 0.0f;               // 世界の更新回数の、小数の部分の持ち越し(CalcWorldSteps_)
  StageImpactEffects stageImpact_;                  // 突き破った瞬間の衝撃(白いフラッシュ)
  StageImpactSettings stageImpactSettings_;         // 衝撃の設定(ステージごとの値へ差し替えられる)
  SpeedStreaks speedStreaks_;                       // 加速の間の速度線
  SpeedStreakSettings speedStreakSettings_;         // 速度線の設定(濃さ、伸び方)
  bool showDebugFracture_ = false;                // 板の分割の輪郭線を描く(確認用。分割の形を調整するときだけ true にする)

  GameFlow flow_;                           // ゲームの進行(道中、ボス戦、死亡演出、撃破演出、終了の要求済み)。Initialize で道中から始める
  PlayerDeathDirector deathDirector_;       // 死亡演出の進行(サブフェーズ、世界の時間の速さ、自機の落下)
  CloudImpact cloudImpact_;                 // 雲海への着地の反応(くぼみと波の縁。着地の瞬間に始まる)
  CloudImpactDebugUi cloudImpactDebugUi_;   // 雲の着地の反応の、確認用の調整窓(着地点と強さを保持する)
  WingShatter wingShatter_;                 // 蝶の翅が裂けて飛び散る破片(崩壊)
  PlayerDeathDust playerDeathDust_;         // 崩壊の鱗粉(破片の解放と朽ちる縁から出る、熾火から灰へ冷める粒)
  DeathCameraDirector deathCamera_;         // 死亡カメラの進行(蝶を中心にした回り込み・急降下)
  DeathCameraSettings deathCameraSettings_; // 死亡カメラの設定(キーフレームの表)
  bool debugHoldAtCover_ = false;           // デバッグ: Cover で遷移を要求せず、演出をその場で保つ(演出だけを、何度も見るため)
  PlayerDeathSettings deathSettings_;       // 死亡演出の設定(ステージごとの値へ差し替えられる)
  ClearDirector clearDirector_;             // ボス撃破演出の進行(サブフェーズ、世界の時間の速さ)
  ClearSettings clearSettings_;             // 撃破演出の設定(ステージ(ボス)ごとの値へ差し替えられる)
  // このステージのボスの資産(外殻とコアのモデル、ディゾルブのマスク)の先読み。出現の瞬間の読み込みで止まらないよう、強い参照を持つ
  std::vector<std::shared_ptr<ModelResource>> bossModelHolds_;
  std::shared_ptr<TextureResource> bossMaskHold_;
  BossShardInfo bossShardInfo_; // このステージのボスの、欠片の付属データ(撃破演出が使う。欠片のないボスは空)
  BossDefeatCameraSettings bossDefeatCameraSettings_; // 撃破演出のカメラワーク(周回)の設定
  NextIslandView nextIsland_;         // 粒が飛んでいく先の、次のステージをイメージする仮の島
  BossDefeatVisual bossDefeatVisual_; // 撃破演出の、ボスの見た目(外殻のひびと剥がれ、コアの光)

  std::unique_ptr<GameHUD> gameHUD_;
  HudStatusView hudStatus_; // HUD の文字(目的、スコア、進行バー)
};
