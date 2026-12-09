#pragma once
#include "PlayerParams.h"

// 自機の調整値のファイル(resources/app/player/player_params.json)を読み、検証して、PlayerParams にする。
// ファイルが無い、書式が違う、値が不正のときは、探した場所と理由を表示してアプリを終了する(壊れた調整値で、黙って進まないため)。
namespace PlayerParamsLoader {
// 読み込んで返す(持ち主の GameData が、アプリの初期化で 1 回呼ぶ)
PlayerParams Load();
} // namespace PlayerParamsLoader
