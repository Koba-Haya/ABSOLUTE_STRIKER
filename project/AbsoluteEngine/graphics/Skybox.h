#pragma once
#include "Method.h"
#include <memory>
#include <string>
#include <vector>
#include <d3d12.h>

#include "GpuConstantBuffer.h"
#include "GpuMesh.h"

// 前方宣言
class TextureResource;

class Skybox {
public:
  // 頂点構造体
  struct Vertex {
    Vector4 position;
  };

  // 定数バッファ用構造体（実装側で使用するため定義を戻す）
  struct MaterialCB {
    Vector4 color{1.0f, 1.0f, 1.0f, 1.0f};
  };
  struct TransformCB {
    Matrix4x4 WVP = MakeIdentity4x4();
    Matrix4x4 World = MakeIdentity4x4();
    Matrix4x4 WorldInverseTranspose = MakeIdentity4x4();
  };

  bool Initialize(const std::string &texturePath);
  // 引数をGameSceneでの呼び出しに合わせて修正（scaleを追加）
  void Update(const Matrix4x4 &view, const Matrix4x4 &proj,
              const Vector3 &camPos, const Vector3 &scale = {1, 1, 1});
  void Draw();

  // Rendererが描画に使うアクセサ(メッシュは、パイプラインと定数バッファを設定したあとに Draw で描く)
  const GpuMesh &GetMesh() const { return mesh_; }
  D3D12_GPU_VIRTUAL_ADDRESS GetMaterialCBAddress() const { return material_.GetGpuAddress(); }
  D3D12_GPU_VIRTUAL_ADDRESS GetTransformCBAddress() const { return transform_.GetGpuAddress(); }
  std::shared_ptr<TextureResource> GetTexture() const { return texture_; }

  void SetColor(const Vector4 &color);

private:
  static void CreateVertices_(std::vector<Vertex> &vertices,
                              std::vector<uint32_t> &indices);

private:
  GpuMesh mesh_;                             // 立方体のメッシュ(カメラを囲む箱)
  GpuConstantBuffer<MaterialCB> material_;   // 色
  GpuConstantBuffer<TransformCB> transform_; // 変換(カメラの位置へ置く)
  std::shared_ptr<TextureResource> texture_;
};
