#include "ShapeMesh.h"
#include "Method.h"

namespace {
// 見た目の初期値: 白(頂点の色とテクスチャを、そのまま出す)
constexpr Vector4 kDefaultColor = {1.0f, 1.0f, 1.0f, 1.0f};
// ライティングは使わない(演出の形は、光を受けない)
constexpr int kLightingDisabled = 0;
} // namespace

bool ShapeMesh::Initialize(ID3D12Device *device, const ShapeMeshData &data) {
  if (!device) return false;
  if (!transform_.Initialize(device) || !material_.Initialize(device)) {
    return false;
  }
  SetMaterial(kDefaultColor, MakeIdentity4x4());
  return Rebuild(device, data);
}

bool ShapeMesh::Rebuild(ID3D12Device *device, const ShapeMeshData &data) {
  return mesh_.Upload(device, data.vertices, data.indices);
}

void ShapeMesh::SetTransform(const Matrix4x4 &world, const Matrix4x4 &view, const Matrix4x4 &proj) {
  TransformCB *cb = transform_.Get();
  if (!cb) return;
  cb->World = world;
  cb->WVP = Multiply(Multiply(world, view), proj);
}

void ShapeMesh::SetMaterial(const Vector4 &color, const Matrix4x4 &uvTransform, float alphaReference) {
  MaterialCB *cb = material_.Get();
  if (!cb) return;
  cb->color = color;
  cb->enableLighting = kLightingDisabled;
  cb->alphaReference = alphaReference;
  cb->pad0 = 0.0f;
  cb->uvTransform = uvTransform;
}
