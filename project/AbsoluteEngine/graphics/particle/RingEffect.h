#pragma once
#include "BaseEffect.h"
#include "graphics/primitive/ShapeMesh.h"
#include <memory>

class TextureResource;

// 広がりながら消える輪の演出(被弾などで出す)。形は単位の輪(外径 1、内径 0)を 1 回だけ作り、毎フレームは拡大の行列と色で動かす。
// カメラへ正対させる(ビルボード)。動きが CylinderEffect と違うので、演出のクラスとしては分けている
class RingEffect : public BaseEffect {
public:
    // texture は shared_ptr で受け取り、Effect自身が生存期間だけ参照を保持する。
    // EffectManagerはシーンをまたいで生存するシングルトンのため、呼び出し元(GameScene等)が
    // 破棄された後もこのEffectが生きている間はテクスチャが解放されないようにするため。
    // デバイスはUpdate()同様、内部でRenderer::GetInstance()から取得するため引数に取らない
    RingEffect(const std::shared_ptr<TextureResource>& texture, const Vector3& position);
    ~RingEffect() override = default;

    void Draw() override;

protected:
    // 進行度 progress に応じて、拡大しながら透明になる(寿命の管理は BaseEffect::Update が行う)
    void OnUpdate(float progress, float deltaTime, const Camera* camera) override;

private:
    static constexpr float kLifetime = 0.5f;       // 寿命(秒)
    static constexpr float kMaxOuterRadius = 4.0f; // 寿命の終わりの外径(単位の輪に対する倍率)
    static constexpr uint32_t kDivide = 32;        // 円周の分割数

    // 板の向きを、指定のカメラの行列に合わせて作り、描画に使う行列と色を設定する。
    // Update(更新時のカメラ)と、Draw(描画時の、いま Renderer が持つカメラ)の両方で呼ぶ。
    // 更新と描画の間に、カメラが動いたり、ずらされたりしても、リングが描画のカメラへ正しく向く
    void ApplyTransform_(const Matrix4x4& viewMatrix, const Matrix4x4& projMatrix);

    ShapeMesh ring_;                           // 単位の輪のメッシュ(作るのは 1 回だけ)
    std::shared_ptr<TextureResource> texture_;
    float outerRadius_ = 1.0f;                 // 今の外径(単位の輪に掛ける拡大率)
    float alpha_ = 1.0f;                       // 今の透明度(Update で時間から決める)
};
