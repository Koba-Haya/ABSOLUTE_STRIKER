#pragma once
#include <cstdint>
#include <d3d12.h>
#include <type_traits>
#include <vector>
#include <wrl.h>

/// <summary>
/// GPU に置く、頂点バッファとインデックスバッファの組(メッシュの入れ物)。頂点の形式は問わない(1 頂点のバイト数だけを知る)。
///
/// 分けた理由: 「頂点・インデックスのバッファを作り、書き込み、ビューを作って、描く」処理が、Ring、Cylinder、ArcRing、
/// ShaderQuad、ShieldDome、TornadoMesh などの図形ごとにコピーされていた。形(どんな頂点を作るか)とは関係のない処理なので、
/// 形を知らないこの部品にまとめ、どの図形も使えるようにする。
///
/// 使い方: Upload(頂点とインデックスを渡す。何度でも呼べる)-> Draw(毎フレーム)
/// 注意: 中身は CPU から書けるバッファ(アップロード用)に置く。エンジンは毎フレームの終わりに GPU を待つので、
///       毎フレーム Upload しても、描画中のデータを壊さない。
/// </summary>
class GpuMesh {
public:
  /// <summary>
  /// 頂点とインデックスを、GPU のバッファへ書き込む。いまのバッファに入りきるなら、作り直さずに使い回す。
  /// </summary>
  /// <param name="device">バッファを作るデバイス</param>
  /// <param name="vertices">頂点の並びの先頭</param>
  /// <param name="vertexCount">頂点の数</param>
  /// <param name="vertexStride">1 頂点のバイト数(頂点の構造体の sizeof)</param>
  /// <param name="indices">インデックスの並びの先頭。インデックスを使わない(頂点を順に描く)ときは nullptr</param>
  /// <param name="indexCount">インデックスの数(使わないときは 0)</param>
  /// <param name="indexFormat">インデックスの形式(DXGI_FORMAT_R16_UINT か DXGI_FORMAT_R32_UINT)</param>
  /// <returns>書き込めたら true。バッファを作れなかったら false(前の中身は捨てる)</returns>
  bool Upload(ID3D12Device *device, const void *vertices, uint32_t vertexCount, uint32_t vertexStride,
              const void *indices, uint32_t indexCount, DXGI_FORMAT indexFormat);

  /// 型つきの入口: 頂点とインデックスの並びを、先頭と数で渡す(1 頂点のバイト数と、インデックスの形式は、型から決まる)。
  /// インデックスの型は uint16_t か uint32_t(それ以外はコンパイルで止める)
  template <typename Vertex, typename Index>
  bool Upload(ID3D12Device *device, const Vertex *vertices, uint32_t vertexCount, const Index *indices, uint32_t indexCount) {
    return Upload(device, vertices, vertexCount, static_cast<uint32_t>(sizeof(Vertex)), indices, indexCount, IndexFormatOf<Index>());
  }
  /// 型つきの入口: 頂点の配列とインデックスの配列を、そのまま渡す
  template <typename Vertex, typename Index>
  bool Upload(ID3D12Device *device, const std::vector<Vertex> &vertices, const std::vector<Index> &indices) {
    return Upload(device, vertices.data(), static_cast<uint32_t>(vertices.size()), indices.empty() ? nullptr : indices.data(),
                  static_cast<uint32_t>(indices.size()));
  }
  /// 型つきの入口: インデックスを使わない(頂点を順に描く)メッシュ
  template <typename Vertex>
  bool Upload(ID3D12Device *device, const std::vector<Vertex> &vertices) {
    return Upload(device, vertices.data(), static_cast<uint32_t>(vertices.size()), static_cast<uint32_t>(sizeof(Vertex)), nullptr, 0,
                  DXGI_FORMAT_UNKNOWN);
  }

  /// <summary>
  /// 頂点とインデックスを設定して、三角形のリストとして描く。インデックスが無ければ、頂点を順に描く。
  /// パイプラインと定数バッファの設定は、呼び出し側が先に済ませておくこと
  /// </summary>
  /// <param name="instanceCount">同じメッシュを重ねて描く数(インスタンス描画。普通は 1)</param>
  void Draw(ID3D12GraphicsCommandList *cmdList, uint32_t instanceCount = 1) const;

  /// 描ける状態か(頂点が 1 つ以上書き込まれているか)
  bool IsReady() const { return vertexBuffer_ != nullptr && vertexCount_ > 0; }
  uint32_t GetVertexCount() const { return vertexCount_; }
  uint32_t GetIndexCount() const { return indexCount_; }

private:
  /// インデックスの型から、インデックスバッファの形式を決める(uint16_t -> R16、uint32_t -> R32)
  template <typename Index> static constexpr DXGI_FORMAT IndexFormatOf() {
    static_assert(std::is_same_v<Index, uint16_t> || std::is_same_v<Index, uint32_t>, "index type must be uint16_t or uint32_t");
    return std::is_same_v<Index, uint16_t> ? DXGI_FORMAT_R16_UINT : DXGI_FORMAT_R32_UINT;
  }
  /// インデックスの形式の、1 つ分のバイト数
  static uint32_t IndexStrideOf_(DXGI_FORMAT format) { return format == DXGI_FORMAT_R16_UINT ? sizeof(uint16_t) : sizeof(uint32_t); }

  /// buffer が size バイト以上なら、そのまま使う。足りない、または無いなら、作り直す。作れなければ false
  static bool EnsureCapacity_(ID3D12Device *device, Microsoft::WRL::ComPtr<ID3D12Resource> &buffer, UINT64 size);

  Microsoft::WRL::ComPtr<ID3D12Resource> vertexBuffer_;
  Microsoft::WRL::ComPtr<ID3D12Resource> indexBuffer_;
  D3D12_VERTEX_BUFFER_VIEW vbView_{};
  D3D12_INDEX_BUFFER_VIEW ibView_{};
  uint32_t vertexCount_ = 0;
  uint32_t indexCount_ = 0;
};
