#pragma once
#include "../AudioEngine/AudioEngine.h"
#include <d2d1.h>
#include <dwrite.h>
#include <windows.h>
#include <array>
#include <string>
#include <vector>

namespace HitHand { namespace UI {

struct ConsoleLayout {
    D2D1_RECT_F topToolbar{};
    D2D1_RECT_F topWaveform{};
    D2D1_RECT_F leftMaster{};
    D2D1_RECT_F centerConsole{};
    D2D1_RECT_F rightAnalyzers{};

    // Top Editing Toolbar (Icon buttons)
    D2D1_RECT_F toolSel{};
    D2D1_RECT_F toolSplit{};
    D2D1_RECT_F toolTrim{};
    D2D1_RECT_F toolFadeIn{};
    D2D1_RECT_F toolFadeOut{};
    D2D1_RECT_F toolUndo{};

    // Left SSL Master Strip
    D2D1_RECT_F btnPlay{};
    D2D1_RECT_F btnStop{};
    D2D1_RECT_F knobEqLow{};
    D2D1_RECT_F knobEqMid{};
    D2D1_RECT_F knobEqHigh{};
    D2D1_RECT_F btnEqBypass{};
    D2D1_RECT_F btnMono{};
    D2D1_RECT_F btnDim{};
    D2D1_RECT_F btnMr4Cal{};
    D2D1_RECT_F faderTrack{};

    // Center 4 Analog Modules + Top Routing Switches + 16 Knobs
    D2D1_RECT_F routeToggles[3]{}; // Top bar: 0=M/S<->EQ, 1=COMP<->MANLEY, 2=LINK<->M/S LIM
    D2D1_RECT_F modPanels[4]{};
    D2D1_RECT_F modBypassBtns[4]{};
    D2D1_RECT_F rackKnobs[16]{};
};

class Direct2DRenderer {
public:
    Direct2DRenderer() = default;
    ~Direct2DRenderer();

    bool init(HWND hwnd);
    void shutdown();
    void resize(UINT width, UINT height);

    ConsoleLayout computeLayout(float width, float height) const;
    void render(const Master::AudioEngine& engine, int activeTool, float hoverWaveNorm);

private:
    bool createDeviceResources();
    void discardDeviceResources();

    void drawText(const std::wstring& text, const D2D1_RECT_F& rect, ID2D1SolidColorBrush* brush, bool center = true, bool smallFont = false);
    void drawRoundedPanel(const D2D1_RECT_F& r, float radius, ID2D1SolidColorBrush* fill, ID2D1SolidColorBrush* border, float strokeW = 1.0f);
    void drawTactileButton(const D2D1_RECT_F& r, const std::wstring& label, bool active, ID2D1SolidColorBrush* accentBrush, ID2D1SolidColorBrush* glowBrush);
    void drawToolIconButton(const D2D1_RECT_F& r, int toolId, const std::wstring& label, bool active, ID2D1SolidColorBrush* accentBrush, ID2D1SolidColorBrush* glowBrush);
    void drawRotaryKnob(const D2D1_RECT_F& r, const std::wstring& label, const std::wstring& valStr, double norm, bool bipolar, bool bypassed, ID2D1SolidColorBrush* ledBrush, ID2D1SolidColorBrush* glowBrush);
    void drawLedPath(const std::vector<D2D_POINT_2F>& pts, ID2D1SolidColorBrush* onBrush, ID2D1SolidColorBrush* glowBrush, bool reverseFlow);

    HWND targetHwnd = nullptr;
    ID2D1Factory* factory = nullptr;
    ID2D1HwndRenderTarget* rt = nullptr;
    IDWriteFactory* writeFactory = nullptr;
    IDWriteTextFormat* fontMain = nullptr;
    IDWriteTextFormat* fontSmall = nullptr;

    ID2D1SolidColorBrush* brChassisBg = nullptr;
    ID2D1SolidColorBrush* brDeepSpace = nullptr;
    ID2D1SolidColorBrush* brPanelTop = nullptr;
    ID2D1SolidColorBrush* brPurpleNebula = nullptr;
    ID2D1SolidColorBrush* brLilacHighlight = nullptr;
    ID2D1SolidColorBrush* brCosmicSage = nullptr;
    ID2D1SolidColorBrush* brNeonPulsar = nullptr;
    ID2D1SolidColorBrush* brNeonPulsarGlow = nullptr;
    ID2D1SolidColorBrush* brVioletLed = nullptr;
    ID2D1SolidColorBrush* brVioletGlow = nullptr;
    ID2D1SolidColorBrush* brSkyLed = nullptr;
    ID2D1SolidColorBrush* brSkyGlow = nullptr;
    ID2D1SolidColorBrush* brGoldLed = nullptr;
    ID2D1SolidColorBrush* brGoldGlow = nullptr;
    ID2D1SolidColorBrush* brOrangeWarn = nullptr;
    ID2D1SolidColorBrush* brOrangeGlow = nullptr;
    ID2D1SolidColorBrush* brCyanRetro = nullptr;
    ID2D1SolidColorBrush* brDustyRose = nullptr;
    ID2D1SolidColorBrush* brSwampBg = nullptr;
    ID2D1SolidColorBrush* brMatrixGreen = nullptr;
    ID2D1SolidColorBrush* brMatrixDark = nullptr;
    ID2D1SolidColorBrush* brAcidNeon = nullptr;
    ID2D1SolidColorBrush* brAcidGlow = nullptr;
    ID2D1SolidColorBrush* brHotScarlet = nullptr;
    ID2D1SolidColorBrush* brHotScarletGlow = nullptr;
    ID2D1SolidColorBrush* brAluminumLight = nullptr;
    ID2D1SolidColorBrush* brAluminumMid = nullptr;
    ID2D1SolidColorBrush* brAluminumDark = nullptr;
    ID2D1SolidColorBrush* brShadowDeep = nullptr;
    ID2D1SolidColorBrush* brDarkSlot = nullptr;

    std::vector<float> cachedMin;
    std::vector<float> cachedMax;
    size_t cachedFrames = 0;
    uint32_t cachedRevision = 0;
    std::array<float, 36> peakHoldBars{};
    uint32_t animTick = 0;
};

}} // namespace HitHand::UI


