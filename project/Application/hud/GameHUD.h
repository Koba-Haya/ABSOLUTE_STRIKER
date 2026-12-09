#pragma once
#include "../ui/UiGlowBatch.h"
#include "Type/Vector.h"

class Camera;

/// <summary>レティクルの表示に使う値。シーンが毎フレーム作って渡す</summary>
struct ReticleState {
  bool lockingMode = false;  // ロックオン中(通常のレティクルは出さない)
  float targetRadius = 0.0f; // カーソルが重なっている敵の画面上の半径(px)。重なっていなければ 0
  int shotCount = 0;         // 突風を撃った累計。増えたら、撃った反動の動きを出す
  float reload = 1.0f;       // 突風の再装填の進み(0 = 撃った直後、1 = 撃てる)
  Vector3 guideWorldPos{};   // 弾道の途中の点(手前の輪)のワールド座標
  Vector3 aimWorldPos{};     // 照準点(奥の輪)のワールド座標
};

/// <summary>
/// 突風のレティクル。再装填の間は手前の輪を薄くし、進みを弧で示す。手前の大きい輪と、奥(照準点)の小さい輪の 2 つで奥行きを示す。
/// 敵に重なると、大きい輪が敵の外側まで開いて囲み、小さい輪は消える(敵の体の上に何も描かないため)。
/// ロックオンの輪と敵の印は HudStatusView(HudLockRing, HudLockMarkEffect)、HP などの文字も HudStatusView が出す。
/// </summary>
class GameHUD {
public:
  GameHUD() = default;
  ~GameHUD() = default;

  void Initialize();

  /// <summary>毎フレーム呼ぶ</summary>
  /// <param name="camera">ワールド座標を画面座標へ変えるカメラ(nullptr なら何も描かない)</param>
  /// <param name="state">表示する値</param>
  void Update(Camera *camera, const ReticleState &state);

  void Draw();

private:
  /// ワールド座標を画面座標へ変える。カメラの前にあれば true
  bool WorldToScreen_(Camera *camera, const Vector3 &worldPos, Vector2 &outScreen) const;

  UiGlowBatch arcs_;

  Vector2 aimScreen_{};
  Vector2 guideScreen_{};
  bool aimVisible_ = false;
  bool guideVisible_ = false;
  bool lockingMode_ = false;

  float targetBlend_ = 0.0f; // 敵に重なった度合い(0 から 1)
  float openRadius_ = 0.0f;  // 敵を囲むときの輪の半径(外れたあとも、戻る間は使う)
  float shotKick_ = 0.0f;    // 撃った反動の残り(1 から 0)
  float rotation_ = 0.0f;    // 輪の回転
  int lastShotCount_ = 0;
  float reload_ = 1.0f;      // 突風の再装填の進み
};
