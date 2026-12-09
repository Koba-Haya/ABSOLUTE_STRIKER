#pragma once
#include <d3d12.h>

// GPU のバッファの大きさや置き場所に関する、アラインメント(切り上げ)の道具(ヘッダだけで使える)。
// 分けた理由: 「定数バッファの大きさを 256 バイトの倍数にする」計算が、約 14 か所に、関数や式として、
// 型(UINT、UINT64、size_t、uint32_t)も書き方もばらばらにコピーされていたため。
namespace GpuAlignment {

/// 定数バッファの大きさと置き場所の境界(バイト)。Direct3D 12 が決めている値(256)
inline constexpr unsigned long long kConstantBuffer = D3D12_CONSTANT_BUFFER_DATA_PLACEMENT_ALIGNMENT;

/// <summary>
/// 定数バッファの大きさ size(バイト)を、256 の倍数へ切り上げる。
/// 受け取った型のまま返す(UINT、UINT64、size_t、uint32_t のどれでも使える)
/// </summary>
/// <param name="size">もとの大きさ(バイト)。構造体なら sizeof</param>
template <typename T> constexpr T AlignConstantBuffer(T size) {
  constexpr T kAlign = static_cast<T>(kConstantBuffer);
  return (size + kAlign - 1) & ~(kAlign - 1);
}

} // namespace GpuAlignment
