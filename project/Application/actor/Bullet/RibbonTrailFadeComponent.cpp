#include "RibbonTrailFadeComponent.h"
#include "ShadowedRibbonPainter.h"

void RibbonTrailFadeComponent::Initialize(const RibbonTrail& trail) {
    trail_ = trail;
}

void RibbonTrailFadeComponent::Update(float deltaTime) {
    if (!GetOwner()) return;

    // 新しい点は記録せず、点を古くするだけ。寿命の割合で先細りとフェードが進み、尾が縮んで消える
    trail_.Fade(deltaTime);

    // 帯を作れなくなったら、尾は消えきった。GameObject ごと破棄する(実際の削除はシーンが行う)
    if (!trail_.HasRibbon()) {
        GetOwner()->Destroy();
    }
}

void RibbonTrailFadeComponent::Draw() {
    // 弾の尾と同じ描き方(影の帯 + 光る帯)で、消えていく尾を描く
    ShadowedRibbonPainter::Draw(trail_);
}
