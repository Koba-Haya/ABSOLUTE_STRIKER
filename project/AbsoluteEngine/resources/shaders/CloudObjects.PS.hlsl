#include "Fullscreen.hlsli"
#include "VolumeCloud.hlsli"

// 地形の雲(ワールドに置いた多数の雲)を、全部まとめて 1 回の全画面パスで描く。ボリューム雲のパス 2 の代わりで、
// 出力の形(rgb = 雲の光、a = 1 - 透過率)と、拡大して重ねるパス 3(VolumeCloudComposite.PS)は同じ。
//
// 画素ごとの手順:
//   1. 視線が通る雲(楕円体)を調べ、手前から kMaxHits 個まで集める。
//   2. 区間が重なる雲はまとめて 1 つの区間にして、手前の区間から順に進む(重なりの部分は、濃い方の値を使う)。
//   3. 濃さは、雲海の箱の形と同じ作り方(ShapeDensity)に、残量マスの値を掛ける。晴れた所は 0 になる。
// 見た目の共通の値(しきい値、光、風など)は定数バッファ、雲ごとの値(位置、大きさ)は gClouds から読む。

// C++ の CloudObjectGpuData::Instance と同じ並び
struct CloudInstance {
    float32_t3 center;
    float32_t densityScale;  // 濃さの倍率
    float32_t3 halfSize;
    uint32_t maskSlot;       // 残量マスの区画の番号
    float32_t3 noiseOffset;  // 形のノイズを引く位置のずらし(同じ形が並ばないように)
    float32_t3 litColor;     // 光が当たる面の色(雲の種類ごと)
    float32_t3 shadowColor;  // 影の側の色(雲の種類ごと)
};

StructuredBuffer<CloudInstance> gClouds : register(t4);
Texture3D<float32_t> gMaskAtlas : register(t5); // 全部の雲の残量マス(区画に分けて並べたもの)
SamplerState gClamp : register(s0);             // 線形補間 + 端を引き伸ばす

// 残量マスの分割数と区画の並び。C++ の CloudVolume.h と CloudMaskAtlas.h の値と同じにすること
static const float32_t3 kMaskSize = float32_t3(16.0f, 8.0f, 16.0f);
static const uint32_t kMaskColumns = 8u;
static const uint32_t kMaskRows = 16u;

static const uint32_t kMaxHits = 8u;          // 1 本の視線で扱う雲の数の上限(手前から)
static const uint32_t kMaxTotalSteps = 96u;   // 1 本の視線の、歩数の合計の上限
static const float32_t kMinRemaining = 0.002f;
// 上側の空の光の色味(雲の litColor を掛けて使う)
static const float32_t3 kObjectAmbientHigh = float32_t3(0.80f, 0.86f, 1.00f);
// 薄い部分の幅を狭くするときの境目(gEdgeHardness が 1 のとき、この範囲だけが中間の濃さになる)
static const float32_t kHardRemainingLow = 0.35f; // 残量がこれ以下は、晴れた扱い
static const float32_t kHardRemainingHigh = 0.65f; // 残量がこれ以上は、全部ある扱い
static const float32_t kHardShapeHigh = 0.18f;     // 模様の濃さがこれ以上は、最も濃い扱い
// 模様の動き方(C++ の CloudMotionStyle の値の間の境目)
static const float32_t kMotionBoilFrom = 0.5f;
static const float32_t kMotionSwirlFrom = 1.5f;
static const float32_t kDetailMotionRatio = 2.0f;  // 細かい模様は、大きな形より速く動かす(形が崩れながら動くように)

struct Hit {
    float32_t tNear;
    float32_t tFar;
    uint32_t index;
};

// 視線と、雲の楕円体の交差。箱の角には雲が無いので、箱ではなく楕円体で区間を求める(歩数を無駄にしない)
bool RayEllipsoid(float32_t3 origin, float32_t3 dir, CloudInstance cloud, out float32_t tNear, out float32_t tFar) {
    // 楕円体が半径 1 の球になる座標で解く(t の値は、元の座標と同じ)
    float32_t3 o = (origin - cloud.center) / cloud.halfSize;
    float32_t3 d = dir / cloud.halfSize;
    float32_t a = dot(d, d);
    float32_t b = dot(o, d);
    float32_t c = dot(o, o) - 1.0f;
    float32_t discriminant = b * b - a * c;
    tNear = 0.0f;
    tFar = 0.0f;
    if (discriminant <= 0.0f) {
        return false;
    }
    float32_t root = sqrt(discriminant);
    tNear = (-b - root) / a;
    tFar = (-b + root) / a;
    return tFar > 0.0f;
}

// 残量マスの値(0 から 1)。unit: 雲の箱の中の位置(各軸 0 から 1)
float32_t SampleRemaining(uint32_t slot, float32_t3 unit) {
    // 区画の外の値を混ぜないように、端のマスの中心より外へは出さない
    float32_t3 texel = clamp(unit * kMaskSize, 0.5f, kMaskSize - 0.5f);
    float32_t3 tile = float32_t3(float32_t(slot % kMaskColumns), float32_t(slot / kMaskColumns), 0.0f);
    float32_t3 atlasSize = kMaskSize * float32_t3(float32_t(kMaskColumns), float32_t(kMaskRows), 1.0f);
    return gMaskAtlas.SampleLevel(gClamp, (tile * kMaskSize + texel) / atlasSize, 0.0f);
}

