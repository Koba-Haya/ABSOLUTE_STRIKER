#pragma once

// 突風の調整値。自機(PlayerComponent)が持ち、撃つときに 1 発ごとへ写す。調整 UI は、コピーを編集して戻す
struct GustSettings {
  float interval = 3.0f;    // 次に撃てるまでの秒(連射の強化で短くなる)
  float speed = 120.0f;     // 進む速さ(ユニット / 秒。カメラから見た速さ)
  float range = 160.0f;     // 撃った位置から消えるまでの距離(ユニット。カメラから見た距離)
  float startRadius = 6.0f; // 撃った直後の半径
  float endRadius = 14.0f;  // 射程の終わりの半径(進むほど広がる)
  float startPower = 6.0f;  // 撃った直後の、雲を晴らす威力(通り道の中心の雲に与える量の目安)
  float endPower = 4.0f;    // 射程の終わりの威力(広がるほど弱くなる)
  float visualScale = 0.6f; // 竜巻の見た目の大きさ(当たりの半径に対する割合)。当たりより細くして、周りを巻き込むように見せる
};
