#pragma once
#include <memory>
#include <vector>

class StageClouds;
namespace AbsoluteEngine {
class GameObject;
}

// 突風の通り道を、地形の雲へ反映する。突風(弾の部品)と雲(StageClouds)の、どちらも相手を知らずに済むように、間に置く
namespace GustCloudClearing {

// objects の中の突風が記録した場所を受け取り、clouds に穴を開ける。世界を更新したあとに、毎フレーム呼ぶ
void Apply(const std::vector<std::shared_ptr<AbsoluteEngine::GameObject>> &objects, StageClouds &clouds);

} // namespace GustCloudClearing
