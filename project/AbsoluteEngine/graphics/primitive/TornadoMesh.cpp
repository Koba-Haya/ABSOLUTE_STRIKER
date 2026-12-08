#include "TornadoMesh.h"

#include "Method.h"
#include <algorithm>
#include <cstring>
#include <vector>

namespace {
// 定数バッファは 256 バイト単位で確保する(D3D12 の決まり)
constexpr UINT64 kConstantBufferAlignment = 256;
// 格子の分割数(回る向き、高さや幅の向き)
constexpr uint32_t kAroundSegments = 48;
constexpr uint32_t kAlongSegments = 20;

constexpr UINT64 AlignConstantBuffer(UINT64 size) {
    return (size + kConstantBufferAlignment - 1) & ~(kConstantBufferAlignment - 1);
}
} // namespace

Microsoft::WRL::ComPtr<ID3D12Resource> TornadoMesh::CreateUploadBuffer_(ID3D12Device* device, UINT64 size) {
    D3D12_HEAP_PROPERTIES heapProps{};
    heapProps.Type = D3D12_HEAP_TYPE_UPLOAD;

    D3D12_RESOURCE_DESC desc{};
    desc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    desc.Width = size;
    desc.Height = 1;
    desc.DepthOrArraySize = 1;
    desc.MipLevels = 1;
    desc.SampleDesc.Count = 1;
    desc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;

    Microsoft::WRL::ComPtr<ID3D12Resource> buffer;
    const HRESULT hr = device->CreateCommittedResource(&heapProps, D3D12_HEAP_FLAG_NONE, &desc,
        D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, IID_PPV_ARGS(&buffer));
    if (FAILED(hr)) return nullptr;
    return buffer;
}

bool TornadoMesh::Initialize(ID3D12Device* device) {
    if (!device) return false;

    // 格子: 回る向きは端と端が同じ位置になるので、列を 1 つ余分に持つ
    std::vector<Vector2> vertices;
    for (uint32_t row = 0; row <= kAlongSegments; ++row) {
        for (uint32_t column = 0; column <= kAroundSegments; ++column) {
            vertices.push_back({ static_cast<float>(column) / kAroundSegments, static_cast<float>(row) / kAlongSegments });
        }
    }
    std::vector<uint16_t> indices;
    constexpr uint32_t kStride = kAroundSegments + 1;
    for (uint32_t row = 0; row < kAlongSegments; ++row) {
        for (uint32_t column = 0; column < kAroundSegments; ++column) {
            const uint16_t a = static_cast<uint16_t>(row * kStride + column);
            const uint16_t b = static_cast<uint16_t>(a + 1);
            const uint16_t c = static_cast<uint16_t>(a + kStride);
            const uint16_t d = static_cast<uint16_t>(c + 1);
            indices.insert(indices.end(), { a, c, b, b, c, d });
        }
    }
    indexCount_ = static_cast<UINT>(indices.size());

    const UINT64 vertexBytes = sizeof(Vector2) * vertices.size();
    const UINT64 indexBytes = sizeof(uint16_t) * indices.size();
    vertexBuffer_ = CreateUploadBuffer_(device, vertexBytes);
    indexBuffer_ = CreateUploadBuffer_(device, indexBytes);
    transformCB_ = CreateUploadBuffer_(device, AlignConstantBuffer(sizeof(TransformCB)));
    paramsCB_ = CreateUploadBuffer_(device, AlignConstantBuffer(sizeof(ParamsCB)));
    if (!IsReady()) return false;

    void* mapped = nullptr;
    vertexBuffer_->Map(0, nullptr, &mapped);
    std::memcpy(mapped, vertices.data(), vertexBytes);
    vertexBuffer_->Unmap(0, nullptr);
    indexBuffer_->Map(0, nullptr, &mapped);
    std::memcpy(mapped, indices.data(), indexBytes);
    indexBuffer_->Unmap(0, nullptr);
    transformCB_->Map(0, nullptr, reinterpret_cast<void**>(&transformMapped_));
    paramsCB_->Map(0, nullptr, reinterpret_cast<void**>(&paramsMapped_));

    vbView_.BufferLocation = vertexBuffer_->GetGPUVirtualAddress();
    vbView_.SizeInBytes = static_cast<UINT>(vertexBytes);
    vbView_.StrideInBytes = sizeof(Vector2);
    ibView_.BufferLocation = indexBuffer_->GetGPUVirtualAddress();
    ibView_.SizeInBytes = static_cast<UINT>(indexBytes);
    ibView_.Format = DXGI_FORMAT_R16_UINT;
    return true;
}

void TornadoMesh::SetParams(const Params& params) {
    if (!paramsMapped_) return;
    layerCount_ = (std::min)(params.layerCount, kMaxLayers);
    time_ = params.time;
    dissolve_ = std::clamp(params.dissolve, 0.0f, 1.0f);

    ParamsCB cb{};
    cb.darkColor = params.darkColor;
    cb.midColor = params.midColor;
    cb.brightColor = params.brightColor;
    cb.cameraTime = { params.cameraPosition.x, params.cameraPosition.y, params.cameraPosition.z, params.time };
    cb.alphaDissolve = { std::clamp(params.alpha, 0.0f, 1.0f), dissolve_, 0.0f, 0.0f };
    for (uint32_t i = 0; i < layerCount_; ++i) {
        const Layer& layer = params.layers[i];
        const float shape = static_cast<float>(layer.shape);
        cb.layers[i].streak = { layer.spin, layer.streakRows, layer.streakLength, layer.streakSlant };
        cb.layers[i].look = { layer.threshold, layer.alpha, shape, 0.0f };
        shapes_[i].radius = { shape, layer.bottomRadius, layer.topRadius, layer.wobble };
        shapes_[i].height = { layer.bottom, layer.top, layer.tilt, 0.0f };
    }
    *paramsMapped_ = cb;
}

void TornadoMesh::SetTransform(const Vector3& center, float radius, const Matrix4x4& view, const Matrix4x4& proj) {
    if (!transformMapped_) return;
    const Matrix4x4 world = Multiply(MakeScaleMatrix(Vector3{ radius, radius, radius }), MakeTranslateMatrix(center));
    TransformCB cb{};
    cb.World = world;
    cb.WVP = Multiply(Multiply(world, view), proj);
    cb.timeDissolve = { time_, dissolve_, 0.0f, 0.0f };
    std::copy(shapes_.begin(), shapes_.end(), cb.layers);
    *transformMapped_ = cb;
}

void TornadoMesh::Draw(ID3D12GraphicsCommandList* cmdList) {
    if (!IsReady() || !cmdList || layerCount_ == 0) return;
    cmdList->IASetVertexBuffers(0, 1, &vbView_);
    cmdList->IASetIndexBuffer(&ibView_);
    cmdList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    // 層を、インスタンスとして重ねて描く(先の層ほど下になる)
    cmdList->DrawIndexedInstanced(indexCount_, layerCount_, 0, 0, 0);
}
