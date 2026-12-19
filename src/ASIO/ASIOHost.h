#pragma once
#include <vector>
#include <atomic>

namespace HitHand { namespace ASIO {

// ASIO хост для Audient iD4 и других интерфейсов
class ASIOHost {
public:
    ASIOHost();
    ~ASIOHost();

    bool init();
    void shutdown();

    bool start();
    void stop();

    // Получение буфера (24-bit int)
    std::span<uint8_t> getBuffer() const { return buffer; }
    uint32_t getBufferSize() const { return bufferSize; }
    uint32_t getSampleRate() const { return sampleRate; }

    // Установка callback для обработки
    using ProcessCallback = std::function<void(float* buffer, uint32_t frames)>;
    void setProcessCallback(ProcessCallback callback);

private:
    ASIOContext context;
    std::atomic<bool> running{false};
    std::span<uint8_t> buffer;
    uint32_t bufferSize = 0;
    uint32_t sampleRate = 48000;
    ProcessCallback processCallback;
};

}} // namespace HitHand::ASIO
