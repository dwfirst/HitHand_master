#include "../core/AudioDocument.h"

namespace hit_hand {

void UndoStack::pushCommand(const Command& cmd) {
    // Переместить текущий redo стек в undo стек (отмена предыдущих действий)
    while (!redoStack_.empty()) {
        undoStack_.push_back(redoStack_.back());
        redoStack_.pop_back();
    }
    
    undoStack_.push_back(cmd);
}

void UndoStack::undo() {
    if (undoStack_.empty()) return;
    
    Command cmd = undoStack_.back();
    undoStack_.pop_back();
    cmd.undoFunc();
    redoStack_.push_back(cmd);
}

void UndoStack::redo() {
    if (redoStack_.empty()) return;
    
    Command cmd = redoStack_.back();
    redoStack_.pop_back();
    cmd.redoFunc();
    undoStack_.push_back(cmd);
}

} // namespace hit_hand
