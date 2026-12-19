#pragma once
#include "../AudioEngine/AudioEngine.h"
#include <d2d1.h>
#include <dwrite.h>
#include <windows.h>
#include <string>
#include <vector>

namespace HitHand { namespace UI {

struct ConsoleLayout {
    D2D1_RECT_F topWaveform{};
    D2D1_RECT_F hDivider{};
    D2D1_RECT_F leftMaster{};
    D2D1_RECT_F vDividerLeft{};
    D2D1_RECT_F centerPlugins{};
    D2D1_RECT_F vDividerRight{};
    D2D1_RECT_F rightAnalyzers{};

    D2D1_RECT_F btnPlay{};
    D2D1_RECT_F btnStop{};
    D2D1_RECT_F btnEqLow{};
    D2D1_RECT_F btnEqMid{};
    D2D1_RECT_F btnEqHigh{};
    D2D1_RECT_F btnEqBypass{};
    D2D1_RECT_F btnMono{};
    D2D1_RECT_F btnDim{};
    D2D1_RECT_F faderTrack{};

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
    void render(const Master::AudioEngine& engine, int activeSlot);

private:
    bool createDeviceResources();
    void discardDeviceResources();
    void drawText(const std::wstring& text, const D2D1_RECT_F& rect, ID2D1SolidColorBrush* brush, bool center = true, bool smallFont = false);

    HWND targetHwnd = nullptr;
    ID2D1Factory* factory = nullptr;
    ID2D1HwndRenderTarget* rt = nullptr;
    IDWriteFactory* writeFactory = nullptr;
    IDWriteTextFormat* fontMain = nullptr;
    IDWriteTextFormat* fontSmall = nullptr;

    ID2D1SolidColorBrush* brDeepSpace = nullptr;      // #212F3E center stage
    ID2D1SolidColorBrush* brPurpleNebula = nullptr;   // #5A4B6E smoky lilac 11px beams
    ID2D1SolidColorBrush* brLilacHighlight = nullptr; // #8B75AB active tab & beam border
    ID2D1SolidColorBrush* brCosmicSage = nullptr;     // #94AE95 sage text & grids
    ID2D1SolidColorBrush* brNeonPulsar = nullptr;     // #F06FCF active switches
    ID2D1SolidColorBrush* brDustyRose = nullptr;      // #E9A0A1 secondary metadata
    ID2D1SolidColorBrush* brSwampBg = nullptr;        // #132218 monochrome CRT analyzer bg
    ID2D1SolidColorBrush* brMatrixGreen = nullptr;    // #36BA01 active signal
    ID2D1SolidColorBrush* brMatrixDark = nullptr;     // #009A22 emerald track fill
    ID2D1SolidColorBrush* brAcidNeon = nullptr;       // #00FF2B pure impulse / cursor
    ID2D1SolidColorBrush* brHotScarlet = nullptr;     // #FF4646 peak / clip
    ID2D1SolidColorBrush* brSignalRed = nullptr;      // #CE3F3C hot zone
    ID2D1SolidColorBrush* brMasterGrey = nullptr;     // #2B2F36 left master strip
    ID2D1SolidColorBrush* brFaderCap = nullptr;       // #88919E console fader cap
    ID2D1SolidColorBrush* brDarkSlot = nullptr;       // #18232E dark recess

    std::vector<float> cachedMin;
    std::vector<float> cachedMax;
    size_t cachedFrames = 0;
};

}} // namespace HitHand::UI
