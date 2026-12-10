#include "MappedUploadBuffer.h"
#include "DirectXResourceUtils.h"

#include <utility>

MappedUploadBuffer::~MappedUploadBuffer() { Release(); }

MappedUploadBuffer::MappedUploadBuffer(MappedUploadBuffer &&other) noexcept
    : resource_(std::move(other.resource_)),
      mapped_(std::exchange(other.mapped_, nullptr)), // 移した元は、Map した先を持たない(二重の Unmap を防ぐ)
      size_(std::exchange(other.size_, 0)) {}

MappedUploadBuffer &MappedUploadBuffer::operator=(MappedUploadBuffer &&other) noexcept {
  if (this != &other) {
    // 自分が持っていたバッファを先に手放してから、相手のものを受け取る
    Release();
    resource_ = std::move(other.resource_);
    mapped_ = std::exchange(other.mapped_, nullptr);
    size_ = std::exchange(other.size_, 0);
  }
  return *this;
}

bool MappedUploadBuffer::Create(ID3D12Device *device, UINT64 sizeInBytes) {
  Release();
  if (!device || sizeInBytes == 0) {
    return false;
  }

  Microsoft::WRL::ComPtr<ID3D12Resource> resource = TryCreateUploadBuffer(device, sizeInBytes);
  if (!resource) {
    return false;
  }
  void *mapped = nullptr;
  if (FAILED(resource->Map(0, nullptr, &mapped)) || !mapped) {
    return false; // resource はここで解放される
  }

  // 作るのと Map が両方できたときだけ、持ち主になる(途中で失敗したときに、半端な状態を残さない)
  resource_ = resource;
  mapped_ = mapped;
  size_ = sizeInBytes;
  return true;
}

void MappedUploadBuffer::SetName(const wchar_t *name) {
  if (resource_ && name) {
    resource_->SetName(name);
  }
}

void MappedUploadBuffer::Release() {
  if (resource_ && mapped_) {
    resource_->Unmap(0, nullptr);
  }
  mapped_ = nullptr;
  size_ = 0;
  resource_.Reset();
}
