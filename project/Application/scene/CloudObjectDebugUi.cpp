#include "CloudObjectDebugUi.h"

#include "Application/cloud/StageClouds.h"
#include "Application/occlusion/CloudOccluders.h"
#include "Method.h"

#ifdef USE_IMGUI
#include <imgui.h>
#include <algorithm>
#include <string>

namespace {
constexpr float kRadiusMin = 1.0f;
constexpr float kRadiusMax = 40.0f;
constexpr float kPowerMin = 0.05f;
constexpr float kPowerMax = 5.0f;
constexpr float kAheadMin = 5.0f;
constexpr float kAheadMax = 300.0f;
constexpr float kPositionDragSpeed = 0.5f;
constexpr float kPercent = 100.0f;
constexpr float kBlockThicknessMin = 0.5f;
constexpr float kBlockThicknessMax = 40.0f;

std::string CloudLabel(const StageClouds &clouds, size_t index) {
  const int percent = static_cast<int>(clouds.GetVolumes()[index].GetRemainingRatio() * kPercent + 0.5f);
  return std::to_string(index) + ": " + clouds.GetType(index).id + " (" + std::to_string(percent) + "%)";
}
} // namespace
#endif

void CloudObjectDebugUi::Draw(StageClouds &clouds, CloudOccluders &occluders, const Vector3 &eye, const Vector3 &target) {
#ifdef USE_IMGUI
  ImGui::SeparatorText("Cloud Objects: carve test");
  const int count = static_cast<int>(clouds.GetVolumes().size());
  if (count == 0) {
    ImGui::TextUnformatted("No clouds");
    return;
  }
  selected_ = std::clamp(selected_, 0, count - 1);

  if (ImGui::BeginCombo("Cloud", CloudLabel(clouds, selected_).c_str())) {
    for (int i = 0; i < count; ++i) {
      if (ImGui::Selectable(CloudLabel(clouds, i).c_str(), i == selected_)) {
        selected_ = i;
        positionSet_ = false; // 選び直したら、その雲の中心へ戻す
      }
    }
    ImGui::EndCombo();
  }

  if (!positionSet_) {
    position_ = clouds.GetVolumes()[selected_].GetCenter();
  }
  positionSet_ |= ImGui::DragFloat3("Hole Position", &position_.x, kPositionDragSpeed, 0.0f, 0.0f, "%.1f");
  if (ImGui::Button("To cloud center")) {
    positionSet_ = false;
  }
  ImGui::SameLine();
  if (ImGui::Button("Ahead of camera")) {
    const Vector3 forward = Normalize({target.x - eye.x, target.y - eye.y, target.z - eye.z});
    position_ = {eye.x + forward.x * aheadDistance_, eye.y + forward.y * aheadDistance_, eye.z + forward.z * aheadDistance_};
    positionSet_ = true;
  }
  ImGui::SliderFloat("Ahead Distance", &aheadDistance_, kAheadMin, kAheadMax, "%.0f");
  ImGui::SliderFloat("Hole Radius", &radius_, kRadiusMin, kRadiusMax, "%.1f");
  ImGui::SliderFloat("Hole Power", &power_, kPowerMin, kPowerMax, "%.2f");

  if (ImGui::Button("Carve")) {
    clouds.Carve(position_, radius_, power_);
  }
  ImGui::SameLine();
  if (ImGui::Button("Restore all clouds")) {
    clouds.RestoreAll();
  }

  // 後の手順の遮蔽とダメージ判定が使う読み取り関数の確認
  ImGui::Text("Remaining at hole position: %.2f", clouds.RemainingAt(position_));
  ImGui::Text("Remaining along camera - hole: %.1f", clouds.RemainingAlong(eye, position_));

  // 遮蔽: カメラから穴の位置までの雲の量が、しきい値以上なら、ロックオンできず、敵も撃たない
  ImGui::SeparatorText("Occlusion");
  float blockThickness = occluders.GetBlockThickness();
  if (ImGui::SliderFloat("Block Thickness", &blockThickness, kBlockThicknessMin, kBlockThicknessMax, "%.1f")) {
    occluders.SetBlockThickness(blockThickness);
  }
  const float thickness = occluders.ThicknessAlong(eye, position_);
  ImGui::Text("Thickness to hole: %.1f (%s)", thickness, thickness >= blockThickness ? "blocked" : "visible");
#else
  (void)clouds;
  (void)occluders;
  (void)eye;
  (void)target;
#endif
}
