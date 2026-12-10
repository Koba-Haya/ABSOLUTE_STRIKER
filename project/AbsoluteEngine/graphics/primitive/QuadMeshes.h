#pragma once
#include <cstdint>

#include "SpriteVertex.h"
#include "Vector.h"

/// <summary>
/// エンジンで共通に使う、板(正方形のポリゴン 1 枚)の頂点とインデックスのデータ。GPU を知らない(データだけ)。
/// 分けた理由: 同じ形の板が、ArcRing、ShaderQuad、SpriteResource、ParticleManager、GPUParticleManager に、
/// それぞれコピーして書かれていた。板の形を 1 か所で決め、GPU のバッファは StandardMeshes(共有)や、各部品の GpuMesh が作る。
/// 板の種類ごとに、頂点の形(シェーダの入力)が違うので、種類ごとに頂点の型を持つ。
/// </summary>
namespace QuadMeshes {

/// 板 1 枚の頂点の数と、インデックスの数(三角形 2 つ)
inline constexpr uint32_t kVertexCount = 4;
inline constexpr uint32_t kIndexCount = 6;

/// ビルボードの板の頂点(ArcRing.VS.hlsl の入力)。位置と、板の中心を原点とした -1 〜 +1 の座標
struct BillboardVertex {
  Vector4 position;
  Vector2 texcoord;
};

/// パーティクルの板の頂点(パーティクルのシェーダの入力)。中心を原点とした -0.5 〜 +0.5 の位置と UV
struct ParticleVertex {
  float px, py, pz;
  float u, v;
};

/// ビルボードの板: XY 平面の -1 〜 +1 の正方形(ピクセルシェーダーが、板の上の絵を計算する。裏から見ても描くので、向きは気にしない)
inline constexpr BillboardVertex kBillboardVertices[kVertexCount] = {
    {{-1.0f, 1.0f, 0.0f, 1.0f}, {-1.0f, 1.0f}},
    {{1.0f, 1.0f, 0.0f, 1.0f}, {1.0f, 1.0f}},
    {{-1.0f, -1.0f, 0.0f, 1.0f}, {-1.0f, -1.0f}},
    {{1.0f, -1.0f, 0.0f, 1.0f}, {1.0f, -1.0f}},
};
inline constexpr uint32_t kBillboardIndices[kIndexCount] = {0, 1, 2, 2, 1, 3};

/// スプライトの板: 左上を原点とした 0 〜 1 の正方形(スプライトのワールド行列で、位置と大きさを決める)
inline constexpr SpriteVertex kSpriteVertices[kVertexCount] = {
    {{0.0f, 1.0f, 0.0f}, {0.0f, 1.0f}},
    {{0.0f, 0.0f, 0.0f}, {0.0f, 0.0f}},
    {{1.0f, 1.0f, 0.0f}, {1.0f, 1.0f}},
    {{1.0f, 0.0f, 0.0f}, {1.0f, 0.0f}},
};
inline constexpr uint16_t kSpriteIndices[kIndexCount] = {0, 1, 2, 2, 1, 3};

/// パーティクルの板: 中心を原点とした -0.5 〜 +0.5 の正方形(1 粒ごとの大きさは、インスタンスのデータで決める)
inline constexpr ParticleVertex kParticleVertices[kVertexCount] = {
    {-0.5f, 0.5f, 0.0f, 0.0f, 0.0f},
    {0.5f, 0.5f, 0.0f, 1.0f, 0.0f},
    {-0.5f, -0.5f, 0.0f, 0.0f, 1.0f},
    {0.5f, -0.5f, 0.0f, 1.0f, 1.0f},
};
inline constexpr uint16_t kParticleIndices[kIndexCount] = {0, 1, 2, 2, 1, 3};

} // namespace QuadMeshes
