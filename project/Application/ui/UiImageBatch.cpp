#include "UiImageBatch.h"
#include "../../AbsoluteEngine/resources/AssetManager.h"
#include "AssetPath.h"
#include "Renderer.h"
#include "SpriteResource.h" // SpriteVertex
#include "TextureResource.h"
#include <cmath>

namespace {
constexpr size_t kVerticesPerQuad = 4;
constexpr float kHalf = 0.5f;
constexpr float kTwoPi = 6.28318530718f;
constexpr float kSegmentAngle = 0.15f; // 弧を分けるときの、四角 1 つぶんの角度の目安(ラジアン)
constexpr float kMiddleU = 0.5f;       // 輪に使う、画像の中央の列
} // namespace

UiImageBatch::UiImageBatch() = default;
UiImageBatch::~UiImageBatch() = default;

void UiImageBatch::Initialize(const char *logicalPath) {
  texture_ = AbsoluteEngine::AssetManager::GetInstance()->Load<TextureResource>(logicalPath);
  if (!texture_) {
    AbsoluteEngine::AssetPath::ReportMissingAndExit("ui image (png)",
                                                    AbsoluteEngine::AssetPath::Resolve(logicalPath).string());
  }
}

void UiImageBatch::Add(const Vector2 &center, const Vector2 &size, float rotation, bool mirrorX) {
  const float c = std::cos(rotation);
  const float s = std::sin(rotation);
  const float hx = size.x * kHalf;
  const float hy = size.y * kHalf;
  const float left = mirrorX ? 1.0f : 0.0f;
  const float right = 1.0f - left;
  // 中心からの相対位置を回してから、中心へ足す
  auto push = [&](float x, float y, float u, float v) {
    vertices_.push_back({{center.x + x * c - y * s, center.y + x * s + y * c, 0.0f}, {u, v}});
  };
  // 並びは、左下、左上、右下、右上(UiRectRenderer と同じ)
  push(-hx, hy, left, 1.0f);
  push(-hx, -hy, left, 0.0f);
  push(hx, hy, right, 1.0f);
  push(hx, -hy, right, 0.0f);
}

void UiImageBatch::AddArc(const Vector2 &center, float radius, float width, float startAngle, float sweep) {
  AddCurve_(center, radius, width, startAngle, sweep, 0.0f, 1.0f);
}

void UiImageBatch::AddRing(const Vector2 &center, float radius, float width) {
  AddCurve_(center, radius, width, 0.0f, kTwoPi, kMiddleU, kMiddleU);
}

void UiImageBatch::AddCurve_(const Vector2 &center, float radius, float width, float startAngle, float sweep, float u0,
                             float u1) {
  const int segments = static_cast<int>(std::ceil(std::fabs(sweep) / kSegmentAngle));
  if (segments <= 0) return;
  const float outer = radius + width * kHalf;
  const float inner = radius - width * kHalf;
  for (int i = 0; i < segments; ++i) {
    // 隣の四角と辺を共有させて、重なり(濃くなる筋)を作らない
    for (int end = 0; end < 2; ++end) {
      const float t = static_cast<float>(i + end) / static_cast<float>(segments);
      const float angle = startAngle + sweep * t;
      const float c = std::cos(angle);
      const float s = std::sin(angle);
      const float u = u0 + (u1 - u0) * t;
      // 並びは Add と同じ(内側が下、外側が上)
      vertices_.push_back({{center.x + c * inner, center.y + s * inner, 0.0f}, {u, 1.0f}});
      vertices_.push_back({{center.x + c * outer, center.y + s * outer, 0.0f}, {u, 0.0f}});
    }
  }
}

void UiImageBatch::Draw(const Vector4 &color) {
  if (texture_ && !vertices_.empty() && color.w > 0.0f) {
    Renderer::GetInstance()->DrawSpriteQuads(vertices_.data(), static_cast<uint32_t>(vertices_.size() / kVerticesPerQuad),
                                             texture_->GetSrvGpu(), color, BlendMode::Alpha);
  }
  vertices_.clear();
}
