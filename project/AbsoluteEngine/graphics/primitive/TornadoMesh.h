#pragma once
#include "Matrix.h"
#include "Vector.h"
#include <array>
#include <cstdint>
#include <d3d12.h>
#include <wrl.h>

// 竜巻を描くための描画物。
//
// 仕組み: (回る角度 u, 高さや幅の向き v) を持つ格子を 1 枚だけ用意し、「層」の数だけ重ねて描く(1 回の描画命令)。
//   層は、漏斗の形の筒(Funnel)か、水平な帯の輪(Band)のどちらか。頂点シェーダー(Tornado.VS)が層ごとの形に曲げ、
//   ピクセルシェーダー(Tornado.PS)が、流れる筋の模様を計算して描く。画像は使わない。
// 分けた理由: 描き方は「格子のメッシュ + 専用シェーダー + 層のパラメータ」という 1 つの責務。どんな層を重ねて、どう動かすかは、
//   アプリ側(突風の見た目)が決めて、数値(Params)だけを渡す。
// 座標: 半径 1、高さ -1 から +1 の大きさで形を作り、SetTransform の中心と半径で、ワールドに置く(竜巻はいつも真上を向く)。
// 使い方: Renderer::InitializeTornado(1 回) -> 毎フレーム SetParams と SetTransform -> Renderer::DrawTornado
class TornadoMesh {
public:
    static constexpr uint32_t kMaxLayers = 8; // Tornado.hlsli の kMaxLayers と同じ値にすること

    // 層の形
    enum class Shape : uint32_t {
        Funnel = 0, // 漏斗の筒。v は下(0)から上(1)
        Band = 1,   // 水平な帯の輪。v は内側(0)から外側(1)
    };

    struct Layer {
        Shape shape = Shape::Funnel;
        float bottomRadius = 0.2f; // Funnel: 下端の半径。Band: 内側の半径
        float topRadius = 0.8f;    // Funnel: 上端の半径。Band: 外側の半径
        float bottom = -1.0f;      // Funnel: 下端の高さ。Band: 輪の高さ
        float top = 1.0f;          // Funnel: 上端の高さ(Band は使わない)
        float wobble = 0.1f;       // 軸のうねり(横ずれの大きさ)
        float tilt = 0.0f;         // Band: 輪の傾き(高さのずれの大きさ)
        float spin = 1.0f;         // 模様が回る速さ(1 秒あたりの周回)
        float streakRows = 8.0f;   // 縦方向の筋の本数の目安(大きいほど細かい)
        float streakLength = 1.5f; // 筋の短さ(小さいほど、回る向きに長く伸びる)
        float streakSlant = 1.5f;  // 筋の傾き
        float threshold = 0.45f;   // 筋が出るしきい値(大きいほど、すき間が増える)
        float alpha = 0.8f;        // この層の濃さ
    };

    struct Params {
        Vector4 darkColor{0.04f, 0.25f, 0.34f, 1.0f};   // 影の色
        Vector4 midColor{0.25f, 0.68f, 0.72f, 1.0f};    // 本体の色
        Vector4 brightColor{0.90f, 1.00f, 0.97f, 1.0f}; // 筋の明るい色
        Vector3 cameraPosition{0.0f, 0.0f, 0.0f};
        float time = 0.0f;     // 模様を流す時間(秒)
        float alpha = 1.0f;    // 全体の濃さ
        float dissolve = 0.0f; // 散る進み具合(0 = そのまま、1 = 消えた)。筋がまばらになりながら、外へ広がる
        uint32_t layerCount = 0;
        std::array<Layer, kMaxLayers> layers{};
    };

    // 格子のメッシュと定数バッファを作る。デバイスから 1 回だけ呼ぶ。失敗したら false
    bool Initialize(ID3D12Device* device);
    bool IsReady() const { return vertexBuffer_ && indexBuffer_ && transformCB_ && paramsCB_; }

    // 色と層を決める(SetTransform より前に呼ぶ)
    void SetParams(const Params& params);
    // 置く場所と大きさを決める。center: 竜巻の中心(ワールド)。radius: 半径(高さは半径の 2 倍)
    void SetTransform(const Vector3& center, float radius, const Matrix4x4& view, const Matrix4x4& proj);

    void Draw(ID3D12GraphicsCommandList* cmdList);

    D3D12_GPU_VIRTUAL_ADDRESS GetParamsCBAddress() const { return paramsCB_->GetGPUVirtualAddress(); }
    D3D12_GPU_VIRTUAL_ADDRESS GetTransformCBAddress() const { return transformCB_->GetGPUVirtualAddress(); }

private:
    struct LayerShapeCB {
        Vector4 radius; // x = shape、y = bottomRadius、z = topRadius、w = wobble
        Vector4 height; // x = bottom、y = top、z = tilt、w = 未使用
    };
    struct LayerStyleCB {
        Vector4 streak; // x = spin、y = streakRows、z = streakLength、w = streakSlant
        Vector4 look;   // x = threshold、y = alpha、z = shape、w = 未使用
    };
    // 頂点シェーダーが読む。Tornado.VS.hlsl の TornadoTransform と並びを合わせること
    struct TransformCB {
        Matrix4x4 WVP;
        Matrix4x4 World;
        Vector4 timeDissolve; // x = time、y = dissolve
        LayerShapeCB layers[kMaxLayers];
    };
    // ピクセルシェーダーが読む。Tornado.PS.hlsl の TornadoParams と並びを合わせること
    struct ParamsCB {
        Vector4 darkColor;
        Vector4 midColor;
        Vector4 brightColor;
        Vector4 cameraTime;   // xyz = カメラの位置、w = time
        Vector4 alphaDissolve; // x = alpha、y = dissolve
        LayerStyleCB layers[kMaxLayers];
    };

    Microsoft::WRL::ComPtr<ID3D12Resource> CreateUploadBuffer_(ID3D12Device* device, UINT64 size);

    Microsoft::WRL::ComPtr<ID3D12Resource> vertexBuffer_;
    Microsoft::WRL::ComPtr<ID3D12Resource> indexBuffer_;
    D3D12_VERTEX_BUFFER_VIEW vbView_{};
    D3D12_INDEX_BUFFER_VIEW ibView_{};
    UINT indexCount_ = 0;
    Microsoft::WRL::ComPtr<ID3D12Resource> transformCB_;
    Microsoft::WRL::ComPtr<ID3D12Resource> paramsCB_;
    TransformCB* transformMapped_ = nullptr;
    ParamsCB* paramsMapped_ = nullptr;
    uint32_t layerCount_ = 0;
    float time_ = 0.0f;
    float dissolve_ = 0.0f;
    std::array<LayerShapeCB, kMaxLayers> shapes_{};
};
