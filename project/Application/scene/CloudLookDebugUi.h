#pragma once

class StageClouds;

// 地形の雲の色と濃さの調整用の UI(開発用)。Release(USE_IMGUI なし)では何も描かない
namespace CloudLookDebugUi {

// 呼び出し側が開いている ImGui のウィンドウの中に、折りたたみの見出し「Cloud Look」を出す
void Draw(StageClouds &clouds);

} // namespace CloudLookDebugUi
