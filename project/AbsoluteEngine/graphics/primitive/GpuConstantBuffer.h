#pragma once
#include <d3d12.h>
#include <type_traits>

#include "GpuAlignment.h"
#include "MappedUploadBuffer.h"

/// <summary>
/// 型 T の内容を、GPU のシェーダへ渡す定数バッファ(1 つ分)。
///
/// 分けた理由: 「大きさを 256 バイトの倍数に切り上げて作り、Map して書き、Unmap する」処理が、図形ごと(Ring、Cylinder、
/// ArcRing、ShaderQuad など)の変換や見た目の定数バッファで、型だけを変えてコピーされていた。型をテンプレートで受け取り、
/// 書き込む型を間違えられないようにした。
///
/// 使い方: Initialize(1 回)-> Get() で書き込む(毎フレーム)-> GetGpuAddress() をルートパラメータに渡す。
/// 注意: 作ったときに 1 回だけ Map し、壊すまで Map したまま使う(Map と Unmap の管理は MappedUploadBuffer に任せる)。
///       エンジンは毎フレームの終わりに GPU を待つので、毎フレーム書き換えてよい。ただし、1 フレームのうちに、
///       同じ定数バッファを、違う値で 2 回描くことはできない(最後に書いた値で、両方が描かれる)。
///       コピーはできない。move はできる(持っているクラスを、vector や map に入れて動かせる)。
/// </summary>
template <typename T> class GpuConstantBuffer {
  // GPU へは、メモリの中身をそのまま渡すので、コピーの処理を持たない(memcpy してよい)型だけを受け付ける
  static_assert(std::is_trivially_copyable_v<T>, "GpuConstantBuffer: T must be trivially copyable");

public:
  /// <summary>定数バッファを作って、Map する。中身は T の既定の値(値初期化)で埋める</summary>
  /// <returns>作れたら true</returns>
  bool Initialize(ID3D12Device *device) {
    if (!buffer_.Create(device, GpuAlignment::AlignConstantBuffer(static_cast<UINT64>(sizeof(T))))) {
      return false;
    }
    *Get() = T{};
    return true;
  }

  /// 書き込み先(Initialize の前、または失敗したときは nullptr)
  T *Get() { return static_cast<T *>(buffer_.GetMapped()); }
  /// 読み取り用(const の関数から、今の値を読むとき)
  const T *Get() const { return static_cast<const T *>(buffer_.GetMapped()); }
  /// シェーダへ渡すアドレス(Initialize の前は 0)
  D3D12_GPU_VIRTUAL_ADDRESS GetGpuAddress() const { return buffer_.GetGpuAddress(); }
  /// バッファそのもの(バッファを受け取る関数へ渡すとき)。Initialize の前は nullptr
  ID3D12Resource *GetResource() const { return buffer_.GetResource(); }
  /// 使える状態か
  bool IsReady() const { return buffer_.IsReady(); }
  /// バッファに名前を付ける(デバッグの表示用)。Initialize のあとで呼ぶ
  void SetName(const wchar_t *name) { buffer_.SetName(name); }

private:
  MappedUploadBuffer buffer_; // バッファと Map の持ち主(デストラクタ、move は、これに任せる)
};
