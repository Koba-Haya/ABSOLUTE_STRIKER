#pragma once
#include <cstdint>

#include "ShapeMesh.h"
#include "Vector.h"

/// <summary>
/// 演出用の形(輪、筒など)の頂点データを作る関数の集まり。GPU を知らない(データを作るだけ)ので、単独で確かめられる。
/// 作ったデータは ShapeMesh::Initialize / Rebuild へ渡す。
/// 新しい形を足すときは、ここに「形の調整値の構造体」と「Build 関数」を 1 組足すだけで済む
/// (クラス、シェーダ、パイプライン、Renderer の描画関数は増やさない)。
/// </summary>
namespace MeshShapes {

/// 一周の角度(ラジアン)
inline constexpr float kFullTurn = 3.14159265f * 2.0f;

/// 輪(XY 平面の上の、内径から外径までの帯)の形
struct RingShapeParams {
  uint32_t divide = 32;      // 円周の分割数(多いほど丸い)
  float outerRadius = 1.0f;  // 外側の半径
  float innerRadius = 0.5f;  // 内側の半径(0 で、穴のない円板)
  float startAngle = 0.0f;   // 帯の始まりの角度(ラジアン)
  float endAngle = kFullTurn; // 帯の終わりの角度(ラジアン)
  bool uvVertical = false;   // false: U が円周、V が内外。true: V が円周、U が内外(放射状のテクスチャ用)
  Vector4 colorInner = {1.0f, 1.0f, 1.0f, 1.0f}; // 内側の頂点の色
  Vector4 colorOuter = {1.0f, 1.0f, 1.0f, 1.0f}; // 外側の頂点の色
};

/// 筒(Y が高さの、側面だけの円筒。上下の半径を変えれば、円錐台にもなる)の形
struct CylinderShapeParams {
  uint32_t divide = 32;        // 円周の分割数
  float topRadiusX = 1.0f;     // 上の縁の X 方向の半径
  float topRadiusZ = 1.0f;     // 上の縁の Z 方向の半径
  float bottomRadiusX = 1.0f;  // 下の縁の X 方向の半径
  float bottomRadiusZ = 1.0f;  // 下の縁の Z 方向の半径
  float height = 3.0f;         // 高さ(下の縁が Y = 0、上の縁が Y = height)
  float startAngle = 0.0f;     // 側面の始まりの角度(ラジアン)
  float endAngle = kFullTurn;  // 側面の終わりの角度(ラジアン)
  bool flipV = true;           // 上下で V を反転するか
  bool uvVertical = true;      // true: U が上下、V が円周(縦の柱にするとき)。false: U が円周、V が上下
  Vector4 colorTop = {1.0f, 1.0f, 1.0f, 1.0f};    // 上の縁の頂点の色
  Vector4 colorBottom = {1.0f, 1.0f, 1.0f, 1.0f}; // 下の縁の頂点の色
};

/// 輪の頂点データを作る。両面で描く前提(ShapeCull::TwoSided)
ShapeMeshData BuildRing(const RingShapeParams &params);

/// 筒の頂点データを作る。外側を表にする(ShapeCull::FrontOnly で、内側の奥の面を描かない)
ShapeMeshData BuildCylinder(const CylinderShapeParams &params);

} // namespace MeshShapes
