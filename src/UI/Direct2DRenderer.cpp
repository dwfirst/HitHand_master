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
    writeFactory->CreateTextFormat(L"Consolas", nullptr, DWRITE_FONT_WEIGHT_BOLD, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 10.0f, L"en-us", &fontSmall);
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
    rt->CreateSolidColorBrush(hexColor(0x7CC8FF, 0.24f), &brSkyGlow);
    rt->CreateSolidColorBrush(hexColor(0xE9A0A1), &brDustyRose);
    rt->CreateSolidColorBrush(hexColor(0x132218), &brSwampBg);
    rt->CreateSolidColorBrush(hexColor(0x36BA01), &brMatrixGreen);
    rt->CreateSolidColorBrush(hexColor(0x0A3814), &brMatrixDark);
    rt->CreateSolidColorBrush(hexColor(0x00FF2B), &brAcidNeon);
    rt->CreateSolidColorBrush(hexColor(0x00FF2B, 0.26f), &brAcidGlow);
    rt->CreateSolidColorBrush(hexColor(0xFF4646), &brHotScarlet);
    rt->CreateSolidColorBrush(hexColor(0xCE3F3C), &brSignalRed);
    rt->CreateSolidColorBrush(hexColor(0xD4D8DF), &brAluminumLight);
    rt->CreateSolidColorBrush(hexColor(0x88919E), &brAluminumMid);
    rt->CreateSolidColorBrush(hexColor(0x121A22), &brDarkSlot);
    return true;
}

void Direct2DRenderer::discardDeviceResources() {
    safeRelease(brDarkSlot);
    safeRelease(brAluminumMid);
    safeRelease(brAluminumLight);
    safeRelease(brSignalRed);
    safeRelease(brHotScarlet);
    safeRelease(brAcidGlow);
    safeRelease(brAcidNeon);
    safeRelease(brMatrixDark);
    safeRelease(brMatrixGreen);
    safeRelease(brSwampBg);
    safeRelease(brDustyRose);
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

void Direct2DRenderer::drawRotaryKnob(const D2D1_RECT_F& r, const std::wstring& label, double valueDb, double minDb, double maxDb, bool bypassed, ID2D1SolidColorBrush* ledBrush, ID2D1SolidColorBrush* glowBrush) {
    float cx = 0.5f * (r.left + r.right);
    float cy = r.top + 22.0f;
    float knobR = 13.5f;
    float ledR = 18.5f;

    double norm = std::clamp((valueDb - minDb) / (maxDb - minDb), 0.0, 1.0);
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
        bool lit = !bypassed && ((valIdx >= centerIdx) ? (i >= centerIdx && i <= valIdx) : (i <= centerIdx && i >= valIdx));
        if (lit) {
            rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(lx, ly), 3.2f, 3.2f), glowBrush);
            rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(lx, ly), 1.6f, 1.6f), ledBrush);
        } else {
            rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(lx, ly), 1.3f, 1.3f), brDarkSlot);
        }
    }

    // Shadow + Machined Aluminum Cap (HitHand Audio signature)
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

    wchar_t valBuf[32];
    swprintf_s(valBuf, L"%+.1f", valueDb);
    drawText(label, D2D1::RectF(r.left, cy + 16.0f, r.right, cy + 28.0f), brCosmicSage, true, true);
    drawText(valBuf, D2D1::RectF(r.left, cy + 27.0f, r.right, cy + 39.0f), bypassed ? brCosmicSage : brDustyRose, true, true);
}

