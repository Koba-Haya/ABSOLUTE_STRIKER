#pragma once
#include "../../../AbsoluteEngine/graphics/primitive/RibbonTrail.h"

/// <summary>
/// 軌跡(リボン)を、暗い影の帯を下に敷いてから、光る帯を重ねて描くクラス。
/// 光る帯(加算合成)だけだと、明るい空や雲の上で白く飛んで見えなくなる。
/// そこで、同じ軌跡を、少し太い暗い帯(通常のアルファ合成)でも描き、光る帯の輪郭を残す。
/// (レティクルの「ぼかした影 + 明るい形」と同じ考え方)
/// 描くだけで状態は持たない。ホーミング弾の尾と、切り離した尾の両方が、同じ描き方を使うためにまとめている。
/// </summary>
class ShadowedRibbonPainter {
public:
    /// <summary>
    /// 影の帯 → 光る帯の順で、軌跡を描く。シーンの Draw の中で呼ぶ。
    /// 描いている間だけ trail の幅と色を一時的に変え、描き終えたら元へ戻す。
    /// </summary>
    /// <param name="trail">描く軌跡</param>
    static void Draw(RibbonTrail& trail);
};
