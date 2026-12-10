#include "ArcRing.h"
#include <algorithm>

void ArcRing::SetParams(const Params& params) {
    ParamsCB cb{};
    cb.edgeColor = params.edgeColor;
    cb.coreColor = params.coreColor;
    cb.innerRadius = params.innerRadius;
    cb.outerRadius = params.outerRadius;
    // Windows.h の max マクロと衝突しないよう、(std::max) と括弧で囲む
    cb.arcCount = static_cast<float>((std::max<uint32_t>)(params.arcCount, 1));
    cb.gapRatio = std::clamp(params.gapRatio, 0.0f, 0.99f);
    cb.rotation = params.rotation;
    cb.tipSoftness = (std::max)(params.tipSoftness, 0.0f);
    cb.edgeSoftness = std::clamp(params.edgeSoftness, 0.0f, 0.5f);
    cb.haloStrength = (std::max)(params.haloStrength, 0.0f);
    cb.haloWidth = (std::max)(params.haloWidth, 0.0001f);
    cb.corePower = (std::max)(params.corePower, 0.0f);
    cb.intensity = (std::max)(params.intensity, 0.0f);
    cb.alpha = std::clamp(params.alpha, 0.0f, 1.0f);

    quad_.SetParams(cb);
}
