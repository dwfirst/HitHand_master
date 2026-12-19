#include "Direct2DRenderer.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace HitHand { namespace UI {

namespace {
std::wstring toWideSafe(const std::string& s) {
    if (s.empty()) return {};
    int len = MultiByteToWideChar(CP_ACP, 0, s.c_str(), -1, nullptr, 0);
    if (len <= 1) return L"Audio Out";
    std::wstring w(len - 1, L'\0');
    MultiByteToWideChar(CP_ACP, 0, s.c_str(), -1, w.data(), len);
    return w;
}

D2D1_COLOR_F hexColor(uint32_t rgb, float alpha = 1.0f) {
    return D2D1::ColorF(
        ((rgb >> 16) & 0xFF) / 255.0f,
        ((rgb >> 8) & 0xFF) / 255.0f,
        (rgb & 0xFF) / 255.0f,
        alpha
    );
}
template <typename T>
void safeRelease(T*& ptr) {
    if (ptr) { ptr->Release(); ptr = nullptr; }
}
} // namespace

Direct2DRenderer::~Direct2DRenderer() { shutdown(); }

bool Direct2DRenderer::init(HWND hwnd) {
    targetHwnd = hwnd;
    if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &factory))) return false;
    if (FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), reinterpret_cast<IUnknown**>(&writeFactory)))) return false;

    writeFactory->CreateTextFormat(L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_BOLD, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 11.5f, L"en-us", &fontMain);
    writeFactory->CreateTextFormat(L"Consolas", nullptr, DWRITE_FONT_WEIGHT_BOLD, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 9.5f, L"en-us", &fontSmall);
    return createDeviceResources();
}

void Direct2DRenderer::shutdown() {
    discardDeviceResources();
    safeRelease(fontSmall);
    safeRelease(fontMain);
    safeRelease(writeFactory);
    safeRelease(factory);
}

bool Direct2DRenderer::createDeviceResources() {
    if (rt) return true;
    RECT rc{};
    GetClientRect(targetHwnd, &rc);
    D2D1_SIZE_U size = D2D1::SizeU(std::max<LONG>(1, rc.right - rc.left), std::max<LONG>(1, rc.bottom - rc.top));

    if (FAILED(factory->CreateHwndRenderTarget(
        D2D1::RenderTargetProperties(),
        D2D1::HwndRenderTargetProperties(targetHwnd, size),
        &rt))) return false;

    rt->CreateSolidColorBrush(hexColor(0x17212B), &brChassisBg);
    rt->CreateSolidColorBrush(hexColor(0x212F3E), &brDeepSpace);
    rt->CreateSolidColorBrush(hexColor(0x2C3D4F), &brPanelTop);
    rt->CreateSolidColorBrush(hexColor(0x5A4B6E), &brPurpleNebula);
    rt->CreateSolidColorBrush(hexColor(0x8B75AB), &brLilacHighlight);
    rt->CreateSolidColorBrush(hexColor(0x94AE95), &brCosmicSage);
    rt->CreateSolidColorBrush(hexColor(0xF06FCF), &brNeonPulsar);
    rt->CreateSolidColorBrush(hexColor(0xF06FCF, 0.24f), &brNeonPulsarGlow);
    rt->CreateSolidColorBrush(hexColor(0xC49BFF), &brVioletLed);
    rt->CreateSolidColorBrush(hexColor(0xC49BFF, 0.24f), &brVioletGlow);
    rt->CreateSolidColorBrush(hexColor(0x7CC8FF), &brSkyLed);
    rt->CreateSolidColorBrush(hexColor(0x7CC8FF, 0.26f), &brSkyGlow);
    rt->CreateSolidColorBrush(hexColor(0xFFC852), &brGoldLed);
    rt->CreateSolidColorBrush(hexColor(0xFFC852, 0.24f), &brGoldGlow);
    rt->CreateSolidColorBrush(hexColor(0xE9A0A1), &brDustyRose);
    rt->CreateSolidColorBrush(hexColor(0x132218), &brSwampBg);
    rt->CreateSolidColorBrush(hexColor(0x36BA01), &brMatrixGreen);
    rt->CreateSolidColorBrush(hexColor(0x0A3814), &brMatrixDark);
    rt->CreateSolidColorBrush(hexColor(0x00FF2B), &brAcidNeon);
    rt->CreateSolidColorBrush(hexColor(0x00FF2B, 0.26f), &brAcidGlow);
    rt->CreateSolidColorBrush(hexColor(0xFF4646), &brHotScarlet);
    rt->CreateSolidColorBrush(hexColor(0xFF4646, 0.28f), &brHotScarletGlow);
    rt->CreateSolidColorBrush(hexColor(0xD4D8DF), &brAluminumLight);
    rt->CreateSolidColorBrush(hexColor(0x88919E), &brAluminumMid);
    rt->CreateSolidColorBrush(hexColor(0x121A22), &brDarkSlot);
    return true;
}