// 縦の軸(y)の周りに回す
float32_t3 RotateY(float32_t3 v, float32_t angle) {
    float32_t s;
    float32_t c;
    sincos(angle, s, c);
    return float32_t3(v.x * c - v.z * s, v.y, v.x * s + v.z * c);
}

// 模様を引く位置を、動き方に合わせてずらす。local: 雲の中心から見た位置。rate: 速さの倍率
float32_t3 MovedPosition(CloudInstance cloud, float32_t3 local, float32_t rate) {
    if (gMotionStyle < kMotionBoilFrom) {
        return local - gWindVelocity * gTime; // 風で流れる(大きな形も細かい模様も同じ速さ)
    }
    float32_t distance = gMotionSpeed * rate * gTime;
    if (gMotionStyle < kMotionSwirlFrom) {
        return local - float32_t3(0.0f, distance, 0.0f); // 下から上へ
    }
    return RotateY(local, distance / max(cloud.halfSize.x, cloud.halfSize.z)); // 外周が速さのとおりに回る
}

// 点 p の、雲 1 個の濃さ
float32_t CloudInstanceDensity(CloudInstance cloud, float32_t3 p, bool useDetail) {
    float32_t3 local = p - cloud.center;
    float32_t3 n = local / cloud.halfSize;
    float32_t fade = 1.0f - smoothstep(1.0f - max(gEdgeFade, kMinEdgeFade), 1.0f, length(n));
    if (fade <= 0.0f) {
        return 0.0f;
    }
    float32_t remaining = SampleRemaining(cloud.maskSlot, n * 0.5f + 0.5f);
    remaining = lerp(remaining, smoothstep(kHardRemainingLow, kHardRemainingHigh, remaining), gEdgeHardness);
    if (remaining <= kMinRemaining) {
        return 0.0f; // 晴れた所は、ノイズを引かずに終わる
    }
    // 模様は動く。残量マスは箱に固定なので、開けた穴は同じ場所に残る
    float32_t3 shapePos = MovedPosition(cloud, local, 1.0f) * gNoiseScale + cloud.noiseOffset;
    float32_t3 detailPos = MovedPosition(cloud, local, kDetailMotionRatio) * gNoiseScale + cloud.noiseOffset;
    float32_t4 shape = gShape.SampleLevel(gWrap, shapePos, 0.0f);
    float32_t density = ShapeDensity(shape, detailPos, fade, gThreshold, 0.0f, useDetail, 0.0f);
    density = lerp(density, smoothstep(0.0f, kHardShapeHigh, density), gEdgeHardness);
    return density * remaining * cloud.densityScale;
}

// まとめた区間に含まれる雲(hits[first] から hits[end - 1])の、点 p の濃さ。重なる所は濃い方。
// heightRatio: 濃い方の雲の中の高さ(0 = 下、1 = 上)。dominant: 濃い方の雲の番号(色を決めるのに使う)
float32_t GroupDensity(Hit hits[kMaxHits], uint32_t first, uint32_t end, float32_t3 p, bool useDetail, out float32_t heightRatio,
                       out uint32_t dominant) {
    float32_t density = 0.0f;
    heightRatio = 0.5f;
    dominant = hits[first].index;
    [loop]
    for (uint32_t i = first; i < end; ++i) {
        CloudInstance cloud = gClouds[hits[i].index];
        float32_t d = CloudInstanceDensity(cloud, p, useDetail);
        if (d > density) {
            density = d;
            dominant = hits[i].index;
            heightRatio = saturate(0.5f + (p.y - cloud.center.y) / (2.0f * cloud.halfSize.y));
        }
    }
    return density;
}

