#pragma once
#include <vector>

#include "BossBalance.h"
#include "BossModelSpec.h"

// ボスの調整値(BossBalance)の、種類ごとの一覧。resources/app/boss/<種類の名前>.json を読んで保持する。
// 責務は「読み込み、検証、検索」だけ(どのボスを出すかの選択は持たない)。StageCatalog と同じ作り。
// 読み込みは Load を呼んだときに、すべての種類をまとめて行う。ファイルが無い、書式が違う、値が不正のときは、
// 探した場所と理由を表示してアプリを終了する(壊れた調整値で、黙って進まないため)。
class BossBalanceCatalog {
public:
    // すべてのボスの種類(BossKind)の調整値を読み、検証する(持ち主の GameData が、アプリの初期化で呼ぶ)
    void Load();

    // 種類の調整値を返す。Load が済んでいること(済んでいなければ std::out_of_range)
    const BossBalance& Get(BossKind kind) const { return balances_.at(static_cast<std::size_t>(kind)); }

private:
    std::vector<BossBalance> balances_; // BossKind の値の順
};
