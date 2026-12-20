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
    D2D1_RECT_F telemetryCards[4]{}; // LOUDNESS, ENERGY, PUNCH, LUFS PLATFORMS
    D2D1_RECT_F leftMaster{};
    D2D1_RECT_F centerConsole{};
    D2D1_RECT_F rightAnalyzers{};

    D2D1_RECT_F toolSel{};
    D2D1_RECT_F toolSplit{};
    D2D1_RECT_F toolTrim{};
    D2D1_RECT_F toolFadeIn{};
    D2D1_RECT_F toolFadeOut{};
    D2D1_RECT_F toolUndo{};
    D2D1_RECT_F toolSave{};
    D2D1_RECT_F toolSaveAs{};
    D2D1_RECT_F presetBtns[4]{};
    D2D1_RECT_F presetSaveBtn{};

    D2D1_RECT_F btnPlay{};
    D2D1_RECT_F btnStop{};
    D2D1_RECT_F knobEqLow{};
    D2D1_RECT_F knobEqMid{};
    D2D1_RECT_F knobEqHigh{};
    D2D1_RECT_F stripSoloBtns[3]{};
    D2D1_RECT_F btnEqBypass{};
    D2D1_RECT_F btnMono{};
    D2D1_RECT_F btnDim{};
    D2D1_RECT_F btnMr4Cal{};
    D2D1_RECT_F btnNoisePink{};
    D2D1_RECT_F btnNoiseGrey{};
    D2D1_RECT_F faderTrack{};

    D2D1_RECT_F routeToggles[3]{};
    D2D1_RECT_F modPanels[4]{};
    D2D1_RECT_F modBypassBtns[4]{};
    D2D1_RECT_F rackKnobs[18]{};
    D2D1_RECT_F rackSoloBtns[18]{};

    // Reason-style Sequential Patchbay (Right side of Center Console)
    D2D1_RECT_F patchBayRect{};
    D2D1_RECT_F patchMasterIn{};
    D2D1_RECT_F patchModJacks[4]{};
    D2D1_RECT_F patchMasterOut{};
};

class Direct2DRenderer {
public:
    Direct2DRenderer() = default;
    ~Direct2DRenderer();

    bool init(HWND hwnd);
    void shutdown();
    void resize(UINT width, UINT height);
    void triggerPresetSaveFlash() { presetSaveFlashFrames = 28; }
    void triggerUndoFlash() { undoFlashFrames = 24; }

    ConsoleLayout computeLayout(float width, float height) const;
    void render(const Master::AudioEngine& engine, int activeTool, float hoverWaveNorm, int activeDragParam = -1, double viewStart = 0.0, double viewEnd = 1.0);

private:
    bool createDeviceResources();
    void discardDeviceResources();

    void drawText(const std::wstring& text, const D2D1_RECT_F& rect, ID2D1SolidColorBrush* brush, bool center = true, bool smallFont = false);
    void drawRoundedPanel(const D2D1_RECT_F& r, float radius, ID2D1Brush* fill, ID2D1Brush* border, float strokeW = 1.0f);
    void drawTactileButton(const D2D1_RECT_F& r, const std::wstring& label, bool active, ID2D1SolidColorBrush* accentBrush, ID2D1SolidColorBrush* glowBrush);
    void drawToolIconButton(const D2D1_RECT_F& r, int toolId, const std::wstring& label, bool active, ID2D1SolidColorBrush* accentBrush, ID2D1SolidColorBrush* glowBrush);
    void drawRotaryKnob(const D2D1_RECT_F& r, const std::wstring& label, const std::wstring& valStr, double norm, bool bipolar, bool bypassed, ID2D1SolidColorBrush* ledBrush, ID2D1SolidColorBrush* glowBrush);
    void drawPatchJack(D2D_POINT_2F c, bool connected, ID2D1SolidColorBrush* ringBrush);
    void drawPatchCable(D2D_POINT_2F p1, D2D_POINT_2F p2, float sagX, ID2D1SolidColorBrush* cableBrush);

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
    ID2D1SolidColorBrush* brNokiaAmberBg = nullptr;
    ID2D1SolidColorBrush* brNokiaAmberInk = nullptr;
    ID2D1SolidColorBrush* brNokiaAmberDim = nullptr;
    ID2D1SolidColorBrush* brMatrixGreen = nullptr;
    ID2D1SolidColorBrush* brMatrixDark = nullptr;
    ID2D1SolidColorBrush* brAcidNeon = nullptr;
    ID2D1SolidColorBrush* brAcidGlow = nullptr;
    ID2D1SolidColorBrush* brHotScarlet = nullptr;
    ID2D1SolidColorBrush* brHotScarletGlow = nullptr;
    ID2D1SolidColorBrush* brAluminumLight = nullptr;
    ID2D1SolidColorBrush* brAluminumMid = nullptr;
    ID2D1SolidColorBrush* brAluminumDark = nullptr;
    ID2D1SolidColorBrush* brDarkSlot = nullptr;
    ID2D1SolidColorBrush* brShadowDeep = nullptr;
    ID2D1SolidColorBrush* brButtonInactive = nullptr;
    ID2D1SolidColorBrush* brButtonBorder = nullptr;
    ID2D1SolidColorBrush* brButtonText = nullptr;
    ID2D1SolidColorBrush* brLedSocket = nullptr;
    ID2D1SolidColorBrush* brIndicator = nullptr;
    ID2D1LinearGradientBrush* brGraphiteGradient = nullptr;
    ID2D1LinearGradientBrush* brKnobSkirtGradient = nullptr;
    ID2D1LinearGradientBrush* brKnobFaceGradient = nullptr;
    ID2D1LinearGradientBrush* brFaderCapGradient = nullptr;

    std::vector<float> cachedMin;
    std::vector<float> cachedMax;
    size_t cachedFrames = 0;
    uint32_t cachedRevision = 0;
    double cachedViewStart = 0.0;
    double cachedViewEnd = 1.0;
    std::array<float, 36> peakHoldBars{};
    std::array<int, 36> peakHoldTimers{};
    std::array<double, 4> zonePeakFreq{};
    std::array<double, 4> zonePeakDb{ -60.0, -60.0, -60.0, -60.0 };
    std::array<int, 4> zoneHoldTimers{};
    int presetSaveFlashFrames = 0;
    int undoFlashFrames = 0;
};

}} // namespace HitHand::UI













