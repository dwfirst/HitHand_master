#define IMGUI_DEFINE_MATH_OPERATORS
#include <imgui.h>
#include <windows.h>
#include <wrl/client.h>
#include <d2d1.h>
#include <d3d11.h>

// HitHand Audio - Прототип редактора аудио дорожки
// Спринт 1: Ядро + ASIO

namespace hit_hand {

class Application {
public:
    Application() {
        // Инициализация COM
        CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        
        // Создание Direct2D
        factory_.Initialize();
    }
    
    ~Application() {
        CoUninitialize();
    }
    
    void run() {
        // Основной цикл приложения
        while (running_) {
            // Отрисовка UI
            renderFrame();
            
            // Обработка аудио
            processAudioFrame();
        }
    }

private:
    bool running_ = true;
    Microsoft::WRL::ComPtr<ID2D1Factory> factory_;
};

} // namespace hit_hand

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPWSTR lpCmdLine, int nCmdShow) {
    using namespace Microsoft::WRL;
    
    hit_hand::Application app;
    app.run();
    
    return 0;
}
