#include "PlayerParamsLoader.h"

#include <filesystem>
#include <fstream>
#include <string>

#include "../../data/JsonFieldReader.h"
#include "AbsoluteEngine/base/AssetPath.h"
#include "Logger.h"
#include "externals/nlohmann/json.hpp"

namespace {
// 調整値のファイルの場所(exe 基準。resources フォルダごと出力先へ複製される)
constexpr const char *kParamsPath = "resources/app/player/player_params.json";
// エラー表示に出す、ファイルの種類の名前
constexpr const char *kLabel = "player params";

// JSON の項目名
constexpr const char *kKeyMaxHp = "maxHp";
constexpr const char *kKeyLockOn = "lockOn";
constexpr const char *kKeyMaxTargets = "maxTargets";
constexpr const char *kKeyRadiusPixels = "radiusPixels";
constexpr const char *kKeyMovement = "movement";
constexpr const char *kKeyCursorSpeed = "cursorSpeed";
constexpr const char *kKeyFollowSpeed = "followSpeed";
constexpr const char *kKeyCameraDistance = "cameraDistance";
constexpr const char *kKeyDodge = "dodge";
constexpr const char *kKeyDuration = "duration";
constexpr const char *kKeyCooldown = "cooldown";
constexpr const char *kKeyMinCooldown = "minCooldown";
constexpr const char *kKeyCursorOffsetPixels = "cursorOffsetPixels";
constexpr const char *kKeyAim = "aim";
constexpr const char *kKeyDefaultDistance = "defaultDistance";
constexpr const char *kKeyMaxDistance = "maxDistance";
constexpr const char *kKeyMinDepthBeyondPlayer = "minDepthBeyondPlayer";
constexpr const char *kKeyGuideReticleRatio = "guideReticleRatio";
constexpr const char *kKeyBank = "bank";
constexpr const char *kKeyMaxRoll = "maxRoll";
constexpr const char *kKeyMaxPitch = "maxPitch";
constexpr const char *kKeySpeed = "speed";
constexpr const char *kKeyHoming = "homing";
constexpr const char *kKeyRadius = "radius";
constexpr const char *kKeyDurationSec = "durationSec";
constexpr const char *kKeySideOffsetMax = "sideOffsetMax";
constexpr const char *kKeyUpOffsetMin = "upOffsetMin";
constexpr const char *kKeyUpOffsetMax = "upOffsetMax";
constexpr const char *kKeyGust = "gust";
constexpr const char *kKeyInterval = "interval";
constexpr const char *kKeyRange = "range";
constexpr const char *kKeyStartRadius = "startRadius";
constexpr const char *kKeyEndRadius = "endRadius";
constexpr const char *kKeyStartPower = "startPower";
constexpr const char *kKeyEndPower = "endPower";
constexpr const char *kKeyVisualScale = "visualScale";
constexpr const char *kKeyMinIntervalScale = "minIntervalScale";

// 値の範囲
constexpr int kMinHp = 1;            // 最大 HP は 1 以上(0 だと、始まった瞬間に倒れている)
constexpr int kMinCount = 0;         // ロックオンの数は 0 以上
constexpr float kMinValue = 0.0f;    // 距離、時間、角度などは 0 以上
constexpr float kRatioMax = 1.0f;    // 割合の上限
} // namespace

