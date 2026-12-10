#pragma once
#include <cassert>
#include <cstdint>
#include <cstring>
#include <d3d12.h>
#include <type_traits>

#include "MappedUploadBuffer.h"

/// <summary>
/// 型 T の要素を count 個並べた、CPU から毎フレーム書き換える GPU のバッファ
/// (StructuredBuffer で読むインスタンスの情報、毎フレーム作り直す頂点など)。
///
/// 分けた理由: 要素の並びのバッファも、「作って Map し、要素を書き、壊すときに Unmap する」処理を、
/// 使う側(パーティクル、スキンの骨の行列など)がそれぞれ生のポインタで手書きしていた。
/// GpuConstantBuffer は 1 要素用で、大きさを 256 バイトの倍数に切り上げるので、並び用には別の部品にする。
///
/// 使い方: Initialize(要素の数を決めて 1 回)-> [i] で要素を書く(毎フレーム)
///         -> GetResource() でビューを作る、または GetGpuAddress() をルートパラメータに渡す。
/// 注意: 作ったときに 1 回だけ Map し、壊すまで Map したまま使う(Map と Unmap の管理は MappedUploadBuffer に任せる)。
///       エンジンは毎フレームの終わりに GPU を待つので、毎フレーム書き換えてよい。
///       コピーはできない。move はできる(持っているクラスを、vector や map に入れて動かせる)。
/// </summary>
template <typename T> class GpuUploadArray {
  // GPU へは、メモリの中身をそのまま渡すので、コピーの処理を持たない(memcpy してよい)型だけを受け付ける
  static_assert(std::is_trivially_copyable_v<T>, "GpuUploadArray: T must be trivially copyable");

public:
  /// <summary>要素 count 個ぶんのバッファを作って、Map する。どの要素も T の既定の値(値初期化)で埋める</summary>
  /// <param name="device">バッファを作るデバイス</param>
  /// <param name="count">要素の数(0 は失敗)</param>
  /// <returns>作れたら true。失敗したら false(要素の数は 0 になる)</returns>
  bool Initialize(ID3D12Device *device, uint32_t count) {
    if (count == 0) {
      buffer_.Release();
      return false;
    }
    if (!buffer_.Create(device, static_cast<UINT64>(sizeof(T)) * count)) {
      return false;
    }
    T *elements = Data();
    for (uint32_t i = 0; i < count; ++i) {
      elements[i] = T{};
    }
    return true;
  }

  /// i 番目の要素(書き込み先)。i は Count() より小さいこと
  T &operator[](uint32_t i) {
    assert(i < Count() && "GpuUploadArray: index out of range");
    return Data()[i];
  }
  /// i 番目の要素(読み取り用)。i は Count() より小さいこと
  const T &operator[](uint32_t i) const {
    assert(i < Count() && "GpuUploadArray: index out of range");
    return static_cast<const T *>(buffer_.GetMapped())[i];
  }

  /// <summary>first 番目から、src の count 個の要素をまとめて書く(頂点の追記など)</summary>
  /// <returns>書けたら true。範囲を超えるとき、src が無いときは何も書かずに false</returns>
  bool Write(uint32_t first, const T *src, uint32_t count) {
    if (!src || !IsReady() || first > Count() || count > Count() - first) {
      return false;
    }
    std::memcpy(Data() + first, src, sizeof(T) * count);
    return true;
  }

  /// 要素の数(Initialize の前、失敗したとき、move で中身を移したあとは 0)。
  /// 数は別に持たず、バッファの大きさから求める(別に持つと、move のあとに、空のバッファと数が食い違うため)
  uint32_t Count() const { return static_cast<uint32_t>(buffer_.GetSize() / sizeof(T)); }
  /// 1 要素のバイト数(StructuredBuffer のビューの StructureByteStride などに使う)
  static constexpr uint32_t Stride() { return static_cast<uint32_t>(sizeof(T)); }
  /// バッファそのもの(ビューを作るときに使う)。Initialize の前は nullptr
  ID3D12Resource *GetResource() const { return buffer_.GetResource(); }
  /// シェーダへ渡すアドレス(先頭の要素。Initialize の前は 0)
  D3D12_GPU_VIRTUAL_ADDRESS GetGpuAddress() const { return buffer_.GetGpuAddress(); }
  /// i 番目の要素のアドレス(要素ごとに定数バッファとして渡すとき、頂点の途中から描くときなど)
  D3D12_GPU_VIRTUAL_ADDRESS GetElementGpuAddress(uint32_t i) const {
    assert(i < Count() && "GpuUploadArray: index out of range");
    return GetGpuAddress() + static_cast<D3D12_GPU_VIRTUAL_ADDRESS>(sizeof(T)) * i;
  }
  /// バッファ全体のバイト数(頂点バッファのビューの SizeInBytes などに使う)
  UINT64 GetSizeInBytes() const { return buffer_.GetSize(); }
  /// 使える状態か
  bool IsReady() const { return buffer_.IsReady(); }
  /// バッファに名前を付ける(デバッグの表示用)。Initialize のあとで呼ぶ
  void SetName(const wchar_t *name) { buffer_.SetName(name); }

private:
  /// 先頭の要素(Initialize の前は nullptr)
  T *Data() { return static_cast<T *>(buffer_.GetMapped()); }

  MappedUploadBuffer buffer_; // バッファと Map の持ち主(デストラクタ、move は、これに任せる)。状態はこれだけ
};
