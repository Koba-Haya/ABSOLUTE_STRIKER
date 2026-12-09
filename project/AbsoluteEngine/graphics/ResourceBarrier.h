#pragma once
#include <d3d12.h>

// リソースバリア(リソースの使い道の切り替え)を作る道具(ヘッダだけで使える)。
// 分けた理由: 「遷移(Transition)のバリアを作る」6 行(種類、リソース、遷移前、遷移後の設定)が、
// 描画先の切り替えなどで、約 20 か所にコピーして書かれていたため。
namespace ResourceBarrier {

/// <summary>
/// リソース resource の状態を before から after へ切り替える、遷移のバリアを作る。
/// サブリソースは指定しない(0。これまでのコピーと同じ。ミップや配列が 1 つのリソースでは、全体と同じ)
/// </summary>
inline D3D12_RESOURCE_BARRIER MakeTransition(ID3D12Resource *resource, D3D12_RESOURCE_STATES before, D3D12_RESOURCE_STATES after) {
  D3D12_RESOURCE_BARRIER barrier{};
  barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
  barrier.Flags = D3D12_RESOURCE_BARRIER_FLAG_NONE;
  barrier.Transition.pResource = resource;
  barrier.Transition.StateBefore = before;
  barrier.Transition.StateAfter = after;
  return barrier;
}

} // namespace ResourceBarrier
