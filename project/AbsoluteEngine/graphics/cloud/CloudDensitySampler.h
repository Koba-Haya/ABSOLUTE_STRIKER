#pragma once
#include <vector>

#include "AbsoluteEngine/graphics/VolumeCloudSettings.h"
#include "CloudVolume.h"

class CloudNoiseTextures;

// 地形の雲の濃さを、画面の描画と同じ作り方で CPU から調べる(模様の隙間、動き、晴らした穴を反映する)。
// shaders/CloudObjects.PS.hlsl の CloudInstanceDensity と MarchCloudObjects の写しなので、
// 片方の計算を変えたら、もう片方も同じに変えること。
//
// 分けた理由: 「見えている絵と判定をそろえる」ための計算だけを担当する。見えるかどうかのルールは呼び出し側が持つ
namespace CloudDensitySampler {

// 線分 from-to を通る間に雲が光を弱める量(光学的な厚み)。透けて届く光の割合は exp(-戻り値)。
// look と time は、描画に渡しているものと同じ値を渡す。stopAt を超えたら、そこで打ち切る
float OpticalDepth(const std::vector<CloudVolume> &volumes, const VolumeCloudSettings &look, float time,
                   const CloudNoiseTextures &noise, const Vector3 &from, const Vector3 &to, float stopAt);

} // namespace CloudDensitySampler