void Direct2DRenderer::discardDeviceResources() {
    safeRelease(brDarkSlot);
    safeRelease(brAluminumMid);
    safeRelease(brAluminumLight);
    safeRelease(brHotScarletGlow);
    safeRelease(brHotScarlet);
    safeRelease(brAcidGlow);
    safeRelease(brAcidNeon);
    safeRelease(brMatrixDark);
    safeRelease(brMatrixGreen);
    safeRelease(brSwampBg);
    safeRelease(brDustyRose);
    safeRelease(brGoldGlow);
    safeRelease(brGoldLed);
    safeRelease(brSkyGlow);
    safeRelease(brSkyLed);
    safeRelease(brVioletGlow);
    safeRelease(brVioletLed);
    safeRelease(brNeonPulsarGlow);
    safeRelease(brNeonPulsar);
    safeRelease(brCosmicSage);
    safeRelease(brLilacHighlight);
    safeRelease(brPurpleNebula);
    safeRelease(brPanelTop);
    safeRelease(brDeepSpace);
    safeRelease(brChassisBg);
    safeRelease(rt);
}

void Direct2DRenderer::resize(UINT width, UINT height) {
    if (rt && width > 0 && height > 0) rt->Resize(D2D1::SizeU(width, height));
}

void Direct2DRenderer::drawText(const std::wstring& text, const D2D1_RECT_F& rect, ID2D1SolidColorBrush* brush, bool center, bool smallFont) {
    IDWriteTextFormat* fmt = smallFont ? fontSmall : fontMain;
    if (!fmt || !rt || !brush) return;
    fmt->SetTextAlignment(center ? DWRITE_TEXT_ALIGNMENT_CENTER : DWRITE_TEXT_ALIGNMENT_LEADING);
    fmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    rt->DrawText(text.c_str(), static_cast<UINT32>(text.size()), fmt, rect, brush);
}

void Direct2DRenderer::drawRoundedPanel(const D2D1_RECT_F& r, float radius, ID2D1SolidColorBrush* fill, ID2D1SolidColorBrush* border, float strokeW) {
    D2D1_ROUNDED_RECT rr = D2D1::RoundedRect(r, radius, radius);
    if (fill) rt->FillRoundedRectangle(rr, fill);
    if (border) rt->DrawRoundedRectangle(rr, border, strokeW);
}

void Direct2DRenderer::drawTactileButton(const D2D1_RECT_F& r, const std::wstring& label, bool active, ID2D1SolidColorBrush* accentBrush, ID2D1SolidColorBrush* glowBrush) {
    D2D1_RECT_F shadow = D2D1::RectF(r.left, r.top + 1.5f, r.right, r.bottom + 1.5f);
    drawRoundedPanel(shadow, 5.0f, brDarkSlot, nullptr);
    drawRoundedPanel(r, 5.0f, active ? glowBrush : brPanelTop, active ? accentBrush : brLilacHighlight, active ? 1.4f : 0.9f);
    drawText(label, r, active ? accentBrush : brAluminumLight, true, true);
}

void Direct2DRenderer::drawRotaryKnob(const D2D1_RECT_F& r, const std::wstring& label, const std::wstring& valStr, double norm, bool bipolar, bool bypassed, ID2D1SolidColorBrush* ledBrush, ID2D1SolidColorBrush* glowBrush) {
    float cx = 0.5f * (r.left + r.right);
    float cy = r.top + 23.0f;
    float knobR = 14.0f;
    float ledR = 19.0f;

    norm = std::clamp(norm, 0.0, 1.0);
    constexpr int numLeds = 15;
    constexpr float startAng = -2.3561945f;
    constexpr float endAng = 2.3561945f;
    int centerIdx = numLeds / 2;
    int valIdx = static_cast<int>(std::llround(norm * (numLeds - 1)));

    for (int i = 0; i < numLeds; ++i) {
        float t = static_cast<float>(i) / (numLeds - 1);
        float ang = startAng + t * (endAng - startAng);
        float lx = cx + ledR * std::sin(ang);
        float ly = cy - ledR * std::cos(ang);
        bool lit = false;
        if (!bypassed) {
            if (bipolar) {
                lit = (valIdx >= centerIdx) ? (i >= centerIdx && i <= valIdx) : (i <= centerIdx && i >= valIdx);
            } else {
                lit = (i <= valIdx && norm > 0.005);
            }
        }
        if (lit) {
            rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(lx, ly), 3.1f, 3.1f), glowBrush);
            rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(lx, ly), 1.55f, 1.55f), ledBrush);
        } else {
            rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(lx, ly), 1.25f, 1.25f), brDarkSlot);
        }
    }

    rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy + 2.0f), knobR, knobR), brDarkSlot);
    rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), knobR, knobR), brAluminumMid);
    rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), knobR - 2.2f, knobR - 2.2f), brPanelTop);
    rt->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), knobR, knobR), brAluminumLight, 1.0f);

    float ptrAng = startAng + static_cast<float>(norm) * (endAng - startAng);
    float px1 = cx + 3.5f * std::sin(ptrAng);
    float py1 = cy - 3.5f * std::cos(ptrAng);
    float px2 = cx + (knobR - 2.0f) * std::sin(ptrAng);
    float py2 = cy - (knobR - 2.0f) * std::cos(ptrAng);
    rt->DrawLine(D2D1::Point2F(px1, py1), D2D1::Point2F(px2, py2), bypassed ? brCosmicSage : ledBrush, 2.0f);

    drawText(label, D2D1::RectF(r.left, cy + 16.0f, r.right, cy + 28.0f), brCosmicSage, true, true);
    drawText(valStr, D2D1::RectF(r.left, cy + 27.0f, r.right, cy + 39.0f), bypassed ? brCosmicSage : brDustyRose, true, true);
}

