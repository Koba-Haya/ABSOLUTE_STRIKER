// 竜巻の頂点シェーダー。格子(u, v)を、層ごとの形(漏斗の筒か、水平な帯の輪)に曲げる。
// 形は、半径 1、高さ -1 から +1 の大きさで作る。
#include "Tornado.hlsli"

struct LayerShape {
    float4 radius; // x = shape、y = bottomRadius、z = topRadius、w = wobble
    float4 height; // x = bottom、y = top、z = tilt、w = 未使用
};

struct TornadoTransform {
    float4x4 WVP;
    float4x4 World;
    float4 timeDissolve; // x = time、y = dissolve
    LayerShape layers[kMaxLayers];
};
ConstantBuffer<TornadoTransform> gTransform : register(b0);

static const float kFlarePower = 1.7f;     // 漏斗の開き方(大きいほど、上のほうで急に開く)
static const float kWobbleWaves = 3.2f;    // 軸のうねりの回数(下から上まで)
static const float kWobbleSpeed = 5.0f;    // うねりが昇る速さ
static const float kWobblePhase = 1.9f;    // 層ごとのうねりのずれ
static const float kDissolveSpread = 0.8f; // 散るときに、外へ広がる割合

VertexShaderOutput main(float2 uv : POSITION0, uint instance : SV_InstanceID) {
    const LayerShape shape = gTransform.layers[instance];
    const float time = gTransform.timeDissolve.x;
    const float spread = 1.0f + gTransform.timeDissolve.y * kDissolveSpread;
    const float angle = uv.x * kTwoPi;
    const float2 around = float2(cos(angle), sin(angle));

    float3 local;
    float3 normal;
    if (shape.radius.x > kShapeBand) {
        // 帯の輪: v は内側から外側。傾きは、角度に合わせて高さをずらす
        const float radius = lerp(shape.radius.y, shape.radius.z, uv.y) * spread;
        const float height = shape.height.x + sin(angle + time * shape.radius.w * kWobbleSpeed + instance) * shape.height.z;
        local = float3(around.x * radius, height, around.y * radius);
        normal = float3(0.0f, 1.0f, 0.0f);
    } else {
        // 漏斗の筒: v は下から上。上ほど開き、軸が昇るようにうねる
        const float radius = lerp(shape.radius.y, shape.radius.z, pow(uv.y, kFlarePower)) * spread;
        const float phase = uv.y * kWobbleWaves - time * kWobbleSpeed + instance * kWobblePhase;
        const float2 sway = float2(sin(phase), cos(phase * 0.8f)) * shape.radius.w * uv.y;
        const float height = lerp(shape.height.x, shape.height.y, uv.y);
        local = float3(around.x * radius + sway.x, height, around.y * radius + sway.y);
        normal = float3(around.x, 0.0f, around.y);
    }

    VertexShaderOutput output;
    output.position = mul(float4(local, 1.0f), gTransform.WVP);
    output.worldPos = mul(float4(local, 1.0f), gTransform.World).xyz;
    output.uv = uv;
    output.normal = normal;
    output.layer = instance;
    return output;
}