ConsoleLayout Direct2DRenderer::computeLayout(float w, float h) const {
    ConsoleLayout L{};
    const float pad = 8.0f;
    const float beam = 9.0f;
    const float toolbarH = 26.0f;
    const float waveH = 66.0f; // Sleek narrow top editing track
    const float topTotal = pad + toolbarH + 4.0f + waveH;
    const float leftW = 164.0f;
    const float rightW = 248.0f;

    L.topToolbar = D2D1::RectF(pad, pad, w - pad, pad + toolbarH);
    L.topWaveform = D2D1::RectF(pad, pad + toolbarH + 4.0f, w - pad, topTotal);
    L.hDivider = D2D1::RectF(pad, topTotal + 5.0f, w - pad, topTotal + 5.0f + beam);

    float tx = L.topToolbar.left + 128.0f;
    float tw = 56.0f;
    float th = toolbarH - 4.0f;
    float ty = L.topToolbar.top + 2.0f;
    L.toolSel     = D2D1::RectF(tx, ty, tx + tw, ty + th); tx += tw + 5.0f;
    L.toolSplit   = D2D1::RectF(tx, ty, tx + tw, ty + th); tx += tw + 5.0f;
    L.toolTrim    = D2D1::RectF(tx, ty, tx + tw, ty + th); tx += tw + 5.0f;
    L.toolFadeIn  = D2D1::RectF(tx, ty, tx + tw + 6.0f, ty + th); tx += tw + 11.0f;
    L.toolFadeOut = D2D1::RectF(tx, ty, tx + tw + 10.0f, ty + th); tx += tw + 15.0f;
    L.toolUndo    = D2D1::RectF(tx, ty, tx + tw, ty + th);

    float bodyTop = L.hDivider.bottom + 5.0f;
    float bodyBottom = std::max(bodyTop + 160.0f, h - pad);

    L.leftMaster = D2D1::RectF(pad, bodyTop, pad + leftW, bodyBottom);
    L.vDividerLeft = D2D1::RectF(L.leftMaster.right + 5.0f, bodyTop, L.leftMaster.right + 5.0f + beam, bodyBottom);

    float rightStart = std::max(L.vDividerLeft.right + 220.0f, w - pad - rightW);
    L.vDividerRight = D2D1::RectF(rightStart - 5.0f - beam, bodyTop, rightStart - 5.0f, bodyBottom);
    L.rightAnalyzers = D2D1::RectF(rightStart, bodyTop, w - pad, bodyBottom);
    L.centerPlugins = D2D1::RectF(L.vDividerLeft.right + 5.0f, bodyTop, L.vDividerRight.left - 5.0f, bodyBottom);

    // Left Console Layout: SSL Transport + 3 Colored EQ Knobs + 100mm Aluminum Fader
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
    y += 28.0f;

    float faderBottom = std::max(y + 80.0f, bodyBottom - 22.0f);
    L.faderTrack = D2D1::RectF(lx + 28.0f, y, lx + lw - 28.0f, faderBottom);

    // Center FX Chain: 3 compact rounded tab buttons + BYP + plugin view
    float cx = L.centerPlugins.left + 8.0f;
    float cw = (L.centerPlugins.right - L.centerPlugins.left) - 16.0f;
    float barTop = bodyTop + 8.0f;
    float barBottom = barTop + 24.0f;
    float bypW = 54.0f;
    float tabsAreaW = std::max(120.0f, cw - bypW - 8.0f);
    float tabW = (tabsAreaW - 8.0f) / 3.0f;
    for (int i = 0; i < 3; ++i) {
        float bx = cx + i * (tabW + 4.0f);
        L.vstTabButtons[i] = D2D1::RectF(bx, barTop, bx + tabW, barBottom);
    }
    L.vstActiveBypass = D2D1::RectF(cx + cw - bypW, barTop, cx + cw, barBottom);
    L.pluginViewArea = D2D1::RectF(cx, barBottom + 8.0f, cx + cw, bodyBottom - 8.0f);

    return L;
}

