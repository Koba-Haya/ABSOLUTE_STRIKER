#pragma once
#include <filesystem>

#include "AbsoluteEngine/base/AssetPath.h"

// セーブデータのファイルの場所を決める道具。
// 分けた理由: 継承(InheritanceState)と、ステージの進行(StageProgress)が、保存フォルダ("savedata")と、
// 「exe のあるフォルダの下」という場所の決め方を、それぞれコピーして持っていたため。
// 保存場所を変えたいとき(たとえば、保存フォルダの名前)は、ここだけを直す。
namespace SaveFile {
// 保存フォルダの名前(exe のあるフォルダの下)
inline constexpr const char *kSaveDirectory = "savedata";

/// セーブデータのファイルの場所(exe 基準)を返す。fileName: 保存するファイルの名前("progress.json" など)
inline std::filesystem::path GetPath(const char *fileName) {
  return AbsoluteEngine::AssetPath::GetExeDirectory() / kSaveDirectory / fileName;
}
} // namespace SaveFile
