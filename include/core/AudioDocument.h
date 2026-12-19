#pragma once

#include <vector>
#include <memory>
#include <functional>
#include <string>
#include <cstdint>

namespace hit_hand {

// ============================================================================
// Piece Table - Non-destructive сегментированное хранение волны
// ============================================================================
class PieceTable {
public:
    struct Segment {
        uint64_t offset;      // Смещение в исходном файле (байты)
        size_t length;        // Длина сегмента (сэмплы)
        float gain;           // Громкость сегмента (dB)
        bool muted;           // Мьют сегмента
    };

    PieceTable() = default;
    
    // Добавить сегмент в таблицу
    void addSegment(uint64_t offset, size_t length, float gain = 0.0f, bool muted = false);
    
    // Удалить сегмент по индексу
    void removeSegment(size_t index);
    
    // Получить количество сегментов
    size_t segmentCount() const { return segments_.size(); }
    
    // Получить сегмент по индексу
    const Segment& getSegment(size_t index) const { return segments_[index]; }
    
    // Получить все сегменты
    const std::vector<Segment>& getSegments() const { return segments_; }
    
    // Получить общую длину волны в сэмплах
    size_t totalLength() const;
    
    // Получить смещение в исходном файле для позиции
    uint64_t sourceOffsetAt(size_t sample) const;
    
    // Получить длину сегмента, содержащего позицию
    size_t segmentLengthAt(size_t sample) const;

private:
    std::vector<Segment> segments_;
};

// ============================================================================
// Undo Stack - Мгновенное Undo/Redo для всех операций
// ============================================================================
class UndoStack {
public:
    struct Command {
        std::string name;
        std::function<void()> undoFunc;
        std::function<void()> redoFunc;
    };

    void pushCommand(const Command& cmd);
    void undo();
    void redo();
    
    bool canUndo() const { return !undoStack_.empty(); }
    bool canRedo() const { return !redoStack_.empty(); }
    
    size_t commandCount() const { return undoStack_.size(); }

private:
    std::vector<Command> undoStack_;
    std::vector<Command> redoStack_;
};

// ============================================================================
// AudioDocument - Основной документ с Piece Table и Undo
// ============================================================================
class AudioDocument {
public:
    AudioDocument();
    ~AudioDocument();
    
    // Загрузка волны из файла
    bool loadFromFile(const std::string& path, uint32_t sampleRate);
    
    // Сохранение в WAV
    bool saveAsWav(const std::string& path, uint32_t sampleRate = 48000);
    
    // Получение Piece Table
    const PieceTable& getPieceTable() const { return pieceTable_; }
    
    // Получение Undo Stack
    UndoStack& getUndoStack() { return undoStack_; }
    
    // Получить буфер для рендеринга (выполняет Piece Table)
    std::vector<float> renderBuffer(size_t length);
    
    // Получить текущую длину волны в сэмплах
    size_t length() const { return pieceTable_.totalLength(); }
    
    // Получить sample rate
    uint32_t sampleRate() const { return sampleRate_; }

private:
    PieceTable pieceTable_;
    UndoStack undoStack_;
    uint32_t sampleRate_ = 48000;
    std::string sourcePath_;
};

} // namespace hit_hand
