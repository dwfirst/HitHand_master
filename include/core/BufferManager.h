#pragma once

#include <vector>
#include <memory>
#include <string>

namespace hit_hand {

// ============================================================================
// Buffer Manager - Управление буферами для ASIO
// ============================================================================
class BufferManager {
public:
    struct Config {
        uint32_t sampleRate = 48000;
        size_t bufferFrames = 512;
    };

    BufferManager(const Config& config);
    
    // Получить буфер для записи
    std::vector<float>& getWriteBuffer();
    
    // Получить буфер для чтения
    const std::vector<float>& getReadBuffer() const;
    
    // Получить размер буфера в сэмплах
    size_t bufferSize() const { return config_.bufferFrames; }
    
    // Получить sample rate
    uint32_t sampleRate() const { return config_.sampleRate; }

private:
    Config config_;
    std::vector<float> writeBuffer_;
    std::vector<float> readBuffer_;
};

} // namespace hit_hand
