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
    void handleCommand(WORD cmdId);
    void handleDropFiles(HDROP hDrop);
    void handleMouseDown(int x, int y, bool rightButton);
    void handleDoubleClick(int x, int y);
    void handleMouseMove(int x, int y);
    void handleMouseWheel(int x, int y, short delta);
    void updateFaderFromY(float y);
    void resetWaveView();
    void clampWaveView();
    void openWavDialog();
    void saveWavDialog();

    HWND hwnd = nullptr;
    Master::AudioEngine* engine = nullptr;
    Direct2DRenderer renderer;
    bool draggingFader = false;
    bool scrubbingWave = false;
    int draggingStripKnob = -1; // 0..2 (Left Master EQ)
    int draggingRackKnob = -1;  // 0..15 (Center 16 Rack Knobs)
    int knobDragStartY = 0;
    double knobDragStartVal = 0.0;
    size_t selAnchorFrame = 0;
    int activeEditTool = 0;
    float hoverWaveNorm = -1.0f;
    double viewStart = 0.0;
    double viewEnd = 1.0;
};

}} // namespace HitHand::UI


