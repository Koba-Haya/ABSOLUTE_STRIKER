#ifndef VOLUME_CLOUD_HLSLI
#define VOLUME_CLOUD_HLSLI

// ボリューム雲(3D ノイズ + レイマーチ)。外形は 2 種類(gShapeMode):
//   箱: ワールドに固定した箱の中に、雲を 1 つ浮かべる(箱に内接する楕円体の塊)
//   層: 下面と上面の高さだけで決まる、水平に無限に続く雲の層(雲海。上から見下ろす)。
//       水平はノイズが繰り返す。歩幅は入口の近くを細かくし、遠くは霞へ溶かす。
//
// 仕組み(Horizon Zero Dawn と同じ考え方):
//   1. 視線と外形の範囲(入口 tNear と出口 tFar)を求める。範囲の外の画素は、ここで終わる(軽い)。
//   2. 入口から出口まで、一定の歩幅で進む(レイマーチ)。シーンの深度(物体までの距離)で打ち切るので、
//      物体の手前にある雲だけが、物体に重なる = 雲の中の敵や弾が霞んで見える。
//   3. 各点で雲の濃さ(密度)を 3D ノイズから求める。
//        形(shape): R = Perlin-Worley(大まかな形)。G/B/A の Worley で削って、もこもこした輪郭にする。
//        細かい模様(detail): 3 つの Worley で、さらに細かく削る。
//        箱の縁は薄くして(BoxFade)、箱の形が見えないようにする。
//   4. 光を求める。太陽方向へ少数の点で濃さを調べ(LightOpticalDepth)、ビアの法則で届く光を求める。
//      散乱の向き(位相関数)は Henyey-Greenstein。太陽の方を見ると雲が明るく光る(前方散乱)。
//   5. 視線に沿って、透過率(光がどれだけ通り抜けるか)と、雲が足す光を積算する。
//      出力は「雲の光 + (1 - 透過率)」。ブレンドで、元の画面 * 透過率 + 雲の光 になる(プリマルチプライド)。
//
// 色はリニアで書く(描画先が sRGB のため、ハードウェアが表示用へ変換する)。
//
// 雲は、シーンより低い解像度で描く(VolumeCloud.PS)。深度を縮める(VolumeCloudDepth.PS)のと、
// 元の解像度へ拡大して重ねる(VolumeCloudComposite.PS)のは、別のパス。3 つのパスは VolumeCloudParam.hlsli の定数を共有する。

#include "VolumeCloudParam.hlsli"

Texture3D<float32_t4> gShape : register(t0);   // 形のノイズ(R: Perlin-Worley, G/B/A: Worley)
Texture3D<float32_t4> gDetail : register(t1);  // 細かい模様(R/G/B: Worley)
Texture2D<float32_t> gSceneDistance : register(t2); // カメラから物体までの距離(パス 1 で、低解像度へ縮めた結果)
Texture2D<float32_t> gBlueNoise : register(t3);     // 青色雑音(レイの開始位置を画素ごとにずらす乱数。0〜1 に一様)
SamplerState gWrap : register(s1);             // 線形補間 + 繰り返し(ノイズはタイル可能)

static const uint32_t kMaxSteps = 64u;                 // gSteps の上限(ループを抑える)
static const uint32_t kMaxLightSteps = 8u;             // gLightSteps の上限
static const float32_t kMinDirComponent = 1.0e-6f;     // 視線の成分がこれより小さいときの置き換え(0 割り回避)
static const float32_t kMinRange = 1.0e-4f;            // Remap で割る幅の下限
static const float32_t kMinEdgeFade = 1.0e-3f;
static const float32_t kMinRimPower = 0.01f;           // 縁の光の鋭さの下限(0 乗を避ける)
static const float32_t kDebugSurfaceTransmittance = 0.5f; // 確認用: 雲の表面と見なす透過率
static const float32_t kDebugViewOffThreshold = 0.5f;  // gDebugView はこの値より大きければ確認用の表示(float で受けるので、整数との比較に幅を持たせる)
static const float32_t kDebugViewSurfaceThreshold = 1.5f; // これ以上は「表面の高さ」の表示
static const float32_t kMinDensity = 0.001f;           // これ以下の密度は、光の計算を飛ばす
static const float32_t kOpaqueCutoff = 0.01f;          // 透過率がこれ以下になったら、積算を打ち切る
static const float32_t kLightStepGrowth = 1.5f;        // 太陽方向の歩幅を、1 歩ごとに伸ばす倍率(遠くまで見る)
static const float32_t kFbmWeightA = 0.625f;           // Worley 3 つを fbm にまとめる重み(合計 1)
static const float32_t kFbmWeightB = 0.25f;
static const float32_t kFbmWeightC = 0.125f;
static const float32_t kBackLobeRatio = 0.5f;          // 後ろ向きの散乱の強さ(前向きに対する比)
static const float32_t kForwardWeight = 0.7f;          // 位相関数: 前向きの山の割合(残りは後ろ向き)
static const float32_t kMinPhaseDenominator = 1.0e-3f;
static const float32_t kPhaseExponent = 1.5f;

