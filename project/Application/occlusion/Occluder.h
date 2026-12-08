#pragma once
#include "Type/Vector.h"
#include <cstdint>

// 遮蔽物(視線や弾を遮るもの)の種類。ビット旗として扱い、問い合わせ側が「どの種類を遮蔽として扱うか」を選ぶ。
// 種類ごとに、遮られたときの意味が違うため(島: 弾も止まる、雲: 弾は通り抜ける)、問い合わせのたびに選べるようにしている。
// 新しい種類(雲など)を足すときは、ここに旗を足して、IOccluderSet を実装したクラスを OcclusionWorld へ登録する
namespace OccluderKind {
constexpr uint32_t kIsland = 1u << 0; // 浮島。完全に隠す(見えない、ロックオンできない、弾が当たらない、撃たない)
constexpr uint32_t kCloud = 1u << 1;  // 地形の雲。ロックオンできない、敵は撃たず突進も始めない。弾は通り抜ける
constexpr uint32_t kAll = 0xFFFFFFFFu; // すべての種類
} // namespace OccluderKind

// 同じ種類の遮蔽物のまとまり。「2 点を結ぶ線分が、このまとまりのどれかに遮られるか」だけを答える。
// 責務を問い合わせ 1 つに絞ることで、島(円柱)と雲(別の形)のように、形も持ち方も違う遮蔽物を、同じ窓口で扱える
class IOccluderSet {
public:
  virtual ~IOccluderSet() = default;

  // このまとまりの種類(OccluderKind の旗 1 つ)
  virtual uint32_t GetKind() const = 0;

  // 点 from から点 to までの線分が、このまとまりのどれかに遮られるなら true。
  // 端点が遮蔽物の内側にある場合も、遮られるとみなす。毎フレーム、弾の数だけ呼ばれるので、軽く保つこと
  virtual bool IsSegmentBlocked(const Vector3 &from, const Vector3 &to) const = 0;

  // 点 from から見て、中心 center、半径 radius の物体が隠れているなら true。
  // 既定は中心への線分だけで決める(島)。体のどれだけが見えるかで決めたいもの(雲)は、上書きする
  virtual bool IsBodyBlocked(const Vector3 &from, const Vector3 &center, float radius) const {
    (void)radius;
    return IsSegmentBlocked(from, center);
  }
};
