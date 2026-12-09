#include "CloudCatalog.h"

#include <filesystem>
#include <fstream>

#include "AbsoluteEngine/base/AssetPath.h"
#include "AbsoluteEngine/graphics/cloud/CloudMaskAtlas.h"
#include "externals/nlohmann/json.hpp"

namespace {
// 定義のファイル(exe 基準。Application/resources が resources/app へ複製される)
constexpr const char *kTypesPath = "resources/app/cloud/cloudTypes.json";
constexpr const char *kPlacementsPath = "resources/app/cloud/cloudPlacements.json";
constexpr const char *kDemoPlacementsPath = "resources/app/cloud/cloudPlacements_demo.json";

// JSON の項目名
constexpr const char *kKeyTones = "tones";
constexpr const char *kKeyTone = "tone";
constexpr const char *kKeyLitColor = "litColor";
constexpr const char *kKeyShadowColor = "shadowColor";
constexpr const char *kKeyTypes = "types";
constexpr const char *kKeyId = "id";
constexpr const char *kKeyHalfSize = "halfSize";
constexpr const char *kKeyDensityScale = "densityScale";
constexpr const char *kKeyClearResistance = "clearResistance";
constexpr const char *kKeyClouds = "clouds";
constexpr const char *kKeyType = "type";
constexpr const char *kKeyDistance = "distance";
constexpr const char *kKeyLateral = "lateral";
constexpr const char *kKeyHeight = "height";

constexpr size_t kVectorComponentCount = 3;

[[noreturn]] void FailInvalid(const std::string &path, const std::string &reason) {
  AbsoluteEngine::AssetPath::ReportMissingAndExit("cloud definition is invalid (" + reason + ")", path);
}

// エラーの文に使う、要素の場所の表記(例: "types[2].halfSize")
std::string EntryLabel(const char *list, size_t index, const char *key) {
  return std::string(list) + "[" + std::to_string(index) + "]." + key;
}

// ファイルを読み、list という名前の、空でない配列を返す
nlohmann::json ReadList(const std::string &path, const char *list) {
  std::ifstream file{std::filesystem::path(path)};
  if (!file) {
    AbsoluteEngine::AssetPath::ReportMissingAndExit("cloud definition file", path);
  }
  nlohmann::json root;
  try {
    root = nlohmann::json::parse(file);
  } catch (const nlohmann::json::exception &e) {
    FailInvalid(path, e.what());
  }
  const auto it = root.find(list);
  if (it == root.end() || !it->is_array() || it->empty()) {
    FailInvalid(path, std::string(list) + " must be a non-empty array");
  }
  return *it;
}

// 数値の項目を読む(省略したら既定値のまま)
void ReadNumber(const nlohmann::json &entry, const char *key, float &target, const std::string &label, const std::string &path) {
  const auto it = entry.find(key);
  if (it == entry.end()) return;
  if (!it->is_number()) {
    FailInvalid(path, label + " must be a number");
  }
  target = it->get<float>();
}

// 空でない文字列の項目を読む(必須)
std::string ReadName(const nlohmann::json &entry, const char *key, const std::string &label, const std::string &path) {
  const auto it = entry.find(key);
  if (it == entry.end() || !it->is_string() || it->get<std::string>().empty()) {
    FailInvalid(path, label + " must be a non-empty string");
  }
  return it->get<std::string>();
}
// 3 つの 0 以上の数の配列を読む(省略したら既定値のまま)
void ReadVector(const nlohmann::json &entry, const char *key, Vector3 &target, const std::string &label, const std::string &path) {
  const auto it = entry.find(key);
  if (it == entry.end()) return;
  bool valid = it->is_array() && it->size() == kVectorComponentCount;
  for (size_t i = 0; valid && i < kVectorComponentCount; ++i) {
    valid = (*it)[i].is_number() && (*it)[i].get<float>() >= 0.0f;
  }
  if (!valid) {
    FailInvalid(path, label + " must be an array of 3 numbers (0 or more)");
  }
  target = {(*it)[0].get<float>(), (*it)[1].get<float>(), (*it)[2].get<float>()};
}
} // namespace