static const float32_t kShapeModeLayerThreshold = 0.5f; // gShapeMode はこの値より大きければ層(float で受けるので、整数との比較に幅を持たせる)
static const float32_t kLayerMarchTopRatio = 0.8f;     // 層: 視線を進め始める高さ(下面から上面までの割合)。上面近くは、薄くて実際には雲がほぼ無いので、そこを飛ばして、雲の表面に近い所から細かい歩幅で進む
static const float32_t kSeaFillMarchExtra = 0.10f;    // 層: 満たしたとき、視線を進め始める高さを上げる割合(満たすと、雲の面が上へ伸びる)
static const float32_t kMoundSlice = 0.71f;            // 層の起伏: ノイズを引く高さ(ノイズ座標。濃淡と別の値にして、模様を重ねない)
static const float32_t kMoundSecondScale = 2.3f;       // 層の起伏: 2 つ目の細かさ(1 つ目に対する倍率。割り切れない値)
static const float32_t kMoundSecondSlice = 0.29f;
static const float32_t kMoundSecondMix = 0.35f;        // 層の起伏: 2 つ目の混ぜ具合
static const float32_t kMoundLow = 0.30f;              // 層の起伏: 形のノイズ R の値を 0〜1 にならす範囲
static const float32_t kMoundHigh = 0.80f;
static const float32_t kLayerBottomFade = 0.15f;       // 層: 下面から、この高さの割合までで濃くなる(下面は平らに近い)
static const float32_t kLayerStepPower = 2.0f;         // 層: 歩幅の伸び方(大きいほど、入口の近くが細かく、遠くが粗い)
static const float32_t kLayerMaxPathLength = 300.0f;   // 層: 1 本の視線が層の中を進む長さの上限(水平に近い視線は、層の中を長く進むが、それより先は光が尽きていて見えない。歩幅を細かく保つ)
static const float32_t kLayerJitterMin = 0.30f;        // 層: 区間の中でのずらしの範囲(0〜1 全部だと粒が目立つので、中央寄りに狭める。縞と粒の兼ね合い)
static const float32_t kLayerJitterRange = 0.4f;
static const float32_t kLayerEdgeSharpness = 0.5f;     // 層: 雲の縁の急さ(小さいほど急で、輪郭がくっきりする。大きいと、ぼやける)
static const float32_t kLayerEdgeFadeStart = 0.5f;     // 層: 描く距離のこの割合から、雲を薄くして霞へ溶かし始める
static const float32_t3 kLayerHazeColor = float32_t3(0.612f, 0.755f, 1.000f); // 層: 遠くの霞の色(リニア。旧方式の雲海の地平線の色)
// 層は水平に無限に続くので、ノイズのタイルが繰り返して見える(遠くでは縞になる)。次の 2 つで崩す。
//   大きな周期の濃淡: タイルと割り切れない大きさの周期で、雲の量をゆるやかに変える(周期が違う 2 つが重なり、繰り返しが目立たない)
//   遠くの細かさの省略: 遠いほど、1 画素が広い範囲を覆うので、細かい模様を平均へ寄せる(粒や縞になるのを防ぐ)
static const float32_t kLayerCoverageScale = 0.137f;     // 大きな周期の濃淡: 形のノイズの細かさに対する倍率(1 以下の、割り切れない値)
static const float32_t kLayerCoverageSlice = 0.37f;      // 大きな周期の濃淡: ノイズを引く高さ(ノイズ座標)
static const float32_t kLayerCoverageStrength = 0.40f;   // 大きな周期の濃淡: 最も薄い所で、雲の量をどこまで減らすか(割合)
static const float32_t kCoverageLow = 0.55f;             // 形のノイズ R の値を 0〜1 にならす範囲
static const float32_t kCoverageHigh = 0.85f;
static const float32_t kLayerLodStartRatio = 0.35f;      // 細かい模様を省き始める距離(描く距離の上限に対する割合)
static const float32_t kLayerLodEndRatio = 0.90f;        // 細かい模様を完全に省く距離
// 歩幅による細かさの省略: 歩幅 dt を、細かい模様の波長(1 / (noiseScale * detailScale))で割った値 r を見る。
// 標本化定理により、r = 0.5(波長の半分)を超えると、模様を正しく測れず、偽の模様(エイリアシング)がカメラの移動でちらつく。
// r が小さい(歩幅が細かい)うちはそのまま、限界に近づくにつれて省き、限界で完全に平均へ寄せる
static const float32_t kLayerStepLodStart = 0.25f;       // 細かい模様を省き始める r(波長の 1/4)
static const float32_t kLayerStepLodEnd = 0.50f;         // 完全に省く r(波長の 1/2。測れる限界)
// 着地の反応(くぼみと波の縁)。振幅や半径などの調整値は定数バッファ(gImpact*)。ここは形を決める定数
static const float32_t kImpactOnsetSeconds = 0.10f;      // 着地の瞬間に、くぼみと波が立ち上がるまでの秒(一瞬で凹むが、ゼロ秒だと不連続に見える)
static const float32_t kImpactTroughRatio = 0.35f;       // 波の縁の内側にできる谷の深さ(山に対する比)
static const float32_t kImpactPuffRadiusScale = 1.6f;    // 着地点の雲の塊の広がり(くぼみの半径に対する倍率)
static const float32_t kImpactPuffRiseStart = 0.10f;     // 雲の塊が立ち上がり始める着地後の秒
static const float32_t kImpactPuffRiseEnd = 0.60f;       // 立ち上がりきる秒
static const float32_t kImpactBillowScale = 2.5f;        // 波・塊のむらの細かさ(細かい模様に対する倍率)
static const float32_t kImpactBillowWarp = 2.0f;         // 形のノイズでゆがませる量(格子を崩す)
static const float32_t kImpactRotateCos = 0.8660254f;    // 2 つ目の模様の向きの回転(30 度)
static const float32_t kImpactRotateSin = 0.5f;
static const float32_t kImpactBillowSecondScale = 0.63f; // 2 つ目の模様の細かさ(1 つ目に対する倍率。割り切れない値)
static const float32_t kImpactBillowMix = 0.5f;          // 2 つの混ぜ具合
static const float32_t kImpactBillowStrength = 0.65f;    // むらで、雲の湧きを減らす最大の割合
static const float32_t kImpactBillowLow = 0.25f;         // 細かい模様の値を 0〜1 にならす範囲
static const float32_t kImpactBillowHigh = 0.75f;
static const float32_t kImpactFillAmount = 1.5f;         // 波の縁に足す雲の量の倍率(1 で、山の頂上は雲がいっぱいに湧く)
static const float32_t kImpactRingNoiseFreq = 0.12f;     // 波の縁の方向ノイズ: 円周を引く円の半径(ノイズ座標)。R の格子は 1 辺 4 なので、1 周に約 3 つのむら(G は約 6 つ)。大きくすると花びら状に細かくなる
static const float32_t kImpactRingNoiseSlice = 0.53f;    // 波の縁の方向ノイズ: ノイズを引く高さ(ノイズ座標)
static const float32_t kImpactRingArcLow = 0.35f;        // 弧の強さ: 形のノイズ R の値を 0〜1 にならす範囲
static const float32_t kImpactRingArcHigh = 0.75f;
static const float32_t kImpactRingEaseSeconds = 0.7f;    // 広がりの減速の時定数(秒)。到達距離は gImpactRingSpeed * この秒 へ近づく
static const float32_t kImpactRingReachWidths = 5.0f;    // 波の縁の影響が届く範囲(縁の幅に対する倍率。これより外はノイズを引かず、省く)
static const float32_t kImpactTroughOffset = 1.6f;       // 谷の位置(波の縁の幅に対する倍率。山の内側)
static const float32_t kLowFbmMean = 0.476f;           // 形のノイズ G/B/A の fbm の平均(生成したノイズの統計。省いたときの寄せ先)