void Direct2DRenderer::render(const Master::AudioEngine& engine, int activeSlot, int activeTool) {
    if (!createDeviceResources()) return;

    D2D1_SIZE_F sz = rt->GetSize();
    ConsoleLayout L = computeLayout(sz.width, sz.height);

    rt->BeginDraw();
    rt->Clear(hexColor(0x17212B));

    // Rounded Module Panels (HitHand Audio signature)
    drawRoundedPanel(L.topToolbar, 6.0f, brDeepSpace, brLilacHighlight, 0.9f);
    drawRoundedPanel(L.topWaveform, 7.0f, brDarkSlot, brLilacHighlight, 1.0f);
    drawRoundedPanel(L.leftMaster, 8.0f, brDeepSpace, brLilacHighlight, 1.0f);
    drawRoundedPanel(L.centerPlugins, 8.0f, brDeepSpace, brLilacHighlight, 1.0f);
    drawRoundedPanel(L.rightAnalyzers, 8.0f, brSwampBg, brMatrixGreen, 1.1f);

    // Smoky Lilac Structural Beams
    drawRoundedPanel(L.hDivider, 4.5f, brPurpleNebula, brLilacHighlight, 0.9f);
    drawRoundedPanel(L.vDividerLeft, 4.5f, brPurpleNebula, brLilacHighlight, 0.9f);
    drawRoundedPanel(L.vDividerRight, 4.5f, brPurpleNebula, brLilacHighlight, 0.9f);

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

    // Sleek Multi-Color Dynamic Gradient Waveform
    float wfLeft = L.topWaveform.left + 10.0f;
    float wfRight = L.topWaveform.right - 10.0f;
    float wfTop = L.topWaveform.top + 6.0f;
    float wfBottom = L.topWaveform.bottom - 6.0f;
    float wfMidY = 0.5f * (wfTop + wfBottom);
    float wfHalfH = 0.46f * (wfBottom - wfTop);

    size_t wfBins = static_cast<size_t>(std::max(10.0f, wfRight - wfLeft));
    size_t totalFrames = engine.getTotalFrames();
    if (cachedMin.size() != wfBins || cachedFrames != totalFrames) {
        engine.copyWaveformPeaks(cachedMin, cachedMax, wfBins);
        cachedFrames = totalFrames;
    }

    // Selection Highlight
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

        // Color-coded frequency/dynamic gradient:
        // Low/Warm Body = Violet/Indigo | Punch/Mid = Sky/Pulsar | Sharp Transients/Peaks = Scarlet/Acid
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

    // Left Console: SSL Buttons + 3 Colored EQ Knobs + 100mm Aluminum Fader
    const auto& bus = engine.getMasterBus();
    const auto& eq = bus.getEQ();
    const auto& fader = bus.getFader();

    drawText(L"CONSOLE // SSL MASTER", D2D1::RectF(L.leftMaster.left, L.leftMaster.top + 3.0f, L.leftMaster.right, L.leftMaster.top + 19.0f), brDustyRose, true, true);
    drawTactileButton(L.btnPlay, engine.isPlaying() ? L"PAUSE" : L"PLAY", engine.isPlaying(), brAcidNeon, brAcidGlow);
    drawTactileButton(L.btnStop, L"STOP", false, brHotScarlet, brNeonPulsarGlow);

    drawRotaryKnob(L.knobEqLow,  L"LOW",  eq.getLowGain(),  -6.0, 6.0, eq.isBypassed(), brVioletLed,  brVioletGlow);
    drawRotaryKnob(L.knobEqMid,  L"MID",  eq.getMidGain(),  -6.0, 6.0, eq.isBypassed(), brSkyLed,     brSkyGlow);
    drawRotaryKnob(L.knobEqHigh, L"HIGH", eq.getHighGain(), -6.0, 6.0, eq.isBypassed(), brNeonPulsar, brNeonPulsarGlow);

    drawTactileButton(L.btnEqBypass, eq.isBypassed() ? L"BYP" : L"EQ", !eq.isBypassed(), brSkyLed, brSkyGlow);
    drawTactileButton(L.btnMono, L"MONO", bus.isMono(), brNeonPulsar, brNeonPulsarGlow);
    drawTactileButton(L.btnDim,  L"DIM",  bus.isDim(),  brHotScarlet, brNeonPulsarGlow);

    // Realistic 100mm Aluminum SSL Console Fader
    float trackCenterX = 0.5f * (L.faderTrack.left + L.faderTrack.right);
    for (int dbMark : { 6, 0, -6, -12, -24, -40, -60 }) {
        float mNorm = static_cast<float>((dbMark - (-60.0)) / 66.0);
        float mY = L.faderTrack.bottom - mNorm * (L.faderTrack.bottom - L.faderTrack.top);
        bool isUnity = (dbMark == 0);
        rt->DrawLine(D2D1::Point2F(L.faderTrack.left - 12.0f, mY), D2D1::Point2F(L.faderTrack.left - 3.0f, mY), isUnity ? brAcidNeon : brCosmicSage, isUnity ? 1.4f : 0.8f);
        rt->DrawLine(D2D1::Point2F(L.faderTrack.right + 3.0f, mY), D2D1::Point2F(L.faderTrack.right + 12.0f, mY), isUnity ? brAcidNeon : brCosmicSage, isUnity ? 1.4f : 0.8f);
    }

    // Recessed Fader Slot
    drawRoundedPanel(D2D1::RectF(trackCenterX - 4.0f, L.faderTrack.top, trackCenterX + 4.0f, L.faderTrack.bottom), 3.0f, brDarkSlot, brPanelTop, 1.0f);

    double volDb = fader.getVolumeDb();
    float normPos = std::clamp(static_cast<float>((volDb - (-60.0)) / 66.0), 0.0f, 1.0f);
    float capY = L.faderTrack.bottom - normPos * (L.faderTrack.bottom - L.faderTrack.top);

    // 3D Machined Aluminum Fader Cap (SSL Style)
    D2D1_RECT_F capShadow = D2D1::RectF(L.faderTrack.left - 11.0f, capY - 12.0f, L.faderTrack.right + 11.0f, capY + 17.0f);
    drawRoundedPanel(capShadow, 4.0f, brDarkSlot, nullptr);

    D2D1_RECT_F capBody = D2D1::RectF(L.faderTrack.left - 11.0f, capY - 14.0f, L.faderTrack.right + 11.0f, capY + 14.0f);
    drawRoundedPanel(capBody, 4.0f, brAluminumMid, brAluminumLight, 1.1f);

    D2D1_RECT_F capTopBevel = D2D1::RectF(capBody.left + 2.0f, capBody.top + 2.0f, capBody.right - 2.0f, capY - 2.0f);
    drawRoundedPanel(capTopBevel, 2.5f, brAluminumLight, nullptr);

    D2D1_RECT_F capBottomBevel = D2D1::RectF(capBody.left + 2.0f, capY + 2.0f, capBody.right - 2.0f, capBody.bottom - 2.0f);
    drawRoundedPanel(capBottomBevel, 2.5f, brPanelTop, nullptr);

    rt->DrawLine(D2D1::Point2F(capBody.left + 2.0f, capY), D2D1::Point2F(capBody.right - 2.0f, capY), brNeonPulsar, 2.2f);

    wchar_t buf[256];
    swprintf_s(buf, L"%+.1f dB", volDb);
    drawText(buf, D2D1::RectF(L.leftMaster.left, L.faderTrack.bottom + 3.0f, L.leftMaster.right, L.leftMaster.bottom - 2.0f), brDustyRose, true, true);

    // Center FX Chain: 3 Tactile Rounded Tab Buttons + Clean Plugin Canvas
    const auto& vst = bus.getVST3();
    for (int i = 0; i < 3; ++i) {
        const auto& slot = vst.getSlot(i);
        bool isSelected = (activeSlot == i);
        std::wstring label = L"VST " + std::to_wstring(i + 1);
        if (slot.loaded) label += L": " + toWideSafe(slot.name);
        drawTactileButton(L.vstTabButtons[i], label, isSelected, brLilacHighlight, brVioletGlow);
    }

    bool activeByp = vst.isBypassed(static_cast<size_t>(std::clamp(activeSlot, 0, 2)));
    drawTactileButton(L.vstActiveBypass, activeByp ? L"BYP" : L"ON", !activeByp, brAcidNeon, brAcidGlow);
    drawRoundedPanel(L.pluginViewArea, 6.0f, brDarkSlot, brPurpleNebula, 1.0f);

    // Right Monochrome CRT Tetris Pixel-Matrix Analyzer
    float ax = L.rightAnalyzers.left + 12.0f;
    float aw = (L.rightAnalyzers.right - L.rightAnalyzers.left) - 24.0f;
    float ay = L.rightAnalyzers.top + 6.0f;

    drawText(L"CRT PIXEL MATRIX // TETRIS DSP", D2D1::RectF(ax, ay, ax + aw, ay + 16.0f), brAcidNeon, true, true);
    ay += 22.0f;

    // 16x12 Tetris-style Pixel Grid Spectrum / Dynamics Matrix
    constexpr int cols = 16;
    constexpr int rows = 12;
    float matrixH = 114.0f;
    float cellW = (aw - (cols - 1) * 2.0f) / cols;
    float cellH = (matrixH - (rows - 1) * 2.0f) / rows;

    std::array<float, Master::AudioEngine::kScopeSize> scope{};
    engine.copyScopeData(scope);

    for (int c = 0; c < cols; ++c) {
        size_t idx0 = (c * scope.size()) / cols;
        size_t idx1 = ((c + 1) * scope.size()) / cols;
        float energy = 0.0f;
        for (size_t k = idx0; k < idx1; ++k) energy = std::max(energy, std::abs(scope[k]));
        float level = std::clamp(std::sqrt(energy) * 1.15f, 0.0f, 1.0f);
        if (level > peakHoldBars[c]) peakHoldBars[c] = level;
        else peakHoldBars[c] = std::max(0.0f, peakHoldBars[c] - 0.018f);

        int litRows = static_cast<int>(std::llround(level * rows));
        int holdRow = static_cast<int>(std::llround(peakHoldBars[c] * (rows - 1)));

        for (int r = 0; r < rows; ++r) {
            int rowFromBottom = rows - 1 - r;
            float cx0 = ax + c * (cellW + 2.0f);
            float cy0 = ay + r * (cellH + 2.0f);
            D2D1_RECT_F cell = D2D1::RectF(cx0, cy0, cx0 + cellW, cy0 + cellH);

            bool isLit = (rowFromBottom < litRows);
            bool isHold = (holdRow > 0 && rowFromBottom == holdRow);
            if (isLit || isHold) {
                ID2D1SolidColorBrush* pxBrush = (rowFromBottom >= rows - 2) ? brHotScarlet : ((rowFromBottom >= rows - 4) ? brAcidNeon : brMatrixGreen);
                drawRoundedPanel(cell, 1.5f, pxBrush, nullptr);
            } else {
                drawRoundedPanel(cell, 1.5f, brMatrixDark, nullptr);
            }
        }
    }
    ay += matrixH + 10.0f;

    // Pixel Phase Correlation Bar
    double corr = bus.getCorrelation();
    swprintf_s(buf, L"PHASE CORR: %+.2f", corr);
    drawText(buf, D2D1::RectF(ax, ay, ax + aw, ay + 15.0f), brCosmicSage, true, true);
    ay += 17.0f;

    constexpr int pCells = 17;
    float pW = (aw - (pCells - 1) * 2.0f) / pCells;
    int activePCell = std::clamp(static_cast<int>(std::llround((corr + 1.0) * 0.5 * (pCells - 1))), 0, pCells - 1);
    for (int p = 0; p < pCells; ++p) {
        float px = ax + p * (pW + 2.0f);
        D2D1_RECT_F pc = D2D1::RectF(px, ay, px + pW, ay + 9.0f);
        bool lit = (p == activePCell || p == pCells / 2);
        ID2D1SolidColorBrush* pb = (p == activePCell) ? (corr < 0.0 ? brHotScarlet : brAcidNeon) : (lit ? brCosmicSage : brMatrixDark);
        drawRoundedPanel(pc, 1.5f, pb, nullptr);
    }
    ay += 16.0f;

    // Segmented Tetris-Pixel Level Meters (CH L / CH R)
    float meterBottom = std::max(ay + 56.0f, L.rightAnalyzers.bottom - 22.0f);
    float meterH = meterBottom - ay;
    constexpr int segCount = 18;
    float segH = (meterH - (segCount - 1) * 2.0f) / segCount;
    float barW = 34.0f;

    auto drawPixelMeter = [&](float bx, double peakLin, const wchar_t* chName) {
        double db = (peakLin > 1e-9) ? 20.0 * std::log10(peakLin) : -60.0;
        float norm = static_cast<float>(std::clamp((db + 60.0) / 60.0, 0.0, 1.0));
        int litSegs = static_cast<int>(std::llround(norm * segCount));
        for (int s = 0; s < segCount; ++s) {
            int fromBot = segCount - 1 - s;
            float sy = ay + s * (segH + 2.0f);
            D2D1_RECT_F sr = D2D1::RectF(bx, sy, bx + barW, sy + segH);
            bool lit = (fromBot < litSegs);
            ID2D1SolidColorBrush* sb = brMatrixDark;
            if (lit) {
                sb = (fromBot >= segCount - 2) ? brHotScarlet : ((fromBot >= segCount - 5) ? brAcidNeon : brMatrixGreen);
            }
            drawRoundedPanel(sr, 1.5f, sb, nullptr);
        }
        drawText(chName, D2D1::RectF(bx - 6.0f, meterBottom + 2.0f, bx + barW + 6.0f, meterBottom + 18.0f), brCosmicSage, true, true);
    };

    drawPixelMeter(ax + aw * 0.28f - barW * 0.5f, bus.getPeakLeft(), L"CH L");
    drawPixelMeter(ax + aw * 0.72f - barW * 0.5f, bus.getPeakRight(), L"CH R");

    if (rt->EndDraw() == D2DERR_RECREATE_TARGET) discardDeviceResources();
}

}} // namespace HitHand::UI
