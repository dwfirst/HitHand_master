#include "HitHand.h"
#include "src/AudioEngine/AudioEngine.h"
#include "src/Core/BufferManager.h"
#include "src/ASIO/ASIOHost.h"
#include "src/UI/MainWindow.h"

namespace HitHand { namespace Master {

Application::Application() = default;
Application::~Application() = default;

Application& Application::getInstance() {
    static Application instance;
    return instance;
}

bool Application::init() {
    // Инициализация компонентов
    asioHost.init();
    bufferManager.init();
    
    // Инициализация AudioEngine
    AudioEngine::Config audioConfig;
    audioConfig.sampleRate = 48000;
    audioConfig.bufferFrames = 512;
    audioConfig.useASIO = true;
    
    if (!audioEngine.init(audioConfig)) {
        return false;
    }
    
    // Инициализация ASIO
    asioHost.init(48000, 512);
    
    return true;
}

void Application::shutdown() {
    stopAudioEngine();
    asioHost.shutdown();
}

bool Application::startAudioEngine() {
    if (!running) {
        running = true;
        asioHost.start();
        audioEngine.start();
        return true;
    }
    return false;
}

void Application::stopAudioEngine() {
    if (running) {
        audioEngine.stop();
        asioHost.stop();
        running = false;
    }
}

void Application::renderFrame() {
    // Рендеринг UI
    mainWindow.onPaint();
}

void Application::setWindow(HWND hwnd) {
    window = hwnd;
    mainWindow.init(hwnd);
}

Application& getApplication() {
    return Application::getInstance();
}

}} // namespace HitHand::Master