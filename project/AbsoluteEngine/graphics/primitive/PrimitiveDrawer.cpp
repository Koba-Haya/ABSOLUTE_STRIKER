#include "PrimitiveDrawer.h"
#include "GpuUploadArray.h"
#include "DirectXCommon.h"
#include <d3d12.h>
#include <wrl.h>

// using Microsoft::WRL::ComPtr; // ← これを削除して、衝突を回避します

struct PrimitiveDrawer::Impl {
  DirectXCommon *dx = nullptr;
  // 線の頂点(作成時から Map したまま。後片付けは部品に任せる)
  GpuUploadArray<PrimitiveVertex> vertexBuffer;
  D3D12_VERTEX_BUFFER_VIEW vbView{};

  std::vector<PrimitiveVertex> vertices;
  uint32_t maxVertices = 0;
};

PrimitiveDrawer::PrimitiveDrawer() : pImpl_(std::make_unique<Impl>()) {}

// Impl の中身が見えるここで定義する(unique_ptr<Impl> の解放には、型の中身が要るため)
PrimitiveDrawer::~PrimitiveDrawer() = default;

void PrimitiveDrawer::Initialize(DirectXCommon *dx, uint32_t maxVertices) {
  pImpl_->dx = dx;
  pImpl_->maxVertices = maxVertices;
  pImpl_->vertices.reserve(maxVertices);

  pImpl_->vertexBuffer.Initialize(dx->GetDevice(), maxVertices); // 作れなかったときは、Draw が何も描かない

  pImpl_->vbView.BufferLocation = pImpl_->vertexBuffer.GetGpuAddress();
  pImpl_->vbView.SizeInBytes = static_cast<UINT>(pImpl_->vertexBuffer.GetSizeInBytes());
  pImpl_->vbView.StrideInBytes = sizeof(PrimitiveVertex);
}

void PrimitiveDrawer::AddLine(const Vector3 &start, const Vector3 &end,
                              const Vector4 &color) {
  if (pImpl_->vertices.size() + 2 > pImpl_->maxVertices)
    return;
  pImpl_->vertices.push_back({start, color});
  pImpl_->vertices.push_back({end, color});
}

void PrimitiveDrawer::AddGrid(float size, int divisions, const Vector4 &color) {
  float step = size / divisions;
  float halfSize = size * 0.5f;
  for (int i = 0; i <= divisions; ++i) {
    float pos = -halfSize + i * step;
    // X方向の線
    AddLine({pos, 0.0f, -halfSize}, {pos, 0.0f, halfSize}, color);
    // Z方向の線
    AddLine({-halfSize, 0.0f, pos}, {halfSize, 0.0f, pos}, color);
  }
}

void PrimitiveDrawer::Reset() { pImpl_->vertices.clear(); }

void PrimitiveDrawer::Draw(ID3D12GraphicsCommandList *cmdList) {
  if (pImpl_->vertices.empty())
    return;

  if (!pImpl_->vertexBuffer.Write(0, pImpl_->vertices.data(), static_cast<uint32_t>(pImpl_->vertices.size())))
    return;

  cmdList->IASetVertexBuffers(0, 1, &pImpl_->vbView);
  cmdList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_LINELIST);
  cmdList->DrawInstanced(static_cast<UINT>(pImpl_->vertices.size()), 1, 0, 0);
}