static const float32_t kMinKnee = 0.05f;                 // ハイライト圧縮の始まりの下限(0 に近いと、全体が潰れる)
static const float32_t kKneeOffThreshold = 0.999f;       // 圧縮の始まりがこの値以上なら、圧縮しない

static const float32_t3 kSunColor = float32_t3(1.00f, 0.93f, 0.80f);
static const float32_t3 kAmbientLow = float32_t3(0.20f, 0.27f, 0.42f);   // 箱の下側の、空からの光
static const float32_t3 kAmbientHigh = float32_t3(0.55f, 0.62f, 0.78f);  // 箱の上側
// 層(雲海)の、空からの光。影の青みを、旧方式の雲海の影の色(表示用 0.46, 0.56, 0.76)に合わせる(暗い灰色にならないように)
static const float32_t3 kLayerAmbientLow = float32_t3(0.20f, 0.30f, 0.56f);   // 層の下側(影)
static const float32_t3 kLayerAmbientHigh = float32_t3(0.62f, 0.72f, 0.92f);  // 層の上側

float32_t Remap(float32_t v, float32_t oldMin, float32_t oldMax, float32_t newMin, float32_t newMax) {
    return newMin + (v - oldMin) / max(oldMax - oldMin, kMinRange) * (newMax - newMin);
}

// 画素ごとの乱数(0〜1)。レイの開始位置をずらして、ステップの段状の縞を細かい粒に変える。
// 青色雑音を、画素の座標で引く(画像より広い範囲は、折り返して繰り返す)。
// 規則的な乱数だと、粒が格子状に並んで、網点のようなドットに見える。青色雑音は、並びに規則性がなく、細かい砂目に見える
float32_t PixelJitter(float32_t2 pixel) {
    uint32_t width;
    uint32_t height;
    gBlueNoise.GetDimensions(width, height);
    return gBlueNoise.Load(int3(int2(pixel) % int2(width, height), 0));
}

