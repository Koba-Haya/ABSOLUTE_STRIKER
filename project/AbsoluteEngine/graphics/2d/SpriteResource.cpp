#include "SpriteResource.h"
#include "../../resources/AssetManager.h"
#include "TextureResource.h"

struct SpriteResource::Impl {
  std::shared_ptr<TextureResource> texture;
};

SpriteResource::SpriteResource() : pImpl_(std::make_unique<Impl>()) {}
SpriteResource::~SpriteResource() = default;

bool SpriteResource::Initialize(const std::string &texturePath) {
  pImpl_->texture = AbsoluteEngine::AssetManager::GetInstance()->Load<TextureResource>(texturePath);
  if (!pImpl_->texture)
    return false;

  return true;
}

std::shared_ptr<TextureResource> SpriteResource::GetTexture() const {
  return pImpl_->texture;
}