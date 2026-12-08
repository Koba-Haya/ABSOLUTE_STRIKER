#include "EnemyShootUtil.h"
#include "AbsoluteEngine/scene/GameObject.h"
#include "../Player/PlayerComponent.h"
#include "AbsoluteEngine/scene/IScreenView.h"
#include "Application/occlusion/OcclusionWorld.h"

namespace EnemyShootUtil {

bool IsHiddenFromCamera(const AbsoluteEngine::IScreenView& screen, const Vector3& position) {
    if (!screen.HasCamera()) return false;
    return OcclusionWorld::GetInstance().IsSegmentBlocked(screen.GetEye(), position, OccluderKind::kIsland | OccluderKind::kCloud);
}

void HideGate::Update(const AbsoluteEngine::IScreenView& screen, const Vector3& position, float deltaTime) {
    if (IsHiddenFromCamera(screen, position)) {
        visibleTime_ = 0.0f; // 隠れた。出てきたら、待ち時間を最初から数える
    } else {
        visibleTime_ += deltaTime;
    }
}

} // namespace EnemyShootUtil
