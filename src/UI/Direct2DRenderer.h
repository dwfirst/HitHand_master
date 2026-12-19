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
    D2D1_RECT_F hDivider{};
    D2D1_RECT_F leftMaster{};
    D2D1_RECT_F vDividerLeft{};
    D2D1_RECT_F centerPlugins{};
    D2D1_RECT_F vDividerRight{};
    D2D1_RECT_F rightAnalyzers{};

    // Top Editing Toolbar buttons
    D2D1_RECT_F toolSel{};
    D2D1_RECT_F toolSplit{};
    D2D1_RECT_F toolTrim{};
    D2D1_RECT_F toolFadeIn{};
    D2D1_RECT_F toolFadeOut{};
    D2D1_RECT_F toolUndo{};

    // Left Console: SSL Transport, 3 Rotary Knobs & 100mm Aluminum Fader
    D2D1_RECT_F btnPlay{};
    D2D1_RECT_F btnStop{};
    D2D1_RECT_F knobEqLow{};
    D2D1_RECT_F knobEqMid{};
    D2D1_RECT_F knobEqHigh{};
    D2D1_RECT_F btnEqBypass{};
    D2D1_RECT_F btnMono{};
    D2D1_RECT_F btnDim{};
    D2D1_RECT_F faderTrack{};

    // Center FX Chain
    D2D1_RECT_F vstTabButtons[3]{};
    D2D1_RECT_F vstActiveBypass{};
    D2D1_RECT_F pluginViewArea{};
};

class Direct2DRenderer {
public:
    Direct2DRenderer() = default;
    ~Direct2DRenderer();

    bool init(HWND hwnd);
    void shutdown();
    void resize(UINT width, UINT height);

    ConsoleLayout computeLayout(float width, float height) const;
    void render(const Master::AudioEngine& engine, int activeSlot, int activeTool);

private:
    bool createDeviceResources();
    void discardDeviceResources();

    void drawText(const std::wstring& text, const D2D1_RECT_F& rect, ID2D1SolidColorBrush* brush, bool center = true, bool smallFont = false);
    void drawRoundedPanel(const D2D1_RECT_F& r, float radius, ID2D1SolidColorBrush* fill, ID2D1SolidColorBrush* border, float strokeW = 1.0f);
    void drawTactileButton(const D2D1_RECT_F& r, const std::wstring& label, bool active, ID2D1SolidColorBrush* accentBrush, ID2D1SolidColorBrush* glowBrush);
    void drawRotaryKnob(const D2D1_RECT_F& r, const std::wstring& label, double valueDb, double minDb, double maxDb, bool bypassed, ID2D1SolidColorBrush* ledBrush, ID2D1SolidColorBrush* glowBrush);

    HWND targetHwnd = nullptr;
    ID2D1Factory* factory = nullptr;
    ID2D1HwndRenderTarget* rt = nullptr;
    IDWriteFactory* writeFactory = nullptr;
    IDWriteTextFormat* fontMain = nullptr;
    IDWriteTextFormat* fontSmall = nullptr;

    // Cinematic Interstellar + HitHand Audio Palette
    ID2D1SolidColorBrush* brChassisBg = nullptr;       // #17212B deep cinema slate
    ID2D1SolidColorBrush* brDeepSpace = nullptr;       // #212F3E module surface
    ID2D1SolidColorBrush* brPanelTop = nullptr;        // #2C3D4F bevel highlight
    ID2D1SolidColorBrush* brPurpleNebula = nullptr;    // #5A4B6E smoky lilac structural beam
    ID2D1SolidColorBrush* brLilacHighlight = nullptr;  // #8B75AB active tab & beam edge
    ID2D1SolidColorBrush* brCosmicSage = nullptr;      // #94AE95 sage text & grids
    ID2D1SolidColorBrush* brNeonPulsar = nullptr;      // #F06FCF neon pulsar accent
    ID2D1SolidColorBrush* brNeonPulsarGlow = nullptr;  // #F06FCF alpha 0.25
    ID2D1SolidColorBrush* brVioletLed = nullptr;       // #C49BFF EQ Low ring
    ID2D1SolidColorBrush* brVioletGlow = nullptr;      // #C49BFF alpha 0.25
    ID2D1SolidColorBrush* brSkyLed = nullptr;          // #7CC8FF EQ Mid ring
    ID2D1SolidColorBrush* brSkyGlow = nullptr;         // #7CC8FF alpha 0.25
    ID2D1SolidColorBrush* brDustyRose = nullptr;       // #E9A0A1 warm metallic text
    ID2D1SolidColorBrush* brSwampBg = nullptr;         // #132218 CRT monochrome matrix bg
    ID2D1SolidColorBrush* brMatrixGreen = nullptr;     // #36BA01 active pixel block
    ID2D1SolidColorBrush* brMatrixDark = nullptr;      // #0A3814 unlit pixel cell
    ID2D1SolidColorBrush* brAcidNeon = nullptr;        // #00FF2B bright impulse / cursor
    ID2D1SolidColorBrush* brAcidGlow = nullptr;        // #00FF2B alpha 0.28
    ID2D1SolidColorBrush* brHotScarlet = nullptr;      // #FF4646 peak / clip
    ID2D1SolidColorBrush* brSignalRed = nullptr;       // #CE3F3C hot zone
    ID2D1SolidColorBrush* brAluminumLight = nullptr;   // #D4D8DF machined aluminum cap
    ID2D1SolidColorBrush* brAluminumMid = nullptr;     // #88919E brushed metal body
    ID2D1SolidColorBrush* brDarkSlot = nullptr;        // #121A22 recessed slot

    std::vector<float> cachedMin;
    std::vector<float> cachedMax;
    size_t cachedFrames = 0;
    std::array<float, 16> peakHoldBars{};
};

}} // namespace HitHand::UI
