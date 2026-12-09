#pragma once

namespace AbsoluteEngine {
class GameObject;
}

// 自機の攻撃(PlayerBullet タグ)が、相手に当たったものとして数えるかの判定。敵とボスが共通で使う。
// 分けた理由: 攻撃の種類ごとの決まり(ロックオン弾は狙った相手だけ、突風は 1 発につき 1 回だけ)を、当たる側に書かないため
namespace PlayerShotHit {

// shot が victim に当たるなら true。突風は当たった相手を覚えるので、結果を使うときだけ呼ぶこと
bool TryHit(AbsoluteEngine::GameObject &shot, const AbsoluteEngine::GameObject *victim);

// 通常の敵に与えるダメージ。突風は雲を晴らすのが役目で弱く、ロック弾が敵を倒す手段(ボスは別の決まりで、どちらも 1)
int Damage(AbsoluteEngine::GameObject &shot);

} // namespace PlayerShotHit
