#pragma once
#include "Vector.h"
#include <memory>
#include <vector>

struct SpriteVertex;
class TextureResource;

/// <summary>
/// 同じ画像を、位置、大きさ、回転を変えて何枚も描くクラス(鱗粉の粒など)。弧や輪の形に曲げて貼ることもできる。
/// Add 系で積んで、Draw で 1 回の描画命令にまとめて描く(Renderer::DrawSpriteQuads)。
/// 分けた理由: Sprite は 1 枚ごとに定数バッファを持つため、数が多く毎フレーム変わる絵には向かない。
/// 単色の四角を塗る UiRectRenderer とは、画像を貼って回転させる点が違うので、別のクラスにする。
/// </summary>
class UiImageBatch {
public:
  UiImageBatch();
  ~UiImageBatch();

  /// <summary>画像を読む。ファイルが無いときは、探した場所を表示して終了する</summary>
  /// <param name="logicalPath">AssetPath の論理パス</param>
  void Initialize(const char *logicalPath);

  /// <summary>1 枚積む</summary>
  /// <param name="center">中心の画面座標</param>
  /// <param name="size">幅と高さ(画面ピクセル)</param>
  /// <param name="rotation">中心まわりの回転(ラジアン。画面上で時計回り)</param>
  /// <param name="mirrorX">左右を反転して貼る</param>
  void Add(const Vector2 &center, const Vector2 &size, float rotation = 0.0f, bool mirrorX = false);

  /// <summary>画像を弧の形に曲げて積む。画像の横が弧の長さ方向、縦が太さ方向になる。
  /// 半径を変えても太さは変わらない(画像を拡大する方式だと、広げた輪が太くなる)</summary>
  /// <param name="center">弧の中心の画面座標</param>
  /// <param name="radius">弧の半径(太さの中央)</param>
  /// <param name="width">太さ方向の描く幅(画面ピクセル)</param>
  /// <param name="startAngle">始まりの角度(ラジアン。右が 0、画面上で時計回り)</param>
  /// <param name="sweep">弧の角度(ラジアン)</param>
  void AddArc(const Vector2 &center, float radius, float width, float startAngle, float sweep);

  /// <summary>切れ目のない輪を積む。画像の横方向は中央の列だけを使うので、両端が薄い画像でも継ぎ目が出ない</summary>
  void AddRing(const Vector2 &center, float radius, float width);

  /// <summary>積んだものを描いて、空にする</summary>
  /// <param name="color">画像に掛ける色</param>
  void Draw(const Vector4 &color);

private:
  /// 弧を細かい四角に分けて積む。u0 から u1 が、弧の始まりから終わりに割り当てる画像の横の範囲
  void AddCurve_(const Vector2 &center, float radius, float width, float startAngle, float sweep, float u0, float u1);

  std::shared_ptr<TextureResource> texture_;
  std::vector<SpriteVertex> vertices_; // 積んだ頂点(領域は使い回す)
};
