#pragma once
#include <cstddef>

#include "Vector.h"

// 評価のランク(低い順。数値の大小が、ランクの高低と対応する)。
// 分けた理由: ランクの「表示文字」と「色」を 1 つの表(データテーブル)にまとめ、
// 結果の型(RunResult)とは独立に、文字だけ欲しい所(セーブ、ログ)と、色も欲しい所(UI)の両方から使えるようにするため。
enum class RunRank {
  C,
  B,
  A,
  S,
};

namespace RunRankTable {

// ランク 1 つ分の見た目のデータ(表の 1 行)
struct RankStyle {
  const char *label; // 画面やログ、セーブに出す文字("S" など)
  Vector4 color;     // 画面で、ランクを描くときの色
};

// ランクの数(RunRank の最後の要素 + 1)。列挙にランクを足したときは、ここも直す(下の static_assert が知らせる)
inline constexpr std::size_t kRankCount = static_cast<std::size_t>(RunRank::S) + 1;

// ランクごとの見た目の表。添え字は RunRank の値(C=0, B=1, A=2, S=3)。分岐を書かず、この表を引くだけで済ませる
inline constexpr RankStyle kRankStyles[] = {
    {"C", {0.70f, 0.74f, 0.80f, 1.00f}}, // C: 灰
    {"B", {0.45f, 0.78f, 1.00f, 1.00f}}, // B: 水色
    {"A", {1.00f, 0.55f, 0.25f, 1.00f}}, // A: 橙
    {"S", {1.00f, 0.84f, 0.30f, 1.00f}}, // S: 金
};

// 表の行数がランクの数と合っているか(列挙の追加と、表の追加の食い違いを、ビルドの時点で止める)
static_assert(sizeof(kRankStyles) / sizeof(kRankStyles[0]) == kRankCount, "kRankStyles must have one row per RunRank");

} // namespace RunRankTable

// ランクの見た目(文字と色)を表から引く。
// 引数: rank = 調べるランク。戻り値: 表の 1 行への参照。
// 注意: 範囲外の値(キャストで作った不正な値)のときは、最低のランク(C)の行を返す。
inline const RunRankTable::RankStyle &GetRankStyle(RunRank rank) {
  const std::size_t index = static_cast<std::size_t>(rank);
  return RunRankTable::kRankStyles[index < RunRankTable::kRankCount ? index : static_cast<std::size_t>(RunRank::C)];
}

// ランクを、画面やログに出す文字("S" など)にする
inline const char *RankToString(RunRank rank) { return GetRankStyle(rank).label; }

// ランクを、画面に描くときの色にする
inline const Vector4 &RankColor(RunRank rank) { return GetRankStyle(rank).color; }
