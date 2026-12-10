#include "MeshShapes.h"

#include <cmath>

namespace MeshShapes {

namespace {
// 1 区切り(円周の 1 分割)あたりの、頂点の数とインデックスの数(四角形 1 枚 = 三角形 2 つ)
constexpr uint32_t kVerticesPerSegment = 4;
constexpr uint32_t kIndicesPerSegment = 6;

// 円周の i 番目の区切りの、始まりと終わりの角度での sin / cos と、円周の上の割合(0 〜 1)
struct SegmentAngles {
  float sin, cos;         // 始まりの角度
  float sinNext, cosNext; // 終わりの角度
  float t, tNext;         // 円周の上の割合(始まり、終わり)
};

SegmentAngles MakeSegmentAngles(uint32_t i, uint32_t divide, float startAngle, float endAngle) {
  const float radianPerDivide = (endAngle - startAngle) / static_cast<float>(divide);
  const float angle = startAngle + static_cast<float>(i) * radianPerDivide;
  const float angleNext = startAngle + static_cast<float>(i + 1) * radianPerDivide;
  SegmentAngles a;
  a.sin = std::sin(angle);
  a.cos = std::cos(angle);
  a.sinNext = std::sin(angleNext);
  a.cosNext = std::cos(angleNext);
  a.t = static_cast<float>(i) / static_cast<float>(divide);
  a.tNext = static_cast<float>(i + 1) / static_cast<float>(divide);
  return a;
}

// 頂点データの入れ物を、区切りの数ぶん、前もって確保する
ShapeMeshData ReserveSegments(uint32_t divide) {
  ShapeMeshData data;
  data.vertices.reserve(static_cast<size_t>(divide) * kVerticesPerSegment);
  data.indices.reserve(static_cast<size_t>(divide) * kIndicesPerSegment);
  return data;
}
} // namespace

ShapeMeshData BuildRing(const RingShapeParams &params) {
  ShapeMeshData data = ReserveSegments(params.divide);

  for (uint32_t i = 0; i < params.divide; ++i) {
    const SegmentAngles a = MakeSegmentAngles(i, params.divide, params.startAngle, params.endAngle);

    // 外側の 2 点(v1, v2)と、内側の 2 点(v3, v4)。XY 平面の上
    ShapeVertex v1, v2, v3, v4;
    v1.position = {-a.sin * params.outerRadius, a.cos * params.outerRadius, 0.0f, 1.0f};
    v2.position = {-a.sinNext * params.outerRadius, a.cosNext * params.outerRadius, 0.0f, 1.0f};
    v3.position = {-a.sin * params.innerRadius, a.cos * params.innerRadius, 0.0f, 1.0f};
    v4.position = {-a.sinNext * params.innerRadius, a.cosNext * params.innerRadius, 0.0f, 1.0f};

    if (!params.uvVertical) {
      // U が円周、V が内外
      v1.texcoord = {a.t, 0.0f};
      v2.texcoord = {a.tNext, 0.0f};
      v3.texcoord = {a.t, 1.0f};
      v4.texcoord = {a.tNext, 1.0f};
    } else {
      // V が円周、U が内外
      v1.texcoord = {0.0f, a.t};
      v2.texcoord = {0.0f, a.tNext};
      v3.texcoord = {1.0f, a.t};
      v4.texcoord = {1.0f, a.tNext};
    }

    v1.color = params.colorOuter;
    v2.color = params.colorOuter;
    v3.color = params.colorInner;
    v4.color = params.colorInner;

    data.vertices.push_back(v1);
    data.vertices.push_back(v2);
    data.vertices.push_back(v3);
    data.vertices.push_back(v4);

    // 三角形 2 つ(両面で描くので、向きは描画に影響しない)
    const uint32_t offset = i * kVerticesPerSegment;
    data.indices.push_back(offset + 0);
    data.indices.push_back(offset + 2);
    data.indices.push_back(offset + 1);
    data.indices.push_back(offset + 2);
    data.indices.push_back(offset + 3);
    data.indices.push_back(offset + 1);
  }
  return data;
}

ShapeMeshData BuildCylinder(const CylinderShapeParams &params) {
  ShapeMeshData data = ReserveSegments(params.divide);

  // 上下の縁の V(flipV なら、上が 1、下が 0)
  const float vTop = params.flipV ? 1.0f : 0.0f;
  const float vBottom = params.flipV ? 0.0f : 1.0f;

  for (uint32_t i = 0; i < params.divide; ++i) {
    const SegmentAngles a = MakeSegmentAngles(i, params.divide, params.startAngle, params.endAngle);

    ShapeVertex topLeft, topRight, bottomLeft, bottomRight;
    if (params.uvVertical) {
      topLeft.texcoord = {vTop, a.t};
      topRight.texcoord = {vTop, a.tNext};
      bottomLeft.texcoord = {vBottom, a.t};
      bottomRight.texcoord = {vBottom, a.tNext};
    } else {
      topLeft.texcoord = {a.t, vTop};
      topRight.texcoord = {a.tNext, vTop};
      bottomLeft.texcoord = {a.t, vBottom};
      bottomRight.texcoord = {a.tNext, vBottom};
    }

    // XZ 平面で円を描き、Y を高さにする
    topLeft.position = {-a.sin * params.topRadiusX, params.height, a.cos * params.topRadiusZ, 1.0f};
    topRight.position = {-a.sinNext * params.topRadiusX, params.height, a.cosNext * params.topRadiusZ, 1.0f};
    bottomLeft.position = {-a.sin * params.bottomRadiusX, 0.0f, a.cos * params.bottomRadiusZ, 1.0f};
    bottomRight.position = {-a.sinNext * params.bottomRadiusX, 0.0f, a.cosNext * params.bottomRadiusZ, 1.0f};
    topLeft.color = params.colorTop;
    topRight.color = params.colorTop;
    bottomLeft.color = params.colorBottom;
    bottomRight.color = params.colorBottom;

    data.vertices.push_back(topLeft);
    data.vertices.push_back(topRight);
    data.vertices.push_back(bottomLeft);
    data.vertices.push_back(bottomRight);

    // 三角形 2 つ(外側が表になる向き。裏面を描かないときに、外側だけが見える)
    const uint32_t offset = i * kVerticesPerSegment;
    data.indices.push_back(offset + 0);
    data.indices.push_back(offset + 1);
    data.indices.push_back(offset + 2);
    data.indices.push_back(offset + 2);
    data.indices.push_back(offset + 1);
    data.indices.push_back(offset + 3);
  }
  return data;
}

} // namespace MeshShapes
