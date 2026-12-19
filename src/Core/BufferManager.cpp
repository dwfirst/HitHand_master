#include "BufferManager.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>

namespace HitHand { namespace Core {

double BufferManager::nextTpdf() {
    auto nextUniform = [&]() -> double {
        rngState ^= rngState << 13;
        rngState ^= rngState >> 17;
        rngState ^= rngState << 5;
        return static_cast<double>(rngState) / static_cast<double>(0xFFFFFFFFu);
    };
    return (nextUniform() - nextUniform());
}

void BufferManager::generateTestTone(AudioBuffer& buffer, double freqHz, double durationSec, uint32_t sampleRate) {
    size_t totalFrames = static_cast<size_t>(durationSec * sampleRate);
    buffer.sampleRate = sampleRate;
    buffer.channels = 2;
    buffer.resize(totalFrames);

    for (size_t i = 0; i < totalFrames; ++i) {
        double t = static_cast<double>(i) / static_cast<double>(sampleRate);
        double env = 1.0;
        if (i < 480) env = static_cast<double>(i) / 480.0;
        if (totalFrames - i < 480) env = static_cast<double>(totalFrames - i) / 480.0;

        double sig = 0.25 * env * (
            std::sin(2.0 * M_PI * freqHz * t) +
            0.35 * std::sin(2.0 * M_PI * (freqHz * 2.0) * t) +
            0.15 * std::sin(2.0 * M_PI * (freqHz * 3.0) * t)
        );
        buffer.left[i] = sig;
        buffer.right[i] = sig * 0.92;
    }
}

bool BufferManager::loadWAV(const std::string& path, AudioBuffer& outBuffer) {
    std::ifstream file(std::filesystem::u8path(path), std::ios::binary);
    if (!file.is_open()) return false;

    char riff[4];
    file.read(riff, 4);
    if ((std::strncmp(riff, "RIFF", 4) != 0 && std::strncmp(riff, "RF64", 4) != 0)) return false;

    file.seekg(8, std::ios::beg);
    char wave[4];
    file.read(wave, 4);
    if (std::strncmp(wave, "WAVE", 4) != 0) return false;

    uint16_t audioFormat = 1;
    uint16_t numChannels = 2;
    uint32_t sampleRate = 48000;
    uint16_t bitsPerSample = 16;
    uint16_t subFormatTag = 1;

    while (file.good() && !file.eof()) {
        char chunkId[4];
        uint32_t chunkSize = 0;
        file.read(chunkId, 4);
        file.read(reinterpret_cast<char*>(&chunkSize), 4);
        if (!file.good()) break;

        if (std::strncmp(chunkId, "fmt ", 4) == 0) {
            std::streampos fmtStart = file.tellg();
            file.read(reinterpret_cast<char*>(&audioFormat), 2);
            file.read(reinterpret_cast<char*>(&numChannels), 2);
            file.read(reinterpret_cast<char*>(&sampleRate), 4);
            file.seekg(6, std::ios::cur);
            file.read(reinterpret_cast<char*>(&bitsPerSample), 2);
            subFormatTag = audioFormat;
            if (audioFormat == 0xFFFE && chunkSize >= 40) {
                file.seekg(8, std::ios::cur);
                file.read(reinterpret_cast<char*>(&subFormatTag), 2);
            }
            file.seekg(fmtStart + static_cast<std::streamoff>(chunkSize), std::ios::beg);
        } else if (std::strncmp(chunkId, "data", 4) == 0) {
            uint32_t bytesPerSample = bitsPerSample / 8;
            if (bytesPerSample == 0 || numChannels == 0) return false;
            size_t totalFrames = chunkSize / (bytesPerSample * numChannels);
            outBuffer.sampleRate = sampleRate;
            outBuffer.channels = numChannels;
            outBuffer.resize(totalFrames);

            std::vector<uint8_t> raw(chunkSize);
            file.read(reinterpret_cast<char*>(raw.data()), chunkSize);

            for (size_t f = 0; f < totalFrames; ++f) {
                for (uint16_t c = 0; c < std::min<uint16_t>(numChannels, 2); ++c) {
                    size_t offset = (f * numChannels + c) * bytesPerSample;
                    double sample = 0.0;
                    if (subFormatTag == 1 && bitsPerSample == 16) {
                        int16_t v = *reinterpret_cast<const int16_t*>(&raw[offset]);
                        sample = static_cast<double>(v) / 32768.0;
                    } else if (subFormatTag == 1 && bitsPerSample == 24) {
                        int32_t v = (raw[offset] | (raw[offset + 1] << 8) | (raw[offset + 2] << 16));
                        if (v & 0x800000) v |= ~0xFFFFFF;
                        sample = static_cast<double>(v) / 8388608.0;
                    } else if (subFormatTag == 1 && bitsPerSample == 32) {
                        int32_t v = *reinterpret_cast<const int32_t*>(&raw[offset]);
                        sample = static_cast<double>(v) / 2147483648.0;
                    } else if (subFormatTag == 3 && bitsPerSample == 32) {
                        float v = *reinterpret_cast<const float*>(&raw[offset]);
                        sample = static_cast<double>(v);
                    } else if (subFormatTag == 3 && bitsPerSample == 64) {
                        sample = *reinterpret_cast<const double*>(&raw[offset]);
                    }
                    if (c == 0) outBuffer.left[f] = sample;
                    else outBuffer.right[f] = sample;
                }
                if (numChannels == 1) outBuffer.right[f] = outBuffer.left[f];
            }
            return true;
        } else {
            file.seekg(chunkSize + (chunkSize & 1), std::ios::cur);
        }
    }
    return false;
}

bool BufferManager::saveWAV24(const std::string& path, const AudioBuffer& buffer, bool applyTpdfDither) {
    std::ofstream file(std::filesystem::u8path(path), std::ios::binary);
    if (!file.is_open()) return false;

    uint32_t numChannels = 2;
    uint32_t bitsPerSample = 24;
    uint32_t byteRate = buffer.sampleRate * numChannels * (bitsPerSample / 8);
    uint16_t blockAlign = static_cast<uint16_t>(numChannels * (bitsPerSample / 8));
    uint32_t dataSize = static_cast<uint32_t>(buffer.frames() * blockAlign);
    uint32_t riffSize = 36 + dataSize;

    file.write("RIFF", 4);
    file.write(reinterpret_cast<const char*>(&riffSize), 4);
    file.write("WAVE", 4);
    file.write("fmt ", 4);
    uint32_t fmtSize = 16;
    uint16_t audioFormat = 1;
    file.write(reinterpret_cast<const char*>(&fmtSize), 4);
    file.write(reinterpret_cast<const char*>(&audioFormat), 2);
    uint16_t ch16 = static_cast<uint16_t>(numChannels);
    file.write(reinterpret_cast<const char*>(&ch16), 2);
    file.write(reinterpret_cast<const char*>(&buffer.sampleRate), 4);
    file.write(reinterpret_cast<const char*>(&byteRate), 4);
    file.write(reinterpret_cast<const char*>(&blockAlign), 2);
    uint16_t bps16 = static_cast<uint16_t>(bitsPerSample);
    file.write(reinterpret_cast<const char*>(&bps16), 2);
    file.write("data", 4);
    file.write(reinterpret_cast<const char*>(&dataSize), 4);

    constexpr double scale = 8388607.0;
    for (size_t i = 0; i < buffer.frames(); ++i) {
        double ch[2] = { buffer.left[i], buffer.right[i] };
        for (int c = 0; c < 2; ++c) {
            double s = std::clamp(ch[c], -1.0, 1.0) * scale;
            if (applyTpdfDither) s += nextTpdf();
            int32_t val = static_cast<int32_t>(std::llround(std::clamp(s, -8388608.0, 8388607.0)));
            uint8_t bytes[3] = {
                static_cast<uint8_t>(val & 0xFF),
                static_cast<uint8_t>((val >> 8) & 0xFF),
                static_cast<uint8_t>((val >> 16) & 0xFF)
            };
            file.write(reinterpret_cast<const char*>(bytes), 3);
        }
    }
    return true;
}

}} // namespace HitHand::Core

