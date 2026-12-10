#pragma once
#include "CloudVolume.h"
#include "MappedUploadBuffer.h"
#include "graphics/descriptor/SrvHandle.h"
#include <array>
#include <d3d12.h>
#include <vector>
#include <wrl.h>

class DirectXCommon;

// 残量マスを持てる雲の数の上限。1 枚の 3D テクスチャを、雲ごとの区画に分けて使う
constexpr size_t kMaxCloudVolumes = 128;
// 区画の並べ方(横の数。残りは縦に並ぶ)。shaders/CloudObjects.PS.hlsl の kMaskColumns と kMaskRows と同じにすること
constexpr int32_t kCloudMaskAtlasColumns = 8;
constexpr int32_t kCloudMaskAtlasRows = static_cast<int32_t>(kMaxCloudVolumes) / kCloudMaskAtlasColumns;

// 全部の雲の残量マスを 1 枚の 3D テクスチャ(R8)にまとめて、GPU に置くクラス。
// 雲の番号(slot)が区画の位置を決める。内容が変わった雲があるフレームだけ、テクスチャへ転送し直す。
//
// 分けた理由: CPU の残量マス(CloudVolume)を GPU のテクスチャへ写す手順(区画の配置、行の幅合わせ、状態の切り替え)だけを担当する。
// DirectXCommon は毎フレーム GPU の完了を待つので、転送用のバッファは 1 つでよい。
class CloudMaskAtlas {
public:
  // テクスチャと転送用のバッファを作る。失敗したら false
  bool Initialize(DirectXCommon *dx);

  // volumes の内容のうち、前回から変わった区画を書き換え、変化があればテクスチャへ転送する命令を積む。
  // volumes の添字が区画の番号になる(kMaxCloudVolumes 個を超える分は無視する)
  void Update(ID3D12GraphicsCommandList *cmdList, const std::vector<CloudVolume> &volumes);

  D3D12_GPU_DESCRIPTOR_HANDLE GetSrvGpu() const { return srvGpu_; }

private:
  void WriteSlot_(size_t slot, const CloudVolume &volume);

  Microsoft::WRL::ComPtr<ID3D12Resource> texture_;
  // テクスチャへ転送するための、CPU から書くバッファ(作成時から Map したまま。後片付けは部品に任せる)。
  // 中身は型のある要素の並びではなく、footprint_ の決まりで並ぶバイト列なので、型を持たない MappedUploadBuffer で持つ
  MappedUploadBuffer upload_;
  D3D12_PLACED_SUBRESOURCE_FOOTPRINT footprint_{}; // 転送用バッファの中の並び(行の幅は 256 バイト単位)
  SrvHandle srv_;
  D3D12_GPU_DESCRIPTOR_HANDLE srvGpu_{};
  std::array<uint64_t, kMaxCloudVolumes> uploadedStamps_{}; // 区画ごとの、送った内容の版(0 はまだ送っていない)
};
