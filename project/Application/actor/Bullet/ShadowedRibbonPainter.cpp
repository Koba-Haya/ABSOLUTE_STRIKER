#include "ShadowedRibbonPainter.h"
#include "Renderer.h"

namespace {
// 影の帯の幅は、光る帯の幅のこの倍にする。光る帯の周りに、暗い縁が出る
constexpr float kShadowWidthScale = 1.5f;

// 影の帯の色(暗い紺)。線形の値。橙の光る帯とも、青い空とも、白い雲とも離れた暗さにしている
constexpr float kShadowRed = 0.02f;
constexpr float kShadowGreen = 0.02f;
constexpr float kShadowBlue = 0.08f;

// 影の帯のアルファ。リボンのシェーダは、端と尾に向かってアルファを薄くする(端は 0 に近づく)。
// 1 より大きくしておくと、薄れる途中の部分も出力が 1 に張り付き、縁の近くまで濃い影になる(出力は最後に 1 で切られる)
constexpr float kShadowAlpha = 1.5f;
} // namespace

void ShadowedRibbonPainter::Draw(RibbonTrail& trail) {
    // 光る帯の幅と色を覚えておき、影を描いたあとに戻す
    const float glowWidth = trail.GetWidth();
    const Vector4 glowColor = trail.GetColor();

    // 影の帯: 通常のアルファ合成。先に描いて、光る帯が上に乗るようにする
    trail.SetWidth(glowWidth * kShadowWidthScale);
    trail.SetColor({ kShadowRed, kShadowGreen, kShadowBlue, kShadowAlpha });
    Renderer::GetInstance()->DrawRibbon(trail, BlendMode::Alpha);

    // 光る帯: 元の幅と色で、加算合成
    trail.SetWidth(glowWidth);
    trail.SetColor(glowColor);
    Renderer::GetInstance()->DrawRibbon(trail, BlendMode::Add);
}
