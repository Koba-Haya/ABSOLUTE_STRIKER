#pragma once
#include "UiImageBatch.h"

/// <summary>光る形の色の組。本体の色と、その下に敷く影の色</summary>
struct UiGlowStyle {
  Vector4 core;
  Vector4 shadow;
};

/// <summary>
/// 「ぼかした暗い影の上に、明るい形を重ねる」絵を何個も描くクラス。
/// 白い雲の上でも暗い影の上でも形が読め、白い縁取りのようにシールを貼った見た目にならない。
/// 画像は白の 2 枚組(本体の name.png と、影の name_shadow.png)で、色は描くときに付ける。
/// 分けた理由: 2 枚を同じ位置に重ねる手順を、使う側ごとに書かないようにするため。
/// </summary>
class UiGlowBatch {
public:
  /// <param name="logicalBaseName">拡張子を除いた AssetPath の論理パス(例: "Reticle/glow_flake")</param>
  void Initialize(const char *logicalBaseName);

  // 積み方は UiImageBatch と同じ
  void Add(const Vector2 &center, const Vector2 &size, float rotation = 0.0f, bool mirrorX = false);
  void AddArc(const Vector2 &center, float radius, float width, float startAngle, float sweep);
  void AddRing(const Vector2 &center, float radius, float width);

  /// <summary>影、本体の順に描いて、空にする</summary>
  /// <param name="alpha">全体の透明度(0 から 1)</param>
  void Draw(const UiGlowStyle &style, float alpha = 1.0f);

private:
  UiImageBatch shadow_;
  UiImageBatch core_;
};
