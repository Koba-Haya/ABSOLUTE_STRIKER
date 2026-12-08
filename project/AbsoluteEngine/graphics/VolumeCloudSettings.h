#pragma once
#include "Method.h"
#include <cstdint>

// ボリューム雲(ワールドに固定した箱 1 つ)の見た目のパラメータ。
// 描画(Renderer::AddVolumeCloud / VolumeCloud.PS.hlsl)とデバッグ UI(VolumeCloudDebugUi)の両方が参照するデータだけの構造体。
// 描画の仕組み(3D ノイズ + レイマーチ)は shaders/VolumeCloud.hlsli を参照。
constexpr int32_t kVolumeCloudMinResolutionDivisor = 1;
constexpr int32_t kVolumeCloudMaxResolutionDivisor = 4;

// 外形の種類
enum class VolumeCloudShape : int32_t {
  Box = 0,   // ワールドに固定した箱(に内接する楕円体の塊)
  Layer = 1, // 水平に無限に続く層(雲海。下面と上面の高さで決まる)
};

// 層の雲への「着地の反応」(物体が雲の面に落ちたときの、くぼみと、外へ広がる波の縁)。
// 層のシェーダー(VolumeCloud.hlsli の ImpactDisplacement)が、密度を引く高さをずらして表現する。strength が 0 なら何も起きない。
// 時間と位置は、これを管理する側(Application の CloudImpact)が毎フレーム書く。
struct VolumeCloudImpact {
  float strength = 0.0f;         // 反応の強さ(0 = 無効)
  float centerX = 0.0f;          // 着地点のワールド座標
  float centerZ = 0.0f;
  float age = 0.0f;              // 着地からの経過秒
  float craterRadius = 3.5f;     // くぼみの半径(ユニット)
  float craterDepth = 7.0f;      // くぼみの深さ(雲の面を押し下げる量。層の厚みは 20)
  float ringWidth = 2.4f;        // 波の縁の幅
  float ringHeight = 3.5f;       // 波の縁の盛り上がり
  float ringSpeed = 5.0f;        // 波の縁が外へ広がる速さ(ユニット / 秒)
  float refillSeconds = 2.5f;    // くぼみが埋まり戻るまでの秒
  float ringFadeSeconds = 2.2f;  // 波の縁が消えるまでの秒
  float ringEase = 1.0f;         // 波の縁の広がりの減速の度合い(0 = 一定の速さ、1 = だんだん遅くなる。初速は ringSpeed)
  float ringWobble = 0.7f;       // 波の縁の半径を形のノイズで揺らす量(ユニット。0 でゆらぎなし)
  float ringBreak = 0.35f;       // 波の縁の方向ごとの強さのむら(0 = 全周が同じ。大きいほどむらが強い)
  // 雲海を常に満たす(プレイの最初から、隙間の少ない雲海にする)。雲海自身のノイズを使い、濃淡の減りの打ち消しと、
  // しきい値の引き下げで、雲の領域を広げる(着地のむらは掛けない)
  float seaFill = 0.7f;          // 満たす量(0〜1。0 = 隙間のある雲海、1 = しきい値が seaFillThreshold まで下がる)
  float seaFillThreshold = 0.45f; // 満たしきったときの、雲になるしきい値(雲海の threshold より小さいとき有効)
  float seaFillRelief = 0.4f;    // 満たしたとき、大きな周期の濃淡(盛り上がり)を残す割合(0 = 全部均す、1 = 満たさない場合と同じ)
};

// 地形の雲の縁の見せ方の種類
enum class CloudEdgeStyle : int32_t {
  None = 0,          // 縁の処理なし
  DarkRim = 1,       // 縁を濃い色にする
  SharpLightRim = 2, // 薄い部分の幅を狭くして、縁を光らせる
};

