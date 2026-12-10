#include "EnergyRibbon.h"
#include "DirectXResourceUtils.h"
#include <algorithm>
#include <cstring>

namespace {
// 定数バッファは 256 バイト単位で確保する(D3D12 の決まり)。1 つの枠も、この大きさにする
constexpr UINT64 kSlotSize = 256;
}

bool EnergyRibbonParamsRing::Initialize(ID3D12Device* device, uint32_t maxSlots) {
    if (!device || maxSlots == 0) return false;

    buffer_ = TryCreateUploadBuffer(device, kSlotSize * maxSlots);
    if (!buffer_) return false;

    void* mapped = nullptr;
    if (FAILED(buffer_->Map(0, nullptr, &mapped)) || !mapped) return false;
    mapped_ = static_cast<uint8_t*>(mapped);
    maxSlots_ = maxSlots;
    usedSlots_ = 0;
    return true;
}

D3D12_GPU_VIRTUAL_ADDRESS EnergyRibbonParamsRing::Write(const EnergyRibbonStyle& style) {
    if (!mapped_ || usedSlots_ >= maxSlots_) return 0;

    ParamsCB cb{};
    cb.glowColor = style.glowColor;
    cb.coreColor = style.coreColor;
    cb.outlineColor = style.outlineColor;
    cb.time = style.time;
    cb.seed = style.seed;
    // Windows.h の max マクロと衝突しないよう、(std::max) と括弧で囲む
    cb.intensity = (std::max)(style.intensity, 0.0f);
    cb.flowSpeed = style.flowSpeed;

    const UINT64 offset = kSlotSize * usedSlots_;
    std::memcpy(mapped_ + offset, &cb, sizeof(cb));
    ++usedSlots_;
    return buffer_->GetGPUVirtualAddress() + offset;
}
