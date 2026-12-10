#include "EnergyRibbon.h"
#include <algorithm>

bool EnergyRibbonParamsRing::Initialize(ID3D12Device* device, uint32_t maxSlots) {
    usedSlots_ = 0;
    return slots_.Initialize(device, maxSlots);
}

D3D12_GPU_VIRTUAL_ADDRESS EnergyRibbonParamsRing::Write(const EnergyRibbonStyle& style) {
    if (!slots_.IsReady() || usedSlots_ >= slots_.Count()) return 0;

    ParamsCB cb{};
    cb.glowColor = style.glowColor;
    cb.coreColor = style.coreColor;
    cb.outlineColor = style.outlineColor;
    cb.time = style.time;
    cb.seed = style.seed;
    // Windows.h の max マクロと衝突しないよう、(std::max) と括弧で囲む
    cb.intensity = (std::max)(style.intensity, 0.0f);
    cb.flowSpeed = style.flowSpeed;

    slots_[usedSlots_].params = cb;
    const D3D12_GPU_VIRTUAL_ADDRESS address = slots_.GetElementGpuAddress(usedSlots_);
    ++usedSlots_;
    return address;
}
