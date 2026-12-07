#include "CloudMaskAtlas.h"

#include "DirectXCommon.h"
#include "DirectXResourceUtils.h"

#include <algorithm>

namespace {
constexpr DXGI_FORMAT kFormat = DXGI_FORMAT_R8_UNORM; // 残量 0 から 1 を、1 バイトで持つ
constexpr float kByteScale = 255.0f;
constexpr uint32_t kAtlasWidth = static_cast<uint32_t>(kCloudMaskSizeX * kCloudMaskAtlasColumns);
constexpr uint32_t kAtlasHeight = static_cast<uint32_t>(kCloudMaskSizeY * kCloudMaskAtlasRows);
constexpr uint16_t kAtlasDepth = static_cast<uint16_t>(kCloudMaskSizeZ);
} // namespace

bool CloudMaskAtlas::Initialize(DirectXCommon *dx) {
  ID3D12Device *device = dx->GetDevice();

  // GPU 側の 3D テクスチャ
  const CD3DX12_RESOURCE_DESC desc = CD3DX12_RESOURCE_DESC::Tex3D(kFormat, kAtlasWidth, kAtlasHeight, kAtlasDepth, 1);
  const CD3DX12_HEAP_PROPERTIES heap(D3D12_HEAP_TYPE_DEFAULT);
  if (FAILED(device->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,
                                             nullptr, IID_PPV_ARGS(&texture_)))) {
    return false;
  }
  texture_->SetName(L"CloudMaskAtlas");

  // 転送用のバッファ(テクスチャ全体の分)
  UINT64 uploadSize = 0;
  device->GetCopyableFootprints(&desc, 0, 1, 0, &footprint_, nullptr, nullptr, &uploadSize);
  upload_ = CreateBufferResource(device, static_cast<size_t>(uploadSize));
  if (!upload_ || FAILED(upload_->Map(0, nullptr, reinterpret_cast<void **>(&uploadMapped_)))) {
    return false;
  }

  D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc{};
  srvDesc.Format = kFormat;
  srvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE3D;
  srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
  srvDesc.Texture3D.MipLevels = 1;
  SrvAllocator &allocator = dx->GetSrvAllocator();
  const UINT index = allocator.Allocate();
  device->CreateShaderResourceView(texture_.Get(), &srvDesc, allocator.Cpu(index));
  srv_ = SrvHandle(&allocator, index);
  srvGpu_ = allocator.Gpu(index);
  return true;
}

void CloudMaskAtlas::WriteSlot_(size_t slot, const CloudVolume &volume) {
  const size_t column = slot % kCloudMaskAtlasColumns;
  const size_t row = slot / kCloudMaskAtlasColumns;
  const size_t rowPitch = footprint_.Footprint.RowPitch;
  const size_t slicePitch = rowPitch * kAtlasHeight;
  const auto &cells = volume.GetCells();

  size_t cell = 0; // cells の並び(x が最も速く、次が y、最後が z)の順に読む
  for (int32_t z = 0; z < kCloudMaskSizeZ; ++z) {
    for (int32_t y = 0; y < kCloudMaskSizeY; ++y) {
      uint8_t *dst = uploadMapped_ + footprint_.Offset + slicePitch * z + rowPitch * (row * kCloudMaskSizeY + y) +
                     column * kCloudMaskSizeX;
      for (int32_t x = 0; x < kCloudMaskSizeX; ++x) {
        dst[x] = static_cast<uint8_t>(std::clamp(cells[cell++], 0.0f, 1.0f) * kByteScale + 0.5f);
      }
    }
  }
}

void CloudMaskAtlas::Update(ID3D12GraphicsCommandList *cmdList, const std::vector<CloudVolume> &volumes) {
  bool changed = false;
  const size_t count = (std::min)(volumes.size(), kMaxCloudVolumes);
  for (size_t slot = 0; slot < count; ++slot) {
    if (uploadedStamps_[slot] == volumes[slot].GetStamp()) {
      continue;
    }
    WriteSlot_(slot, volumes[slot]);
    uploadedStamps_[slot] = volumes[slot].GetStamp();
    changed = true;
  }
  if (!changed) {
    return;
  }

  // 転送用バッファは前回までの内容を保っているので、テクスチャ全体をまとめて写してよい(全体で約 256KB)
  const auto toCopy = CD3DX12_RESOURCE_BARRIER::Transition(texture_.Get(), D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,
                                                           D3D12_RESOURCE_STATE_COPY_DEST);
  cmdList->ResourceBarrier(1, &toCopy);
  const CD3DX12_TEXTURE_COPY_LOCATION dst(texture_.Get(), 0);
  const CD3DX12_TEXTURE_COPY_LOCATION src(upload_.Get(), footprint_);
  cmdList->CopyTextureRegion(&dst, 0, 0, 0, &src, nullptr);
  const auto toRead = CD3DX12_RESOURCE_BARRIER::Transition(texture_.Get(), D3D12_RESOURCE_STATE_COPY_DEST,
                                                           D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
  cmdList->ResourceBarrier(1, &toRead);
}