PlayerParams PlayerParamsLoader::Load() {
  const std::filesystem::path path = AbsoluteEngine::AssetPath::Resolve(kParamsPath);
  const std::string pathText = path.string();

  std::ifstream file(path);
  if (!file) {
    AbsoluteEngine::AssetPath::ReportMissingAndExit("player params file", pathText);
  }

  nlohmann::json rootJson;
  try {
    rootJson = nlohmann::json::parse(file);
  } catch (const nlohmann::json::exception &e) {
    AbsoluteEngine::AssetPath::ReportMissingAndExit(std::string(kLabel) + " is invalid (" + e.what() + ")", pathText);
  }

  const JsonFieldReader root(rootJson, "root", pathText, kLabel);
  PlayerParams params;
  params.maxHp = root.Int(kKeyMaxHp, kMinHp);

  const JsonFieldReader lockOn = root.Object(kKeyLockOn);
  params.lockOn.maxTargets = lockOn.Int(kKeyMaxTargets, kMinCount);
  params.lockOn.radiusPixels = lockOn.Float(kKeyRadiusPixels, kMinValue);

  // カーソルの速さは、マウスの移動量を方向へ直すときの割り算の分母になる。カメラの距離は、可動域を求める平面の距離。どちらも 0 では成り立たない
  const JsonFieldReader movement = root.Object(kKeyMovement);
  params.movement.cursorSpeed = movement.PositiveFloat(kKeyCursorSpeed);
  params.movement.followSpeed = movement.Float(kKeyFollowSpeed, kMinValue);
  params.movement.cameraDistance = movement.PositiveFloat(kKeyCameraDistance);

  // 回避の時間は、進み具合(経過 / 時間)の分母になるので、0 では成り立たない
  const JsonFieldReader dodge = root.Object(kKeyDodge);
  params.dodge.duration = dodge.PositiveFloat(kKeyDuration);
  params.dodge.cooldown = dodge.Float(kKeyCooldown, kMinValue);
  params.dodge.minCooldown = dodge.Float(kKeyMinCooldown, kMinValue);
  params.dodge.cursorOffsetPixels = dodge.Float(kKeyCursorOffsetPixels, kMinValue);
  if (params.dodge.minCooldown > params.dodge.cooldown) {
    dodge.Fail(dodge.Path(kKeyMinCooldown) + " must be <= " + kKeyCooldown);
  }

  const JsonFieldReader aim = root.Object(kKeyAim);
  params.aim.defaultDistance = aim.PositiveFloat(kKeyDefaultDistance);
  params.aim.maxDistance = aim.PositiveFloat(kKeyMaxDistance);
  params.aim.minDepthBeyondPlayer = aim.Float(kKeyMinDepthBeyondPlayer, kMinValue);
  params.aim.guideReticleRatio = aim.Float(kKeyGuideReticleRatio, kMinValue, kRatioMax);

  const JsonFieldReader bank = root.Object(kKeyBank);
  params.bank.maxRoll = bank.Float(kKeyMaxRoll, kMinValue);
  params.bank.maxPitch = bank.Float(kKeyMaxPitch, kMinValue);
  params.bank.speed = bank.Float(kKeySpeed, kMinValue);

  const JsonFieldReader homing = root.Object(kKeyHoming);
  params.homing.radius = homing.Float(kKeyRadius, kMinValue);
  params.homing.durationSec = homing.PositiveFloat(kKeyDurationSec);
  params.homing.sideOffsetMax = homing.Float(kKeySideOffsetMax, kMinValue);
  params.homing.upOffsetMin = homing.Float(kKeyUpOffsetMin, kMinValue);
  params.homing.upOffsetMax = homing.Float(kKeyUpOffsetMax, kMinValue);
  // 乱数の範囲(最小から最大)として使うので、最小が最大を超えると成り立たない
  if (params.homing.upOffsetMin > params.homing.upOffsetMax) {
    homing.Fail(homing.Path(kKeyUpOffsetMin) + " must be <= " + kKeyUpOffsetMax);
  }

  const JsonFieldReader gust = root.Object(kKeyGust);
  params.gust.interval = gust.Float(kKeyInterval, kMinValue);
  params.gust.speed = gust.Float(kKeySpeed, kMinValue);
  params.gust.range = gust.Float(kKeyRange, kMinValue);
  params.gust.startRadius = gust.Float(kKeyStartRadius, kMinValue);
  params.gust.endRadius = gust.Float(kKeyEndRadius, kMinValue);
  params.gust.startPower = gust.Float(kKeyStartPower, kMinValue);
  params.gust.endPower = gust.Float(kKeyEndPower, kMinValue);
  params.gust.visualScale = gust.Float(kKeyVisualScale, kMinValue);
  // 間隔の倍率の下限は、0 より大きく 1 以下(0 だと、強化で間隔が 0 になり、連射が止まらなくなる)
  params.minGustIntervalScale = gust.PositiveFloat(kKeyMinIntervalScale);
  if (params.minGustIntervalScale > kRatioMax) {
    gust.Fail(gust.Path(kKeyMinIntervalScale) + " must be <= " + std::to_string(kRatioMax));
  }

  Logger::GetInstance().Log("[PlayerParams] loaded: %s", pathText.c_str());
  return params;
}
