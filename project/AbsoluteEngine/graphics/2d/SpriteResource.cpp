#include "SpriteResource.h"
#include "DirectXResourceUtils.h"
#include "Renderer.h"
#include "../../resources/AssetManager.h"
#include "TextureResource.h"
#include <cassert>
#include <d3d12.h>
#include <wrl/client.h>

struct SpriteResource::Impl {
  Microsoft::WRL::ComPtr<ID3D12Resource> vertexBuffer;
  Microsoft::WRL::ComPtr<ID3D12Resource> indexBuffer;
  std::shared_ptr<TextureResource> texture;
};

SpriteResource::SpriteResource() : pImpl_(std::make_unique<Impl>()) {}
SpriteResource::~SpriteResource() = default;

bool SpriteResource::Initialize(const std::string &texturePath) {
  auto *renderer = Renderer::GetInstance();

  pImpl_->texture = AbsoluteEngine::AssetManager::GetInstance()->Load<TextureResource>(texturePath);
  if (!pImpl_->texture)
    return false;

  SpriteVertex vertices[4] = {
      {{0.0f, 1.0f, 0.0f}, {0.0f, 1.0f}},
      {{0.0f, 0.0f, 0.0f}, {0.0f, 0.0f}},
      {{1.0f, 1.0f, 0.0f}, {1.0f, 1.0f}},
      {{1.0f, 0.0f, 0.0f}, {1.0f, 0.0f}},
  };
  uint16_t indices[6] = {0, 1, 2, 2, 1, 3};

  pImpl_->vertexBuffer = renderer->CreateUploadBuffer(sizeof(vertices));
  FillUploadBuffer(pImpl_->vertexBuffer.Get(), vertices, sizeof(vertices));

  pImpl_->indexBuffer = renderer->CreateUploadBuffer(sizeof(indices));
  FillUploadBuffer(pImpl_->indexBuffer.Get(), indices, sizeof(indices));

  return true;
}

unsigned long long SpriteResource::GetVBAddress() const {
  return pImpl_->vertexBuffer->GetGPUVirtualAddress();
}
unsigned int SpriteResource::GetVBSize() const {
  return (unsigned int)pImpl_->vertexBuffer->GetDesc().Width;
}
unsigned long long SpriteResource::GetIBAddress() const {
  return pImpl_->indexBuffer->GetGPUVirtualAddress();
}
unsigned int SpriteResource::GetIBSize() const {
  return (unsigned int)pImpl_->indexBuffer->GetDesc().Width;
}
std::shared_ptr<TextureResource> SpriteResource::GetTexture() const {
  return pImpl_->texture;
}