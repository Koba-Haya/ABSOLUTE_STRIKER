#pragma once
#include "../Bullet/GustSettings.h"

// 自機の調整値の一式(ゲームバランスと操作感に関わる数値)。外部ファイル(resources/app/player/player_params.json)から読む。
//
// 分けた理由: これらを PlayerComponent の中の定数にすると、調整のたびに再ビルドが要り、プランナーが触れない。
// 外部ファイルに出し、読み込んだ結果を、この型で持つ。読み込みと検証は PlayerParamsLoader が行う。
// 強化(アイテム、継承)の「1 回あたりの量」と「上限の回数」は items.json にある。ここにあるのは、強化の前の「土台」と、
// 強化で縮めても、これ以下にはならない「下限」。実際の値は、土台に強化を足して(引いて)求める(ItemEffectApplier)。

// ロックオンの土台
struct PlayerLockOnParams {
  int maxTargets = 0;         // ロックオンできる数の上限(強化で増える前)
  float radiusPixels = 0.0f;  // ロックオンの範囲の半径(スクリーンのピクセル。強化で広がる前)
};

// カーソルと自機の動き
struct PlayerMovementParams {
  float cursorSpeed = 0.0f;    // カーソルの移動速度(ピクセル/秒)
  float followSpeed = 0.0f;    // 自機がカーソルへ追従する速さ(Lerp の係数)
  float cameraDistance = 0.0f; // カメラから自機までの前方距離
};

// 回避(バレルロール)
struct PlayerDodgeParams {
  float duration = 0.0f;           // 無敵とロール演出の時間(秒)
  float cooldown = 0.0f;           // 再発動までのクールダウン(秒。強化で縮む前)
  float minCooldown = 0.0f;        // 強化で縮めても、これより短くならない(秒)
  float cursorOffsetPixels = 0.0f; // 回避のとき、カーソルを瞬間移動させる距離(ピクセル)
};

// 照準
struct PlayerAimParams {
  float defaultDistance = 0.0f;       // カーソルに敵が重なっていないときの、カメラから照準点までの距離
  float maxDistance = 0.0f;           // 敵の奥行きに合わせるときの、照準が届く最大の距離
  float minDepthBeyondPlayer = 0.0f;  // 敵の奥行きに合わせる範囲の、自機より奥へ置く最小の距離
  float guideReticleRatio = 0.0f;     // 弾道の途中の小さな目印の位置(発射基点 0 から照準点 1 への割合)
};

// 傾き(バンク)
struct PlayerBankParams {
  float maxRoll = 0.0f;   // 最大ロール角(ラジアン)
  float maxPitch = 0.0f;  // 最大ピッチ追加角(ラジアン)
  float speed = 0.0f;     // 補間の速さ(大きいほど、素早く傾き、素早く戻る)
};

// ホーミング弾
struct PlayerHomingParams {
  float radius = 0.0f;        // コライダー半径
  float durationSec = 0.0f;   // 着弾までの時間(秒)
  float sideOffsetMax = 0.0f; // ベジェ制御点の横ブレ幅(±)
  float upOffsetMin = 0.0f;   // ベジェ制御点の上方向オフセット(最小)
  float upOffsetMax = 0.0f;   // 同(最大)
};

struct PlayerParams {
  int maxHp = 0; // 最大 HP の土台(強化で増える前)
  PlayerLockOnParams lockOn;
  PlayerMovementParams movement;
  PlayerDodgeParams dodge;
  PlayerAimParams aim;
  PlayerBankParams bank;
  PlayerHomingParams homing;
  GustSettings gust;                 // 突風の調整値(interval は、強化で縮む前の間隔)
  float minGustIntervalScale = 0.0f; // 強化で連射を速くしても、突風の間隔の倍率は、これより小さくならない
};
