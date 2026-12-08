// 竜巻のピクセルシェーダー。回りながら流れる筋の模様を、画像を使わずに計算して描く。
// 雲の合成のあと(描画先が色だけ)に描くので、シーンの深度をテクスチャとして読み、手前の物(自機や島)の後ろは描かない。
#include "Tornado.hlsli"

struct LayerStyle {
    float4 streak; // x = spin、y = streakRows、z = streakLength、w = streakSlant
    float4 look;   // x = threshold、y = alpha、z = shape、w = 未使用
};

struct TornadoParams {
    float4 darkColor;
    float4 midColor;
    float4 brightColor;
    float4 cameraTime;    // xyz = カメラの位置、w = time
    float4 alphaDissolve; // x = alpha、y = dissolve
    LayerStyle layers[kMaxLayers];
};
ConstantBuffer<TornadoParams> gParams : register(b0);
Texture2D<float> gSceneDepth : register(t0);

static const float kDepthBias = 0.0005f;      // シーンの深度との比較の余裕
static const float kStreakSoftness = 0.14f;   // 筋の縁のやわらかさ
static const float kBrightStart = 0.10f;      // しきい値をこれだけ超えた所を、明るい筋にする
static const float kBrightSoftness = 0.12f;
static const float kDetailScale = 2.1f;       // 2 層目の模様の細かさ
static const float kDetailWeight = 0.35f;
static const float kHazeAlpha = 0.30f;        // 筋の無い所にうっすら残す濃さ(漏斗の芯の厚み)
static const float kEdgeFadeStart = 0.05f;    // 漏斗の輪郭(視線と面が浅い所)を薄くする範囲
static const float kEdgeFadeEnd = 0.45f;
static const float kBottomFade = 0.10f;       // 漏斗の下端と上端を薄くする幅
static const float kTopFade = 0.28f;
static const float kDissolveCut = 0.45f;      // 散るときに、しきい値を上げる量

// 整数の格子点の乱数
float Hash31(int3 p) {
    uint h = uint(p.x) * 374761393u + uint(p.y) * 668265263u + uint(p.z) * 2246822519u;
    h = (h ^ (h >> 13u)) * 1274126177u;
    h ^= h >> 16u;
    return float(h) * (1.0f / 4294967295.0f);
}

// 3 次元の値ノイズ(0 から 1)。円筒の表面の点を 3 次元の位置として引くので、回る向きに継ぎ目が出ない
float Noise3(float3 p) {
    const int3 cell = int3(floor(p));
    const float3 f = frac(p);
    const float3 u = f * f * (3.0f - 2.0f * f);
    const float x00 = lerp(Hash31(cell), Hash31(cell + int3(1, 0, 0)), u.x);
    const float x10 = lerp(Hash31(cell + int3(0, 1, 0)), Hash31(cell + int3(1, 1, 0)), u.x);
    const float x01 = lerp(Hash31(cell + int3(0, 0, 1)), Hash31(cell + int3(1, 0, 1)), u.x);
    const float x11 = lerp(Hash31(cell + int3(0, 1, 1)), Hash31(cell + int3(1, 1, 1)), u.x);
    return lerp(lerp(x00, x10, u.y), lerp(x01, x11, u.y), u.z);
}

float4 main(VertexShaderOutput input) : SV_TARGET {
    const float sceneDepth = gSceneDepth.Load(int3(int2(input.position.xy), 0));
    if (input.position.z > sceneDepth + kDepthBias) {
        discard;
    }

    const LayerStyle style = gParams.layers[input.layer];
    const bool band = style.look.z > kShapeBand;
    const float time = gParams.cameraTime.w;

    // 筋の模様: 回る向きは粗く、縦の向きは細かく引くと、回る向きに長く伸びた筋になる。傾きは、角度に合わせて縦の位置をずらす
    const float angle = (input.uv.x - time * style.streak.x) * kTwoPi;
    const float3 p = float3(cos(angle) * style.streak.z, sin(angle) * style.streak.z,
                            input.uv.y * style.streak.y + sin(angle) * style.streak.w + input.layer * 7.3f);
    const float noise = Noise3(p) * (1.0f - kDetailWeight) + Noise3(p * kDetailScale) * kDetailWeight;

    const float threshold = style.look.x + gParams.alphaDissolve.y * kDissolveCut;
    const float streak = smoothstep(threshold, threshold + kStreakSoftness, noise);
    const float bright = smoothstep(threshold + kBrightStart, threshold + kBrightStart + kBrightSoftness, noise);

    float coverage;
    if (band) {
        // 帯の輪: 幅の中央が濃く、内と外の端は消える
        coverage = streak * sin(input.uv.y * 3.14159265f);
    } else {
        // 漏斗: 輪郭と上下の端をやわらげる。筋の間にも、うっすら厚みを残す
        const float3 viewDir = normalize(gParams.cameraTime.xyz - input.worldPos);
        const float facing = abs(dot(normalize(input.normal), viewDir));
        const float edge = smoothstep(kEdgeFadeStart, kEdgeFadeEnd, facing);
        const float ends = smoothstep(0.0f, kBottomFade, input.uv.y) * smoothstep(0.0f, kTopFade, 1.0f - input.uv.y);
        coverage = saturate(kHazeAlpha * (1.0f - gParams.alphaDissolve.y) + streak) * edge * ends;
    }

    float3 color = lerp(gParams.darkColor.rgb, gParams.midColor.rgb, streak);
    color = lerp(color, gParams.brightColor.rgb, bright);
    const float alpha = coverage * style.look.y * gParams.alphaDissolve.x * (1.0f - gParams.alphaDissolve.y);
    return float4(color, alpha);
}
