#pragma once
#include <vector>
#include <memory>
#include "Type/Vector.h"

// 前方宣言
namespace AbsoluteEngine {
    class GameObject;
    class IScreenView;
    class ISceneQuery;
}

class LockOnSystem {
public:
    LockOnSystem() = default;
    ~LockOnSystem() = default;

    void Initialize();
    
    // 長押し時間のカウントや敵の検索を行う。fireHeld は発射/ロックボタンを押している間 true
    void Update(float deltaTime, bool fireHeld, const AbsoluteEngine::IScreenView& screen, const AbsoluteEngine::ISceneQuery& query, const Vector2& cursorPos);

    bool IsLockingMode() const { return isLockingMode_; }
    // weak_ptrのリストを返す（呼び出し側でlock()して生存確認してから使うこと）
    const std::vector<std::weak_ptr<AbsoluteEngine::GameObject>>& GetLockedTargets() const { return lockedTargets_; }
    
    // ロックオンできる数の上限
    int GetMaxLockTargets() const { return maxLockTargets_; }
    // 上限を変える(成長システム用)。0 未満は 0 にする。Initialize(撃った後のリセット)では変わらない
    void SetMaxLockTargets(int maxTargets) { maxLockTargets_ = maxTargets < 0 ? 0 : maxTargets; }
    // ロックオンの範囲の半径(スクリーンのピクセル)
    float GetLockRadius() const { return lockRadius_; }
    // 範囲を変える(強化用)。0 未満は 0 にする。Initialize(撃った後のリセット)では変わらない
    void SetLockRadius(float radius) { lockRadius_ = radius < 0.0f ? 0.0f : radius; }

    // いま捕まえている数
    int GetLockedCount() const { return static_cast<int>(lockedTargets_.size()); }

private:
    // weak_ptrで保持することで、ターゲットが破棄された後も安全に参照できる
    std::vector<std::weak_ptr<AbsoluteEngine::GameObject>> lockedTargets_;
    // 上限と範囲の土台は、自機の調整値(PlayerParams)が決める。PlayerComponent が、生成のときに SetMaxLockTargets / SetLockRadius で入れる。
    // カーソルからこの距離以内の敵を捕まえる。判定(SearchAndLockTargets)と、範囲の輪の表示(HUD)の両方が、GetLockRadius の値を使う
    int maxLockTargets_ = 0;     // ロックオンできる数の上限
    float lockRadius_ = 0.0f;    // ロックオンの範囲の半径(スクリーンのピクセル)

    float holdTimer_ = 0.0f;
    float lockOnThreshold_ = 0.2f; // 何秒長押ししたらロックオンモードに入るか
    bool isLockingMode_ = false;

    // 敵をスクリーン上に収めているか判定し、ロックする処理
    void SearchAndLockTargets(const AbsoluteEngine::IScreenView& screen, const AbsoluteEngine::ISceneQuery& query, const Vector2& cursorPos);
};

