#include "../core/AudioDocument.h"
#include <dr_wav.h>
#include <algorithm>

namespace hit_hand {

AudioDocument::AudioDocument() = default;
AudioDocument::~AudioDocument() = default;

bool AudioDocument::loadFromFile(const std::string& path, uint32_t sampleRate) {
    sourcePath_ = path;
    sampleRate_ = sampleRate;
    
    // Инициализация Piece Table с одним сегментом (исходная волна)
    PieceTable emptyTable;
    pieceTable_ = emptyTable;
    
    // Загрузка исходной волны в память
    std::vector<float> rawBuffer;
    {
        drwav wav;
        if (!drwav_init_file(path.c_str(), &wav)) {
            return false;
        }
        
        size_t channels = wav.channels;
        uint32_t bitsPerSample = wav.bitsPerSample;
        uint32_t sampleRateWav = wav.sampleRate;
        
        // Конвертация в float
        if (bitsPerSample == 16) {
            rawBuffer.resize(wav.totalFrames * channels);
            for (size_t i = 0; i < wav.totalFrames; ++i) {
                for (uint32_t ch = 0; ch < channels; ++ch) {
                    int16_t sample = drwav_read_int16(&wav);
                    rawBuffer[i * channels + ch] = sample / 32768.0f;
                }
            }
        } else if (bitsPerSample == 24) {
            rawBuffer.resize(wav.totalFrames * channels);
            for (size_t i = 0; i < wav.totalFrames; ++i) {
                for (uint32_t ch = 0; ch < channels; ++ch) {
                    int32_t sample = drwav_read_int32(&wav);
                    rawBuffer[i * channels + ch] = sample / 8388608.0f;
                }
            }
        } else if (bitsPerSample == 32) {
            rawBuffer.resize(wav.totalFrames * channels);
            for (size_t i = 0; i < wav.totalFrames; ++i) {
                for (uint32_t ch = 0; ch < channels; ++ch) {
                    float sample = drwav_read_f32(&wav);
                    rawBuffer[i * channels + ch] = sample;
                }
            }
        }
        
        drwav_uninit(&wav);
    }
    
    // Добавление исходного сегмента
    pieceTable_.addSegment(0, rawBuffer.size(), 0.0f, false);
    
    return true;
}

bool AudioDocument::saveAsWav(const std::string& path, uint32_t sampleRate) {
    sampleRate_ = sampleRate;
    
    // Рендер буфера из Piece Table
    std::vector<float> renderBuffer = renderBuffer(pieceTable_.totalLength());
    
    // Конвертация в int16 для WAV
    std::vector<int16_t> int16Buffer;
    int16Buffer.resize(renderBuffer.size() * 2); // stereo
    for (size_t i = 0; i < renderBuffer.size(); ++i) {
        int16Buffer[i * 2 + 0] = static_cast<int16_t>(renderBuffer[i] * 32767.0f);
        int16Buffer[i * 2 + 1] = static_cast<int16_t>(renderBuffer[i] * 32767.0f); // mono
    }
    
    // Запись WAV
    drwav wav;
    if (!drwav_init_write_file(path.c_str(), &wav, 2, 16, sampleRate_)) {
        return false;
    }
    
    for (size_t i = 0; i < int16Buffer.size(); ++i) {
        drwav_write_int16(&wav, int16Buffer[i]);
    }
    
    drwav_uninit(&wav);
    return true;
}

std::vector<float> AudioDocument::renderBuffer(size_t length) {
    std::vector<float> output;
    output.resize(length * 2); // stereo
    
    uint64_t sourceOffset = 0;
    size_t currentSample = 0;
    
    for (const auto& seg : pieceTable_.getSegments()) {
        if (seg.muted) continue;
        
        float gainLinear = powf(1.0f, seg.gain / 20.0f); // 0 dB = 1.0
        
        size_t segmentLength = seg.length;
        size_t remainingSamples = length - currentSample;
        size_t samplesToProcess = std::min(segmentLength, remainingSamples);
        
        // Получаем данные из исходного буфера (упрощенно)
        for (size_t i = 0; i < samplesToProcess; ++i) {
            float sample = 0.0f; // Здесь должна быть логика чтения из сегмента
            output[currentSample * 2 + 0] = sample * gainLinear;
            output[currentSample * 2 + 1] = sample * gainLinear;
            currentSample++;
        }
        
        sourceOffset += samplesToProcess;
    }
    
    return output;
}

} // namespace hit_hand
