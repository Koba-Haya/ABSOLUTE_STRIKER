#pragma once

class CloudOccluders;
class StageClouds;

// 地形の雲の色、濃さ、縁の見せ方、動き方、狙える条件の調整用の UI(開発用)。Release(USE_IMGUI なし)では何も描かない
namespace CloudLookDebugUi {

// 呼び出し側が開いている ImGui のウィンドウの中に、折りたたみの見出し「Cloud Look」を出す
void Draw(StageClouds &clouds, CloudOccluders &occluders);

} // namespace CloudLookDebugUi