ConsoleLayout Direct2DRenderer::computeLayout(float w, float h) const {
    ConsoleLayout L{};
    const float pad = 8.0f;
    const float gap = 6.0f;
    const float toolbarH = 26.0f;
    const float waveH = 114.0f; // Wider mastering track for clear dynamics & transients
    const float topTotal = pad + toolbarH + 4.0f + waveH;
    const float leftW = 166.0f;
    const float rightW = 296.0f;

    L.topToolbar = D2D1::RectF(pad, pad, w - pad, pad + toolbarH);
    L.topWaveform = D2D1::RectF(pad, pad + toolbarH + 4.0f, w - pad, topTotal);

    float tx = L.topToolbar.left + 128.0f;
    float tw = 54.0f;
    float th = toolbarH - 4.0f;
    float ty = L.topToolbar.top + 2.0f;
    L.toolSel     = D2D1::RectF(tx, ty, tx + tw, ty + th); tx += tw + 5.0f;
    L.toolSplit   = D2D1::RectF(tx, ty, tx + tw, ty + th); tx += tw + 5.0f;
    L.toolTrim    = D2D1::RectF(tx, ty, tx + tw, ty + th); tx += tw + 5.0f;
    L.toolFadeIn  = D2D1::RectF(tx, ty, tx + tw + 6.0f, ty + th); tx += tw + 11.0f;
    L.toolFadeOut = D2D1::RectF(tx, ty, tx + tw + 10.0f, ty + th); tx += tw + 15.0f;
    L.toolUndo    = D2D1::RectF(tx, ty, tx + tw, ty + th);

    float bodyTop = topTotal + gap;
    float bodyBottom = std::max(bodyTop + 260.0f, h - pad);

    L.leftMaster = D2D1::RectF(pad, bodyTop, pad + leftW, bodyBottom);
    float rightStart = std::max(L.leftMaster.right + gap + 360.0f, w - pad - rightW);
    L.rightAnalyzers = D2D1::RectF(rightStart, bodyTop, w - pad, bodyBottom);
    L.centerConsole = D2D1::RectF(L.leftMaster.right + gap, bodyTop, L.rightAnalyzers.left - gap, bodyBottom);

    // Left Console Strip
    float lx = L.leftMaster.left + 8.0f;
    float lw = leftW - 16.0f;
    float y = bodyTop + 22.0f;

    L.btnPlay = D2D1::RectF(lx, y, lx + lw * 0.48f, y + 22.0f);
    L.btnStop = D2D1::RectF(lx + lw * 0.52f, y, lx + lw, y + 22.0f);
    y += 28.0f;

    float knobW = lw / 3.0f;
    L.knobEqLow  = D2D1::RectF(lx, y, lx + knobW, y + 60.0f);
    L.knobEqMid  = D2D1::RectF(lx + knobW, y, lx + knobW * 2.0f, y + 60.0f);
    L.knobEqHigh = D2D1::RectF(lx + knobW * 2.0f, y, lx + lw, y + 60.0f);
    y += 64.0f;

    float btn3W = (lw - 8.0f) / 3.0f;
    L.btnEqBypass = D2D1::RectF(lx, y, lx + btn3W, y + 20.0f);
    L.btnMono     = D2D1::RectF(lx + btn3W + 4.0f, y, lx + btn3W * 2.0f + 4.0f, y + 20.0f);
    L.btnDim      = D2D1::RectF(lx + (btn3W + 4.0f) * 2.0f, y, lx + lw, y + 20.0f);
    y += 24.0f;
    L.btnMr4Cal   = D2D1::RectF(lx, y, lx + lw, y + 20.0f);
    y += 26.0f;

    float faderBottom = std::max(y + 80.0f, bodyBottom - 22.0f);
    L.faderTrack = D2D1::RectF(lx + 36.0f, y, lx + lw - 36.0f, faderBottom);

    // Center 4 Analog Mastering Modules + Right Side Routing Switches with LED Flow
    float cx = L.centerConsole.left + 8.0f;
    float cw = (L.centerConsole.right - L.centerConsole.left) - 16.0f;
    float routeColW = 78.0f;
    float modW = std::max(180.0f, cw - routeColW - 8.0f);
    float modGap = 6.0f;
    float modH = ((bodyBottom - bodyTop) - 16.0f - modGap * 3.0f) / 4.0f;

    for (int m = 0; m < 4; ++m) {
        float my = bodyTop + 8.0f + m * (modH + modGap);
        L.modPanels[m] = D2D1::RectF(cx, my, cx + modW, my + modH);
        L.modBypassBtns[m] = D2D1::RectF(cx + modW - 38.0f, my + 4.0f, cx + modW - 6.0f, my + 18.0f);

        float kAreaX = cx + 8.0f;
        float kAreaW = modW - 16.0f;
        float kw = kAreaW / 4.0f;
        float ky = my + 18.0f;
        for (int k = 0; k < 4; ++k) {
            L.rackKnobs[m * 4 + k] = D2D1::RectF(kAreaX + k * kw, ky, kAreaX + (k + 1) * kw, my + modH - 2.0f);
        }
    }

    // 3 Side Routing Toggles aligned between modules 0-1, 2-3, and 3
    float rx = cx + modW + 8.0f;
    float rw = routeColW;
    for (int r = 0; r < 3; ++r) {
        float ry = (r == 0) ? (L.modPanels[0].bottom - 14.0f)
                 : ((r == 1) ? (L.modPanels[2].bottom - 14.0f)
                             : (L.modPanels[3].top + modH * 0.5f - 14.0f));
        L.routeToggles[r] = D2D1::RectF(rx, ry, rx + rw, ry + 32.0f);
    }

    return L;
}

