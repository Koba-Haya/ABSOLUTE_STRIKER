#pragma once
#include "PlayerParams.h"

#include <string>

// 自機の調整値のファイル(player/player_params.json)を読み、検証して、PlayerParams にする。また、調整 UI から保存する。
// ファイルの場所は、シーンやプレハブと同じ決まり(AssetPath::ResolveEditableData)。
//   エディタビルド(USE_IMGUI): ソースツリーの resources 配下を直接読み書きする(保存した値が、次の起動で、そのまま使われる)
//   配布ビルド: exe 基準の resources/app 配下(読み取りだけ)
// 読み込みで、ファイルが無い、書式が違う、値が不正のときは、探した場所と理由を表示してアプリを終了する(壊れた調整値で、黙って進まないため)。
namespace PlayerParamsLoader {
// 読み込んで返す(持ち主の GameData が、アプリの初期化で 1 回呼ぶ)
PlayerParams Load();

// params を、調整値のファイルへ書く(調整 UI の保存ボタン用。エディタビルドだけで使うこと)。
// 一時ファイルへ書いてから置き換えるので、途中で失敗しても、元のファイルは壊れない。
// 戻り値: 書けたら true。失敗したら false にして、理由を errorMessage へ入れる
bool Save(const PlayerParams& params, std::string& errorMessage);

// 調整値のファイルの場所(調整 UI が、保存先を見せるため)
std::string GetFilePath();
} // namespace PlayerParamsLoader
