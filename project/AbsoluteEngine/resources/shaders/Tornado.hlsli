// 竜巻(TornadoMesh)の頂点シェーダーとピクセルシェーダーが共有する定義。

static const uint kMaxLayers = 8;          // TornadoMesh.h の kMaxLayers と同じ値にすること
static const float kShapeBand = 0.5f;      // shape がこれより大きければ、水平な帯の輪(それ以外は漏斗の筒)
static const float kTwoPi = 6.2831853f;

struct VertexShaderOutput {
    float4 position : SV_POSITION;
    float3 worldPos : TEXCOORD0;
    float2 uv : TEXCOORD1;                       // x = 回る向き(0 から 1)、y = 高さや幅の向き(0 から 1)
    float3 normal : TEXCOORD2;                   // 面の向き(ワールド。拡大は同じ倍率なので、そのまま使える)
    nointerpolation uint layer : TEXCOORD3;
};
