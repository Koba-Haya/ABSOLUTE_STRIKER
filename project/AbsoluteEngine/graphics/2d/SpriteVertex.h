#pragma once
#include "Vector.h"

// スプライト(2D の板)の頂点。位置(xyz)と UV。
// 分けた理由: SpriteResource、SpriteBatchDrawer、BitmapFont、共通の板(QuadMeshes)が、同じ頂点の形を使う。
// SpriteResource.h に置いたままだと、板の定義(primitive)が 2D の部品(SpriteResource)を include することになるので、
// 頂点の形だけを、この小さなヘッダに分けた
struct SpriteVertex {
  Vector3 pos;
  Vector2 uv;
};
