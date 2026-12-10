#pragma once
#include "CloudMaskAtlas.h"
#include "GpuUploadArray.h"
#include <vector>

// 1 フレームに描く雲の数の上限(カメラの前で、近い順に残す)。
// shaders/CloudObjects.PS.hlsl は、定数バッファの gObjectCount 個だけを読む
constexpr size_t kMaxVisibleClouds = 64;

// 地形の雲をまとめて描くための、GPU 側のデータ(見えている雲の一覧と、残量マスのテクスチャ)を用意するクラス。
//
// 分けた理由: 「どの雲を今のフレームに描くか(選別と並べ替え)」と「シェーダーが読む形にすること」だけを担当する。
// パイプラインの設定と描画の順序は Renderer、雲の持ち主はシーン側。
class CloudObjectGpuData {
public:
  bool Initialize(DirectXCommon *dx);

  // カメラの後ろと、maxDistance より遠い雲を外し、近い順に並べて一覧へ書く。残量マスの変化もここで送る。
  // forward: カメラの向き(正規化済み)。戻り値: 描く雲の数
  uint32_t Prepare(ID3D12GraphicsCommandList *cmdList, const std::vector<CloudVolume> &volumes, const Vector3 &cameraPosition,
                   const Vector3 &forward, float maxDistance);

  D3D12_GPU_DESCRIPTOR_HANDLE GetInstanceSrvGpu() const { return instanceSrvGpu_; }
  D3D12_GPU_DESCRIPTOR_HANDLE GetMaskSrvGpu() const { return maskAtlas_.GetSrvGpu(); }

private:
  // shaders/CloudObjects.PS.hlsl の struct CloudInstance と同じ並びにすること
  struct Instance {
    Vector3 center;
    float densityScale;
    Vector3 halfSize;
    uint32_t maskSlot;
    Vector3 noiseOffset;
    Vector3 litColor;
    Vector3 shadowColor;
  };
  struct Candidate {
    float nearDistance; // カメラから雲のいちばん近い所までの目安(並べ替え用)
    float densityScale; // 遠くで薄めたあとの濃さの倍率
    uint32_t slot;
  };

  CloudMaskAtlas maskAtlas_;
  // 見えている雲の一覧(StructuredBuffer。作成時から Map したまま。後片付けは部品に任せる)
  GpuUploadArray<Instance> instances_;
  SrvHandle instanceSrv_;
  D3D12_GPU_DESCRIPTOR_HANDLE instanceSrvGpu_{};
  std::vector<Candidate> candidates_; // 毎フレーム作り直す作業用(確保をくり返さないために持つ)
};
