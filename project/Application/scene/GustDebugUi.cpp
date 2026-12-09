#include "GustDebugUi.h"

#include "Application/actor/Player/PlayerComponent.h"
#include "Application/cloud/StageClouds.h"

#ifdef USE_IMGUI
#include <imgui.h>

namespace {
constexpr float kIntervalMin = 0.2f;
constexpr float kIntervalMax = 6.0f;
constexpr float kSpeedMin = 10.0f;
constexpr float kSpeedMax = 300.0f;
constexpr float kRangeMin = 10.0f;
constexpr float kRangeMax = 400.0f;
constexpr float kRadiusMin = 1.0f;
constexpr float kRadiusMax = 30.0f;
constexpr float kPowerMin = 0.1f;
constexpr float kPowerMax = 20.0f;
constexpr float kVisualScaleMin = 0.2f;
constexpr float kVisualScaleMax = 1.2f;
} // namespace
#endif

namespace GustDebugUi {

void Draw(PlayerComponent &player, StageClouds &clouds) {
#ifdef USE_IMGUI
  // 調整しやすいように、窓の上のほうに、開いた状態で出す
  if (!ImGui::CollapsingHeader("Gust", ImGuiTreeNodeFlags_DefaultOpen)) {
    return;
  }
  GustSettings settings = player.GetGustSettings();
  ImGui::SliderFloat("Interval", &settings.interval, kIntervalMin, kIntervalMax, "%.2f s");
  ImGui::SliderFloat("Speed", &settings.speed, kSpeedMin, kSpeedMax, "%.0f");
  ImGui::SliderFloat("Range", &settings.range, kRangeMin, kRangeMax, "%.0f");
  ImGui::SliderFloat("Start Radius", &settings.startRadius, kRadiusMin, kRadiusMax, "%.1f");
  ImGui::SliderFloat("End Radius", &settings.endRadius, kRadiusMin, kRadiusMax, "%.1f");
  ImGui::SliderFloat("Start Power", &settings.startPower, kPowerMin, kPowerMax, "%.2f");
  ImGui::SliderFloat("End Power", &settings.endPower, kPowerMin, kPowerMax, "%.2f");
  ImGui::SliderFloat("Visual Size", &settings.visualScale, kVisualScaleMin, kVisualScaleMax, "%.2f");
  if (ImGui::Button("Reset Gust")) {
    settings = player.GetParams().gust; // 外部ファイルから読んだ値に戻す
  }
  player.SetGustSettings(settings);
  ImGui::SameLine();
  if (ImGui::Button("Restore clouds")) {
    clouds.RestoreAll();
  }
#else
  (void)player;
  (void)clouds;
#endif
}

} // namespace GustDebugUi
