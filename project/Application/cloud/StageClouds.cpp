#include "StageClouds.h"

#include <algorithm>
#include <cmath>

#include "Application/camera/RailCameraComponent.h"
#include "AbsoluteEngine/graphics/Renderer.h"
#include "AbsoluteEngine/graphics/cloud/CloudDensitySampler.h"

namespace {
// 晴らすのに必要な量の基準になる大きさ(3 軸の halfSize の平均がこの値なら、clearResistance がそのまま必要な量)
constexpr float kReferenceHalfSize = 10.0f;
// 雲ごとのノイズのずらし(番号に掛けて小数部を取る。割り切れない値にして、似た形が並ばないようにする)
constexpr Vector3 kNoiseOffsetStep{0.618f, 0.381f, 0.173f};

float Fraction(float value) { return value - std::floor(value); }
} // namespace

void StageClouds::Initialize(const CloudCatalog &catalog, const std::vector<CloudPlacement> &placements,
                             const RailCameraComponent &rail) {
  catalog_ = &catalog;
  placements_ = &placements;
  tones_.clear();
  for (const CloudToneDefinition &tone : catalog.GetTones()) {
    tones_.push_back(tone.tone);
  }
  volumes_.clear();
  volumes_.reserve(placements.size());
  for (const CloudPlacement &placement : placements) {
    const CloudTypeDefinition &type = catalog.GetTypes()[placement.typeIndex];
    const AbsoluteEngine::RailFrame frame = rail.GetRailFrame(placement.distance);
    const Vector3 center{frame.position.x + frame.right.x * placement.lateral,
                         frame.position.y + frame.right.y * placement.lateral + placement.height,
                         frame.position.z + frame.right.z * placement.lateral};
    const float number = static_cast<float>(volumes_.size());
    const Vector3 noiseOffset{Fraction(number * kNoiseOffsetStep.x), Fraction(number * kNoiseOffsetStep.y),
                              Fraction(number * kNoiseOffsetStep.z)};
    volumes_.emplace_back(center, type.halfSize, noiseOffset, type.densityScale, tones_[type.toneIndex]);
  }
}

void StageClouds::Draw(Renderer *renderer, const Vector3 &sunDirection, float time) {
  noise_ = renderer->GetCloudNoise();
  drawTime_ = time;
  renderer->AddCloudObjects(look_, volumes_, sunDirection, time);
}

float StageClouds::OpticalDepthAlong(const Vector3 &from, const Vector3 &to, float stopAt) const {
  if (!noise_ || !look_.enabled) {
    return 0.0f;
  }
  return CloudDensitySampler::OpticalDepth(volumes_, look_, drawTime_, *noise_, from, to, stopAt);
}

const CloudTypeDefinition &StageClouds::GetType(size_t index) const {
  return catalog_->GetTypes()[(*placements_)[index].typeIndex];
}

const std::string &StageClouds::GetToneName(size_t toneIndex) const { return catalog_->GetTones()[toneIndex].id; }

void StageClouds::SetTone(size_t toneIndex, const CloudTone &tone) {
  tones_[toneIndex] = tone;
  for (size_t i = 0; i < volumes_.size(); ++i) {
    if (GetType(i).toneIndex == toneIndex) {
      volumes_[i].SetTone(tone);
    }
  }
}

void StageClouds::ResetLook() {
  look_ = MakeCloudObjectSettings();
  for (size_t i = 0; i < tones_.size(); ++i) {
    SetTone(i, catalog_->GetTones()[i].tone);
  }
}

int StageClouds::Carve(const Vector3 &position, float radius, float power) {
  int changed = 0;
  for (size_t i = 0; i < volumes_.size(); ++i) {
    const Vector3 &half = volumes_[i].GetHalfSize();
    const float meanHalfSize = (half.x + half.y + half.z) / 3.0f;
    const float required = GetType(i).clearResistance * meanHalfSize / kReferenceHalfSize;
    if (volumes_[i].Carve(position, radius, power / required)) {
      ++changed;
    }
  }
  return changed;
}

void StageClouds::RestoreAll() {
  for (CloudVolume &volume : volumes_) {
    volume.Restore();
  }
}

float StageClouds::RemainingAt(const Vector3 &position) const {
  float remaining = 0.0f;
  for (const CloudVolume &volume : volumes_) {
    remaining = (std::max)(remaining, volume.RemainingAt(position, look_.edgeFade));
  }
  return remaining;
}

float StageClouds::RemainingAlong(const Vector3 &from, const Vector3 &to) const {
  float sum = 0.0f;
  for (const CloudVolume &volume : volumes_) {
    sum += volume.RemainingAlong(from, to, look_.edgeFade);
  }
  return sum;
}
