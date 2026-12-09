#pragma once

// ボスの攻撃 1 回の定義(データの型)。フェーズごとに、どの攻撃をどの順番で、どんな間隔で行うかは、外部ファイル
// (resources/app/boss/*.json)で決め、BossBalance が持つ。この型は、その 1 行分。
//
// 分けた理由: 攻撃の種類や数値を、状態クラスのコードに埋め込まず、データとして外に出すため。
// 調整は、JSON の数値を変えるだけで済む(再ビルド不要)。フェーズごとに攻撃を足す・並べ替えるのも、JSON の編集で済む。
//
// 1 回の攻撃の流れ:  待機(idleSec) -> 予告(telegraphSec) -> 溜め(chargeSec) -> 発射 -> 隙(recoverSec) -> 次の攻撃の待機
// 攻撃は 1 つずつ順番に行う(予告が重なって、何が来るか分からなくなるのを避けるため)。
// フェーズの表の最後まで進んだら、先頭へ戻る。

// 攻撃の種類
enum class BossAttackKind {
    Aimed,  // 自機狙いの単発弾
    Spread, // 自機方向を中心にした扇状弾
    // 誘導弾: 予告でボスの周りに玉が現れ、溜めの間は固定で待ち、発射で 1 つずつ自機へ飛ぶ(自機は、玉を撃ち落とせる)。
    // 玉の数は count。発射の間隔は launchIntervalSec、飛行の時間は flightSec。speed と spreadAngleDeg は使わない。
    // 予告と溜めの間が、玉を撃ち落とす猶予になるので、ほかの攻撃より長い
    HomingOrbs,
};

// 1 回の攻撃の定義
struct BossAttackSpec {
    BossAttackKind kind;
    float idleSec;      // この攻撃の前の待機(秒)
    float telegraphSec; // 予告(構えへ移る。秒)
    float chargeSec;    // 溜め(構えたまま力を溜める。秒)
    float recoverSec;   // 発射のあとの隙(秒)
    float speed;        // 弾速
    int count;          // 弾の数(Spread のとき。Aimed は 1 発なので使わない)
    float spreadAngleDeg; // 弾と弾の間の角度(度。Spread のとき)
    // 誘導弾(HomingOrbs)のとき。ほかの攻撃では使わない(表の行では、省略してよい)
    float launchIntervalSec = 0.0f; // 玉を 1 つずつ発射する間隔(秒)
    float flightSec = 0.0f;         // 発射から自機へ着くまでの時間(秒。速くしすぎない)
};
