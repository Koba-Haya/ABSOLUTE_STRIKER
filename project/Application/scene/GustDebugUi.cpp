#include "GustDebugUi.h"

#include "Application/actor/Player/PlayerComponent.h"
#include "Application/actor/Player/PlayerParamsLoader.h"
#include "Application/cloud/StageClouds.h"

#ifdef USE_IMGUI
#include <imgui.h>

#include <string>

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

// 保存の結果の表示(直近の 1 回分)。保存ボタンを押したあと、パネルに出し続ける
constexpr ImVec4 kSaveOkColor = ImVec4(0.45f, 0.90f, 0.50f, 1.0f);
constexpr ImVec4 kSaveFailColor = ImVec4(1.0f, 0.45f, 0.40f, 1.0f);
std::string g_saveMessage; // 空なら、まだ保存していない
bool g_saveFailed = false;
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
  // 調整した値を、調整値のファイル(player_params.json)へ保存する。保存した値は、次の起動から使われ、「リセット」の戻り先にもなる
  if (ImGui::Button("Save Gust to JSON")) {
    PlayerParams toSave = player.GetParams();
    toSave.gust = settings;
    std::string error;
    g_saveFailed = !PlayerParamsLoader::Save(toSave, error);
    if (g_saveFailed) {
      g_saveMessage = "Save failed: " + error;
    } else {
      g_saveMessage = "Saved: " + PlayerParamsLoader::GetFilePath();
      player.SetBaseGustSettings(settings);
    }
  }
  if (!g_saveMessage.empty()) {
    ImGui::TextColored(g_saveFailed ? kSaveFailColor : kSaveOkColor, "%s", g_saveMessage.c_str());
  }
  if (ImGui::Button("Restore clouds")) {
    clouds.RestoreAll();
  }
#else
  (void)player;
  (void)clouds;
#endif
}

} // namespace GustDebugUi
