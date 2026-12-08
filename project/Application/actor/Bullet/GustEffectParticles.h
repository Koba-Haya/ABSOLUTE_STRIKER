#pragma once
#include <cstdint>

// 突風の演出(竜巻の足元の煙、飛び散る風の粒)が使う、粒のグループの名前と画像。
// どちらも、アルファ合成で、雲の合成のあとに描く(雲の中を飛んでも見えるように)
namespace GustEffectParticles {
constexpr const char *kSmokeGroupName = "GustSmoke";
constexpr const char *kSmokeTexturePath = "resources/app/title/puff.png";
constexpr const char *kSparkGroupName = "GustSpark";
constexpr const char *kSparkTexturePath = "resources/app/particle/boss_streak.png";
constexpr uint32_t kSmokeMaxInstances = 600;
constexpr uint32_t kSparkMaxInstances = 600;

// 2 つのグループを、無いものだけ作る
void EnsureGroups();
} // namespace GustEffectParticles
