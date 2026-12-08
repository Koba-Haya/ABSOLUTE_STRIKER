#include "GustCloudClearing.h"

#include "AbsoluteEngine/scene/GameObject.h"
#include "Application/actor/Bullet/GustComponent.h"
#include "StageClouds.h"

namespace GustCloudClearing {

void Apply(const std::vector<std::shared_ptr<AbsoluteEngine::GameObject>> &objects, StageClouds &clouds) {
  for (const auto &object : objects) {
    if (!object) continue;
    auto *gust = object->GetComponent<GustComponent>();
    if (!gust) continue;
    for (const GustComponent::ClearStamp &stamp : gust->ConsumeClearStamps()) {
      clouds.Carve(stamp.position, stamp.radius, stamp.power);
    }
  }
}

} // namespace GustCloudClearing
