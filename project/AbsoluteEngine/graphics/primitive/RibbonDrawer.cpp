#include "RibbonDrawer.h"
#include "DirectXResourceUtils.h"
#include <cstring>

RibbonDrawer::~RibbonDrawer() {
    if (vertexBuffer_) {
        vertexBuffer_->Unmap(0, nullptr);
    }
}

void RibbonDrawer::Initialize(ID3D12Device* device, uint32_t maxVertices) {
    maxVertices_ = maxVertices;
    usedVertices_ = 0;

    const UINT64 sizeInBytes = sizeof(RibbonVertex) * static_cast<UINT64>(maxVertices);

    vertexBuffer_ = TryCreateUploadBuffer(device, sizeInBytes);

    vertexBuffer_->Map(0, nullptr, reinterpret_cast<void**>(&mappedVertices_));
}

void RibbonDrawer::Reset() {
    usedVertices_ = 0;
}

void RibbonDrawer::Draw(ID3D12GraphicsCommandList* cmdList, const RibbonTrail& trail, const Vector3& cameraPosition) {
    if (!vertexBuffer_) return;

    trail.BuildVertices(cameraPosition, scratch_);
    if (scratch_.empty()) return;

    const uint32_t count = static_cast<uint32_t>(scratch_.size());
    if (usedVertices_ + count > maxVertices_) return; // バッファの空きが足りない

    // 共有バッファの空き位置(usedVertices_)へ追記する。
    // 前に描いたリボンの頂点は上書きしない(GPU はコマンドの実行時にまとめて読むため)
    std::memcpy(mappedVertices_ + usedVertices_, scratch_.data(), sizeof(RibbonVertex) * count);

    D3D12_VERTEX_BUFFER_VIEW view{};
    view.BufferLocation = vertexBuffer_->GetGPUVirtualAddress() + sizeof(RibbonVertex) * usedVertices_;
    view.SizeInBytes = static_cast<UINT>(sizeof(RibbonVertex) * count);
    view.StrideInBytes = sizeof(RibbonVertex);

    cmdList->IASetVertexBuffers(0, 1, &view);
    // 左・右・左・右...と並んだ頂点を、隣り合う3点ずつで三角形にする
    cmdList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
    cmdList->DrawInstanced(count, 1, 0, 0);

    usedVertices_ += count;
}
