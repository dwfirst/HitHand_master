#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace HitHand { namespace Core {

struct AudioBuffer {
    uint32_t sampleRate = 48000;
    uint32_t channels = 2;
    std::vector<double> left;
    std::vector<double> right;

    void resize(size_t frames) {
        left.assign(frames, 0.0);
        right.assign(frames, 0.0);
    }

    size_t frames() const { return left.size(); }
};

class BufferManager {
public:
    BufferManager() = default;
    ~BufferManager() = default;

    bool loadWAV(const std::string& path, AudioBuffer& outBuffer);
    bool saveWAV24(const std::string& path, const AudioBuffer& buffer, bool applyTpdfDither = true);
    void generateTestTone(AudioBuffer& buffer, double freqHz, double durationSec, uint32_t sampleRate = 48000);

private:
    uint32_t rngState = 0x12345678u;
    double nextTpdf();
};

}} // namespace HitHand::Core
