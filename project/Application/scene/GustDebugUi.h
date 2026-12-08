#pragma once

class PlayerComponent;
class StageClouds;

// 突風の調整用の UI(開発用)。Release(USE_IMGUI なし)では何も描かない
namespace GustDebugUi {

// 呼び出し側が開いている ImGui のウィンドウの中に、折りたたみの見出し「Gust」を出す。
// clouds: 撃ち直して確かめるために、晴らした雲を元に戻すのに使う
void Draw(PlayerComponent &player, StageClouds &clouds);

} // namespace GustDebugUi
