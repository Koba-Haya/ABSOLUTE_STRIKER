#pragma once
#include <d3d12.h>

#include "BillboardMath.h"
#include "GpuConstantBuffer.h"
#include "Matrix.h"
#include "Method.h"
#include "Vector.h"

/// <summary>
/// 板 1 枚 + シェーダーで描く演出(EnergyOrb、ArcRing など)の、変換行列とパラメータの定数バッファを持つ部品。
/// 板の上の絵は、ピクセルシェーダーが計算して描く(テクスチャは使わない)。
///
/// 分けた理由: 「板 1 枚 + シェーダー」の演出ごとに、定数バッファとビルボードの行列の作り方を、コピーして書かないようにするため。
/// 演出ごとに違うのは、パラメータの中身だけなので、パラメータの型 TParams をテンプレートで受け取る
/// (以前は、バイト数と void* で受け取っていて、型を取り違えても気づけなかった)。
/// 板そのもの(頂点とインデックス)は持たない。形がどの演出でも同じなので、StandardMeshes のビルボードの板を、全体で共有する。
/// 板の頂点シェーダーは、ArcRing.VS.hlsl と共通(板の上の座標 -1 〜 +1 を、ピクセルシェーダーへ渡す)。
///
/// 使い方: Initialize(1 回) -> 毎フレーム SetParams と SetBillboardTransform -> Renderer の Draw 関数が、共有の板を描く
/// </summary>
template <typename TParams> class ShaderQuad {
public:
  /// 定数バッファを作る。デバイスから 1 回だけ呼ぶ。失敗したら false
  bool Initialize(ID3D12Device *device) { return transform_.Initialize(device) && params_.Initialize(device); }

  /// パラメータを、定数バッファへ書く
  void SetParams(const TParams &params) {
    if (TParams *dst = params_.Get()) *dst = params;
  }

  /// 変換行列を直接決める(world: 板のワールド行列。板は XY 平面、-1 〜 +1 の正方形)
  void SetTransform(const Matrix4x4 &world, const Matrix4x4 &view, const Matrix4x4 &proj) {
    TransformCB *cb = transform_.Get();
    if (!cb) return;
    cb->World = world;
    cb->WVP = Multiply(Multiply(world, view), proj);
  }

  /// 板を、カメラのほうへ向けて置く(ビルボード)。position: 板の中心(ワールド)。worldRadius: 板の半分の長さ(ワールド)
  void SetBillboardTransform(const Vector3 &position, float worldRadius, const Matrix4x4 &view, const Matrix4x4 &proj) {
    SetTransform(BillboardMath::MakeBillboardWorld(position, worldRadius, view), view, proj);
  }

  /// 描画の前準備が済んでいるか(Initialize に成功したか)
  bool IsReady() const { return transform_.IsReady() && params_.IsReady(); }

  D3D12_GPU_VIRTUAL_ADDRESS GetParamsCBAddress() const { return params_.GetGpuAddress(); }
  D3D12_GPU_VIRTUAL_ADDRESS GetTransformCBAddress() const { return transform_.GetGpuAddress(); }

private:
  // 頂点シェーダー(ArcRing.VS.hlsl)の変換行列と並びを合わせる
  struct TransformCB {
    Matrix4x4 WVP;
    Matrix4x4 World;
  };

  GpuConstantBuffer<TransformCB> transform_;
  GpuConstantBuffer<TParams> params_;
};
