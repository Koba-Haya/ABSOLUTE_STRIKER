#include "Sprite.h"
#include "DirectXCommon.h"
#include "GpuConstantBuffer.h"
#include "Renderer.h"
#include "SpriteManager.h"
#include "SpriteResource.h"
#include "TextureResource.h"
#include <cassert>
#include <d3d12.h>
#include <wrl/client.h>

// DirectX依存のメンバを隠蔽する構造体
struct Sprite::Impl {
  // 色と UV 変換、変換行列の定数バッファ(作るときに Map し、壊すまで Map したまま。後片付けは部品に任せる)
  GpuConstantBuffer<Sprite::MaterialCB> material;
  GpuConstantBuffer<Sprite::TransformCB> transform;
  std::shared_ptr<SpriteResource> resource;
};

Sprite::Sprite() : pImpl_(std::make_unique<Impl>()) {}
Sprite::~Sprite() = default;

bool Sprite::Initialize(const CreateInfo &info) {
  auto *renderer = Renderer::GetInstance();

  // 1. SpriteManager経由でリソースを取得
  pImpl_->resource = SpriteManager::GetInstance()->Load(info.texturePath);
  if (!pImpl_->resource)
    return false;

  // 2. 定数バッファ作成
  ID3D12Device *device = renderer->GetDX()->GetDevice();
  if (!pImpl_->material.Initialize(device) || !pImpl_->transform.Initialize(device)) {
    assert(false && "Sprite: 定数バッファを作れない");
    return false;
  }

  // 初期値
  color_ = info.color;
  scale_ = {info.size.x, info.size.y, 1.0f};

  return true;
}

void Sprite::Draw() {
  if (!pImpl_->material.IsReady() || !pImpl_->transform.IsReady())
    return;

  // 行列の更新
  worldMatrix_ = MakeAffineMatrix(scale_, rotation_, position_);

  // 定数バッファの書き換え (Worldのみ。WVPはRendererで合成)
  pImpl_->material.Get()->color = color_;
  pImpl_->material.Get()->uvTransform = uvMatrix_;
  pImpl_->transform.Get()->World = worldMatrix_;

  // Rendererに自分自身の描画を依頼
  Renderer::GetInstance()->DrawSprite(this);
}

unsigned long long Sprite::GetMaterialCBAddress() const {
  return pImpl_->material.GetGpuAddress();
}

unsigned long long Sprite::GetTransformCBAddress() const {
  return pImpl_->transform.GetGpuAddress();
}

SpriteResource *Sprite::GetResource() const { return pImpl_->resource.get(); }

Sprite::TransformCB *Sprite::GetTransformMapped() {
  return pImpl_->transform.Get();
}

D3D12_GPU_DESCRIPTOR_HANDLE Sprite::GetTextureHandle() const {
  if (overrideTextureHandle_.ptr != 0) {
    return overrideTextureHandle_;
  }
  return pImpl_->resource->GetTexture()->GetSrvGpu();
}