// 地形の雲の縁の見せ方(輪郭と、晴らした穴の縁の両方に効く)。
// 縁の色は、重ねるパス(VolumeCloudComposite.PS)で、周りより雲が濃い画素を縁とみなして付ける。
// 強さを方式ごとに分けて持つのは、方式を切り替えて比べても、それぞれの調整値が残るようにするため
struct CloudEdgeLook {
  CloudEdgeStyle style = CloudEdgeStyle::None;
  float rimWidth = 24.0f;     // 縁の幅(画面の画素)
  float darkStrength = 0.9f;  // 濃い縁の強さ(0 から 1。DarkRim)
  float lightStrength = 0.6f; // 光る縁の強さ(0 から 1。SharpLightRim)
  float hardness = 1.0f;      // 薄い部分の幅を狭くする度合い(0 = そのまま、1 = 最も狭い。SharpLightRim)
};

// 地形の雲の模様の動き方の種類(雲海は横に流れるので、違う動きにすると見分けやすい)
enum class CloudMotionStyle : int32_t {
  Drift = 0, // 風で横に流れる(雲海と同じ)
  Boil = 1,  // 下から上へ湧き上がる
  Swirl = 2, // 縦の軸の周りに渦を巻く
};

// 地形の雲の模様の動き。雲の位置と、開けた穴は動かない
struct CloudMotion {
  CloudMotionStyle style = CloudMotionStyle::Boil;
  float speed = 2.0f; // 模様が動く速さ(ユニット / 秒。Swirl は雲の外周の速さ。Drift は wind を使うので無関係)
};

struct VolumeCloudSettings {
  bool enabled = true;
  VolumeCloudShape shape = VolumeCloudShape::Box;

  // --- 箱(ワールド座標) ---
  // 既定は、ゲームのレール(x = 0, y = 0 で、z 方向へまっすぐ進む)の途中に置いた箱。カメラはこの中を通り抜ける
  Vector3 center{0.0f, -2.8f, 267.0f};
  Vector3 halfSize{40.0f, 16.0f, 45.0f}; // 中心から面までの距離(ユニット)

  // --- 層(shape が Layer のとき。箱の位置と大きさは使わない) ---
  float layerBottom = -44.0f; // 下面の高さ(ワールド y)。既定は旧方式の雲海(平均 y = -35.5、厚み 9)に合わせた値
  float layerTop = -24.0f;  // 上面の高さ(旧方式の雲海の起伏の最大に合わせた値)
  float maxDistance = 1000.0f; // 描く距離の上限(カメラから。ゲームカメラの遠方クリップと同じ。その先は霞)
  float fogDensity = 0.0014f;  // 距離に対する霞の強さ(大きいほど、遠くの雲が早く霞に溶ける。小さいと、描く距離の端で雲が急に途切れて見える)

  // --- 形 ---
  float noiseScale = 0.05f; // 形のノイズの細かさ(1 ユニットあたりのタイル数。0.05 なら 20 ユニットで 1 周期)
  float detailScale = 2.0f; // 細かい模様の倍率(形のノイズに対する比)
  float threshold = 0.75f;  // 雲になるしきい値(大きいほど隙間が増える)
  float edgeFade = 0.60f;   // 外形(箱に内接する楕円体)の縁を薄くする幅(0〜1)
  float erosion = 0.50f;    // 細かい模様で削る強さ
  Vector3 wind{2.0f, 0.0f, 0.0f}; // ノイズが流れる速さ(ユニット / 秒)

  // --- 光と濃さ ---
  float density = 0.06f;          // 消光係数(大きいほど濃く、向こうが見えなくなる)
  float sunIntensity = 0.7f;      // 太陽の光の強さ
  float ambientIntensity = 0.7f;  // 空からの光の強さ
  float phaseG = 0.55f;           // 前方散乱の強さ(0〜1)
  float highlightKnee = 0.75f;    // 明るい部分の圧縮を始める値(0〜1)。光が強くても、これを超える分は 1 へ滑らかに圧縮されて、白飛びが減る。1 で圧縮なし
  float shadowLift = 0.15f;       // 影の持ち上げ(0〜1)。大きいほど、影の部分に空からの明るい光が回り、影が浅くなる
  // 上面の起伏(層のみ): 低い周波数のノイズで、雲の上面の高さを持ち上げ・下げして、盛り上がりと谷を作る(満たした雲海が、平らな板に見えるのを防ぐ)
  float moundAmplitude = 0.30f;   // 起伏の大きさ(層の厚みに対する割合。山と谷の差)。0 で平ら
  float moundScale = 0.60f;       // 起伏の細かさ(形のノイズの細かさに対する倍率。大きいほど、小さな盛り上がり)
  // 縁の光(層のみ): 太陽側へ光が抜けやすい薄い所(塊の縁、盛り上がりの肩)を明るくして、起伏の輪郭を立たせる
  float rimStrength = 0.8f;       // 縁の光の強さ(0 で無効)
  float rimWidth = 0.12f;         // 縁の光が届く深さ(消光に掛ける倍率。小さいほど、雲の奥まで届く)
  float rimPower = 1.5f;          // 縁の光の鋭さ(大きいほど、縁の薄い所だけが光る)
  // 確認用の表示(層のみ)。起伏が本当にあるのか、光の当たり方だけの問題かを見分ける
  int32_t debugView = 0;          // 0 = 通常、1 = 光の厚み(1 - 透過率。照明なし)、2 = 雲の表面の高さ(明るいほど高い。照明なし)

