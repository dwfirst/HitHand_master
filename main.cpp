#include "AudioEngine/AudioEngine.h"
#include "ASIO/ASIOHost.h"
#include "VST3/VST3Host.h"
#include "DSP/EQ3Band.h"
#include "DSP/Fader.h"
#include "Core/BufferManager.h"
#include "UI/MainWindow.h"

int main() {
    // 1. Инициализация ASIO
    HitHand::ASIO::ASIOHost asio;
    if (!asio.init()) {
        return -1;
    }

    // 2. Инициализация AudioEngine
    HitHand::Master::AudioEngine audio;
    audio.init(HitHand::Master::AudioEngine::Config{
        .sampleRate = 48000,
        .bufferFrames = 512,
        .useASIO = true
    });

    // 3. Инициализация DSP
    HitHand::DSP::EQ3Band eq;
    eq.setLowShelf(40.0f, 0.0f);
    eq.setMidBell(2500.0f, 0.0f, 0.8f);
    eq.setHighShelf(14000.0f, 0.0f);

    HitHand::DSP::Fader fader;
    fader.setVolume(0.0f);

    // 4. Инициализация VST3 хоста
    HitHand::VST3::VST3Host vst3;
    vst3.init();

    // 5. Запуск ASIO
    asio.start();

    // 6. Основной цикл
    while (true) {
        float* buffer = reinterpret_cast<float*>(asio.getBuffer().data());
        uint32_t frames = asio.getBufferSize() / sizeof(float);

        // Обработка через DSP
        eq.process(48000.0, buffer, buffer, frames);
        fader.updatePeak(buffer[0]);
        float gain = fader.dbToGain(fader.getVolume());
        for (uint32_t i = 0; i < frames; ++i) {
            buffer[i] *= gain;
        }

        // Отдача в UI
        asio.setProcessCallback([](float* buf, uint32_t frames) {
            // UI callback
        });

        asio.process();
    }

    return 0;
}
