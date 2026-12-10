#include "TornadoMesh.h"
#include "DirectXResourceUtils.h"
#include "GpuAlignment.h"

#include "Method.h"
#include <algorithm>
#include <cstring>
#include <vector>

namespace {
// 格子の分割数(回る向き、高さや幅の向き)
constexpr uint32_t kAroundSegments = 48;
constexpr uint32_t kAlongSegments = 20;

} // namespace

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
    if (!transform_.Initialize(device) || !params_.Initialize(device)) return false;
    return mesh_.Upload(device, vertices, indices);
}

void TornadoMesh::SetParams(const Params& params) {
    ParamsCB* dst = params_.Get();
    if (!dst) return;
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
    *dst = cb;
}

void TornadoMesh::SetTransform(const Vector3& center, float radius, const Matrix4x4& view, const Matrix4x4& proj) {
    TransformCB* dst = transform_.Get();
    if (!dst) return;
    const Matrix4x4 world = Multiply(MakeScaleMatrix(Vector3{ radius, radius, radius }), MakeTranslateMatrix(center));
    TransformCB cb{};
    cb.World = world;
    cb.WVP = Multiply(Multiply(world, view), proj);
    cb.timeDissolve = { time_, dissolve_, 0.0f, 0.0f };
    std::copy(shapes_.begin(), shapes_.end(), cb.layers);
    *dst = cb;
}

