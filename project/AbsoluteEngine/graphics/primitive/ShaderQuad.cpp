#include "ShaderQuad.h"
#include "DirectXResourceUtils.h"
#include "GpuAlignment.h"
#include "BillboardMath.h"
#include "Method.h"
#include <cstring>

namespace {
// 定数バッファは 256 バイト単位で確保する(D3D12 の決まり)
// 板の頂点数とインデックス数(正方形 1 枚 = 三角形 2 つ)
constexpr UINT kQuadVertexCount = 4;
constexpr UINT kQuadIndexCount = 6;
// 板の半分の長さを 1 としたときの、角の座標
constexpr float kQuadHalf = 1.0f;

}

bool ShaderQuad::Initialize(ID3D12Device* device, std::size_t paramsByteSize) {
    if (!device || paramsByteSize == 0) return false;
    paramsByteSize_ = paramsByteSize;

    // 板(XY 平面。裏から見ても描くので、向きは気にしない)
    const Vertex vertices[kQuadVertexCount] = {
        { { -kQuadHalf,  kQuadHalf, 0.0f, 1.0f }, { -kQuadHalf,  kQuadHalf } },
        { {  kQuadHalf,  kQuadHalf, 0.0f, 1.0f }, {  kQuadHalf,  kQuadHalf } },
        { { -kQuadHalf, -kQuadHalf, 0.0f, 1.0f }, { -kQuadHalf, -kQuadHalf } },
        { {  kQuadHalf, -kQuadHalf, 0.0f, 1.0f }, {  kQuadHalf, -kQuadHalf } },
    };
    const uint32_t indices[kQuadIndexCount] = { 0, 1, 2, 2, 1, 3 };

    vertexBuffer_ = TryCreateUploadBuffer(device, sizeof(vertices));
    indexBuffer_ = TryCreateUploadBuffer(device, sizeof(indices));
    transformCB_ = TryCreateUploadBuffer(device, GpuAlignment::AlignConstantBuffer(sizeof(TransformCB)));
    paramsCB_ = TryCreateUploadBuffer(device, GpuAlignment::AlignConstantBuffer(paramsByteSize));
    if (!IsReady()) return false;

    FillUploadBuffer(vertexBuffer_.Get(), vertices, sizeof(vertices));
    vbView_.BufferLocation = vertexBuffer_->GetGPUVirtualAddress();
    vbView_.SizeInBytes = static_cast<UINT>(sizeof(vertices));
    vbView_.StrideInBytes = sizeof(Vertex);

    FillUploadBuffer(indexBuffer_.Get(), indices, sizeof(indices));
    ibView_.BufferLocation = indexBuffer_->GetGPUVirtualAddress();
    ibView_.SizeInBytes = static_cast<UINT>(sizeof(indices));
    ibView_.Format = DXGI_FORMAT_R32_UINT;
    return true;
}

void ShaderQuad::SetParamsData(const void* data, std::size_t byteSize) {
    if (!paramsCB_ || !data || byteSize > paramsByteSize_) return;
    void* mapped = nullptr;
    paramsCB_->Map(0, nullptr, &mapped);
    if (mapped) {
        std::memcpy(mapped, data, byteSize);
        paramsCB_->Unmap(0, nullptr);
    }
}

void ShaderQuad::SetTransform(const Matrix4x4& world, const Matrix4x4& view, const Matrix4x4& proj) {
    if (!transformCB_) return;
    void* mapped = nullptr;
    transformCB_->Map(0, nullptr, &mapped);
    if (mapped) {
        TransformCB* cb = static_cast<TransformCB*>(mapped);
        cb->World = world;
        cb->WVP = Multiply(Multiply(world, view), proj);
        transformCB_->Unmap(0, nullptr);
    }
}

void ShaderQuad::SetBillboardTransform(const Vector3& position, float worldRadius, const Matrix4x4& view, const Matrix4x4& proj) {
    // ビルボード: 板をカメラへ正対させる(行列の作り方は BillboardMath::MakeBillboardWorld)
    SetTransform(BillboardMath::MakeBillboardWorld(position, worldRadius, view), view, proj);
}

void ShaderQuad::Draw(ID3D12GraphicsCommandList* cmdList) {
    if (!IsReady() || !cmdList) return;
    cmdList->IASetVertexBuffers(0, 1, &vbView_);
    cmdList->IASetIndexBuffer(&ibView_);
    cmdList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    cmdList->DrawIndexedInstanced(kQuadIndexCount, 1, 0, 0, 0);
}
