#pragma once
#include "../ui/UiGlowBatch.h"

/// <summary>
/// ロックオン中に、カーソルの周りに出す「鱗粉の輪」。菱形の粒を輪の形に並べて回す。内側は塗らない。
/// 輪の半径は、ロックオンの判定の半径と同じ値を呼び出し側が渡す(判定と表示がずれないように)。
/// 上限まで捕まえている間は、金色の切れ目のない輪に変わる(プレイ中でも、色と形ですぐ分かるように)。
/// 敵の上の印は HudLockMarkEffect が出す(照準まわりの輪とは、状態も寿命も違うので分ける)。
/// </summary>
class HudLockRing {
public:
  HudLockRing() = default;
  ~HudLockRing() = default;

  void Initialize();

  /// <summary>状態を受け取り、回転を進める(毎フレーム呼ぶ)</summary>
  void Update(bool lockingMode, bool isFull);

  /// <summary>描く。ロックオン中でなければ何も描かない</summary>
  /// <param name="cursorPos">輪の中心の画面座標</param>
  /// <param name="radius">輪の半径(画面ピクセル)</param>
  void Draw(const Vector2 &cursorPos, float radius);

private:
  UiGlowBatch flakes_;
  UiGlowBatch line_; // 上限のときの、切れ目のない輪
  bool lockingMode_ = false;
  bool isFull_ = false;
  float rotation_ = 0.0f;
};
