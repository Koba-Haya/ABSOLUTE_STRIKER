#include "BossBalanceCatalog.h"

#include <array>
#include <filesystem>
#include <fstream>
#include <string>
#include <utility>

#include "../../data/JsonFieldReader.h"
#include "AbsoluteEngine/base/AssetPath.h"
#include "Logger.h"
#include "externals/nlohmann/json.hpp"

namespace {
// ボスの調整値のファイルの場所(exe 基準。resources フォルダごと出力先へ複製される)。ファイル名は、ボスの種類の名前 + 拡張子(beetle.json など)
constexpr const char *kBalanceDirectory = "resources/app/boss/";
constexpr const char *kBalanceExtension = ".json";
// エラー表示に出す、ファイルの種類の名前
constexpr const char *kLabel = "boss balance";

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
constexpr int kMinCount = 0;        // 数は 0 以上(攻撃の種類によっては、さらに 1 以上を求める)
constexpr int kMinPositiveCount = 1;

// 攻撃の種類の名前(JSON の "kind" の文字列)と、コード側の BossAttackKind の対応表。攻撃の種類を増やすときは、ここに足す
constexpr std::pair<const char *, BossAttackKind> kAttackKindNames[] = {
    {"aimed", BossAttackKind::Aimed},
    {"spread", BossAttackKind::Spread},
    {"homingOrbs", BossAttackKind::HomingOrbs},
};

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
BossAttackSpec ParseAttack(const JsonFieldReader &entry) {
  BossAttackKind kind = BossAttackKind::Aimed;
  const std::string kindName = entry.String(kKeyKind);
  if (!ParseAttackKind(kindName, kind)) {
    Logger::GetInstance().Log("[BossBalance] unknown attack kind \"%s\" at %s", kindName.c_str(), entry.Path(kKeyKind).c_str());
    entry.Fail(entry.Path(kKeyKind) + " is unknown: \"" + kindName + "\"");
  }

  BossAttackSpec spec{};
  spec.kind = kind;
  spec.idleSec = entry.Float(kKeyIdleSec, kMinSeconds);
  spec.telegraphSec = entry.Float(kKeyTelegraphSec, kMinSeconds);
  spec.chargeSec = entry.Float(kKeyChargeSec, kMinSeconds);
  spec.recoverSec = entry.Float(kKeyRecoverSec, kMinSeconds);
  // 弾速、数、角度、誘導弾の項目は、使わない攻撃では省略できる(省略は 0)
  spec.speed = entry.FloatOr(kKeySpeed, kMinSeconds, 0.0f);
  spec.count = entry.IntOr(kKeyCount, kMinCount, 0);
  spec.spreadAngleDeg = entry.FloatOr(kKeySpreadAngleDeg, kMinSeconds, 0.0f);
  spec.launchIntervalSec = entry.FloatOr(kKeyLaunchIntervalSec, kMinSeconds, 0.0f);
  spec.flightSec = entry.FloatOr(kKeyFlightSec, kMinSeconds, 0.0f);

  // 種類ごとに、使う項目が 0 のままだと、攻撃が成り立たない(弾が出ない、止まったまま)ので、ここで止める
  const bool usesSpeed = (kind == BossAttackKind::Aimed || kind == BossAttackKind::Spread);
  if (usesSpeed && spec.speed <= 0.0f) {
    entry.Fail(entry.Path(kKeySpeed) + " must be > 0 for this attack kind");
  }
  const bool usesCount = (kind == BossAttackKind::Spread || kind == BossAttackKind::HomingOrbs);
  if (usesCount && spec.count < kMinPositiveCount) {
    entry.Fail(entry.Path(kKeyCount) + " must be >= 1 for this attack kind");
  }
  if (kind == BossAttackKind::HomingOrbs && spec.flightSec <= 0.0f) {
    entry.Fail(entry.Path(kKeyFlightSec) + " must be > 0 for homingOrbs");
  }
  return spec;
}

// フェーズの配列を読む。フェーズの数、境目の並び、攻撃の有無を確かめる
std::array<BossPhaseBalance, kBossPhaseCount> ParsePhases(const JsonFieldReader &root, const std::string &filePath) {
  const nlohmann::json &phasesJson = root.Array(kKeyPhases);
  if (phasesJson.size() != kBossPhaseCount) {
    root.Fail(root.Path(kKeyPhases) + " must have exactly " + std::to_string(kBossPhaseCount) + " phases");
  }

  std::array<BossPhaseBalance, kBossPhaseCount> phases;
  float previousRatio = 1.0f; // 1 つ前の「入る」境目(2 番目以降のフェーズは、フェーズが進むほど小さくなる。最初のフェーズは境目なし)
  for (std::size_t i = 0; i < kBossPhaseCount; ++i) {
    const std::string where = root.Path(kKeyPhases) + "[" + std::to_string(i) + "]";
    const JsonFieldReader entry(phasesJson[i], where, filePath, kLabel);

    BossPhaseBalance &phase = phases[i];
    phase.enterHpRatio = entry.Float(kKeyEnterHpRatio, 0.0f, 1.0f);
    if (i == 0) {
      if (phase.enterHpRatio != 0.0f) {
        entry.Fail(entry.Path(kKeyEnterHpRatio) + " of the first phase must be 0");
      }
    } else {
      // 2 番目以降: 0 より大きく、1 つ前の境目より小さい(0 だと、倒れる瞬間にしか入れない。1 つ前以上だと、順番が逆になる)
      if (phase.enterHpRatio <= 0.0f || phase.enterHpRatio >= previousRatio) {
        entry.Fail(entry.Path(kKeyEnterHpRatio) + " must be > 0 and smaller than the previous phase's boundary (" + std::to_string(previousRatio) + ")");
      }
      previousRatio = phase.enterHpRatio;
    }

    const nlohmann::json &attacksJson = entry.Array(kKeyAttacks);
    if (attacksJson.empty()) {
      entry.Fail(entry.Path(kKeyAttacks) + " must not be empty");
    }
    for (std::size_t a = 0; a < attacksJson.size(); ++a) {
      const JsonFieldReader attack(attacksJson[a], entry.Path(kKeyAttacks) + "[" + std::to_string(a) + "]", filePath, kLabel);
      phase.attacks.push_back(ParseAttack(attack));
    }
  }
  return phases;
}

// シールドの数値を読む
BossShieldParams ParseShield(const JsonFieldReader &root) {
  const JsonFieldReader shieldReader = root.Object(kKeyShield);

  BossShieldParams shield;
  shield.shieldHp = shieldReader.Int(kKeyShieldHp, kMinPositiveCount); // 耐久が 0 以下だと、展開した瞬間に壊れている扱いになる
  shield.deploySeconds = shieldReader.Float(kKeyDeploySeconds, kMinSeconds);
  shield.timeLimitSeconds = shieldReader.Float(kKeyTimeLimitSeconds, kMinSeconds);
  shield.warningSeconds = shieldReader.Float(kKeyWarningSeconds, kMinSeconds);
  shield.burstSeconds = shieldReader.Float(kKeyBurstSeconds, kMinSeconds);
  shield.breakStaggerSeconds = shieldReader.Float(kKeyBreakStaggerSeconds, kMinSeconds);
  shield.blastDamage = shieldReader.Int(kKeyBlastDamage, kMinCount);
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

  nlohmann::json rootJson;
  try {
    rootJson = nlohmann::json::parse(file);
  } catch (const nlohmann::json::exception &e) {
    AbsoluteEngine::AssetPath::ReportMissingAndExit(std::string(kLabel) + " is invalid (" + e.what() + ")", pathText);
  }

  const JsonFieldReader root(rootJson, "root", pathText, kLabel);
  const int maxHp = root.Int(kKeyMaxHp, kMinPositiveCount);
  return BossBalance(maxHp, ParsePhases(root, pathText), ParseShield(root));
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
