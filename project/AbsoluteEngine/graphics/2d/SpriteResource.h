#pragma once
#include "SpriteVertex.h"
#include "Vector.h"
#include <memory>
#include <string>

class TextureResource;

// スプライトの絵(テクスチャ)の入れ物。SpriteManager が、同じ画像を 1 つだけ読むために持つ。
// 板(頂点とインデックス)は持たない。形がどのスプライトでも同じなので、Renderer の StandardMeshes のスプライトの板を共有する
// (以前は、テクスチャごとに、同じ板のバッファを作っていた)
class SpriteResource {
public:
  SpriteResource();
  ~SpriteResource(); // 実装は .cpp へ

  bool Initialize(const std::string &texturePath);

  std::shared_ptr<TextureResource> GetTexture() const;

private:
  struct Impl;
  std::unique_ptr<Impl> pImpl_;
};