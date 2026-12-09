#pragma once

// ボスのシールドの、数値の型と、外へ見せる状態(データ)。
//
// 分けた理由: シールドの状態クラス(BossShieldStageState と、その 4 つの段階)に数値を埋め込まず、数値を外部ファイルで調整できるようにするため。
// また、シールドの見た目(今後作るドームや、時間切れの警告)が、状態クラスを直接知らずに、このデータだけを読めるようにする。
//
// シールドの流れ:
//   Deploy(展開) : ボスの HP が、次のフェーズの境目を切った瞬間に始まる。攻撃を中断して、シールドを張る。この間は、攻撃を受けても何も起きない
//   Hold(維持)   : 制限時間の間、ボスは力を溜める。自機の攻撃は、ボスの HP ではなく、シールドの耐久を減らす。耐久が 0 になれば成功
//   Break(成功)  : シールドが砕ける。ボスはひるみ、少しの間、攻撃しない。そのあと、次のフェーズへ進む
//   Burst(失敗)  : 制限時間が来た。全画面が光る爆発が起きて、自機がダメージを受ける(回避の無敵の間は受けない)。そのあと、次のフェーズへ進む
enum class BossShieldStage {
    None,   // シールドの最中ではない
    Deploy,
    Hold,
    Break,
    Burst,
};

// 外から読める、シールドの今の状態(毎フレーム、状態クラスが更新する)
struct BossShieldView {
    BossShieldStage stage = BossShieldStage::None;
    float hpRatio = 0.0f;       // シールドの耐久の残り(1 = 満タン、0 = 壊れた)
    float timeRatio = 0.0f;     // Hold の残り時間の割合(1 = 始まり、0 = 時間切れ)
    float stageProgress = 0.0f; // いまの段の中の進み具合(0 〜 1)
    bool warning = false;       // 時間切れの直前か(爆発を避ける回避を促す、警告の間)
};

// シールドの数値(調整値)。ボスの種類ごとに、外部ファイル(resources/app/boss/*.json の "shield")で決める。
// 読み込みは BossBalanceCatalog が行い、検証(0 以下の耐久など)もそこで済んでいる。
struct BossShieldParams {
    int shieldHp = 0;                  // シールドの耐久(自機の 1 発が 1 ダメージ)
    float deploySeconds = 0.0f;        // 展開の時間(この間は無敵)
    float timeLimitSeconds = 0.0f;     // 維持の制限時間
    float warningSeconds = 0.0f;       // 時間切れの何秒前から、警告を出すか
    float burstSeconds = 0.0f;         // 失敗の爆発の段の長さ(爆発は、段の始まりに起きる)
    float breakStaggerSeconds = 0.0f;  // 成功のあとの、ボスがひるむ時間(自機の攻撃のチャンス)
    int blastDamage = 0;               // 時間切れの爆発で、自機が受けるダメージ(回避の無敵の間は 0)
};
