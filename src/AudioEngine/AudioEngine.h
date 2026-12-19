#pragma once
#include <memory>
#include <functional>
#include <atomic>
#include <mutex>

namespace HitHand { namespace Master {

// Аудио-движок с 64-bit float внутренней разрядностью
class AudioEngine {
public:
    enum class State { STOPPED, RUNNING, PAUSED };

    struct Config {
        uint32_t sampleRate = 48000;
        uint32_t bufferFrames = 512;
        bool useASIO = true;
        double internalSampleRate = 48000.0; // Всегда 48k для стабильности
    };

    AudioEngine() = default;
    ~AudioEngine();

    void init(const Config& config);
    void shutdown();

    bool start();
    void stop();
    void pause();
    void resume();

    // Доступ к буферу (через mutex)
    std::span<const float> getBuffer() const { return buffer; }
    std::span<float> getBufferMutable() { return buffer; }

    // Функция обработки (callback)
    using ProcessCallback = std::function<void(float* buffer, uint32_t frames)>;
    void setProcessCallback(ProcessCallback callback);

    // Статус
    State getState() const { return state.load(std::memory_order_relaxed); }
    double getLatency() const { return latency; }

private:
    void processAudio(float* buffer, uint32_t frames);
    void scheduleProcessing();

    Config config{};
    std::atomic<State> state{State::STOPPED};
    double latency = 0.0;
    std::span<float> buffer;
    ProcessCallback processCallback;
    std::mutex bufferMutex;
    bool processingScheduled = false;
};

}} // namespace HitHand::Master
