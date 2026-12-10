#pragma once
#include "BaseEffect.h"
#include "graphics/primitive/ShapeMesh.h"
#include <memory>

class TextureResource;

// 上へ伸びて広がりながら消える筒の演出。形は単位の筒(半径 1、高さ 1)を 1 回だけ作り、毎フレームは拡大の行列と色で動かす。
// 動きが RingEffect と違うので、演出のクラスとしては分けている
class CylinderEffect : public BaseEffect {
public:
    // texture は shared_ptr で受け取る（RingEffectと同じ理由: EffectManagerはシーンをまたいで
    // 生存するシングルトンのため、呼び出し元が破棄された後もこのEffectが生きている間は
    // テクスチャが解放されないようにする）。デバイスは内部でRenderer::GetInstance()から取得する
    CylinderEffect(const std::shared_ptr<TextureResource>& texture, const Vector3& position);
    ~CylinderEffect() override = default;

    void Draw() override;

protected:
    // 進行度 progress に応じて、上へ伸びて広がり、透明になる(寿命の管理は BaseEffect::Update が行う)
    void OnUpdate(float progress, float deltaTime, const Camera* camera) override;

private:
    static constexpr float kLifetime = 0.8f;       // 寿命(秒)
    static constexpr float kMaxHeight = 8.0f;      // 寿命の終わりの高さ
    static constexpr float kRadiusGrowth = 0.5f;   // 寿命の間に、半径が増える量(単位の筒の半径 1 に足す)
    static constexpr float kUvRepeatU = 5.0f;      // テクスチャを U 方向に繰り返す回数(縦方向の線を表現する)
    static constexpr uint32_t kDivide = 32;        // 円周の分割数

    ShapeMesh cylinder_;                       // 単位の筒のメッシュ(作るのは 1 回だけ)
    std::shared_ptr<TextureResource> texture_;
};