// 視線と箱の交差。交差すれば true で、tNear / tFar に入口と出口の距離(カメラから)を返す
bool RayBox(float32_t3 origin, float32_t3 dir, out float32_t tNear, out float32_t tFar) {
    float32_t3 safeDir = select(abs(dir) < kMinDirComponent, float32_t3(kMinDirComponent, kMinDirComponent, kMinDirComponent), dir);
    float32_t3 invDir = 1.0f / safeDir;
    float32_t3 t0 = (gBoxCenter - gBoxHalfSize - origin) * invDir;
    float32_t3 t1 = (gBoxCenter + gBoxHalfSize - origin) * invDir;
    float32_t3 tMin = min(t0, t1);
    float32_t3 tMax = max(t0, t1);
    tNear = max(max(tMin.x, tMin.y), tMin.z);
    tFar = min(min(tMax.x, tMax.y), tMax.z);
    return tFar > max(tNear, 0.0f);
}

bool IsLayer() {
    return gShapeMode > kShapeModeLayerThreshold;
}

// 着地の反応が有効か(強さがあり、着地のあとか)
bool IsImpactActive() {
    return gImpactStrength > 0.0f && gImpactAge >= 0.0f;
}

// 着地による層の上下のずれ(ワールド y。正 = 雲の面が持ち上がる、負 = 凹む)。xz: 水平位置。
// 2 つの成分を足す:
//   くぼみ: 着地点を中心にしたガウス形の凹み。一瞬で凹み(kImpactOnsetSeconds)、gImpactRefillSeconds かけて埋まり戻る
//   波の縁: 着地点から外へ広がるリング状の盛り上がり。山のすぐ内側に浅い谷を伴う(水面の波のように、盛り上がりの後ろが凹む)。
//           gImpactRingFadeSeconds かけて消える。広がりは減速し(ease-out)、半径と強さは向きごとに揺らす(真円にしない)
// 雲の密度を、高さ方向にずらした位置で引くことで(SampleDensity)、雲の面そのものが動いて見える
// fill: 波の縁に沿って湧く雲の量(0〜1)。雲の無い隙間でも、波が立つ場所に雲を足す(隙間の上では、面をずらすだけでは何も見えないため)
float32_t ImpactField(float32_t2 xz, out float32_t fill) {
    fill = 0.0f;
    if (!IsImpactActive()) {
        return 0.0f;
    }
    float32_t r = length(xz - gImpactCenter);
    float32_t onset = smoothstep(0.0f, kImpactOnsetSeconds, gImpactAge);

    // 着地点の雲の塊の立ち上がり(くぼみが、この塊で埋まっていく)
    float32_t puffRise = smoothstep(kImpactPuffRiseStart, kImpactPuffRiseEnd, gImpactAge);

    // くぼみ(塊が立ち上がるにつれて浅くなり、塊に埋まる)
    float32_t refill = 1.0f - smoothstep(0.0f, max(gImpactRefillSeconds, kMinRange), gImpactAge);
    float32_t bowl = r / max(gImpactCraterRadius, kMinRange);
    float32_t crater = -gImpactCraterDepth * exp(-bowl * bowl) * onset * refill * (1.0f - puffRise);

    // 波の縁(くぼみの縁から広がり始める)
    float32_t ringFade = 1.0f - smoothstep(0.0f, max(gImpactRingFadeSeconds, kMinRange), gImpactAge);
    // 広がりの減速(ease-out): 初速は gImpactRingSpeed のまま、指数的に遅くなる。gImpactRingEase で、一定の速さ(0)との間を混ぜる
    float32_t easedTravel = gImpactRingSpeed * kImpactRingEaseSeconds * (1.0f - exp(-gImpactAge / kImpactRingEaseSeconds));
    float32_t ringTravel = lerp(gImpactRingSpeed * gImpactAge, easedTravel, gImpactRingEase);
    float32_t ringRadius = gImpactCraterRadius + ringTravel;

    // 方向ごとのゆらぎ: 着地点から見た向きの単位円を、形のノイズ空間の円周として引く(1 周して継ぎ目なくつながる)。
    //   G: 縁の半径のずれ(少しいびつな形)、R: 縁の強さ(弱い向きは少し薄く、むらのある輪になる)
    // 縁から遠い画素は縁の影響が無いので引かない(層の歩ごとに呼ばれるため、引く回数を抑える)
    float32_t ringGain = 1.0f;
    float32_t reach = gImpactRingWidth * kImpactRingReachWidths + gImpactRingWobble;
    if (ringFade > 0.0f && abs(r - ringRadius) < reach) {
        float32_t2 dir = (xz - gImpactCenter) / max(r, kMinRange);
        float32_t3 ringNoisePos = float32_t3(dir * kImpactRingNoiseFreq + gImpactCenter * gNoiseScale, kImpactRingNoiseSlice);
        float32_t4 ringNoise = gShape.SampleLevel(gWrap, ringNoisePos, 0.0f);
        ringRadius += (ringNoise.g - kLowFbmMean) * 2.0f * gImpactRingWobble;
        ringGain = lerp(1.0f - gImpactRingBreak, 1.0f, smoothstep(kImpactRingArcLow, kImpactRingArcHigh, ringNoise.r));
    }
    float32_t crest = (r - ringRadius) / max(gImpactRingWidth, kMinRange);
    float32_t trough = crest + kImpactTroughOffset;
    float32_t crestProfile = exp(-crest * crest);
    float32_t ring = gImpactRingHeight * (crestProfile - kImpactTroughRatio * exp(-trough * trough)) * onset * ringFade * ringGain;

    // 波の縁に湧く雲 + 着地点に湧き上がる雲の塊(くぼみの上へ、少し遅れて立ち上がり、埋まり戻る間に薄れる)
    float32_t ringFill = crestProfile * onset * ringFade * ringGain;
    float32_t puffRadius = bowl / kImpactPuffRadiusScale;
    float32_t puffFill = exp(-puffRadius * puffRadius) * puffRise * refill;
    fill = saturate(max(ringFill, puffFill) * gImpactStrength * kImpactFillAmount);
    return (crater + ring) * gImpactStrength;
}

