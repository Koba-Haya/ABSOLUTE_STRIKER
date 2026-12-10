#pragma once
#include <d3d12.h>
#include <wrl.h>

#include "DirectXResourceUtils.h"
#include "GpuAlignment.h"

/// <summary>
/// 型 T の内容を、GPU のシェーダへ渡す定数バッファ(1 つ分)。
///
/// 分けた理由: 「大きさを 256 バイトの倍数に切り上げて作り、Map して書き、Unmap する」処理が、図形ごと(Ring、Cylinder、
/// ArcRing、ShaderQuad など)の変換や見た目の定数バッファで、型だけを変えてコピーされていた。型をテンプレートで受け取り、
/// 書き込む型を間違えられないようにした。
///
/// 使い方: Initialize(1 回)-> Get() で書き込む(毎フレーム)-> GetGpuAddress() をルートパラメータに渡す。
/// 注意: 作ったときに 1 回だけ Map し、壊すまで Map したまま使う(アップロード用のヒープなので、Map したままでよい)。
///       エンジンは毎フレームの終わりに GPU を待つので、毎フレーム書き換えてよい。ただし、1 フレームのうちに、
///       同じ定数バッファを、違う値で 2 回描くことはできない(最後に書いた値で、両方が描かれる)。
/// </summary>
template <typename T> class GpuConstantBuffer {
public:
  GpuConstantBuffer() = default;
  ~GpuConstantBuffer() {
    if (buffer_ && mapped_) {
      buffer_->Unmap(0, nullptr);
    }
  }
  // Map した先のポインタを 2 つが持つと、片方を壊したときに、もう片方が壊れた先へ書くので、コピーは禁止する
  GpuConstantBuffer(const GpuConstantBuffer &) = delete;
  GpuConstantBuffer &operator=(const GpuConstantBuffer &) = delete;

  /// <summary>定数バッファを作って、Map する。中身は T の既定の値(値初期化)で埋める</summary>
  /// <returns>作れたら true</returns>
  bool Initialize(ID3D12Device *device) {
    buffer_ = TryCreateUploadBuffer(device, GpuAlignment::AlignConstantBuffer(static_cast<UINT64>(sizeof(T))));
    if (!buffer_) {
      return false;
    }
    void *mapped = nullptr;
    if (FAILED(buffer_->Map(0, nullptr, &mapped)) || !mapped) {
      buffer_.Reset();
      return false;
    }
    mapped_ = static_cast<T *>(mapped);
    *mapped_ = T{};
    return true;
  }

  /// 書き込み先(Initialize の前、または失敗したときは nullptr)
  T *Get() { return mapped_; }
  /// シェーダへ渡すアドレス(Initialize の前は 0)
  D3D12_GPU_VIRTUAL_ADDRESS GetGpuAddress() const { return buffer_ ? buffer_->GetGPUVirtualAddress() : 0; }
  /// 使える状態か
  bool IsReady() const { return mapped_ != nullptr; }

private:
  Microsoft::WRL::ComPtr<ID3D12Resource> buffer_;
  T *mapped_ = nullptr;
};
