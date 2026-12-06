#pragma once
#include "Vector.h"
#include <vector>

class LockOnSystem;
namespace AbsoluteEngine {
class ISceneQuery;
class IScreenView;
}

/// <summary>敵の上に印を出す相手 1 つ</summary>
struct LockMarkSource {
  const void *id = nullptr; // 相手を区別する値(中身は参照しない)
  Vector2 screenPos{};      // 相手の画面座標
  float screenRadius = 0.0f; // 相手の見かけの半径(画面ピクセル。当たり判定の大きさから求める)
  bool shot = false;        // ロック弾が飛んでいる最中
};

/// <summary>
/// 印を出す相手を集める。捕まえている敵と、ロック弾が向かっている敵(撃ったあと、当たるまで印を残すため)。
/// 分けた理由: ゲームの状態を調べる処理を、描くだけの HUD の部品とシーンから切り離すため。
/// ロックの判定は変えず、読み取りだけを行う。
/// </summary>
std::vector<LockMarkSource> CollectLockMarkSources(const LockOnSystem &lockOn, const AbsoluteEngine::ISceneQuery &query,
                                                   const AbsoluteEngine::IScreenView &screen);