float32_t ImpactDisplacement(float32_t2 xz) {
    float32_t fill;
    return ImpactField(xz, fill);
}

// 層を進み始める高さ。着地の波で雲の面が持ち上がるぶん、有効なあいだは上へ広げる
float32_t LayerMarchTop() {
    // 満たしたとき、起伏の山が上へ伸びる。進み始める高さが低いままだと、そこで山の頂が平らに切れる(のっぺりした板に見える)ので、その分を上げる
    float32_t ratio = min(1.0f, kLayerMarchTopRatio + gSeaFill * kSeaFillMarchExtra + 0.5f * gMoundAmplitude);
    float32_t top = gLayerBottom + (gLayerTop - gLayerBottom) * ratio;
    return IsImpactActive() ? top + gImpactRingHeight * gImpactStrength : top;
}

// 視線と層(下面と上面の間)の交差。交差すれば true で、tNear / tFar に入口と出口の距離(カメラから)を返す。
// 水平に近い視線は、層の中にいるときだけ、距離の上限まで続く
bool RaySlab(float32_t3 origin, float32_t3 dir, out float32_t tNear, out float32_t tFar) {
    tNear = 0.0f;
    tFar = gMaxDistance;
    float32_t marchTop = LayerMarchTop();
    if (abs(dir.y) < kMinDirComponent) {
        return origin.y >= gLayerBottom && origin.y <= marchTop;
    }
    float32_t t0 = (gLayerBottom - origin.y) / dir.y;
    float32_t t1 = (marchTop - origin.y) / dir.y;
    tNear = min(t0, t1);
    tFar = max(t0, t1);
    return tFar > max(tNear, 0.0f);
}

// 層の高さ方向の重み(0〜1)。下面から少し上で濃くなり(下面は平らに近い)、上面へ向けて薄くなる(edgeFade の幅)。
// 上面は、ノイズの値で削られる位置が変わるので、起伏のある雲の頂になる
float32_t LayerFade(float32_t3 p) {
    float32_t h = (p.y - gLayerBottom) / max(gLayerTop - gLayerBottom, kMinRange); // 下面 0、上面 1
    if (h <= 0.0f || h >= 1.0f) {
        return 0.0f;
    }
    float32_t rise = smoothstep(0.0f, kLayerBottomFade, h);
    float32_t fall = 1.0f - smoothstep(1.0f - max(gEdgeFade, kMinEdgeFade), 1.0f, h);
    return rise * fall;
}

// 雲の外形の縁へ向けて 1 -> 0 になる値。箱に内接する楕円体を外形にして、その縁を薄くする
// (箱の面や角がそのまま雲の輪郭になると、直方体に見えてしまうため)。
// 楕円体の表面で 0、中心側(縁から edgeFade の幅より内側)で 1。箱の角は、外形の外なので 0
float32_t BoxFade(float32_t3 p) {
    float32_t radius = length((p - gBoxCenter) / gBoxHalfSize); // 楕円体の表面で 1、中心で 0
    return 1.0f - smoothstep(1.0f - max(gEdgeFade, kMinEdgeFade), 1.0f, radius);
}

// ノイズの値から雲の濃さ(0〜1)を作る。雲海の層、箱の雲、地形の雲(CloudObjects.PS)で共通の「形の作り方」。
// shape: 形のノイズの値、noisePos: それを引いた座標、fade: 外形の縁の重み、threshold: 雲になるしきい値、
// fill: 雲の量を押し上げる割合(層の着地の波だけが使う。ほかは 0)
float32_t ShapeDensity(float32_t4 shape, float32_t3 noisePos, float32_t fade, float32_t threshold, float32_t fill, bool useDetail, float32_t lod) {
    // 形: Perlin-Worley の起伏を、細かさの違う Worley の fbm で削る(遠くでは、fbm を平均へ寄せる)
    float32_t lowFbm = shape.g * kFbmWeightA + shape.b * kFbmWeightB + shape.a * kFbmWeightC;
    lowFbm = lerp(lowFbm, kLowFbmMean, lod);
    float32_t base = saturate(Remap(shape.r, lowFbm - 1.0f, 1.0f, 0.0f, 1.0f));
    base = lerp(base, 1.0f, fill); // 着地の波の縁: 雲の量を押し上げる(隙間にも雲が湧く)

    // 縁を薄くしてから、しきい値より小さい所を雲なしにする(縁ほど隙間が増え、塊の輪郭になる)
    float32_t cloud = saturate(Remap(base * fade, threshold, 1.0f, 0.0f, 1.0f));

    if (useDetail && cloud > 0.0f && lod < 1.0f) {
        float32_t3 detail = gDetail.SampleLevel(gWrap, noisePos * gDetailScale, 0.0f).rgb;
        float32_t highFbm = detail.r * kFbmWeightA + detail.g * kFbmWeightB + detail.b * kFbmWeightC;
        cloud = saturate(Remap(cloud, highFbm * gErosion * (1.0f - lod), 1.0f, 0.0f, 1.0f));
    }
    return cloud;
}

