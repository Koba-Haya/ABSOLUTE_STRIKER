#pragma once
#include <cstddef>
#include <d3d12.h>
#include <format>
#include <wrl.h>

// namespace省略
template <class T> using ComPtr = Microsoft::WRL::ComPtr<T>;

// DescriptorHeap の共通ヘルパ
ComPtr<ID3D12DescriptorHeap>
CreateDescriptorHeap(const ComPtr<ID3D12Device> &device,
                     D3D12_DESCRIPTOR_HEAP_TYPE heapType, UINT numDescriptors,
                     bool shaderVisible);

// DepthStencil 用テクスチャリソース作成
ComPtr<ID3D12Resource>
CreateDepthStencilTextureResource(const ComPtr<ID3D12Device> &device,
                                  INT32 width, INT32 height);

// 汎用 CPU / GPU ディスクリプタハンドル取得
D3D12_CPU_DESCRIPTOR_HANDLE
GetCPUDescriptorHandle(const ComPtr<ID3D12DescriptorHeap> &descriptorHeap,
                       uint32_t descriptorSize, uint32_t index);

D3D12_GPU_DESCRIPTOR_HANDLE
GetGPUDescriptorHandle(const ComPtr<ID3D12DescriptorHeap> &descriptorHeap,
                       uint32_t descriptorSize, uint32_t index);

// UploadHeap バッファ作成(失敗したら assert で止まる。作れる前提の起動時の確保用)
ComPtr<ID3D12Resource> CreateBufferResource(const ComPtr<ID3D12Device> &device,
                                            size_t sizeInBytes);

// UploadHeap バッファ(CPU から書ける 1 次元のバッファ。幅 size バイト)を作る。
// 失敗したら nullptr を返す(呼び出し側が、作れなかったときの扱いを決める)。CreateBufferResource と、
// 各描画部品(ArcRing、ShaderQuad など)が持っていた同じ作り方のコピーは、これにまとめた
ComPtr<ID3D12Resource> TryCreateUploadBuffer(ID3D12Device *device, UINT64 size);

// UploadHeap バッファ buffer の先頭から、data の size バイトを書き込む(Map -> コピー -> Unmap)。
// buffer か data が無い、Map に失敗したときは、何も書かずに false を返す
bool FillUploadBuffer(ID3D12Resource *buffer, const void *data, size_t size);