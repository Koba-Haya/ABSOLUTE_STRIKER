#include "EnemyShootUtil.h"
#include "AbsoluteEngine/scene/GameObject.h"
#include "../Player/PlayerComponent.h"
#include "../Player/ReticleAim.h"
#include "AbsoluteEngine/scene/IScreenView.h"
#include "Application/occlusion/OcclusionWorld.h"

namespace EnemyShootUtil {

bool IsHiddenFromCamera(const AbsoluteEngine::IScreenView& screen, const AbsoluteEngine::GameObject& body) {
    if (!screen.HasCamera()) return false;
    return OcclusionWorld::GetInstance().IsBodyBlocked(screen.GetEye(), body.GetTransform().translate, ReticleAim::TargetRadius(body),
                                                      OccluderKind::kIsland | OccluderKind::kCloud);
}

void HideGate::Update(const AbsoluteEngine::IScreenView& screen, const AbsoluteEngine::GameObject& body, float deltaTime) {
    if (IsHiddenFromCamera(screen, body)) {
        visibleTime_ = 0.0f; // 隠れた。出てきたら、待ち時間を最初から数える
    } else {
        visibleTime_ += deltaTime;
    }
}

} // namespace EnemyShootUtil