// 点 p の雲の濃さ(0〜1)。useDetail: 細かい模様でも削る(光の計算では、軽くするために使わない)。
// lod: 細かさを省く割合(0 = そのまま、1 = 細かい模様を全部省く)。遠くの層で、粒や縞になるのを防ぐ
float32_t SampleDensity(float32_t3 p, bool useDetail, float32_t lod) {
    bool layer = IsLayer();
    // 層: 着地の反応で雲の面がずれているぶん、高さを逆向きにずらして引く(面が上がっていれば、低い位置を引く)。
    // ノイズの座標も同じ高さを使うので、模様は面と一緒に動く
    float32_t3 layerPos = p;
    float32_t impactFill = 0.0f;
    if (layer) {
        layerPos.y -= ImpactField(p.xz, impactFill);
    }
    // 層の上面の起伏: 低い周波数のノイズ(2 つ)で、高さの重みを上下にずらす(山の所は上面が高く、谷の所は低い)
    float32_t3 fadePos = layerPos;
    if (layer && gMoundAmplitude > 0.0f) {
        float32_t2 moundXz = (layerPos.xz - gWindVelocity.xz * gTime) * (gNoiseScale * gMoundScale);
        float32_t mound1 = gShape.SampleLevel(gWrap, float32_t3(moundXz, kMoundSlice), 0.0f).r;
        float32_t mound2 = gShape.SampleLevel(gWrap, float32_t3(moundXz * kMoundSecondScale, kMoundSecondSlice), 0.0f).r;
        float32_t moundUnit = smoothstep(kMoundLow, kMoundHigh, lerp(mound1, mound2, kMoundSecondMix));
        fadePos.y -= (moundUnit - 0.5f) * gMoundAmplitude * (gLayerTop - gLayerBottom);
    }
    float32_t fade = layer ? LayerFade(fadePos) : BoxFade(p);
    if (fade <= 0.0f) {
        return 0.0f;
    }

    // ノイズの座標へ(風で流れる)。箱は中心を基準にして、ノイズが箱に付く。層はワールド座標のまま(水平に繰り返す)
    float32_t3 local = layer ? layerPos : p - gBoxCenter;
    float32_t3 noisePos = (local - gWindVelocity * gTime) * gNoiseScale;
    float32_t4 shape = gShape.SampleLevel(gWrap, noisePos, 0.0f);

    if (layer && impactFill > 0.0f) {
        // 着地の波・雲の塊を、細かい模様でむらにする(なめらかな輪のままだと、作り物に見える。むらの所は、もこもこした塊に砕ける)
        // 同じ細かい模様をそのまま繰り返すと、格子状に並んで見える。向きを回し、形のノイズでゆがませ、細かさの違う 2 つを混ぜて崩す
        float32_t3 billowPos = noisePos * gDetailScale * kImpactBillowScale;
        billowPos += (shape.gba - 0.5f) * kImpactBillowWarp;
        float32_t3 rotatedPos = float32_t3(billowPos.x * kImpactRotateCos - billowPos.z * kImpactRotateSin, billowPos.y,
                                           billowPos.x * kImpactRotateSin + billowPos.z * kImpactRotateCos);
        float32_t billow = lerp(gDetail.SampleLevel(gWrap, billowPos, 0.0f).r, gDetail.SampleLevel(gWrap, rotatedPos * kImpactBillowSecondScale, 0.0f).g,
                                kImpactBillowMix);
        impactFill *= lerp(1.0f - kImpactBillowStrength, 1.0f, smoothstep(kImpactBillowLow, kImpactBillowHigh, billow));
    }

    if (layer) {
        // 大きな周期の濃淡(繰り返し模様を崩す)
        float32_t3 coveragePos = float32_t3((local.xz - gWindVelocity.xz * gTime) * (gNoiseScale * kLayerCoverageScale), kLayerCoverageSlice);
        float32_t coverage = gShape.SampleLevel(gWrap, coveragePos, 0.0f).r;
        // 着地の波・雲の塊(impactFill)の場所は、雲の薄い領域でも雲が湧くよう、濃淡の減りを打ち消す
        float32_t coverageFade = lerp(1.0f - kLayerCoverageStrength, 1.0f, smoothstep(kCoverageLow, kCoverageHigh, coverage));
        // 雲海を常に満たす量(gSeaFill)も、同じく濃淡の減りを打ち消す。着地のむら(impactFill)と違い、むらは掛けない(泡に見えるため)
        // 満たしたときも、大きな周期の濃淡を gSeaFillRelief の割合だけ残す(全部均すと、のっぺりした一枚の面になる)
        fade *= lerp(coverageFade, 1.0f, max(impactFill, gSeaFill * (1.0f - gSeaFillRelief)));
    }

    // 雲海を常に満たす量(層のみ): しきい値を下げて、雲海自身のノイズのまま、雲の領域を広げる(隙間を減らす)
    float32_t threshold = layer ? lerp(gThreshold, min(gSeaFillThreshold, gThreshold), gSeaFill) : gThreshold;
    float32_t cloud = ShapeDensity(shape, noisePos, fade, threshold, impactFill, useDetail, lod);
    if (layer) {
        // 縁を急にして、輪郭と起伏の陰影をくっきりさせる(ゆるい勾配のままだと、全体がぼやけて見える)
        cloud = smoothstep(0.0f, kLayerEdgeSharpness, cloud);
    }
    return cloud;
}

