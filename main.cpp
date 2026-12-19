#include "AudioEngine/AudioEngine.h"
#include "UI/MainWindow.h"
#include <windows.h>

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, LPWSTR, int nCmdShow) {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    HitHand::Master::AudioEngine engine;
    if (!engine.init(48000, 512)) {
        MessageBoxW(nullptr, L"Failed to initialize 24-bit audio output.", L"HitHand Master", MB_ICONERROR);
        CoUninitialize();
        return -1;
    }

    HitHand::UI::MainWindow window;
    if (!window.create(hInstance, &engine, nCmdShow)) {
        engine.shutdown();
        CoUninitialize();
        return -1;
    }

    int exitCode = window.runMessageLoop();
    engine.shutdown();
    CoUninitialize();
    return exitCode;
}
