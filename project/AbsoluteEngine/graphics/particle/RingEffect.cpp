#include "RingEffect.h"
#include "BillboardMath.h"
#include "MeshShapes.h"
#include "base/DirectXCommon.h"
#include "camera/Camera.h"
#include "graphics/Renderer.h"
#include "graphics/texture/TextureResource.h"
#include "math/Method.h"

RingEffect::RingEffect(std::shared_ptr<TextureResource> texture, const Vector3& position)
    : BaseEffect(kLifetime, position), texture_(std::move(texture)) {
    // 単位の輪(外径 1、内径 0 の円板)。広がりは、毎フレームの拡大の行列で表す(頂点は作り直さない)
    MeshShapes::RingShapeParams shape;
    shape.divide = kDivide;
    shape.innerRadius = 0.0f;
    shape.outerRadius = 1.0f;
    shape.uvVertical = true; // 放射状テクスチャを想定
    ring_.Initialize(Renderer::GetInstance()->GetDX()->GetDevice(), MeshShapes::BuildRing(shape));
}

void RingEffect::OnUpdate(float t, float /*deltaTime*/, const Camera* camera) {
    // 時間経過で拡大し、透明になる
    outerRadius_ = 1.0f + (kMaxOuterRadius - 1.0f) * t;
    alpha_ = 1.0f - t;

    Matrix4x4 viewMatrix = camera ? camera->GetViewMatrix() : MakeIdentity4x4();
    Matrix4x4 projMatrix = camera ? camera->GetProjectionMatrix() : MakeIdentity4x4();
    ApplyTransform_(viewMatrix, projMatrix);
}

void RingEffect::ApplyTransform_(const Matrix4x4& viewMatrix, const Matrix4x4& projMatrix) {
    // ビルボード(カメラの逆回転)に、位置を入れる
    const Transform& transform = GetTransform();
    Matrix4x4 billboard = BillboardMath::MakeBillboardRotation(viewMatrix);
    billboard.m[3][0] = transform.translate.x;
    billboard.m[3][1] = transform.translate.y;
    billboard.m[3][2] = transform.translate.z;

    // 拡大: エフェクトの拡大率に、今の外径(単位の輪に対する倍率)を掛ける
    const Vector3 scale = {transform.scale.x * outerRadius_, transform.scale.y * outerRadius_, transform.scale.z * outerRadius_};
    const Matrix4x4 worldMat = Multiply(MakeScaleMatrix(scale), billboard);
    ring_.SetTransform(worldMat, viewMatrix, projMatrix);

    // 色: 以前は、頂点の色の透明度と、見た目の色の透明度の両方に alpha を入れていた(シェーダで掛け合わされて alpha の 2 乗になる)。
    // 頂点は作り直さないので、同じ見た目になるよう、見た目の色に 2 乗を入れる
    ring_.SetMaterial({1.0f, 1.0f, 1.0f, alpha_ * alpha_}, MakeIdentity4x4());
}

void RingEffect::Draw() {
    if (texture_) {
        // 描画の時点のカメラ(Renderer が持つ行列)で、向きと位置を計算し直す
        auto* renderer = Renderer::GetInstance();
        ApplyTransform_(renderer->GetViewMatrix(), renderer->GetProjectionMatrix());
        renderer->DrawShapeMesh(&ring_, texture_->GetSrvGpu(), ShapeCull::TwoSided);
    }
}
