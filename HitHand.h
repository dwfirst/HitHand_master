#pragma once
#include <string>
#include <vector>
#include <memory>
#include <functional>

// HitHand Master - аудио-DAW с низкой задержкой
// Реализация: C++17, ASIO, Direct2D, VST3

namespace HitHand { namespace Master {

// Главный класс приложения
class Application {
public:
    static Application& getInstance();
    
    bool init();
    void shutdown();
    
    // Запуск обработки аудио
    bool startAudioEngine();
    void stopAudioEngine();
    
    // Рендеринг
    void renderFrame();
    
    // Управление окном
    void setWindow(HWND hwnd);
    HWND getWindow() const { return window; }
    
    // Доступ к компонентам
    AudioEngine& getAudioEngine() { return audioEngine; }
    BufferManager& getBufferManager() { return bufferManager; }
    ASIOHost& getASIOHost() { return asioHost; }
    MainWindow& getMainWindow() { return mainWindow; }
    
    // Состояние
    bool isRunning() const { return running; }
    uint32_t getSampleRate() const { return sampleRate; }
    uint32_t getBufferFrames() const { return bufferFrames; }
    
private:
    Application();
    ~Application();
    Application(const Application&) = delete;
    Application& operator=(const Application&) = delete;
    
    HWND window = nullptr;
    bool running = false;
    uint32_t sampleRate = 48000;
    uint32_t bufferFrames = 512;
    
    AudioEngine audioEngine;
    BufferManager bufferManager;
    ASIOHost asioHost;
    MainWindow mainWindow;
};

// Глобальный доступ
extern Application& getApplication();

}} // namespace HitHand::Master