#include "BossBalanceCatalog.h"

#include <array>
#include <filesystem>
#include <fstream>
#include <string>
#include <utility>

#include "AbsoluteEngine/base/AssetPath.h"
#include "Logger.h"
#include "externals/nlohmann/json.hpp"

namespace {
// ボスの調整値のファイルの場所(exe 基準。resources フォルダごと出力先へ複製される)。ファイル名は、ボスの種類の名前 + 拡張子(beetle.json など)
constexpr const char *kBalanceDirectory = "resources/app/boss/";
constexpr const char *kBalanceExtension = ".json";

// JSON の項目名
constexpr const char *kKeyMaxHp = "maxHp";
constexpr const char *kKeyPhases = "phases";
constexpr const char *kKeyShield = "shield";
constexpr const char *kKeyEnterHpRatio = "enterHpRatio";
constexpr const char *kKeyAttacks = "attacks";
constexpr const char *kKeyKind = "kind";
constexpr const char *kKeyIdleSec = "idleSec";
constexpr const char *kKeyTelegraphSec = "telegraphSec";
constexpr const char *kKeyChargeSec = "chargeSec";
constexpr const char *kKeyRecoverSec = "recoverSec";
constexpr const char *kKeySpeed = "speed";
constexpr const char *kKeyCount = "count";
constexpr const char *kKeySpreadAngleDeg = "spreadAngleDeg";
constexpr const char *kKeyLaunchIntervalSec = "launchIntervalSec";
constexpr const char *kKeyFlightSec = "flightSec";
constexpr const char *kKeyShieldHp = "shieldHp";
constexpr const char *kKeyDeploySeconds = "deploySeconds";
constexpr const char *kKeyTimeLimitSeconds = "timeLimitSeconds";
constexpr const char *kKeyWarningSeconds = "warningSeconds";
constexpr const char *kKeyBurstSeconds = "burstSeconds";
constexpr const char *kKeyBreakStaggerSeconds = "breakStaggerSeconds";
constexpr const char *kKeyBlastDamage = "blastDamage";

// 値の下限と上限
constexpr float kMinSeconds = 0.0f; // 秒数、角度、間隔は、0 以上
constexpr float kRatioMax = 1.0f;   // HP の割合の上限
constexpr int kMinCount = 0;        // 数は 0 以上(攻撃の種類によっては、さらに 1 以上を求める)
constexpr int kMinPositiveCount = 1;

// 攻撃の種類の名前(JSON の "kind" の文字列)と、コード側の BossAttackKind の対応表。攻撃の種類を増やすときは、ここに足す
constexpr std::pair<const char *, BossAttackKind> kAttackKindNames[] = {
    {"aimed", BossAttackKind::Aimed},
    {"spread", BossAttackKind::Spread},
    {"homingOrbs", BossAttackKind::HomingOrbs},
};

// 定義が正しくないときの終了。何が悪いかを、探したファイルの場所と一緒に表示する
[[noreturn]] void FailInvalid(const std::string &resolvedPath, const std::string &reason) {
  AbsoluteEngine::AssetPath::ReportMissingAndExit("boss balance is invalid (" + reason + ")", resolvedPath);
}

// 数値の項目を読む。無い、数値でない、下限より小さいときは、理由つきで終了する。
// where: エラー表示に出す、いまの場所("phases[1].attacks[0]" など)
float ReadFloat(const nlohmann::json &obj, const char *key, const std::string &where, const std::string &path, float minValue) {
  const auto it = obj.find(key);
  if (it == obj.end() || !it->is_number()) {
    FailInvalid(path, where + "." + key + " must be a number");
  }
  const float value = it->get<float>();
  if (value < minValue) {
    FailInvalid(path, where + "." + key + " must be >= " + std::to_string(minValue));
  }
  return value;
}

// 省略できる数値の項目。省略したときは fallback を返す(書くときは、ReadFloat と同じ検証)
float ReadFloatOr(const nlohmann::json &obj, const char *key, const std::string &where, const std::string &path, float minValue, float fallback) {
  return obj.contains(key) ? ReadFloat(obj, key, where, path, minValue) : fallback;
}

// 整数の項目を読む。無い、整数でない、下限より小さいときは、理由つきで終了する
int ReadInt(const nlohmann::json &obj, const char *key, const std::string &where, const std::string &path, int minValue) {
  const auto it = obj.find(key);
  if (it == obj.end() || !it->is_number_integer()) {
    FailInvalid(path, where + "." + key + " must be an integer");
  }
  const int value = it->get<int>();
  if (value < minValue) {
    FailInvalid(path, where + "." + key + " must be >= " + std::to_string(minValue));
  }
  return value;
}

// 省略できる整数の項目
int ReadIntOr(const nlohmann::json &obj, const char *key, const std::string &where, const std::string &path, int minValue, int fallback) {
  return obj.contains(key) ? ReadInt(obj, key, where, path, minValue) : fallback;
}

// 攻撃の種類の名前を BossAttackKind にする。表に無い名前のときは false
bool ParseAttackKind(const std::string &name, BossAttackKind &out) {
  for (const auto &entry : kAttackKindNames) {
    if (name == entry.first) {
      out = entry.second;
      return true;
    }
  }
  return false;
}

// 攻撃 1 つ(attacks の 1 要素)を読む。攻撃の種類ごとに必要な項目(弾速、数、飛行の時間)が正しいことも確かめる
BossAttackSpec ParseAttack(const nlohmann::json &entry, const std::string &where, const std::string &path) {
  if (!entry.is_object()) {
    FailInvalid(path, where + " must be an object");
  }
  const auto kindIt = entry.find(kKeyKind);
  if (kindIt == entry.end() || !kindIt->is_string()) {
    FailInvalid(path, where + "." + kKeyKind + " must be a string");
  }

  BossAttackKind kind = BossAttackKind::Aimed;
  const std::string kindName = kindIt->get<std::string>();
  if (!ParseAttackKind(kindName, kind)) {
    Logger::GetInstance().Log("[BossBalance] unknown attack kind \"%s\" at %s of %s", kindName.c_str(), where.c_str(), path.c_str());
    FailInvalid(path, where + "." + kKeyKind + " is unknown: \"" + kindName + "\"");
  }

  BossAttackSpec spec{};
  spec.kind = kind;
  spec.idleSec = ReadFloat(entry, kKeyIdleSec, where, path, kMinSeconds);
  spec.telegraphSec = ReadFloat(entry, kKeyTelegraphSec, where, path, kMinSeconds);
  spec.chargeSec = ReadFloat(entry, kKeyChargeSec, where, path, kMinSeconds);
  spec.recoverSec = ReadFloat(entry, kKeyRecoverSec, where, path, kMinSeconds);
  // 弾速、数、角度、誘導弾の項目は、使わない攻撃では省略できる(省略は 0)
  spec.speed = ReadFloatOr(entry, kKeySpeed, where, path, kMinSeconds, 0.0f);
  spec.count = ReadIntOr(entry, kKeyCount, where, path, kMinCount, 0);
  spec.spreadAngleDeg = ReadFloatOr(entry, kKeySpreadAngleDeg, where, path, kMinSeconds, 0.0f);
  spec.launchIntervalSec = ReadFloatOr(entry, kKeyLaunchIntervalSec, where, path, kMinSeconds, 0.0f);
  spec.flightSec = ReadFloatOr(entry, kKeyFlightSec, where, path, kMinSeconds, 0.0f);

  // 種類ごとに、使う項目が 0 のままだと、攻撃が成り立たない(弾が出ない、止まったまま)ので、ここで止める
  const bool usesSpeed = (kind == BossAttackKind::Aimed || kind == BossAttackKind::Spread);
  if (usesSpeed && spec.speed <= 0.0f) {
    FailInvalid(path, where + "." + kKeySpeed + " must be > 0 for this attack kind");
  }
  const bool usesCount = (kind == BossAttackKind::Spread || kind == BossAttackKind::HomingOrbs);
  if (usesCount && spec.count < kMinPositiveCount) {
    FailInvalid(path, where + "." + kKeyCount + " must be >= 1 for this attack kind");
  }
  if (kind == BossAttackKind::HomingOrbs && spec.flightSec <= 0.0f) {
    FailInvalid(path, where + "." + kKeyFlightSec + " must be > 0 for homingOrbs");
  }
  return spec;
}

// フェーズの配列を読む。フェーズの数、境目の並び、攻撃の有無を確かめる
std::array<BossPhaseBalance, kBossPhaseCount> ParsePhases(const nlohmann::json &root, const std::string &path) {
  const auto phasesIt = root.find(kKeyPhases);
  if (phasesIt == root.end() || !phasesIt->is_array() || phasesIt->size() != kBossPhaseCount) {
    FailInvalid(path, std::string("\"") + kKeyPhases + "\" must be an array of exactly " + std::to_string(kBossPhaseCount) + " phases");
  }

  std::array<BossPhaseBalance, kBossPhaseCount> phases;
  float previousRatio = kRatioMax; // 1 つ前の「入る」境目(2 番目以降のフェーズは、フェーズが進むほど小さくなる。最初のフェーズは境目なし)
  for (std::size_t i = 0; i < kBossPhaseCount; ++i) {
    const nlohmann::json &entry = (*phasesIt)[i];
    const std::string where = std::string(kKeyPhases) + "[" + std::to_string(i) + "]";
    if (!entry.is_object()) {
      FailInvalid(path, where + " must be an object");
    }

    BossPhaseBalance &phase = phases[i];
    phase.enterHpRatio = ReadFloat(entry, kKeyEnterHpRatio, where, path, kMinSeconds);
    if (i == 0) {
      if (phase.enterHpRatio != 0.0f) {
        FailInvalid(path, where + "." + kKeyEnterHpRatio + " of the first phase must be 0");
      }
    } else {
      // 2 番目以降: 0 より大きく、1 つ前の境目より小さい(0 だと、倒れる瞬間にしか入れない。1 つ前以上だと、順番が逆になる)
      if (phase.enterHpRatio <= 0.0f || phase.enterHpRatio >= previousRatio) {
        FailInvalid(path, where + "." + kKeyEnterHpRatio + " must be > 0 and smaller than the previous phase's boundary (" + std::to_string(previousRatio) + ")");
      }
      previousRatio = phase.enterHpRatio;
    }

    const auto attacksIt = entry.find(kKeyAttacks);
    if (attacksIt == entry.end() || !attacksIt->is_array() || attacksIt->empty()) {
      FailInvalid(path, where + "." + kKeyAttacks + " must be a non-empty array");
    }
    for (std::size_t a = 0; a < attacksIt->size(); ++a) {
      phase.attacks.push_back(ParseAttack((*attacksIt)[a], where + "." + kKeyAttacks + "[" + std::to_string(a) + "]", path));
    }
  }
  return phases;
}

// シールドの数値を読む
BossShieldParams ParseShield(const nlohmann::json &root, const std::string &path) {
  const auto it = root.find(kKeyShield);
  if (it == root.end() || !it->is_object()) {
    FailInvalid(path, std::string("\"") + kKeyShield + "\" must be an object");
  }
  const std::string where = kKeyShield;

  BossShieldParams shield;
  shield.shieldHp = ReadInt(*it, kKeyShieldHp, where, path, kMinPositiveCount); // 耐久が 0 以下だと、展開した瞬間に壊れている扱いになる
  shield.deploySeconds = ReadFloat(*it, kKeyDeploySeconds, where, path, kMinSeconds);
  shield.timeLimitSeconds = ReadFloat(*it, kKeyTimeLimitSeconds, where, path, kMinSeconds);
  shield.warningSeconds = ReadFloat(*it, kKeyWarningSeconds, where, path, kMinSeconds);
  shield.burstSeconds = ReadFloat(*it, kKeyBurstSeconds, where, path, kMinSeconds);
  shield.breakStaggerSeconds = ReadFloat(*it, kKeyBreakStaggerSeconds, where, path, kMinSeconds);
  shield.blastDamage = ReadInt(*it, kKeyBlastDamage, where, path, kMinCount);
  return shield;
}

// 種類 1 つ分のファイルを読む
BossBalance LoadOne(BossKind kind) {
  const std::string assetPath = std::string(kBalanceDirectory) + GetBossKindName(kind) + kBalanceExtension;
  const std::filesystem::path path = AbsoluteEngine::AssetPath::Resolve(assetPath);
  const std::string pathText = path.string();

  std::ifstream file(path);
  if (!file) {
    AbsoluteEngine::AssetPath::ReportMissingAndExit("boss balance file", pathText);
  }

  nlohmann::json root;
  try {
    root = nlohmann::json::parse(file);
  } catch (const nlohmann::json::exception &e) {
    FailInvalid(pathText, e.what());
  }
  if (!root.is_object()) {
    FailInvalid(pathText, "the root must be an object");
  }

  const int maxHp = ReadInt(root, kKeyMaxHp, "root", pathText, kMinPositiveCount);
  return BossBalance(maxHp, ParsePhases(root, pathText), ParseShield(root, pathText));
}
} // namespace

void BossBalanceCatalog::Load() {
  balances_.clear();
  // BossKind の値の順に読む(Get が、種類の値で引けるように)
  for (std::size_t i = 0; i < kBossKindCount; ++i) {
    const BossKind kind = static_cast<BossKind>(i);
    balances_.push_back(LoadOne(kind));
    Logger::GetInstance().Log("[BossBalance] loaded: %s", GetBossKindName(kind));
  }
}
