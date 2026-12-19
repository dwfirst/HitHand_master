#pragma once
#include "../AudioEngine/AudioEngine.h"
#include "Direct2DRenderer.h"
#include <windows.h>

namespace HitHand { namespace UI {

class MainWindow {
public:
    MainWindow() = default;
    ~MainWindow();

    bool create(HINSTANCE hInstance, Master::AudioEngine* enginePtr, int nCmdShow);
    int runMessageLoop();

private:
    static LRESULT CALLBACK staticWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    LRESULT handleMessage(UINT msg, WPARAM wParam, LPARAM lParam);

    void buildMainMenu();
    void handleCommand(WORD cmdId);
    void handleMouseDown(int x, int y, bool rightButton);
    void handleMouseMove(int x, int y);
    void handleMouseWheel(int x, int y, short delta);
    void updateFaderFromY(float y);
    void openWavDialog();
    void saveWavDialog();
    void openVstDialog(size_t slotIndex);

    HWND hwnd = nullptr;
    Master::AudioEngine* engine = nullptr;
    Direct2DRenderer renderer;
    bool draggingFader = false;
    bool scrubbingWave = false;
};

}} // namespace HitHand::UI
