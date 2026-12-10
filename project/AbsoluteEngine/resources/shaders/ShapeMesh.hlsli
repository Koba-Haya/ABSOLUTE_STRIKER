// 演出用の形のメッシュ(ShapeMesh: 輪、筒など)の頂点の入出力。C++ の ShapeVertex と並びを合わせること。
// 以前は Ring.hlsli と Cylinder.hlsli に、同じ内容がコピーされていた
struct VertexShaderInput {
    float4 position : POSITION;
    float2 texcoord : TEXCOORD;
    float4 color : COLOR;
};

struct VertexShaderOutput {
    float4 position : SV_POSITION;
    float2 texcoord : TEXCOORD;
    float4 color : COLOR;
};