void Direct2DRenderer::render(const Master::AudioEngine& engine, int activeTool) {
    if (!createDeviceResources()) return;
    ++animTick;

    D2D1_SIZE_F sz = rt->GetSize();
    ConsoleLayout L = computeLayout(sz.width, sz.height);

    rt->BeginDraw();
    rt->Clear(hexColor(0x17212B));

    drawRoundedPanel(L.topToolbar, 6.0f, brDeepSpace, brLilacHighlight, 0.9f);
    drawRoundedPanel(L.topWaveform, 7.0f, brDarkSlot, brLilacHighlight, 1.0f);
    drawRoundedPanel(L.leftMaster, 8.0f, brDeepSpace, brLilacHighlight, 1.0f);
    drawRoundedPanel(L.centerConsole, 8.0f, brDeepSpace, brLilacHighlight, 1.0f);
    drawRoundedPanel(L.rightAnalyzers, 8.0f, brSwampBg, brMatrixGreen, 1.1f);

    // Top Editing Toolbar + Brand Badge
    drawText(L"HITHAND MASTER", D2D1::RectF(L.topToolbar.left + 10.0f, L.topToolbar.top, L.topToolbar.left + 124.0f, L.topToolbar.bottom), brDustyRose, false, true);
    drawTactileButton(L.toolSel,     L"SEL",      activeTool == 0, brSkyLed,     brSkyGlow);
    drawTactileButton(L.toolSplit,   L"SPLIT",    activeTool == 1, brNeonPulsar, brNeonPulsarGlow);
    drawTactileButton(L.toolTrim,    L"TRIM",     false,           brAcidNeon,   brAcidGlow);
    drawTactileButton(L.toolFadeIn,  L"FADE IN",  false,           brVioletLed,  brVioletGlow);
    drawTactileButton(L.toolFadeOut, L"FADE OUT", false,           brVioletLed,  brVioletGlow);
    drawTactileButton(L.toolUndo,    L"UNDO",     false,           brDustyRose,  brNeonPulsarGlow);

    std::wstring wname = toWideSafe(engine.getLoadedFileName());
    drawText(wname + L"  [" + toWideSafe(engine.getDeviceName()) + L"]",
             D2D1::RectF(L.toolUndo.right + 12.0f, L.topToolbar.top, L.topToolbar.right - 10.0f, L.topToolbar.bottom),
             brCosmicSage, false, true);

    // Wide Multi-Color Dynamic Gradient Waveform
    float wfLeft = L.topWaveform.left + 10.0f;
    float wfRight = L.topWaveform.right - 10.0f;
    float wfTop = L.topWaveform.top + 8.0f;
    float wfBottom = L.topWaveform.bottom - 8.0f;
    float wfMidY = 0.5f * (wfTop + wfBottom);
    float wfHalfH = 0.46f * (wfBottom - wfTop);

    size_t wfBins = static_cast<size_t>(std::max(10.0f, wfRight - wfLeft));
    size_t totalFrames = engine.getTotalFrames();
    if (cachedMin.size() != wfBins || cachedFrames != totalFrames) {
        engine.copyWaveformPeaks(cachedMin, cachedMax, wfBins);
        cachedFrames = totalFrames;
    }

    size_t s0 = engine.getSelStart();
    size_t s1 = engine.getSelEnd();
    if (totalFrames > 0 && s1 > s0) {
        float sx0 = wfLeft + (static_cast<float>(s0) / totalFrames) * (wfRight - wfLeft);
        float sx1 = wfLeft + (static_cast<float>(s1) / totalFrames) * (wfRight - wfLeft);
        rt->FillRectangle(D2D1::RectF(sx0, wfTop, sx1, wfBottom), brNeonPulsarGlow);
        rt->DrawRectangle(D2D1::RectF(sx0, wfTop, sx1, wfBottom), brNeonPulsar, 1.0f);
    }

    rt->DrawLine(D2D1::Point2F(wfLeft, wfMidY), D2D1::Point2F(wfRight, wfMidY), brPanelTop, 1.0f);

    for (size_t i = 0; i < cachedMin.size(); ++i) {
        float x = wfLeft + static_cast<float>(i);
        float pk = std::max(std::abs(cachedMax[i]), std::abs(cachedMin[i]));
        float prevPk = (i > 0) ? std::max(std::abs(cachedMax[i - 1]), std::abs(cachedMin[i - 1])) : pk;
        float transient = std::abs(pk - prevPk);

        ID2D1SolidColorBrush* barCol = brVioletLed;
        if (pk > 0.88f) barCol = brHotScarlet;
        else if (transient > 0.16f) barCol = brAcidNeon;
        else if (pk > 0.52f) barCol = brNeonPulsar;
        else if (pk > 0.25f) barCol = brSkyLed;

        float y1 = wfMidY - cachedMax[i] * wfHalfH;
        float y2 = wfMidY - cachedMin[i] * wfHalfH;
        if (std::abs(y2 - y1) < 1.2f) y2 = y1 + 1.2f;
        rt->DrawLine(D2D1::Point2F(x, y1), D2D1::Point2F(x, y2), barCol, 1.15f);
    }

    if (totalFrames > 0) {
        float ratio = static_cast<float>(engine.getPlayhead()) / static_cast<float>(totalFrames);
        float curX = wfLeft + ratio * (wfRight - wfLeft);
        rt->DrawLine(D2D1::Point2F(curX, wfTop), D2D1::Point2F(curX, wfBottom), brAcidNeon, 1.8f);
    }

    // Left SSL Master Strip
    const auto& bus = engine.getMasterBus();
    const auto& eq = bus.getEQ();
    const auto& fader = bus.getFader();
    const auto& rack = bus.getRack();

    drawText(L"CONSOLE // SSL MASTER", D2D1::RectF(L.leftMaster.left, L.leftMaster.top + 3.0f, L.leftMaster.right, L.leftMaster.top + 19.0f), brDustyRose, true, true);
    drawTactileButton(L.btnPlay, engine.isPlaying() ? L"PAUSE" : L"PLAY", engine.isPlaying(), brAcidNeon, brAcidGlow);
    drawTactileButton(L.btnStop, L"STOP", false, brHotScarlet, brNeonPulsarGlow);

    wchar_t buf[256];
    swprintf_s(buf, L"%+.1f", eq.getLowGain());
    drawRotaryKnob(L.knobEqLow, L"LOW", buf, (eq.getLowGain() + 6.0) / 12.0, true, eq.isBypassed(), brVioletLed, brVioletGlow);
    swprintf_s(buf, L"%+.1f", eq.getMidGain());
    drawRotaryKnob(L.knobEqMid, L"MID", buf, (eq.getMidGain() + 6.0) / 12.0, true, eq.isBypassed(), brSkyLed, brSkyGlow);
    swprintf_s(buf, L"%+.1f", eq.getHighGain());
    drawRotaryKnob(L.knobEqHigh, L"HIGH", buf, (eq.getHighGain() + 6.0) / 12.0, true, eq.isBypassed(), brNeonPulsar, brNeonPulsarGlow);

    drawTactileButton(L.btnEqBypass, eq.isBypassed() ? L"BYP" : L"EQ", !eq.isBypassed(), brSkyLed, brSkyGlow);
    drawTactileButton(L.btnMono, L"MONO", bus.isMono(), brNeonPulsar, brNeonPulsarGlow);
    drawTactileButton(L.btnDim,  L"DIM",  bus.isDim(),  brHotScarlet, brNeonPulsarGlow);
    drawTactileButton(L.btnMr4Cal, bus.isMr4Cal() ? L"MR4 REF: ON" : L"MR4 REF: OFF", bus.isMr4Cal(), brAcidNeon, brAcidGlow);

    double volDb = fader.getVolumeDb();
    float normPos = std::clamp(static_cast<float>((volDb - (-60.0)) / 66.0), 0.0f, 1.0f);
    float unityNorm = static_cast<float>((0.0 - (-60.0)) / 66.0);
    float trackCenterX = 0.5f * (L.faderTrack.left + L.faderTrack.right);

    constexpr int ledRows = 20;
    for (int r = 0; r < ledRows; ++r) {
        float t = static_cast<float>(r) / (ledRows - 1);
        float ly = L.faderTrack.bottom - t * (L.faderTrack.bottom - L.faderTrack.top);
        bool isOverZero = (t > unityNorm + 0.005f);
        bool isLit = (t <= normPos + 0.01f);

        for (float side : { -1.0f, 1.0f }) {
            for (int col = 0; col < 2; ++col) {
                float lx = trackCenterX + side * (22.0f + col * 6.5f);
                if (isLit) {
                    rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(lx, ly), 2.8f, 2.8f), isOverZero ? brHotScarletGlow : brSkyGlow);
                    rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(lx, ly), 1.4f, 1.4f), isOverZero ? brHotScarlet : brSkyLed);
                } else {
                    rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(lx, ly), 1.2f, 1.2f), brDarkSlot);
                }
            }
        }
    }

    drawRoundedPanel(D2D1::RectF(trackCenterX - 3.5f, L.faderTrack.top, trackCenterX + 3.5f, L.faderTrack.bottom), 3.0f, brDarkSlot, brPanelTop, 1.0f);
    float capY = L.faderTrack.bottom - normPos * (L.faderTrack.bottom - L.faderTrack.top);
    rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(trackCenterX, capY + 2.5f), 12.5f, 19.0f), brDarkSlot);
    rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(trackCenterX, capY), 12.5f, 19.0f), brAluminumMid);
    rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(trackCenterX, capY), 10.3f, 16.5f), brPanelTop);
    rt->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(trackCenterX, capY), 12.5f, 19.0f), brAluminumLight, 1.1f);
    rt->DrawLine(D2D1::Point2F(trackCenterX - 9.5f, capY), D2D1::Point2F(trackCenterX + 9.5f, capY), volDb > 0.05 ? brHotScarlet : brSkyLed, 2.0f);

    swprintf_s(buf, L"%+.1f dB", volDb);
    drawText(buf, D2D1::RectF(L.leftMaster.left, L.faderTrack.bottom + 3.0f, L.leftMaster.right, L.leftMaster.bottom - 2.0f), brDustyRose, true, true);

    // Center 4 Analog Mastering Modules + 16 Knobs
    const wchar_t* modNames[4] = {
        L"1 // PHASE & ELLIPTICAL M/S MATRIX",
        L"2 // TUBE-TECH MASTERING EQ",
        L"3 // 3-BAND OPTO MULTICOMP",
        L"4 // MANLEY TUBE SAT & TRUE-PEAK LIMITER"
    };
    const wchar_t* knobNames[16] = {
        L"M/S WIDTH", L"SIDE HPF", L"PHASE ROT", L"M/S BAL",
        L"SUB 47Hz",  L"BODY 300", L"PRES 3.8k", L"AIR 15.7k",
        L"LOW COMP",  L"MID COMP", L"HI COMP",   L"MIX",
        L"12AU7 DRV", L"IRON SAT", L"CEILING",   L"OUT TRIM"
    };
    const bool knobBipolar[16] = {
        true, false, true, true,
        true, true,  true, true,
        false, false, false, false,
        false, false, false, true
    };
    ID2D1SolidColorBrush* modLed[4]  = { brSkyLed,  brVioletLed,  brGoldLed,  brNeonPulsar };
    ID2D1SolidColorBrush* modGlow[4] = { brSkyGlow, brVioletGlow, brGoldGlow, brNeonPulsarGlow };

    for (int m = 0; m < 4; ++m) {
        bool byp = rack.isModuleBypassed(m);
        drawRoundedPanel(L.modPanels[m], 6.0f, brPanelTop, byp ? brPurpleNebula : modLed[m], byp ? 0.8f : 1.1f);
        drawText(modNames[m], D2D1::RectF(L.modPanels[m].left + 10.0f, L.modPanels[m].top + 2.0f, L.modPanels[m].right - 44.0f, L.modPanels[m].top + 18.0f),
                 byp ? brCosmicSage : brDustyRose, false, true);
        drawTactileButton(L.modBypassBtns[m], byp ? L"BYP" : L"ON", !byp, modLed[m], modGlow[m]);

        for (int k = 0; k < 4; ++k) {
            int pid = m * 4 + k;
            double plain = rack.getParamPlain(pid);
            double norm = rack.getParamNormalized(pid);
            wchar_t vStr[32];
            if (pid == DSP::kMsWidth) swprintf_s(vStr, L"%.0f%%", plain);
            else if (pid == DSP::kSideHpfHz) swprintf_s(vStr, L"%.0fHz", plain);
            else if (pid == DSP::kPhaseDeg) swprintf_s(vStr, L"%+.0f\x00B0", plain);
            else if (pid >= DSP::kCompLow && pid <= DSP::kTapeSat) swprintf_s(vStr, L"%.0f%%", plain);
            else swprintf_s(vStr, L"%+.1fdB", plain);

            drawRotaryKnob(L.rackKnobs[pid], knobNames[pid], vStr, norm, knobBipolar[pid], byp, modLed[m], modGlow[m]);
        }
    }

    // Side Routing Toggles + Running LED Marquee Flow
    bool r0 = rack.isRouteMsAfterEq();
    bool r1 = rack.isRouteSatBeforeComp();
    bool r2 = rack.isRouteMsLimLink();

    drawTactileButton(L.routeToggles[0], r0 ? L"EQ -> M/S" : L"M/S -> EQ", r0, brSkyLed, brSkyGlow);
    drawTactileButton(L.routeToggles[1], r1 ? L"SAT -> CMP" : L"CMP -> SAT", r1, brGoldLed, brGoldGlow);
    drawTactileButton(L.routeToggles[2], r2 ? L"M/S LIM" : L"LINK LIM", r2, brNeonPulsar, brNeonPulsarGlow);

    float flowX = L.routeToggles[0].left + (L.routeToggles[0].right - L.routeToggles[0].left) * 0.5f;
    float flowTop = L.modPanels[0].top + 12.0f;
    float flowBot = L.modPanels[3].bottom - 12.0f;
    constexpr int flowDots = 28;
    int phaseStep = static_cast<int>((animTick / 4) % 4);
    for (int d = 0; d < flowDots; ++d) {
        float fy = flowTop + (static_cast<float>(d) / (flowDots - 1)) * (flowBot - flowTop);
        bool behindBtn = false;
        for (int b = 0; b < 3; ++b) {
            if (fy >= L.routeToggles[b].top - 3.0f && fy <= L.routeToggles[b].bottom + 3.0f) behindBtn = true;
        }
        if (behindBtn) continue;

        bool isRunner = ((d % 4) == phaseStep);
        ID2D1SolidColorBrush* dotCol = isRunner ? brAcidNeon : brMatrixDark;
        if (r0 && fy < L.modPanels[1].bottom) dotCol = isRunner ? brSkyLed : brDarkSlot;
        if (r1 && fy > L.modPanels[1].bottom) dotCol = isRunner ? brNeonPulsar : brDarkSlot;
        rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(flowX, fy), isRunner ? 2.4f : 1.5f, isRunner ? 2.4f : 1.5f), dotCol);
    }

    // Right Monochrome CRT High-Density Pixel Matrix: Spectrogram + Mid/Side X-Y + 4 Level Meters (L, R, MID, SIDE)
    float ax = L.rightAnalyzers.left + 10.0f;
    float aw = (L.rightAnalyzers.right - L.rightAnalyzers.left) - 20.0f;
    float ay = L.rightAnalyzers.top + 6.0f;

    float halfW = (aw - 6.0f) * 0.5f;
    D2D1_RECT_F specWin = D2D1::RectF(ax, ay + 16.0f, ax + halfW, ay + 126.0f);
    D2D1_RECT_F xyWin   = D2D1::RectF(ax + halfW + 6.0f, ay + 16.0f, ax + aw, ay + 126.0f);

    drawText(L"SPECTROGRAM", D2D1::RectF(specWin.left, ay, specWin.right, ay + 15.0f), brAcidNeon, true, true);
    drawText(L"MID / SIDE X-Y", D2D1::RectF(xyWin.left, ay, xyWin.right, ay + 15.0f), brAcidNeon, true, true);

    drawRoundedPanel(specWin, 4.0f, brDarkSlot, brMatrixGreen, 0.9f);
    drawRoundedPanel(xyWin, 4.0f, brDarkSlot, brMatrixGreen, 0.9f);

    std::array<float, Master::AudioEngine::kScopeSize> scope{};
    engine.copyScopeData(scope);

    constexpr int sCols = 28;
    constexpr int sRows = 18;
    float sInnerW = (specWin.right - specWin.left) - 6.0f;
    float sInnerH = (specWin.bottom - specWin.top) - 6.0f;
    float cellW = (sInnerW - (sCols - 1) * 1.0f) / sCols;
    float cellH = (sInnerH - (sRows - 1) * 1.0f) / sRows;

    for (int c = 0; c < sCols; ++c) {
        size_t i0 = (c * scope.size()) / sCols;
        size_t i1 = ((c + 1) * scope.size()) / sCols;
        float e = 0.0f;
        for (size_t k = i0; k < i1; ++k) e = std::max(e, std::abs(scope[k]));
        float lvl = std::clamp(std::sqrt(e) * 1.18f, 0.0f, 1.0f);
        if (lvl > peakHoldBars[c]) peakHoldBars[c] = lvl;
        else peakHoldBars[c] = std::max(0.0f, peakHoldBars[c] - 0.016f);

        int litR = static_cast<int>(std::llround(lvl * sRows));
        int holdR = static_cast<int>(std::llround(peakHoldBars[c] * (sRows - 1)));
        for (int r = 0; r < sRows; ++r) {
            int fromBot = sRows - 1 - r;
            float px = specWin.left + 3.0f + c * (cellW + 1.0f);
            float py = specWin.top + 3.0f + r * (cellH + 1.0f);
            D2D1_RECT_F cell = D2D1::RectF(px, py, px + cellW, py + cellH);
            bool lit = (fromBot < litR) || (holdR > 0 && fromBot == holdR);
            ID2D1SolidColorBrush* br = brMatrixDark;
            if (lit) br = (fromBot >= sRows - 2) ? brHotScarlet : ((fromBot >= sRows - 5) ? brAcidNeon : brMatrixGreen);
            rt->FillRectangle(cell, br);
        }
    }

    float xyCx = 0.5f * (xyWin.left + xyWin.right);
    float xyCy = 0.5f * (xyWin.top + xyWin.bottom);
    float xyRx = (xyWin.right - xyWin.left) * 0.44f;
    float xyRy = (xyWin.bottom - xyWin.top) * 0.44f;
    rt->DrawLine(D2D1::Point2F(xyCx - xyRx, xyCy), D2D1::Point2F(xyCx + xyRx, xyCy), brMatrixDark, 0.8f);
    rt->DrawLine(D2D1::Point2F(xyCx, xyCy - xyRy), D2D1::Point2F(xyCx, xyCy + xyRy), brMatrixDark, 0.8f);
    rt->DrawLine(D2D1::Point2F(xyCx - xyRx * 0.7f, xyCy - xyRy * 0.7f), D2D1::Point2F(xyCx + xyRx * 0.7f, xyCy + xyRy * 0.7f), brMatrixDark, 0.8f);
    rt->DrawLine(D2D1::Point2F(xyCx - xyRx * 0.7f, xyCy + xyRy * 0.7f), D2D1::Point2F(xyCx + xyRx * 0.7f, xyCy - xyRy * 0.7f), brMatrixDark, 0.8f);

    for (size_t i = 0; i + 1 < scope.size(); i += 2) {
        float l = scope[i];
        float r = scope[i + 1];
        float mid = (l + r) * 0.707f;
        float side = (l - r) * 0.707f;
        float px = std::clamp(xyCx + side * xyRx * 1.3f, xyWin.left + 3.0f, xyWin.right - 3.0f);
        float py = std::clamp(xyCy - mid * xyRy * 1.3f, xyWin.top + 3.0f, xyWin.bottom - 3.0f);
        rt->FillRectangle(D2D1::RectF(px - 1.2f, py - 1.2f, px + 1.2f, py + 1.2f), (std::abs(side) > std::abs(mid) * 1.2f) ? brHotScarlet : brAcidNeon);
    }

    ay = specWin.bottom + 8.0f;

    double corr = bus.getCorrelation();
    swprintf_s(buf, L"PHASE CORR: %+.2f  |  LIM GR: -%.1f dB", corr, rack.getGainReductionDb());
    drawText(buf, D2D1::RectF(ax, ay, ax + aw, ay + 14.0f), brCosmicSage, true, true);
    ay += 16.0f;

    constexpr int pCells = 27;
    float pW = (aw - (pCells - 1) * 1.5f) / pCells;
    int activePCell = std::clamp(static_cast<int>(std::llround((corr + 1.0) * 0.5 * (pCells - 1))), 0, pCells - 1);
    for (int p = 0; p < pCells; ++p) {
        float px = ax + p * (pW + 1.5f);
        D2D1_RECT_F pc = D2D1::RectF(px, ay, px + pW, ay + 8.0f);
        bool lit = (p == activePCell || p == pCells / 2);
        ID2D1SolidColorBrush* pb = (p == activePCell) ? (corr < 0.0 ? brHotScarlet : brAcidNeon) : (lit ? brCosmicSage : brMatrixDark);
        rt->FillRectangle(pc, pb);
    }
    ay += 14.0f;

    float meterBottom = std::max(ay + 56.0f, L.rightAnalyzers.bottom - 20.0f);
    float meterH = meterBottom - ay;
    constexpr int segCount = 26;
    float segH = (meterH - (segCount - 1) * 1.5f) / segCount;
    float barW = 28.0f;

    auto drawPixelMeter = [&](float bx, double peakLin, const wchar_t* chName) {
        double db = (peakLin > 1e-9) ? 20.0 * std::log10(peakLin) : -60.0;
        float norm = static_cast<float>(std::clamp((db + 60.0) / 60.0, 0.0, 1.0));
        int litSegs = static_cast<int>(std::llround(norm * segCount));
        for (int s = 0; s < segCount; ++s) {
            int fromBot = segCount - 1 - s;
            float sy = ay + s * (segH + 1.5f);
            D2D1_RECT_F sr = D2D1::RectF(bx, sy, bx + barW, sy + segH);
            bool lit = (fromBot < litSegs);
            ID2D1SolidColorBrush* sb = brMatrixDark;
            if (lit) sb = (fromBot >= segCount - 3) ? brHotScarlet : ((fromBot >= segCount - 7) ? brAcidNeon : brMatrixGreen);
            rt->FillRectangle(sr, sb);
        }
        drawText(chName, D2D1::RectF(bx - 4.0f, meterBottom + 2.0f, bx + barW + 4.0f, meterBottom + 17.0f), brCosmicSage, true, true);
    };

    float colStep = aw / 4.0f;
    drawPixelMeter(ax + colStep * 0.5f - barW * 0.5f, bus.getPeakLeft(),  L"CH L");
    drawPixelMeter(ax + colStep * 1.5f - barW * 0.5f, bus.getPeakRight(), L"CH R");
    drawPixelMeter(ax + colStep * 2.5f - barW * 0.5f, bus.getPeakMid(),   L"MID");
    drawPixelMeter(ax + colStep * 3.5f - barW * 0.5f, bus.getPeakSide(),  L"SIDE");

    if (rt->EndDraw() == D2DERR_RECREATE_TARGET) discardDeviceResources();
}

}} // namespace HitHand::UI

