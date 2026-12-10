#pragma once
#include <cstddef>
#include <cstdint>
#include <d3d12.h>
#include <vector>

#include "GpuConstantBuffer.h"
#include "GpuMesh.h"
#include "Matrix.h"
#include "Vector.h"

/// 形のメッシュの頂点(位置、UV、色)。シェーダ ShapeMesh.hlsli の VertexShaderInput と並びを合わせること
struct ShapeVertex {
  Vector4 position;
  Vector2 texcoord;
  Vector4 color;
};

/// 形のメッシュの中身(頂点と、三角形のリストのインデックス)。形を作る関数(MeshShapes)が作り、ShapeMesh へ渡す
struct ShapeMeshData {
  std::vector<ShapeVertex> vertices;
  std::vector<uint32_t> indices;
};

/// 形のメッシュを描くときの、面の描き方。形と独立に選べる(同じ輪を、両面でも、表だけでも描ける)。
/// 並びは Renderer のパイプラインの表の添え字になる。種類を足すときは、Renderer の表(kShapeCullModes)にも足す
enum class ShapeCull {
  TwoSided,  // 表も裏も描く(板のような、裏から見えてもよい形)
  FrontOnly, // 表だけ描く(筒のように、奥の面を描かない形)
};
inline constexpr std::size_t kShapeCullCount = static_cast<std::size_t>(ShapeCull::FrontOnly) + 1;

/// <summary>
/// 演出用の形のメッシュ(輪、筒など)。GPU のメッシュ(GpuMesh)と、変換と見た目の定数バッファを持つ。
///
/// 分けた理由: 以前は、形ごとに Ring / Cylinder のクラスがあり、バッファ、定数バッファ、描画、シェーダ、パイプライン、
/// Renderer の描画関数まで、形ごとにコピーされていた。形の違いは「最初に作る頂点のデータ」だけなので、形は関数(MeshShapes)で
/// 作るデータにし、このクラスは形を知らない共通の入れ物にした。新しい形を足すときは、形を作る関数を 1 つ足すだけで済む。
///
/// 使い方: Initialize(形のデータ)-> 毎フレーム SetTransform / SetMaterial -> Renderer::DrawShapeMesh で描く。
///         形そのものを変えたいとき(拡大では表せない変化)だけ、Rebuild で作り直す。
/// </summary>
class ShapeMesh {
public:
  /// 形のデータを GPU へ置き、変換と見た目の定数バッファを作る。見た目は、白、UV そのまま、捨てるしきい値 0 で始める
  bool Initialize(ID3D12Device *device, const ShapeMeshData &data);
  /// 形のデータを置き直す(バッファは、入りきるなら使い回す)
  bool Rebuild(ID3D12Device *device, const ShapeMeshData &data);

  /// 変換の定数バッファを書く。world: ワールド行列、view / proj: カメラの行列
  void SetTransform(const Matrix4x4 &world, const Matrix4x4 &view, const Matrix4x4 &proj);
  /// <summary>見た目の定数バッファを書く</summary>
  /// <param name="color">頂点の色とテクスチャに掛ける色</param>
  /// <param name="uvTransform">UV に掛ける行列(テクスチャの繰り返しなど)</param>
  /// <param name="alphaReference">この値以下の不透明度の画素を捨てる(0 なら、透明な画素だけ捨てる)</param>
  void SetMaterial(const Vector4 &color, const Matrix4x4 &uvTransform, float alphaReference = 0.0f);

  /// 頂点とインデックスを設定して描く(パイプラインと定数バッファの設定は、Renderer::DrawShapeMesh が行う)
  void Draw(ID3D12GraphicsCommandList *cmdList) const { mesh_.Draw(cmdList); }

  bool IsReady() const { return mesh_.IsReady() && transform_.IsReady() && material_.IsReady(); }
  D3D12_GPU_VIRTUAL_ADDRESS GetTransformCBAddress() const { return transform_.GetGpuAddress(); }
  D3D12_GPU_VIRTUAL_ADDRESS GetMaterialCBAddress() const { return material_.GetGpuAddress(); }

private:
  // 変換の定数バッファ(ShapeMesh.VS.hlsl の TransformationMatrix と並びを合わせる)
  struct TransformCB {
    Matrix4x4 WVP;
    Matrix4x4 World;
  };
  // 見た目の定数バッファ(ShapeMesh.PS.hlsl の Material と並びを合わせる)
  struct MaterialCB {
    Vector4 color;
    int enableLighting;
    float alphaReference;
    float pad0;
    Matrix4x4 uvTransform;
  };

  GpuMesh mesh_;
  GpuConstantBuffer<TransformCB> transform_;
  GpuConstantBuffer<MaterialCB> material_;
};
