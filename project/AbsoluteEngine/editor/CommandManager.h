#pragma once
#include "Command.h"
#include <vector>
#include <memory>
#include <functional>

namespace AbsoluteEngine {

class CommandManager {
public:
    CommandManager() = default;
    ~CommandManager() = default;

    // コマンド実行時のコールバック
    void SetOnCommandExecutedCallback(const std::function<void()>& callback) { onCommandExecuted_ = callback; }

    // コマンドを実行し、履歴に追加する（Undo後の場合はそれ以降の履歴を破棄する）。
    // command の持ち主は、この履歴へ移る(呼び出し側は、std::make_unique で作ったものをそのまま渡すか、std::move で渡す)
    void ExecuteCommand(std::unique_ptr<ICommand> command);
    
    // コマンドを履歴に追加するだけ（すでに操作自体は完了している場合に使用）。command の持ち主は、この履歴へ移る
    void AddCommand(std::unique_ptr<ICommand> command);

    void Undo();
    void Redo();

    void Clear();

private:
    // 取り消しの履歴。コマンドの持ち主は、この履歴だけ(ほかに持つ人がいないので unique_ptr)
    std::vector<std::unique_ptr<ICommand>> history_;
    int currentIndex_ = -1; // 最後に実行したコマンドのインデックス
    std::function<void()> onCommandExecuted_;
};

} // namespace AbsoluteEngine
