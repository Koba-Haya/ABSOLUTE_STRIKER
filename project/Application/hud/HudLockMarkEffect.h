#pragma once
#include "../ui/UiGlowBatch.h"
#include "LockMarkSources.h"
#include "Vector.h"
#include <vector>

/// <summary>
/// 捕まえた敵に付ける「蝶の紋」の演出。紋 1 つごとに状態と経過時間を持つ。
/// 蝶の翅 4 枚を敵の四隅に離して置き、敵の体が胴の位置になる(体と予備動作の光を隠さない)。大きさは敵の見かけに合わせる。
/// 流れ: 鱗粉が渦を巻いて集まる -> 翅が外から締まって吸い付く(輪が広がる) -> ひと羽ばたき ->
/// 翅をゆっくり開閉しながら待つ(周りを鱗粉が回る) -> ロック弾が当たったら弾けて散る(撃たずに外れたら、薄れて消える)。
/// 上限まで捕まえている間は、紋が金色になる。撃ったあとは、撃つ直前の色のまま残る。
/// </summary>
class HudLockMarkEffect {
public:
  HudLockMarkEffect() = default;
  ~HudLockMarkEffect() = default;

  void Initialize();

  /// <summary>相手の一覧に合わせて、紋を作り、動かし、消す(毎フレーム呼ぶ)</summary>
  /// <param name="isFull">上限まで捕まえているか</param>
  void Update(const std::vector<LockMarkSource> &sources, bool isFull);

  void Draw();

private:
  struct Mark {
    const void *id = nullptr;
    Vector2 pos{};        // 画面座標(相手が消えたあとは、最後の位置)
    float radius = 0.0f;  // 相手の見かけの半径(画面ピクセル)
    float age = 0.0f;     // 出てからの秒
    float lost = 0.0f;    // 一覧から消えてからの秒(消える動きの間は、その経過時間)
    bool shot = false;    // ロック弾が向かっていた
    bool full = false;    // 上限の色にするか
    bool leaving = false; // 消える動きの途中
  };

  /// 紋が出ている間の絵(集まる、締まる、羽ばたく、待つ)
  void DrawActive_(const Mark &mark);
  /// 消える動き(弾ける、薄れる)
  void DrawLeaving_(const Mark &mark);
  /// 翅 4 枚を描く。open は開き具合(1 で全開)、spread は四隅の離れ具合の倍率
  void DrawWings_(const Mark &mark, float open, float spread, float alpha);

  std::vector<Mark> marks_;
  UiGlowBatch flakes_;
  UiGlowBatch upperWings_;
  UiGlowBatch lowerWings_;
  UiGlowBatch ring_;
};
