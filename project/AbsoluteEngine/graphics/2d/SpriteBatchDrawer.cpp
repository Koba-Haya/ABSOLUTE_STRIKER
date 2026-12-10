#include "SpriteBatchDrawer.h"
#include "DirectXCommon.h"
#include "DirectXResourceUtils.h"
#include "Renderer.h"
#include <cassert>
#include <cstddef>
#include <vector>

namespace {
constexpr uint32_t kVerticesPerQuad = 4;
constexpr uint32_t kIndicesPerQuad = 6;
// クワッド内のインデックスの並び(Sprite の単位四角形と同じ)
constexpr uint16_t kQuadIndexPattern[kIndicesPerQuad] = {0, 1, 2, 2, 1, 3};

} // namespace

void SpriteBatchDrawer::Initialize(Renderer *renderer) {
  ID3D12Device *device = renderer->GetDX()->GetDevice();

  // 頂点バッファ(毎フレーム書き換えるので Upload ヒープに置き、Map したままにする)
  [[maybe_unused]] const bool verticesReady = vertices_.Initialize(device, kVerticesPerQuad * kMaxQuads);
  assert(verticesReady && "SpriteBatchDrawer: vertex buffer create failed");

  // インデックスバッファ(中身は固定なので、最初に全部書く。Map、コピー、Unmap は FillUploadBuffer に任せる)
  // 描画時は BaseVertexLocation で頂点の開始位置をずらすので、インデックスは 0 起点のままでよい
  std::vector<uint16_t> indices(static_cast<size_t>(kIndicesPerQuad) * kMaxQuads);
  for (uint32_t quad = 0; quad < kMaxQuads; ++quad) {
    for (uint32_t i = 0; i < kIndicesPerQuad; ++i) {
      indices[quad * kIndicesPerQuad + i] =
          static_cast<uint16_t>(quad * kVerticesPerQuad + kQuadIndexPattern[i]);
    }
  }
  indexBuffer_ = renderer->CreateUploadBuffer(sizeof(uint16_t) * indices.size());
  [[maybe_unused]] const bool indicesFilled = FillUploadBuffer(indexBuffer_.Get(), indices.data(), sizeof(uint16_t) * indices.size());
  assert(indicesFilled && "SpriteBatchDrawer: index buffer fill failed");

  // 定数バッファ(描画 kMaxDraws 回ぶんを 1 本にまとめる)
  [[maybe_unused]] const bool constantsReady = constants_.Initialize(device, kMaxDraws);
  assert(constantsReady && "SpriteBatchDrawer: constant buffer create failed");
}

bool SpriteBatchDrawer::Submit(uint64_t frameCount, const SpriteVertex *vertices,
                               uint32_t quadCount, const Vector4 &color,
                               const Matrix4x4 &wvp, Submission *out) {
  if (!vertices_.IsReady() || !constants_.IsReady() || !vertices || !out || quadCount == 0) {
    return false;
  }

  // フレームが変わったら、書き込み位置を先頭へ戻す。
  // GPU は毎フレーム描画の完了を待つので、前のフレームのデータはもう使われていない。
  if (frameCount != lastFrameCount_) {
    lastFrameCount_ = frameCount;
    usedQuads_ = 0;
    usedDraws_ = 0;
  }
  if (usedQuads_ + quadCount > kMaxQuads || usedDraws_ >= kMaxDraws) {
    return false; // 上限を超える分は描かない(あふれてもメモリは壊さない)
  }

  // 頂点を共有バッファの末尾へ追記
  vertices_.Write(usedQuads_ * kVerticesPerQuad, vertices, quadCount * kVerticesPerQuad);

  // 定数バッファの今回の組へ、色と行列を書く
  ConstantSlot &slot = constants_[usedDraws_];
  slot.material.color = color;
  slot.material.uvTransform = MakeIdentity4x4();
  slot.transform.WVP = wvp;
  slot.transform.World = MakeIdentity4x4();

  const D3D12_GPU_VIRTUAL_ADDRESS slotAddress = constants_.GetElementGpuAddress(usedDraws_);
  out->vertexBufferView.BufferLocation = vertices_.GetGpuAddress();
  out->vertexBufferView.SizeInBytes = static_cast<UINT>(vertices_.GetSizeInBytes());
  out->vertexBufferView.StrideInBytes = sizeof(SpriteVertex);
  out->indexBufferView.BufferLocation = indexBuffer_->GetGPUVirtualAddress();
  out->indexBufferView.SizeInBytes = sizeof(uint16_t) * kIndicesPerQuad * kMaxQuads;
  out->indexBufferView.Format = DXGI_FORMAT_R16_UINT;
  out->materialCB = slotAddress + offsetof(ConstantSlot, material);
  out->transformCB = slotAddress + offsetof(ConstantSlot, transform);
  out->indexCount = quadCount * kIndicesPerQuad;
  out->baseVertex = static_cast<int32_t>(usedQuads_ * kVerticesPerQuad);

  usedQuads_ += quadCount;
  ++usedDraws_;
  return true;
}
