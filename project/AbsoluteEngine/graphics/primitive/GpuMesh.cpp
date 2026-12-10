#include "GpuMesh.h"
#include "DirectXResourceUtils.h"

bool GpuMesh::EnsureCapacity_(ID3D12Device *device, Microsoft::WRL::ComPtr<ID3D12Resource> &buffer, UINT64 size) {
  if (buffer && buffer->GetDesc().Width >= size) {
    return true;
  }
  buffer = TryCreateUploadBuffer(device, size);
  return buffer != nullptr;
}

bool GpuMesh::Upload(ID3D12Device *device, const void *vertices, uint32_t vertexCount, uint32_t vertexStride,
                     const void *indices, uint32_t indexCount, DXGI_FORMAT indexFormat) {
  // 書けなかったときに、前の中身で描いてしまわないよう、数を先に 0 にしておく
  vertexCount_ = 0;
  indexCount_ = 0;
  if (!device || !vertices || vertexCount == 0 || vertexStride == 0) {
    return false;
  }

  // 頂点バッファ
  const UINT64 vertexBytes = static_cast<UINT64>(vertexCount) * vertexStride;
  if (!EnsureCapacity_(device, vertexBuffer_, vertexBytes) || !FillUploadBuffer(vertexBuffer_.Get(), vertices, vertexBytes)) {
    return false;
  }
  vbView_.BufferLocation = vertexBuffer_->GetGPUVirtualAddress();
  vbView_.SizeInBytes = static_cast<UINT>(vertexBytes);
  vbView_.StrideInBytes = vertexStride;

  // インデックスバッファ(使わないときは作らない)
  if (indices && indexCount > 0) {
    const UINT64 indexBytes = static_cast<UINT64>(indexCount) * IndexStrideOf_(indexFormat);
    if (!EnsureCapacity_(device, indexBuffer_, indexBytes) || !FillUploadBuffer(indexBuffer_.Get(), indices, indexBytes)) {
      return false;
    }
    ibView_.BufferLocation = indexBuffer_->GetGPUVirtualAddress();
    ibView_.SizeInBytes = static_cast<UINT>(indexBytes);
    ibView_.Format = indexFormat;
  }

  vertexCount_ = vertexCount;
  indexCount_ = (indices && indexCount > 0) ? indexCount : 0;
  return true;
}

void GpuMesh::Draw(ID3D12GraphicsCommandList *cmdList, uint32_t instanceCount) const {
  if (!cmdList || !IsReady() || instanceCount == 0) {
    return;
  }
  cmdList->IASetVertexBuffers(0, 1, &vbView_);
  cmdList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
  if (indexCount_ > 0) {
    cmdList->IASetIndexBuffer(&ibView_);
    cmdList->DrawIndexedInstanced(indexCount_, instanceCount, 0, 0, 0);
  } else {
    cmdList->DrawInstanced(vertexCount_, instanceCount, 0, 0);
  }
}
