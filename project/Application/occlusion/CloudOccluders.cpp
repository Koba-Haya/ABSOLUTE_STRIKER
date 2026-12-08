#include "CloudOccluders.h"

#include "Application/cloud/StageClouds.h"

float CloudOccluders::ThicknessAlong(const Vector3 &from, const Vector3 &to) const {
  const float edgeFade = clouds_.GetLook().edgeFade;
  float thickness = 0.0f;
  for (const CloudVolume &volume : clouds_.GetVolumes()) {
    thickness += volume.RemainingAlong(from, to, edgeFade) * volume.GetDensityScale();
  }
  return thickness;
}

bool CloudOccluders::IsSegmentBlocked(const Vector3 &from, const Vector3 &to) const {
  return ThicknessAlong(from, to) >= blockThickness_;
}