// Henyey-Greenstein 位相関数。等方(g = 0)のとき 1 になるように正規化してある(4π を掛けた形)
float32_t HenyeyGreenstein(float32_t cosTheta, float32_t g) {
    float32_t g2 = g * g;
    return (1.0f - g2) / pow(max(1.0f + g2 - 2.0f * g * cosTheta, kMinPhaseDenominator), kPhaseExponent);
}

// 前向き(太陽の方を見たとき強い)と後ろ向きの 2 つの山を混ぜる
float32_t Phase(float32_t cosTheta) {
    return lerp(HenyeyGreenstein(cosTheta, -gPhaseG * kBackLobeRatio), HenyeyGreenstein(cosTheta, gPhaseG), kForwardWeight);
}

// 点 p から太陽方向へ進み、途中の雲に遮られずに届く光の割合(ビアの法則)
float32_t LightOpticalDepth(float32_t3 p, float32_t lod) {
    uint32_t count = (uint32_t)clamp(gLightSteps, 0.0f, (float32_t)kMaxLightSteps);
    float32_t stepLength = gLightStepLength;
    float32_t opticalDepth = 0.0f;
    [loop]
    for (uint32_t i = 0u; i < count; ++i) {
        p += gSunDirection * stepLength;
        opticalDepth += SampleDensity(p, false, lod) * stepLength;
        stepLength *= kLightStepGrowth;
    }
    return opticalDepth;
}

// 明るい部分だけを、滑らかに圧縮する(ソフトニー)。knee 以下はそのまま、それを超える分を、1 へ向けて有理関数(x / (1 + x))で近づける。
// 指数関数より、1 への近づき方がゆっくりなので、とても明るい所(前方散乱で、太陽の方を見たときなど)でも、明暗の差が残る。
// 光が強いと、足し合わせた光が 1 を超えて、白で潰れる(雲の起伏が見えなくなる)。
// 光を弱める代わりに、明るい所だけを圧縮すれば、暗い所の明るさを保ったまま、白飛びを抑えられる。
float32_t3 CompressHighlights(float32_t3 color) {
    if (gHighlightKnee >= kKneeOffThreshold) {
        return color;
    }
    float32_t knee = max(gHighlightKnee, kMinKnee);
    float32_t range = 1.0f - knee;
    float32_t3 over = max(color - knee, 0.0f) / range; // knee を 0、knee + range を 1 とした値
    float32_t3 compressed = knee + range * (over / (1.0f + over));
    return select(color > knee, compressed, color);
}

struct VolumeCloudResult {
    float32_t3 color;          // 雲が足す光
    float32_t transmittance;   // 雲を通り抜ける光の割合(1 = 雲なし)
};

