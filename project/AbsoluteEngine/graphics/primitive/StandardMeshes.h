#pragma once
#include <d3d12.h>

#include "GpuMesh.h"

/// <summary>
/// 多くの描画物が共有する、決まった形のメッシュ(ビルボードの板、スプライトの板)の置き場。Renderer が 1 つ持つ。
///
/// 分けた理由: 以前は、ArcRing や EnergyOrb は 1 つ(弾 1 発、玉 1 つ)ごとに、SpriteResource はテクスチャごとに、同じ形の板の
/// バッファを作っていた。形が同じなら、GPU のバッファは全体で 1 つで足りる。Renderer に直接メンバを足すと、Renderer が
/// さらに大きくなるので、共有のメッシュは、この部品にまとめた。
///
/// 使い方: Initialize(Renderer の初期化で 1 回)-> 各 Draw 関数が、パイプラインと定数バッファを設定してから GetXxx().Draw(cmdList)
/// </summary>
class StandardMeshes {
public:
  /// 共有のメッシュを作る。失敗したら false
  bool Initialize(ID3D12Device *device);

  /// ビルボードの板(-1 〜 +1。ArcRing、EnergyOrb などの、板 1 枚 + シェーダーの演出が使う)
  const GpuMesh &GetBillboardQuad() const { return billboardQuad_; }
  /// スプライトの板(0 〜 1。Sprite が使う)
  const GpuMesh &GetSpriteQuad() const { return spriteQuad_; }

private:
  GpuMesh billboardQuad_;
  GpuMesh spriteQuad_;
};
