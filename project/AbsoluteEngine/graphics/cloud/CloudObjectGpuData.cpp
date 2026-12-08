#include "CloudObjectGpuData.h"

#include "DirectXCommon.h"
#include "DirectXResourceUtils.h"

#include <algorithm>
#include <cmath>

namespace {
// 描く距離の端で急に現れないように、上限のこの割合の距離から薄くし始める
constexpr float kFadeStartRatio = 0.7f;
} // namespace

bool CloudObjectGpuData::Initialize(DirectXCommon *dx) {
  if (!maskAtlas_.Initialize(dx)) {
    return false;
  }
  ID3D12Device *device = dx->GetDevice();
  instanceBuffer_ = CreateBufferResource(device, sizeof(Instance) * kMaxVisibleClouds);
  if (!instanceBuffer_ || FAILED(instanceBuffer_->Map(0, nullptr, reinterpret_cast<void **>(&instanceMapped_)))) {
    return false;
  }

  D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc{};
  srvDesc.Format = DXGI_FORMAT_UNKNOWN;
  srvDesc.ViewDimension = D3D12_SRV_DIMENSION_BUFFER;
  srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
  srvDesc.Buffer.NumElements = static_cast<UINT>(kMaxVisibleClouds);
  srvDesc.Buffer.StructureByteStride = sizeof(Instance);
  SrvAllocator &allocator = dx->GetSrvAllocator();
  const UINT index = allocator.Allocate();
  device->CreateShaderResourceView(instanceBuffer_.Get(), &srvDesc, allocator.Cpu(index));
  instanceSrv_ = SrvHandle(&allocator, index);
  instanceSrvGpu_ = allocator.Gpu(index);

  candidates_.reserve(kMaxCloudVolumes);
  return true;
}

uint32_t CloudObjectGpuData::Prepare(ID3D12GraphicsCommandList *cmdList, const std::vector<CloudVolume> &volumes,
                                     const Vector3 &cameraPosition, const Vector3 &forward, float maxDistance) {
  candidates_.clear();
  const size_t count = (std::min)(volumes.size(), kMaxCloudVolumes);
  const float fadeStart = maxDistance * kFadeStartRatio;
  for (size_t i = 0; i < count; ++i) {
    const CloudVolume &volume = volumes[i];
    const Vector3 &center = volume.GetCenter();
    const Vector3 &half = volume.GetHalfSize();
    // 雲を包む球の半径(楕円体のいちばん長い半径)
    const float radius = (std::max)({half.x, half.y, half.z});
    const Vector3 toCloud{center.x - cameraPosition.x, center.y - cameraPosition.y, center.z - cameraPosition.z};
    const float along = toCloud.x * forward.x + toCloud.y * forward.y + toCloud.z * forward.z;
    if (along < -radius) {
      continue; // 全体がカメラの後ろ
    }
    const float distance = std::sqrt(toCloud.x * toCloud.x + toCloud.y * toCloud.y + toCloud.z * toCloud.z);
    const float nearDistance = distance - radius;
    if (nearDistance >= maxDistance) {
      continue;
    }
    const float fade = std::clamp((maxDistance - nearDistance) / (std::max)(maxDistance - fadeStart, 1.0f), 0.0f, 1.0f);
    candidates_.push_back({nearDistance, volume.GetDensityScale() * fade, static_cast<uint32_t>(i)});
  }
  if (candidates_.empty()) {
    return 0;
  }

  std::sort(candidates_.begin(), candidates_.end(),
            [](const Candidate &a, const Candidate &b) { return a.nearDistance < b.nearDistance; });
  const size_t visible = (std::min)(candidates_.size(), kMaxVisibleClouds);
  for (size_t i = 0; i < visible; ++i) {
    const CloudVolume &volume = volumes[candidates_[i].slot];
    instanceMapped_[i] = {volume.GetCenter(),    candidates_[i].densityScale, volume.GetHalfSize(), candidates_[i].slot,
                          volume.GetNoiseOffset(), volume.GetTone().lit,       volume.GetTone().shadow};
  }

  maskAtlas_.Update(cmdList, volumes);
  return static_cast<uint32_t>(visible);
}
