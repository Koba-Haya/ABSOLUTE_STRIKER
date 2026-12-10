#pragma once
#include <cstdint>
#include <d3d12.h>
#include <wrl.h>

/// <summary>
/// 作ったときに Map し、壊すまで Map したまま使う、CPU から書ける GPU のバッファ(アップロード用のヒープ)。
/// 「バッファ」と「Map した先のポインタ」の組を、1 つの持ち主として扱う部品。
///
/// 分けた理由: 定数バッファ(GpuConstantBuffer)、要素の並び(GpuUploadArray)など、Map したまま使うバッファの部品は、
/// どれも「作って Map する」「壊すときに Unmap する」「move したら、元は空にする」という同じ後片付けを持つ。
/// これを部品ごとに手書きすると、書き忘れや食い違い(二重の Unmap、壊れた先への書き込み)が起きるので、ここ 1 か所にまとめる。
/// これを持つ側は、デストラクタも move も書かなくてよい(Rule of Zero)。
///
/// Map したままにする理由: D3D12 では、アップロード用のヒープは Map したまま使い続けてよい(永続的マッピング)。
/// 毎フレーム書き換えるバッファを、そのたびに Map と Unmap する必要はない。
///
/// 注意: エンジンは毎フレームの終わりに GPU を待つので、毎フレーム書き換えてよい。
///       コピーはできない(Map した先を 2 つが持つと、片方を壊したときに、もう片方が壊れた先へ書くため)。move はできる。
/// </summary>
class MappedUploadBuffer {
public:
  MappedUploadBuffer() = default;
  ~MappedUploadBuffer();

  MappedUploadBuffer(const MappedUploadBuffer &) = delete;
  MappedUploadBuffer &operator=(const MappedUploadBuffer &) = delete;
  // move: 持ち主を移す。移した元は、何も持たない状態(IsReady が false)になる
  MappedUploadBuffer(MappedUploadBuffer &&other) noexcept;
  MappedUploadBuffer &operator=(MappedUploadBuffer &&other) noexcept;

  /// <summary>
  /// sizeInBytes バイトのバッファを作り、Map する。すでに持っていれば、先に手放してから作る。
  /// </summary>
  /// <param name="device">バッファを作るデバイス</param>
  /// <param name="sizeInBytes">バッファの大きさ(バイト)。0 は失敗</param>
  /// <returns>作って Map できたら true。失敗したら false(何も持たない状態になる)</returns>
  bool Create(ID3D12Device *device, UINT64 sizeInBytes);

  /// 持っているバッファを Unmap して手放す(何も持っていなければ何もしない)
  void Release();

  /// バッファに名前を付ける(PIX やデバッグレイヤーの表示で、どのバッファか分かるようにする)。何も持っていなければ何もしない
  void SetName(const wchar_t *name);

  /// Map した先(書き込み先)。何も持っていなければ nullptr
  void *GetMapped() const { return mapped_; }
  /// バッファそのもの(ビューを作るときなどに使う)。何も持っていなければ nullptr
  ID3D12Resource *GetResource() const { return resource_.Get(); }
  /// シェーダへ渡すアドレス。何も持っていなければ 0
  D3D12_GPU_VIRTUAL_ADDRESS GetGpuAddress() const { return resource_ ? resource_->GetGPUVirtualAddress() : 0; }
  /// バッファの大きさ(バイト)。何も持っていなければ 0
  UINT64 GetSize() const { return size_; }
  /// 書き込める状態か
  bool IsReady() const { return mapped_ != nullptr; }

private:
  Microsoft::WRL::ComPtr<ID3D12Resource> resource_;
  void *mapped_ = nullptr; // resource_ を Map した先(resource_ が持ち主。このクラスは借りているだけ)
  UINT64 size_ = 0;
};