  // --- 縁の見せ方と、模様の動き(地形の雲のみ) ---
  CloudEdgeLook edge;
  CloudMotion motion;

  // --- 着地の反応(層のみ) ---
  VolumeCloudImpact impact;

  // --- 負荷 ---
  // 雲を描く解像度の分母。1 = シーンと同じ、2 = 縦横半分(負荷は約 1/4)、4 = 縦横 1/4。
  // 雲はぼやけた形が多いので、半分でも目立ちにくい。拡大のときに、深度を見て物体の縁へのにじみを抑える
  int32_t resolutionDivisor = 2;
  int32_t steps = 32;             // 視線のステップ数(多いほど重く、きれい)
  int32_t lightSteps = 4;         // 太陽方向のステップ数
  float lightStepLength = 8.0f;   // 太陽方向の 1 歩目の長さ(ユニット)
};

// 地形の雲(CloudVolume。晴らせる雲)の、全部の雲で共通の見た目の既定の設定を作る。
// 濃くはっきりしたかたまりにする(背景の雲海と区別でき、晴らした所が分かるように)。濃くするだけだと
// なめらかな卵形になるので、しきい値と削りを強くして、もこもこさせる(調整 UI で詰める)
inline VolumeCloudSettings MakeCloudObjectSettings() {
  VolumeCloudSettings s;
  s.noiseScale = 0.099f;
  s.threshold = 0.67f;
  s.erosion = 0.76f;
  s.density = 0.75f;
  s.edgeFade = 0.33f;
  s.ambientIntensity = 0.97f;
  s.sunIntensity = 0.40f;
  // 縁: 薄い部分を少し狭くして、細い光の縁を付ける
  s.edge.style = CloudEdgeStyle::SharpLightRim;
  s.edge.rimWidth = 10.0f;
  s.edge.lightStrength = 0.35f;
  s.edge.hardness = 0.30f;
  return s;
}

// 雲海(下に広がる雲の層)の既定の設定を作る。箱の雲と同じ構造体を、層の外形で使う。
// 値は、旧方式の雲海に見た目を寄せるための出発点(調整 UI で詰める)
inline VolumeCloudSettings MakeSeaLayerSettings() {
  VolumeCloudSettings s;
  s.shape = VolumeCloudShape::Layer;
  s.noiseScale = 0.0130f; // 約 77 ユニットで 1 周期(大きな山にする。大きな周期の濃淡を別に重ねて、繰り返しを崩している)
  s.detailScale = 3.7f;
  s.threshold = 0.74f;
  s.edgeFade = 0.35f; // 上面側の薄くなる幅。広いと、上面近くが透けて、水平に近い視線で雲が見えなくなる
  s.erosion = 0.60f;
  s.density = 0.4f;     // 上から見ると、表面近くで光が尽きる濃さ
  s.sunIntensity = 0.75f;
  s.ambientIntensity = 0.75f; // 影の側を暗く保つ(起伏の陰影が見えるように、空からの光を控える)
  s.shadowLift = 0.05f;
  s.resolutionDivisor = 2;
  s.steps = 32;
  s.lightSteps = 4;
  s.lightStepLength = 5.0f; // 盛り上がり(高さ数ユニット)の影を拾えるよう、最初の歩幅を短くする(合計は約 40 ユニット)
  return s;
}
