#pragma once
#include <atomic>
#include <cstdint>
#include <functional>
#include <string>
#include <thread>
#include <vector>

namespace HitHand { namespace ASIO {

struct AsioDriverInfo {
    std::string name;
    std::string clsid;
};

class ASIOHost {
public:
    struct Config {
        uint32_t sampleRate = 48000;
        uint32_t bufferFrames = 512;
        uint32_t channels = 2;
        void* sysHwnd = nullptr;
        int driverIndex = -1; // -1 = Windows Fallback, >= 0 = Native ASIO Driver
    };

    using AudioCallback = std::function<void(double* left, double* right, uint32_t frames)>;

    ASIOHost() = default;
    ~ASIOHost();

    static std::vector<AsioDriverInfo> enumerateAsioDrivers();

    bool init(const Config& cfg);
    void shutdown();

    bool start();
    void stop();
    void openControlPanel();

    void setCallback(AudioCallback cb) { callback = std::move(cb); }
    void processCallback(double* left, double* right, uint32_t frames) {
        if (callback) callback(left, right, frames);
    }
    bool isRunning() const { return running.load(std::memory_order_acquire); }
    bool isNativeAsioActive() const { return nativeAsioActive.load(std::memory_order_acquire); }
    int getActiveDriverIndex() const { return config.driverIndex; }
    std::string getDeviceName() const { return deviceName; }
    uint32_t getSampleRate() const { return config.sampleRate; }
    uint32_t getBufferFrames() const { return config.bufferFrames; }

private:
    void audioThreadLoop();
    void fallbackThreadLoop();

    Config config{};
    AudioCallback callback;
    std::atomic<bool> initialized{false};
    std::atomic<bool> running{false};
    std::atomic<bool> nativeAsioActive{false};
    std::atomic<bool> openPanelRequest{false};
    std::thread workerThread;
    std::string deviceName = "Windows 24-Bit Direct Out";
    uint32_t rngState = 0x87654321u;
    void* nativeState = nullptr;
};

}} // namespace HitHand::ASIO