// 視線に沿って雲を積算する。sceneDistance: カメラから物体までの距離(何もなければ無限遠)、pixel: 画素の座標
VolumeCloudResult MarchVolumeCloud(float32_t3 origin, float32_t3 dir, float32_t sceneDistance, float32_t2 pixel) {
    VolumeCloudResult result;
    result.color = float32_t3(0.0f, 0.0f, 0.0f);
    result.transmittance = 1.0f;

    // 視線が通る範囲(入口と出口)。箱は箱の中、層は下面と上面の間
    bool layer = IsLayer();
    float32_t tNear;
    float32_t tFar;
    bool hit = layer ? RaySlab(origin, dir, tNear, tFar) : RayBox(origin, dir, tNear, tFar);
    if (!hit) {
        return result;
    }
    tNear = max(tNear, 0.0f);
    tFar = min(tFar, sceneDistance); // 物体の向こう側の雲は見えない
    if (layer) {
        tFar = min(tFar, gMaxDistance); // 層は、描く距離の上限で打ち切る(その先は霞)
        tFar = min(tFar, tNear + kLayerMaxPathLength);
    }
    if (tFar <= tNear) {
        return result;
    }

    // 歩幅の配分: 箱は等間隔。層は、入口の近くを細かく、遠くを粗くする(上から見ると、光が近くで尽きるため。
    // 区間を u = 0〜1 に分け、位置を u の累乗で決める)。各区間の中で、画素ごとにずらして縞を粒に変える
    float32_t steps = clamp(gSteps, 1.0f, (float32_t)kMaxSteps);
    float32_t stepPower = layer ? kLayerStepPower : 1.0f;
    float32_t jitter = PixelJitter(pixel);
    float32_t marchLength = tFar - tNear;
    float32_t phase = Phase(dot(dir, gSunDirection));
    float32_t surfaceHeight = 0.0f; // 確認用: 透過率が半分を切った(雲の表面に達した)点の高さの割合(0〜1)。届かなければ 0
    bool surfaceFound = false;

    [loop]
    for (float32_t i = 0.0f; i < steps; i += 1.0f) {
        float32_t tStart = tNear + marchLength * pow(i / steps, stepPower);
        float32_t tEnd = tNear + marchLength * pow((i + 1.0f) / steps, stepPower);
        float32_t dt = tEnd - tStart;
        float32_t t = lerp(tStart, tEnd, layer ? kLayerJitterMin + jitter * kLayerJitterRange : jitter);

        float32_t3 p = origin + dir * t;
        // 遠いほど細かい模様を省く(層のみ)
        // 距離による省略と、歩幅による省略(歩幅が細かい模様の波長に対して粗いほど省く)の、強いほうを使う
        float32_t lod = 0.0f;
        if (layer) {
            float32_t distanceLod = smoothstep(kLayerLodStartRatio * gMaxDistance, kLayerLodEndRatio * gMaxDistance, t);
            float32_t stepToWavelength = dt * gNoiseScale * gDetailScale; // 歩幅 / 細かい模様の波長
            float32_t stepLod = smoothstep(kLayerStepLodStart, kLayerStepLodEnd, stepToWavelength);
            lod = max(distanceLod, stepLod);
        }
        float32_t density = SampleDensity(p, true, lod);
        if (layer) {
            // 描く距離の端へ向けて薄くする(境目を消す)
            density *= 1.0f - smoothstep(kLayerEdgeFadeStart * gMaxDistance, gMaxDistance, t);
        }
        if (density > kMinDensity) {
            float32_t stepTransmittance = exp(-density * gExtinction * dt);

            // 光: 太陽(遮られずに届く分 * 位相)と、空からの光(上ほど明るい)
            // 層は、着地でずれた面に合わせた高さで見る(凹んだ底も、面として明るく照らす)
            float32_t layerHeight = p.y - (layer ? ImpactDisplacement(p.xz) : 0.0f);
            float32_t heightRatio = layer ? saturate((layerHeight - gLayerBottom) / max(gLayerTop - gLayerBottom, kMinRange))
                                          : saturate(0.5f + (p.y - gBoxCenter.y) / (2.0f * gBoxHalfSize.y));
            // 影の持ち上げ: 下側(影)にも、上側の明るい光が回るようにする(大きいほど、影が浅くなる)
            float32_t lift = saturate(heightRatio + gShadowLift * (1.0f - heightRatio));
            float32_t3 ambient = (layer ? lerp(kLayerAmbientLow, kLayerAmbientHigh, lift) : lerp(kAmbientLow, kAmbientHigh, lift)) * gAmbientIntensity;
            float32_t lightDepth = LightOpticalDepth(p, lod) * gExtinction;
            float32_t3 sun = kSunColor * gSunIntensity * exp(-lightDepth) * phase;
            float32_t3 scatter = ambient + sun;
            if (layer) {
                // 縁の光: 太陽側へ抜ける光の深さを、浅く見積もる(消光を rimWidth 倍にする)。太陽側が薄い所ほど明るくなり、
                // 塊の縁や盛り上がりの肩が浮く。厚い雲の中(奥)は、ほぼ 0 になる
                scatter += kSunColor * gSunIntensity * gRimStrength * pow(exp(-lightDepth * gRimWidth), max(gRimPower, kMinRimPower));
            }
            if (layer) {
                // 遠いほど、地平線の色へ溶かす(空気遠近)
                scatter = lerp(scatter, kLayerHazeColor, 1.0f - exp(-t * gFogDensity));
            }

            // この歩幅で雲が足す光は、(1 - 歩幅の透過率) に比例する。手前の雲を通り抜けた分だけ届く
            result.color += result.transmittance * (1.0f - stepTransmittance) * scatter;
            result.transmittance *= stepTransmittance;
            if (!surfaceFound && result.transmittance < kDebugSurfaceTransmittance) {
                surfaceFound = true;
                surfaceHeight = layer ? heightRatio : 0.0f;
            }
            if (result.transmittance < kOpaqueCutoff) {
                break;
            }
        }
    }
    result.color = CompressHighlights(result.color);
    if (layer && gDebugView > kDebugViewOffThreshold) {
        // 確認用: 照明なしの灰色で、雲の厚み、または表面の高さを見せる(雲のある所は不透明にして、空を隠す)
        float32_t value = gDebugView < kDebugViewSurfaceThreshold ? 1.0f - result.transmittance : surfaceHeight;
        result.color = float32_t3(value, value, value);
        result.transmittance = 0.0f;
    }
    return result;
}

#endif
