#include "CylinderEffect.h"
#include "MeshShapes.h"
#include "base/DirectXCommon.h"
#include "camera/Camera.h"
#include "graphics/Renderer.h"
#include "graphics/texture/TextureResource.h"
#include "math/Method.h"

CylinderEffect::CylinderEffect(std::shared_ptr<TextureResource> texture, const Vector3& position)
    : BaseEffect(kLifetime, position), texture_(std::move(texture)) {
    // 単位の筒(半径 1、高さ 1)。伸びと広がりは、毎フレームの拡大の行列で表す(頂点は作り直さない)
    MeshShapes::CylinderShapeParams shape;
    shape.divide = kDivide;
    shape.topRadiusX = 1.0f;
    shape.topRadiusZ = 1.0f;
    shape.bottomRadiusX = 1.0f;
    shape.bottomRadiusZ = 1.0f;
    shape.height = 1.0f;
    cylinder_.Initialize(Renderer::GetInstance()->GetDX()->GetDevice(), MeshShapes::BuildCylinder(shape));
}

void CylinderEffect::OnUpdate(float t, float /*deltaTime*/, const Camera* camera) {
    // 時間経過で上に伸び、広がりながら透明になる
    const float height = kMaxHeight * t;
    const float radius = 1.0f + t * kRadiusGrowth;
    const float alpha = 1.0f - t;

    // 単位の筒を (半径, 高さ, 半径) に拡大してから、エフェクトの拡大・回転・位置を掛ける
    const Transform& transform = GetTransform();
    const Matrix4x4 shapeScale = MakeScaleMatrix({radius, height, radius});
    const Matrix4x4 worldMat = Multiply(shapeScale, MakeAffineMatrix(transform.scale, transform.rotate, transform.translate));
    Matrix4x4 viewMatrix = camera ? camera->GetViewMatrix() : MakeIdentity4x4();
    Matrix4x4 projMatrix = camera ? camera->GetProjectionMatrix() : MakeIdentity4x4();
    cylinder_.SetTransform(worldMat, viewMatrix, projMatrix);

    // 色: 以前は、頂点の色の透明度と、見た目の色の透明度の両方に alpha を入れていた(シェーダで掛け合わされて alpha の 2 乗になる)。
    // 頂点は作り直さないので、同じ見た目になるよう、見た目の色に 2 乗を入れる。テクスチャは U 方向に繰り返す(縦方向の線を表現する)
    cylinder_.SetMaterial({1.0f, 1.0f, 1.0f, alpha * alpha}, MakeScaleMatrix({kUvRepeatU, 1.0f, 1.0f}));
}

void CylinderEffect::Draw() {
    if (texture_) {
        Renderer::GetInstance()->DrawShapeMesh(&cylinder_, texture_->GetSrvGpu(), ShapeCull::FrontOnly);
    }
}