VolumeCloudResult MarchCloudObjects(float32_t3 origin, float32_t3 dir, float32_t sceneDistance, float32_t2 pixel) {
    VolumeCloudResult result;
    result.color = float32_t3(0.0f, 0.0f, 0.0f);
    result.transmittance = 1.0f;

    // 1. 視線が通る雲を、入口の近い順に集める(挿入して並べる。上限を超えたら、遠いものを捨てる)
    Hit hits[kMaxHits];
    uint32_t hitCount = 0u;
    uint32_t cloudCount = (uint32_t)gObjectCount;
    [loop]
    for (uint32_t i = 0u; i < cloudCount; ++i) {
        CloudInstance cloud = gClouds[i];
        float32_t tNear;
        float32_t tFar;
        if (!RayEllipsoid(origin, dir, cloud, tNear, tFar)) {
            continue;
        }
        tNear = max(tNear, 0.0f);
        tFar = min(tFar, sceneDistance); // 物体の向こう側の雲は見えない
        if (tFar <= tNear || (hitCount == kMaxHits && tNear >= hits[kMaxHits - 1u].tNear)) {
            continue;
        }
        uint32_t slot = min(hitCount, kMaxHits - 1u);
        [loop]
        while (slot > 0u && hits[slot - 1u].tNear > tNear) {
            hits[slot] = hits[slot - 1u];
            --slot;
        }
        hits[slot].tNear = tNear;
        hits[slot].tFar = tFar;
        hits[slot].index = i;
        hitCount = min(hitCount + 1u, kMaxHits);
    }
    if (hitCount == 0u) {
        return result;
    }

    // 通る長さの合計(歩数の上限に収まる歩幅を決めるため)
    float32_t covered = 0.0f;
    float32_t coveredEnd = 0.0f;
    [loop]
    for (uint32_t i = 0u; i < hitCount; ++i) {
        covered += max(hits[i].tFar - max(hits[i].tNear, coveredEnd), 0.0f);
        coveredEnd = max(coveredEnd, hits[i].tFar);
    }
    float32_t minStepLength = covered / (float32_t)kMaxTotalSteps;

    float32_t steps = clamp(gSteps, 1.0f, (float32_t)kMaxSteps);
    float32_t jitter = PixelJitter(pixel);
    float32_t phase = Phase(dot(dir, gSunDirection));
    uint32_t lightCount = (uint32_t)clamp(gLightSteps, 0.0f, (float32_t)kMaxLightSteps);

    // 2. 手前の区間から順に進む
    uint32_t first = 0u;
    [loop]
    while (first < hitCount && result.transmittance >= kOpaqueCutoff) {
        // 区間が重なる雲をまとめる。歩幅は、含まれる雲のいちばん小さいもの(雲の平均の直径を gSteps 分割)に合わせる
        float32_t groupStart = hits[first].tNear;
        float32_t groupEnd = hits[first].tFar;
        float32_t stepLength = 0.0f;
        uint32_t end = first;
        [loop]
        while (end < hitCount && hits[end].tNear <= groupEnd) {
            float32_t3 halfSize = gClouds[hits[end].index].halfSize;
            float32_t nominal = (halfSize.x + halfSize.y + halfSize.z) * (2.0f / 3.0f) / steps;
            stepLength = end == first ? nominal : min(stepLength, nominal);
            groupEnd = max(groupEnd, hits[end].tFar);
            ++end;
        }
        stepLength = max(stepLength, minStepLength);

        uint32_t count = min((uint32_t)ceil((groupEnd - groupStart) / stepLength), kMaxTotalSteps);
        [loop]
        for (uint32_t i = 0u; i < count; ++i) {
            float32_t tStart = groupStart + stepLength * (float32_t)i;
            float32_t dt = min(stepLength, groupEnd - tStart);
            float32_t3 p = origin + dir * (tStart + dt * jitter);
            float32_t heightRatio;
            uint32_t dominant;
            float32_t density = GroupDensity(hits, first, end, p, true, heightRatio, dominant);
            if (density <= kMinDensity) {
                continue;
            }
            float32_t stepTransmittance = exp(-density * gExtinction * dt);

            // 光: 太陽(途中の雲に遮られずに届く分 * 位相)と、空からの光(上ほど明るい)。色は雲の種類ごと
            float32_t lightDepth = 0.0f;
            float32_t3 lightPos = p;
            float32_t lightStep = gLightStepLength;
            [loop]
            for (uint32_t l = 0u; l < lightCount; ++l) {
                lightPos += gSunDirection * lightStep;
                float32_t unusedHeight;
                uint32_t unusedDominant;
                lightDepth += GroupDensity(hits, first, end, lightPos, false, unusedHeight, unusedDominant) * lightStep;
                lightStep *= kLightStepGrowth;
            }
            float32_t lift = saturate(heightRatio + gShadowLift * (1.0f - heightRatio));
            float32_t3 litColor = gClouds[dominant].litColor;
            float32_t3 ambient = lerp(gClouds[dominant].shadowColor, kObjectAmbientHigh * litColor, lift) * gAmbientIntensity;
            float32_t3 sun = kSunColor * litColor * gSunIntensity * exp(-lightDepth * gExtinction) * phase;

            result.color += result.transmittance * (1.0f - stepTransmittance) * (ambient + sun);
            result.transmittance *= stepTransmittance;
            if (result.transmittance < kOpaqueCutoff) {
                break;
            }
        }
        first = end;
    }
    result.color = CompressHighlights(result.color);
    return result;
}

struct PixelShaderOutput {
    float32_t4 color : SV_TARGET0;
};

PixelShaderOutput main(VertexShaderOutput input) {
    PixelShaderOutput output;
    float32_t2 ndc = float32_t2(input.texcoord.x * 2.0f - 1.0f, 1.0f - input.texcoord.y * 2.0f);
    float32_t3 dir = RayDirectionFromNdc(ndc);
    float32_t sceneDistance = gSceneDistance.Load(int3(int2(input.position.xy), 0));

    VolumeCloudResult cloud = MarchCloudObjects(gCameraPosition, dir, sceneDistance, input.position.xy);
    output.color = float32_t4(cloud.color, 1.0f - cloud.transmittance);
    return output;
}
