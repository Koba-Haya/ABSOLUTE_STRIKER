#pragma once
#include <array>

#include "Type/Vector.h"

// 展示のアクションのデモの台本(データだけ)。流れ: 飛び回る -> 突風を当てる(敵は倒れない)-> ロックオンで倒す
// -> 敵が雲に隠れてロックできない -> 突風で雲に穴を開ける -> 長押しでなぞると、穴から見える敵はロックでき、
// 縁にかかって見えきらない敵はロックできない -> 撃って、穴を抜けて進む。
// 配置(雲は cloudPlacements_demo.json、レールは editor/scenes/Demo.json)と合わせて調整すること。
// 距離はレールの始点からの長さ。秒と速さを固定しているので、毎回同じ位置で同じことが起きる
namespace ActionDemoScript {

// 照準の動かし先
enum class Aim {
  Point,     // 画面の決まった点(画面の大きさに対する割合)
  Enemy,     // いちばん近い敵
  Cloud,     // 敵を隠している雲の中心
  SweepAll,  // 生きている敵を、順番になぞる(ロックオン用。隠れた敵もなぞる)
};

struct Step {
  float seconds;    // この段の長さ
  float railSpeed;  // 進む速さ(ユニット / 秒)
  Aim aim;
  Vector2 point;    // Aim::Point のときの画面の位置(0 から 1)
  float pressAt;    // 発射ボタンを押し始める時刻(段の始まりから。負なら押さない)
  float releaseAt;  // 離す時刻。押す時間が短ければ突風、長ければロックオン
};

constexpr float kTap = 0.05f; // 短押しの長さ

constexpr std::array<Step, 12> kSteps = {{
    // 飛び回る
    {1.8f, 15.0f, Aim::Point, {0.22f, 0.34f}, -1.0f, -1.0f},
    {1.8f, 15.0f, Aim::Point, {0.80f, 0.68f}, -1.0f, -1.0f},
    {1.4f, 15.0f, Aim::Point, {0.50f, 0.42f}, -1.0f, -1.0f},
    // 突風を当てる(2 体。倒れない)
    {2.2f, 7.0f, Aim::Enemy, {}, 1.0f, 1.0f + kTap},
    // ロックオンで倒す
    {3.0f, 7.0f, Aim::SweepAll, {}, 0.5f, 1.9f},
    // 次の雲まで飛ぶ(雲は、上の突風が届かない遠くに置いてある)
    {4.4f, 27.0f, Aim::Point, {0.68f, 0.36f}, -1.0f, -1.0f},
    // 雲の向こうの敵は、ロックできない(長押ししてなぞっても、何も出ない)
    {3.0f, 1.5f, Aim::SweepAll, {}, 0.4f, 2.4f},
    // 突風で雲に穴を開ける
    {2.2f, 1.5f, Aim::Cloud, {}, 0.9f, 0.9f + kTap},
    {1.2f, 1.5f, Aim::Point, {0.50f, 0.62f}, -1.0f, -1.0f},
    // 長押しでロックして、離して撃つ
    {3.8f, 1.5f, Aim::SweepAll, {}, 0.2f, 3.2f},
    // 穴を抜けて飛ぶ
    {2.5f, 5.0f, Aim::Point, {0.50f, 0.50f}, -1.0f, -1.0f},
    {3.5f, 16.0f, Aim::Point, {0.30f, 0.40f}, -1.0f, -1.0f},
}};

// 敵を出す段と、位置(出す時点のレール上の距離から前へ ahead、横 lateral、高さ vertical)
struct Spawn {
  size_t step;
  const char *prefabId;
  float ahead;
  float lateral;
  float vertical;
};

constexpr std::array<Spawn, 6> kSpawns = {{
    {2, "DemoBee", 90.0f, -4.0f, 2.0f},
    {2, "DemoBee", 92.0f, 4.0f, -1.0f},
    // 雲の裏: 2 体は穴の中に現れる位置(ロックできる)、2 体は穴の縁にかかって体の半分ほどしか見えない位置
    // (6 割に届かないのでロックできない)。横の位置は、突風の穴の大きさで決まるので、突風や雲を変えたら合わせ直す
    {6, "DemoBee", 96.0f, -3.5f, 1.5f},
    {6, "DemoBee", 98.0f, 3.0f, -3.0f},
    {6, "DemoBee", 96.0f, -8.9f, 0.5f},
    {6, "DemoBee", 96.0f, 9.4f, 1.0f},
}};

} // namespace ActionDemoScript