void CloudCatalog::Load() {
  const std::string typesPath = AbsoluteEngine::AssetPath::Resolve(kTypesPath).string();

  // 色
  const nlohmann::json toneList = ReadList(typesPath, kKeyTones);
  tones_.clear();
  for (size_t i = 0; i < toneList.size(); ++i) {
    const nlohmann::json &entry = toneList[i];
    CloudToneDefinition tone;
    tone.id = ReadName(entry, kKeyId, EntryLabel(kKeyTones, i, kKeyId), typesPath);
    ReadVector(entry, kKeyLitColor, tone.tone.lit, EntryLabel(kKeyTones, i, kKeyLitColor), typesPath);
    ReadVector(entry, kKeyShadowColor, tone.tone.shadow, EntryLabel(kKeyTones, i, kKeyShadowColor), typesPath);
    tones_.push_back(std::move(tone));
  }

  // 種類
  const nlohmann::json typeList = ReadList(typesPath, kKeyTypes);
  types_.clear();
  for (size_t i = 0; i < typeList.size(); ++i) {
    const nlohmann::json &entry = typeList[i];
    CloudTypeDefinition type;
    type.id = ReadName(entry, kKeyId, EntryLabel(kKeyTypes, i, kKeyId), typesPath);
    for (const auto &existing : types_) {
      if (existing.id == type.id) FailInvalid(typesPath, "duplicate id \"" + type.id + "\"");
    }

    const std::string halfSizeLabel = EntryLabel(kKeyTypes, i, kKeyHalfSize);
    ReadVector(entry, kKeyHalfSize, type.halfSize, halfSizeLabel, typesPath);
    if (type.halfSize.x <= 0.0f || type.halfSize.y <= 0.0f || type.halfSize.z <= 0.0f) {
      FailInvalid(typesPath, halfSizeLabel + " must be positive");
    }
    const std::string toneId = ReadName(entry, kKeyTone, EntryLabel(kKeyTypes, i, kKeyTone), typesPath);
    while (type.toneIndex < tones_.size() && tones_[type.toneIndex].id != toneId) {
      ++type.toneIndex;
    }
    if (type.toneIndex == tones_.size()) {
      FailInvalid(typesPath, EntryLabel(kKeyTypes, i, kKeyTone) + " is unknown: \"" + toneId + "\"");
    }
    ReadNumber(entry, kKeyDensityScale, type.densityScale, EntryLabel(kKeyTypes, i, kKeyDensityScale), typesPath);
    ReadNumber(entry, kKeyClearResistance, type.clearResistance, EntryLabel(kKeyTypes, i, kKeyClearResistance), typesPath);
    if (type.densityScale <= 0.0f || type.clearResistance <= 0.0f) {
      FailInvalid(typesPath, "densityScale and clearResistance of \"" + type.id + "\" must be positive");
    }
    types_.push_back(std::move(type));
  }

  // 配置
  LoadPlacements_(kPlacementsPath, placements_);
  LoadPlacements_(kDemoPlacementsPath, demoPlacements_);
}

void CloudCatalog::LoadPlacements_(const char *path, std::vector<CloudPlacement> &placements) const {
  const std::string placementsPath = AbsoluteEngine::AssetPath::Resolve(path).string();
  const nlohmann::json cloudList = ReadList(placementsPath, kKeyClouds);
  if (cloudList.size() > kMaxCloudVolumes) {
    FailInvalid(placementsPath, "too many clouds (max " + std::to_string(kMaxCloudVolumes) + ")");
  }
  placements.clear();
  for (size_t i = 0; i < cloudList.size(); ++i) {
    const nlohmann::json &entry = cloudList[i];
    CloudPlacement placement;
    const std::string typeId = ReadName(entry, kKeyType, EntryLabel(kKeyClouds, i, kKeyType), placementsPath);
    while (placement.typeIndex < types_.size() && types_[placement.typeIndex].id != typeId) {
      ++placement.typeIndex;
    }
    if (placement.typeIndex == types_.size()) {
      FailInvalid(placementsPath, EntryLabel(kKeyClouds, i, kKeyType) + " is unknown: \"" + typeId + "\"");
    }
    ReadNumber(entry, kKeyDistance, placement.distance, EntryLabel(kKeyClouds, i, kKeyDistance), placementsPath);
    ReadNumber(entry, kKeyLateral, placement.lateral, EntryLabel(kKeyClouds, i, kKeyLateral), placementsPath);
    ReadNumber(entry, kKeyHeight, placement.height, EntryLabel(kKeyClouds, i, kKeyHeight), placementsPath);
    placements.push_back(placement);
  }
}
