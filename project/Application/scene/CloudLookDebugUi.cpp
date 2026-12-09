#include "CloudLookDebugUi.h"

#include "Application/cloud/StageClouds.h"
#include "Application/occlusion/CloudOccluders.h"

#ifdef USE_IMGUI
#include <imgui.h>
#include <string>

namespace {
constexpr float kDensityMin = 0.02f;
constexpr float kDensityMax = 1.5f;
constexpr float kThresholdMin = 0.3f;
constexpr float kThresholdMax = 0.9f;
constexpr float kEdgeFadeMin = 0.05f;
constexpr float kEdgeFadeMax = 1.0f;
constexpr float kErosionMin = 0.0f;
constexpr float kErosionMax = 1.0f;
constexpr float kNoiseScaleMin = 0.02f;
constexpr float kNoiseScaleMax = 0.2f;
constexpr float kLightMin = 0.0f;
constexpr float kLightMax = 2.0f;
constexpr float kRimWidthMin = 4.0f;
constexpr float kRimWidthMax = 64.0f;
constexpr float kRatioMin = 0.0f;
constexpr float kRatioMax = 1.0f;
// 並びは CloudEdgeStyle の値の順
constexpr const char *kEdgeStyleNames[] = {"R0: None", "R2: Dark rim", "R3+R1: Sharp + light rim"};

constexpr float kMotionSpeedMin = 0.0f;
constexpr float kMotionSpeedMax = 10.0f;
constexpr float kVisibleMin = 0.05f;
constexpr float kVisibleMax = 0.95f;

// 雲の向こうの敵を狙える条件
void DrawVisibility(CloudOccluders &occluders) {
  float light = occluders.GetMinVisibleLight();
  if (ImGui::SliderFloat("Visible Light", &light, kVisibleMin, kVisibleMax, "%.2f")) {
    occluders.SetMinVisibleLight(light);
  }
  float ratio = occluders.GetRequiredBodyRatio();
  if (ImGui::SliderFloat("Visible Body Ratio", &ratio, kVisibleMin, kVisibleMax, "%.2f")) {
    occluders.SetRequiredBodyRatio(ratio);
  }
}

// 並びは CloudMotionStyle の値の順
constexpr const char *kMotionStyleNames[] = {"Drift (same as sea)", "Boil upward", "Swirl"};

// 模様の動き方の切り替え
void DrawMotion(CloudMotion &motion) {
  int style = static_cast<int>(motion.style);
  if (ImGui::Combo("Motion", &style, kMotionStyleNames, IM_ARRAYSIZE(kMotionStyleNames))) {
    motion.style = static_cast<CloudMotionStyle>(style);
  }
  if (motion.style != CloudMotionStyle::Drift) {
    ImGui::SliderFloat("Motion Speed", &motion.speed, kMotionSpeedMin, kMotionSpeedMax, "%.1f");
  }
}

// 縁の見せ方の切り替えと、選んでいる方式の調整
void DrawEdge(CloudEdgeLook &edge) {
  int style = static_cast<int>(edge.style);
  if (ImGui::Combo("Edge Style", &style, kEdgeStyleNames, IM_ARRAYSIZE(kEdgeStyleNames))) {
    edge.style = static_cast<CloudEdgeStyle>(style);
  }
  if (edge.style == CloudEdgeStyle::None) {
    return;
  }
  ImGui::SliderFloat("Rim Width", &edge.rimWidth, kRimWidthMin, kRimWidthMax, "%.0f px");
  if (edge.style == CloudEdgeStyle::DarkRim) {
    ImGui::SliderFloat("Rim Strength", &edge.darkStrength, kRatioMin, kRatioMax, "%.2f");
  } else {
    ImGui::SliderFloat("Rim Strength", &edge.lightStrength, kRatioMin, kRatioMax, "%.2f");
    ImGui::SliderFloat("Edge Hardness", &edge.hardness, kRatioMin, kRatioMax, "%.2f");
  }
}
} // namespace
#endif

namespace CloudLookDebugUi {

void Draw(StageClouds &clouds, CloudOccluders &occluders) {
#ifdef USE_IMGUI
  if (!ImGui::CollapsingHeader("Cloud Look", ImGuiTreeNodeFlags_DefaultOpen)) {
    return;
  }
  // 色の組ごと(値はリニア色。見本の色は、画面の雲より暗く見える)
  for (size_t i = 0; i < clouds.GetToneCount(); ++i) {
    CloudTone tone = clouds.GetTone(i);
    const std::string &name = clouds.GetToneName(i);
    bool changed = ImGui::ColorEdit3((name + " Color").c_str(), &tone.lit.x, ImGuiColorEditFlags_Float);
    changed |= ImGui::ColorEdit3((name + " Shadow").c_str(), &tone.shadow.x, ImGuiColorEditFlags_Float);
    if (changed) {
      clouds.SetTone(i, tone);
    }
  }

  // 全部の雲で共通の濃さと形
  VolumeCloudSettings look = clouds.GetLook();
  DrawEdge(look.edge);
  ImGui::Separator();
  DrawMotion(look.motion);
  ImGui::Separator();
  ImGui::SliderFloat("Density", &look.density, kDensityMin, kDensityMax, "%.2f");
  ImGui::SliderFloat("Gaps", &look.threshold, kThresholdMin, kThresholdMax, "%.2f");
  ImGui::SliderFloat("Edge Softness", &look.edgeFade, kEdgeFadeMin, kEdgeFadeMax, "%.2f");
  ImGui::SliderFloat("Lumpiness", &look.erosion, kErosionMin, kErosionMax, "%.2f");
  ImGui::SliderFloat("Lump Fineness", &look.noiseScale, kNoiseScaleMin, kNoiseScaleMax, "%.3f");
  ImGui::SliderFloat("Sky Light", &look.ambientIntensity, kLightMin, kLightMax, "%.2f");
  ImGui::SliderFloat("Sun Light", &look.sunIntensity, kLightMin, kLightMax, "%.2f");
  clouds.SetLook(look);
  ImGui::Separator();
  DrawVisibility(occluders);

  if (ImGui::Button("Reset Cloud Look")) {
    clouds.ResetLook();
  }
  ImGui::SameLine();
  if (ImGui::Button("Restore clouds##look")) {
    clouds.RestoreAll();
  }
#else
  (void)clouds;
  (void)occluders;
#endif
}

} // namespace CloudLookDebugUi
