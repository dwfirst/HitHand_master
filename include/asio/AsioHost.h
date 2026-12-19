#pragma once

#include <miniaudio.h>
#include <vector>
#include <string>

namespace hit_hand {

// ============================================================================
// ASIO Host - Прямой ASIO без прослоек
// ============================================================================
class AsioHost {
public:
    struct Config {
        uint32_t sampleRate = 48000;      // 48 kHz (Audient iD4)
        size_t bufferFrames = 512;         // Размер буфера
        bool useAsio = true;               // ASIO или WASAPI fallback
    };

    AsioHost(const Config& config);
    ~AsioHost();
    
    // Инициализация ASIO драйвера
    bool initialize();
    
    // Очистка ресурсов
    void shutdown();
    
    // Запуск/остановка
    bool start();
    void stop();
    
    // Получение буфера для записи (ASIO input)
    bool readBuffer(ma_uint32* pOutputData, ma_uint32 frames);
    
    // Воспроизведение в ASIO output
    bool writeBuffer(const ma_float* pInputData, ma_uint32 frames);
    
    // Проверка статуса
    bool isRunning() const { return isRunning_; }
    std::string getLastError() const;

private:
    Config config_;
    bool initialized_ = false;
    bool running_ = false;
    
    // ASIO SDK
    asio::CInterface asioInterface;
    asio::ASIOCallbacks callbacks;
    
    // miniaudio для fallback
    ma_device device_;
    ma_device_config deviceConfig_;
    
    // Буферы
    std::vector<float> inputBuffer_;
    std::vector<float> outputBuffer_;
    
    bool isRunning_ = false;
};

} // namespace hit_hand
