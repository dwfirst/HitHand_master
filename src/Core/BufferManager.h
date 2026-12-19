#pragma once
#include <memory>
#include <vector>
#include <string>

namespace HitHand { namespace Core {

// Управление буфером волны (Piece Table)
class BufferManager {
public:
    struct WaveFile {
        std::string path;
        uint32_t sampleRate = 0;
        uint32_t channels = 0;
        uint64_t samples = 0;
        uint64_t durationSec = 0;
        bool isMono = false;
    };

    BufferManager();
    ~BufferManager();

    // Загрузка WAV
    bool loadWAV(const std::string& path, WaveFile& info);

    // Сохранение WAV
    bool saveWAV(const std::string& path, const float* buffer, uint32_t frames, uint32_t sampleRate);

    // Сохранение MP3 (через LAME)
    bool saveMP3(const std::string& path, const float* buffer, uint32_t frames, uint32_t sampleRate);

    // Загрузка MP3
    bool loadMP3(const std::string& path, WaveFile& info);

    // Сегментация (Piece Table)
    void setSegments(const std::vector<std::span<const float>>& segments);
    std::vector<std::span<const float>> getSegments() const { return segments; }

    // Восстановление из сегментов
    uint32_t reconstruct(float* out, uint32_t frames);

private:
    std::vector<std::span<const float>> segments;
};

}} // namespace HitHand::Core
