#include "UiGlowBatch.h"
#include <string>

void UiGlowBatch::Initialize(const char *logicalBaseName) {
  const std::string base = logicalBaseName;
  core_.Initialize((base + ".png").c_str());
  shadow_.Initialize((base + "_shadow.png").c_str());
}

void UiGlowBatch::Add(const Vector2 &center, const Vector2 &size, float rotation, bool mirrorX) {
  shadow_.Add(center, size, rotation, mirrorX);
  core_.Add(center, size, rotation, mirrorX);
}

void UiGlowBatch::AddArc(const Vector2 &center, float radius, float width, float startAngle, float sweep) {
  shadow_.AddArc(center, radius, width, startAngle, sweep);
  core_.AddArc(center, radius, width, startAngle, sweep);
}

void UiGlowBatch::AddRing(const Vector2 &center, float radius, float width) {
  shadow_.AddRing(center, radius, width);
  core_.AddRing(center, radius, width);
}

void UiGlowBatch::Draw(const UiGlowStyle &style, float alpha) {
  shadow_.Draw({style.shadow.x, style.shadow.y, style.shadow.z, style.shadow.w * alpha});
  core_.Draw({style.core.x, style.core.y, style.core.z, style.core.w * alpha});
}
