#pragma once
#include <atomic>
#include <cstdint>
#include <functional>
#include <string>
#include <thread>
#include <vector>

namespace HitHand { namespace ASIO {

class ASIOHost {
public:
    struct Config {
        uint32_t sampleRate = 48000;
        uint32_t bufferFrames = 512;
        uint32_t channels = 2;
    };

    using AudioCallback = std::function<void(double* left, double* right, uint32_t frames)>;

    ASIOHost() = default;
    ~ASIOHost();

    bool init(const Config& cfg);
    void shutdown();

    bool start();
    void stop();

    void setCallback(AudioCallback cb) { callback = std::move(cb); }
    bool isRunning() const { return running.load(std::memory_order_acquire); }
    std::string getDeviceName() const { return deviceName; }
    uint32_t getSampleRate() const { return config.sampleRate; }
    uint32_t getBufferFrames() const { return config.bufferFrames; }

private:
    void audioThreadLoop();

    Config config{};
    AudioCallback callback;
    std::atomic<bool> initialized{false};
    std::atomic<bool> running{false};
    std::thread workerThread;
    std::string deviceName = "Windows 24-bit PCM Out";
    uint32_t rngState = 0x87654321u;
};

}} // namespace HitHand::ASIO
