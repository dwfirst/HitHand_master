#pragma once
#include "../AudioEngine/AudioEngine.h"
#include "Direct2DRenderer.h"
#include <windows.h>
#include <shellapi.h>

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
    void updatePluginHostBounds();
    void switchActivePluginSlot(int slotIndex);
    void handleCommand(WORD cmdId);
    void handleDropFiles(HDROP hDrop);
    void handleMouseDown(int x, int y, bool rightButton);
    void handleDoubleClick(int x, int y);
    void handleMouseMove(int x, int y);
    void handleMouseWheel(int x, int y, short delta);
    void updateFaderFromY(float y);
    void openWavDialog();
    void saveWavDialog();
    void openVstDialog(size_t slotIndex);
    void showSlotPopupMenu(size_t slotIndex, int screenX, int screenY);
    void selectCustomVstFolder();

    HWND hwnd = nullptr;
    HWND pluginHostHwnd = nullptr;
    Master::AudioEngine* engine = nullptr;
    Direct2DRenderer renderer;
    bool draggingFader = false;
    bool scrubbingWave = false;
    int draggingKnob = -1; // 0=Low, 1=Mid, 2=High
    int knobDragStartY = 0;
    double knobDragStartVal = 0.0;
    size_t selAnchorFrame = 0;
    int activeEditTool = 0; // 0=SEL, 1=SPLIT
    int activePluginSlot = 0;
    size_t activePopupSlot = 0;
};

}} // namespace HitHand::UI
