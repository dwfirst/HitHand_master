#include "Direct2DRenderer.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace HitHand { namespace UI {

namespace {
std::wstring toWideSafe(const std::string& s) {
    if (s.empty()) return {};
    int len = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s.c_str(), -1, nullptr, 0);
    if (len <= 1) return L"Audio Out";
    std::wstring w(static_cast<size_t>(len), L'\0');
    int written = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s.c_str(), -1, w.data(), len);
    if (written == 0) return L"Audio Out";
    w.resize(static_cast<size_t>(written - 1));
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
    if (FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), reinterpret_cast<IUnknown**>(&writeFactory)))) {
        shutdown();
        return false;
    }

    if (FAILED(writeFactory->CreateTextFormat(L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_BOLD, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 11.5f, L"en-us", &fontMain)) ||
        FAILED(writeFactory->CreateTextFormat(L"Consolas", nullptr, DWRITE_FONT_WEIGHT_BOLD, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 9.5f, L"en-us", &fontSmall))) {
        shutdown();
        return false;
    }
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

    constexpr float activeAlpha = 55.0f / 255.0f;
    auto solid = [this](uint32_t color, ID2D1SolidColorBrush** brush, float alpha = 1.0f) {
        return SUCCEEDED(rt->CreateSolidColorBrush(hexColor(color, alpha), brush));
    };
    bool ok =
        solid(0xD4D7DC, &brChassisBg) &&
        solid(0x4A4E54, &brDeepSpace) &&
        solid(0x1B1D21, &brPanelTop) &&
        solid(0x1C1E22, &brPurpleNebula) &&
        solid(0x8E939C, &brLilacHighlight) &&
        solid(0xD6D9DF, &brCosmicSage) &&
        solid(0xC49BFF, &brNeonPulsar) &&
        solid(0xC49BFF, &brNeonPulsarGlow, activeAlpha) &&
        solid(0xC49BFF, &brVioletLed) &&
        solid(0xC49BFF, &brVioletGlow, activeAlpha) &&
        solid(0x7CC8FF, &brSkyLed) &&
        solid(0x7CC8FF, &brSkyGlow, activeAlpha) &&
        solid(0xD6D9DF, &brGoldLed) &&
        solid(0xD6D9DF, &brGoldGlow, activeAlpha) &&
        solid(0xFF4D4D, &brOrangeWarn) &&
        solid(0xFF4D4D, &brOrangeGlow, activeAlpha) &&
        solid(0x7CC8FF, &brCyanRetro) &&
        solid(0xECEFF4, &brDustyRose) &&
        solid(0x94A298, &brSwampBg) &&
        solid(0xB8904E, &brNokiaAmberBg) &&
        solid(0x20160A, &brNokiaAmberInk) &&
        solid(0x9A763E, &brNokiaAmberDim) &&
        solid(0x161918, &brMatrixGreen) &&
        solid(0x222529, &brMatrixDark) &&
        solid(0xC49BFF, &brAcidNeon) &&
        solid(0xC49BFF, &brAcidGlow, activeAlpha) &&
        solid(0xFF4D4D, &brHotScarlet) &&
        solid(0xFF4D4D, &brHotScarletGlow, activeAlpha) &&
        solid(0xD4D7DC, &brAluminumLight) &&
        solid(0x8E939C, &brAluminumMid) &&
        solid(0x50545C, &brAluminumDark) &&
        solid(0x141619, &brDarkSlot) &&
        solid(0x05080C, &brShadowDeep, 0.45f) &&
        solid(0x16181C, &brButtonInactive) &&
        solid(0x41464E, &brButtonBorder) &&
        solid(0x6E737D, &brButtonText) &&
        solid(0x222529, &brLedSocket) &&
        solid(0x1C1E22, &brIndicator);

    auto gradient = [this](const D2D1_GRADIENT_STOP* stops, UINT32 count, ID2D1LinearGradientBrush** brush) {
        ID2D1GradientStopCollection* collection = nullptr;
        if (FAILED(rt->CreateGradientStopCollection(stops, count, &collection))) return false;
        D2D1_LINEAR_GRADIENT_BRUSH_PROPERTIES props{
            D2D1::Point2F(0.0f, 0.0f),
            D2D1::Point2F(0.0f, 1.0f)
        };
        HRESULT result = rt->CreateLinearGradientBrush(props, collection, brush);
        collection->Release();
        return SUCCEEDED(result);
    };
    const D2D1_GRADIENT_STOP graphiteStops[] = {
        { 0.0f, hexColor(0x4A4E54) }, { 1.0f, hexColor(0x1B1D21) }
    };
    const D2D1_GRADIENT_STOP skirtStops[] = {
        { 0.0f, hexColor(0xF5F7FA) }, { 1.0f, hexColor(0x50545C) }
    };
    const D2D1_GRADIENT_STOP faceStops[] = {
        { 0.0f, hexColor(0xE8EBF0) }, { 1.0f, hexColor(0x989EA8) }
    };
    const D2D1_GRADIENT_STOP faderStops[] = {
        { 0.0f, hexColor(0xF2F5F8) }, { 1.0f, hexColor(0x828892) }
    };
    ok = ok &&
        gradient(graphiteStops, static_cast<UINT32>(ARRAYSIZE(graphiteStops)), &brGraphiteGradient) &&
        gradient(skirtStops, static_cast<UINT32>(ARRAYSIZE(skirtStops)), &brKnobSkirtGradient) &&
        gradient(faceStops, static_cast<UINT32>(ARRAYSIZE(faceStops)), &brKnobFaceGradient) &&
        gradient(faderStops, static_cast<UINT32>(ARRAYSIZE(faderStops)), &brFaderCapGradient);
    if (!ok) {
        discardDeviceResources();
        return false;
    }
    return true;
}

void Direct2DRenderer::discardDeviceResources() {
    safeRelease(brFaderCapGradient);
    safeRelease(brKnobFaceGradient);
    safeRelease(brKnobSkirtGradient);
    safeRelease(brGraphiteGradient);
    safeRelease(brIndicator);
    safeRelease(brLedSocket);
    safeRelease(brButtonText);
    safeRelease(brButtonBorder);
    safeRelease(brButtonInactive);
    safeRelease(brShadowDeep);
    safeRelease(brDarkSlot);
    safeRelease(brAluminumDark);
    safeRelease(brAluminumMid);
    safeRelease(brAluminumLight);
    safeRelease(brHotScarletGlow);
    safeRelease(brHotScarlet);
    safeRelease(brAcidGlow);
    safeRelease(brAcidNeon);
    safeRelease(brMatrixDark);
    safeRelease(brMatrixGreen);
    safeRelease(brSwampBg);
    safeRelease(brNokiaAmberBg);
    safeRelease(brNokiaAmberInk);
    safeRelease(brNokiaAmberDim);
    safeRelease(brDustyRose);
    safeRelease(brCyanRetro);
    safeRelease(brOrangeGlow);
    safeRelease(brOrangeWarn);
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
    if (rt && width > 0 && height > 0) {
        HRESULT result = rt->Resize(D2D1::SizeU(width, height));
        if (FAILED(result)) discardDeviceResources();
    }
}

void Direct2DRenderer::drawText(const std::wstring& text, const D2D1_RECT_F& rect, ID2D1SolidColorBrush* brush, bool center, bool smallFont) {
    IDWriteTextFormat* fmt = smallFont ? fontSmall : fontMain;
    if (!fmt || !rt || !brush) return;
    fmt->SetTextAlignment(center ? DWRITE_TEXT_ALIGNMENT_CENTER : DWRITE_TEXT_ALIGNMENT_LEADING);
    fmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    rt->DrawText(text.c_str(), static_cast<UINT32>(text.size()), fmt, rect, brush);
}

void Direct2DRenderer::drawRoundedPanel(const D2D1_RECT_F& r, float radius, ID2D1Brush* fill, ID2D1Brush* border, float strokeW) {
    D2D1_ROUNDED_RECT rr = D2D1::RoundedRect(r, radius, radius);
    if (fill) rt->FillRoundedRectangle(rr, fill);
    if (border) rt->DrawRoundedRectangle(rr, border, strokeW);
}

void Direct2DRenderer::drawTactileButton(const D2D1_RECT_F& r, const std::wstring& label, bool active, ID2D1SolidColorBrush* accentBrush, ID2D1SolidColorBrush* glowBrush) {
    drawRoundedPanel(D2D1::RectF(r.left + 1.0f, r.top + 2.5f, r.right + 1.0f, r.bottom + 2.5f), 5.0f, brShadowDeep, nullptr);
    drawRoundedPanel(r, 5.0f, active ? glowBrush : brButtonInactive, active ? accentBrush : brButtonBorder, active ? 1.4f : 0.9f);
    drawRoundedPanel(D2D1::RectF(r.left + 1.2f, r.top + 1.2f, r.right - 1.2f, r.bottom - 1.2f), 4.0f, active ? glowBrush : brButtonInactive, nullptr);
    rt->DrawLine(D2D1::Point2F(r.left + 4.0f, r.top + 1.0f), D2D1::Point2F(r.right - 4.0f, r.top + 1.0f), active ? accentBrush : brButtonBorder, 0.8f);
    drawText(label, r, active ? accentBrush : brButtonText, true, true);
}

void Direct2DRenderer::drawPatchJack(D2D_POINT_2F c, bool connected, ID2D1SolidColorBrush* ringBrush) {
    // Reason-style 1/4" Aluminum Threaded Jack Socket
    rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(c.x + 1.0f, c.y + 1.5f), 7.5f, 7.5f), brShadowDeep);
    rt->FillEllipse(D2D1::Ellipse(c, 7.2f, 7.2f), brAluminumMid);
    rt->DrawEllipse(D2D1::Ellipse(c, 7.2f, 7.2f), connected ? ringBrush : brAluminumDark, 1.3f);
    rt->FillEllipse(D2D1::Ellipse(c, 4.0f, 4.0f), brDarkSlot);
    if (connected) {
        rt->FillEllipse(D2D1::Ellipse(c, 2.6f, 2.6f), ringBrush);
    }
}

void Direct2DRenderer::drawPatchCable(D2D_POINT_2F p1, D2D_POINT_2F p2, float sagX, ID2D1SolidColorBrush* cableBrush) {
    // Smooth Bezier studio patch cable without intersections
    ID2D1PathGeometry* geo = nullptr;
    if (FAILED(factory->CreatePathGeometry(&geo))) return;
    ID2D1GeometrySink* sink = nullptr;
    if (FAILED(geo->Open(&sink))) {
        geo->Release();
        return;
    }
    sink->BeginFigure(p1, D2D1_FIGURE_BEGIN_HOLLOW);
    D2D1_BEZIER_SEGMENT seg{};
    seg.point1 = D2D1::Point2F(p1.x + sagX, p1.y + (p2.y - p1.y) * 0.25f);
    seg.point2 = D2D1::Point2F(p2.x + sagX, p1.y + (p2.y - p1.y) * 0.75f);
    seg.point3 = p2;
    sink->AddBezier(seg);
    sink->EndFigure(D2D1_FIGURE_END_OPEN);
    HRESULT closeResult = sink->Close();
    sink->Release();
    if (FAILED(closeResult)) {
        geo->Release();
        return;
    }
    rt->DrawGeometry(geo, brShadowDeep, 4.2f);
    rt->DrawGeometry(geo, cableBrush, 2.4f);
    geo->Release();
}

void Direct2DRenderer::drawToolIconButton(const D2D1_RECT_F& r, int toolId, const std::wstring& label, bool active, ID2D1SolidColorBrush* accentBrush, ID2D1SolidColorBrush* glowBrush) {
    drawRoundedPanel(D2D1::RectF(r.left + 1.0f, r.top + 2.5f, r.right + 1.0f, r.bottom + 2.5f), 5.0f, brShadowDeep, nullptr);
    drawRoundedPanel(r, 5.0f, active ? glowBrush : brButtonInactive, active ? accentBrush : brButtonBorder, active ? 1.4f : 0.9f);
    drawRoundedPanel(D2D1::RectF(r.left + 1.2f, r.top + 1.2f, r.right - 1.2f, r.bottom - 1.2f), 4.0f, active ? glowBrush : brButtonInactive, nullptr);
    rt->DrawLine(D2D1::Point2F(r.left + 4.0f, r.top + 1.0f), D2D1::Point2F(r.right - 4.0f, r.top + 1.0f), active ? accentBrush : brButtonBorder, 0.8f);

    ID2D1SolidColorBrush* ink = active ? accentBrush : brButtonText;
    float cx = r.left + 13.0f;
    float cy = 0.5f * (r.top + r.bottom);
    drawText(label, D2D1::RectF(r.left + 21.0f, r.top, r.right - 3.0f, r.bottom), ink, false, true);

    if (toolId == 0) {
        rt->DrawLine(D2D1::Point2F(cx - 4.0f, cy - 6.0f), D2D1::Point2F(cx - 4.0f, cy + 5.0f), ink, 1.5f);
        rt->DrawLine(D2D1::Point2F(cx - 4.0f, cy - 6.0f), D2D1::Point2F(cx + 4.0f, cy + 2.0f), ink, 1.5f);
        rt->DrawLine(D2D1::Point2F(cx - 4.0f, cy + 5.0f), D2D1::Point2F(cx - 0.5f, cy + 2.0f), ink, 1.5f);
        rt->DrawLine(D2D1::Point2F(cx - 0.5f, cy + 2.0f), D2D1::Point2F(cx + 2.5f, cy + 7.0f), ink, 1.5f);
    } else if (toolId == 1) {
        rt->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx - 4.5f, cy - 3.5f), 2.3f, 2.3f), ink, 1.3f);
        rt->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx - 4.5f, cy + 3.5f), 2.3f, 2.3f), ink, 1.3f);
        rt->DrawLine(D2D1::Point2F(cx - 2.2f, cy - 2.5f), D2D1::Point2F(cx + 6.0f, cy + 4.0f), ink, 1.4f);
        rt->DrawLine(D2D1::Point2F(cx - 2.2f, cy + 2.5f), D2D1::Point2F(cx + 6.0f, cy - 4.0f), ink, 1.4f);
    } else if (toolId == 2) {
        rt->DrawLine(D2D1::Point2F(cx - 5.0f, cy - 6.0f), D2D1::Point2F(cx - 5.0f, cy + 4.0f), ink, 1.5f);
        rt->DrawLine(D2D1::Point2F(cx - 7.0f, cy + 4.0f), D2D1::Point2F(cx + 6.0f, cy + 4.0f), ink, 1.5f);
        rt->DrawLine(D2D1::Point2F(cx - 7.0f, cy - 4.0f), D2D1::Point2F(cx + 4.0f, cy - 4.0f), ink, 1.5f);
        rt->DrawLine(D2D1::Point2F(cx + 4.0f, cy - 4.0f), D2D1::Point2F(cx + 4.0f, cy + 6.0f), ink, 1.5f);
    } else if (toolId == 3) {
        rt->DrawLine(D2D1::Point2F(cx - 7.0f, cy + 5.0f), D2D1::Point2F(cx + 7.0f, cy + 5.0f), ink, 1.2f);
        rt->DrawLine(D2D1::Point2F(cx - 7.0f, cy + 5.0f), D2D1::Point2F(cx + 0.5f, cy + 1.5f), ink, 1.6f);
        rt->DrawLine(D2D1::Point2F(cx + 0.5f, cy + 1.5f), D2D1::Point2F(cx + 7.0f, cy - 5.0f), ink, 1.6f);
    } else if (toolId == 4) {
        rt->DrawLine(D2D1::Point2F(cx - 7.0f, cy + 5.0f), D2D1::Point2F(cx + 7.0f, cy + 5.0f), ink, 1.2f);
        rt->DrawLine(D2D1::Point2F(cx - 7.0f, cy - 5.0f), D2D1::Point2F(cx - 0.5f, cy + 1.5f), ink, 1.6f);
        rt->DrawLine(D2D1::Point2F(cx - 0.5f, cy + 1.5f), D2D1::Point2F(cx + 7.0f, cy + 5.0f), ink, 1.6f);
    } else if (toolId == 5) {
        rt->DrawLine(D2D1::Point2F(cx - 5.0f, cy - 2.0f), D2D1::Point2F(cx + 4.0f, cy - 2.0f), ink, 1.5f);
        rt->DrawLine(D2D1::Point2F(cx + 4.0f, cy - 2.0f), D2D1::Point2F(cx + 4.0f, cy + 4.0f), ink, 1.5f);
        rt->DrawLine(D2D1::Point2F(cx + 4.0f, cy + 4.0f), D2D1::Point2F(cx - 2.0f, cy + 4.0f), ink, 1.5f);
        rt->DrawLine(D2D1::Point2F(cx - 5.0f, cy - 2.0f), D2D1::Point2F(cx - 1.5f, cy - 5.0f), ink, 1.5f);
        rt->DrawLine(D2D1::Point2F(cx - 5.0f, cy - 2.0f), D2D1::Point2F(cx - 1.5f, cy + 1.0f), ink, 1.5f);
    }
}

void Direct2DRenderer::drawRotaryKnob(const D2D1_RECT_F& r, const std::wstring& label, const std::wstring& valStr, double norm, bool bipolar, bool bypassed, ID2D1SolidColorBrush* ledBrush, ID2D1SolidColorBrush* glowBrush) {
    float cx = 0.5f * (r.left + r.right);
    float cy = r.top + 17.5f;
    float knobR = 11.5f;
    float ledR = 15.5f;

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
            rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(lx, ly), 3.0f, 3.0f), glowBrush);
            rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(lx, ly), 1.5f, 1.5f), ledBrush);
        } else {
            rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(lx, ly), 1.5f, 1.5f), brLedSocket);
        }
    }

    rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx + 1.5f, cy + 3.0f), knobR + 0.5f, knobR + 0.5f), brShadowDeep);
    brKnobSkirtGradient->SetStartPoint(D2D1::Point2F(cx, cy - knobR));
    brKnobSkirtGradient->SetEndPoint(D2D1::Point2F(cx, cy + knobR));
    rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), knobR, knobR), brKnobSkirtGradient);
    brKnobFaceGradient->SetStartPoint(D2D1::Point2F(cx, cy - knobR + 2.0f));
    brKnobFaceGradient->SetEndPoint(D2D1::Point2F(cx, cy + knobR - 2.0f));
    rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), knobR - 2.0f, knobR - 2.0f), brKnobFaceGradient);
    rt->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), knobR - 2.0f, knobR - 2.0f), brAluminumLight, 0.55f);
    rt->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), knobR, knobR), brAluminumMid, 0.8f);

    float ptrAng = startAng + static_cast<float>(norm) * (endAng - startAng);
    float px1 = cx + 3.5f * std::sin(ptrAng);
    float py1 = cy - 3.5f * std::cos(ptrAng);
    float px2 = cx + (knobR - 2.0f) * std::sin(ptrAng);
    float py2 = cy - (knobR - 2.0f) * std::cos(ptrAng);
    rt->DrawLine(D2D1::Point2F(px1, py1), D2D1::Point2F(px2, py2), brIndicator, 2.0f);

    drawText(label, D2D1::RectF(r.left, cy + 12.5f, r.right, cy + 23.0f), brCosmicSage, true, true);
    drawText(valStr, D2D1::RectF(r.left, cy + 22.0f, r.right, cy + 32.5f), bypassed ? brButtonText : brDustyRose, true, true);
}

ConsoleLayout Direct2DRenderer::computeLayout(float w, float h) const {
    ConsoleLayout L{};
    const float pad = 8.0f;
    const float gap = 6.0f;
    const float toolbarH = 28.0f;
    const float telemH = 44.0f;
    const float minBodyH = 348.0f; // Guarantees >= 74px per rack module so knobs & LEDs never overlap headers
    const float fixedChromeH = pad + toolbarH + 4.0f + 5.0f + telemH + gap + minBodyH + pad;
    const float waveH = std::clamp(h - fixedChromeH, 110.0f, 295.0f);
    const float waveBottom = pad + toolbarH + 4.0f + waveH;
    const float telemTop = waveBottom + 5.0f;
    const float topTotal = telemTop + telemH;
    const float leftW = 166.0f;
    const float rightW = 316.0f;

    L.topToolbar = D2D1::RectF(pad, pad, w - pad, pad + toolbarH);
    L.topWaveform = D2D1::RectF(pad, pad + toolbarH + 4.0f, w - pad, waveBottom);

    float cardGap = 6.0f;
    float cardW = ((w - 2.0f * pad) - 3.0f * cardGap) / 4.0f;
    for (int i = 0; i < 4; ++i) {
        float cx0 = pad + i * (cardW + cardGap);
        L.telemetryCards[i] = D2D1::RectF(cx0, telemTop, cx0 + cardW, topTotal);
    }

    float tx = L.topToolbar.left + 126.0f;
    float th = toolbarH - 4.0f;
    float ty = L.topToolbar.top + 2.0f;
    L.toolSel     = D2D1::RectF(tx, ty, tx + 52.0f, ty + th); tx += 56.0f;
    L.toolSplit   = D2D1::RectF(tx, ty, tx + 62.0f, ty + th); tx += 66.0f;
    L.toolTrim    = D2D1::RectF(tx, ty, tx + 58.0f, ty + th); tx += 62.0f;
    L.toolFadeIn  = D2D1::RectF(tx, ty, tx + 74.0f, ty + th); tx += 78.0f;
    L.toolFadeOut = D2D1::RectF(tx, ty, tx + 80.0f, ty + th); tx += 84.0f;
    L.toolUndo    = D2D1::RectF(tx, ty, tx + 56.0f, ty + th); tx += 60.0f;
    for (int p = 0; p < 4; ++p) { L.presetBtns[p] = D2D1::RectF(tx, ty, tx + 26.0f, ty + th); tx += 29.0f; }
    L.presetSaveBtn = D2D1::RectF(tx + 2.0f, ty, tx + 48.0f, ty + th);

    float bodyTop = topTotal + gap;
    float bodyBottom = std::max(bodyTop + minBodyH, h - pad);

    L.leftMaster = D2D1::RectF(pad, bodyTop, pad + leftW, bodyBottom);
    float rightStart = std::max(L.leftMaster.right + gap + 370.0f, w - pad - rightW);
    L.rightAnalyzers = D2D1::RectF(rightStart, bodyTop, w - pad, bodyBottom);
    L.centerConsole = D2D1::RectF(L.leftMaster.right + gap, bodyTop, L.rightAnalyzers.left - gap, bodyBottom);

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
    const D2D1_RECT_F stripKnobs[3] = { L.knobEqLow, L.knobEqMid, L.knobEqHigh };
    for (int i = 0; i < 3; ++i) {
        float center = 0.5f * (stripKnobs[i].left + stripKnobs[i].right);
        L.stripSoloBtns[i] = D2D1::RectF(center - 10.0f, stripKnobs[i].top + 51.0f, center + 10.0f, stripKnobs[i].top + 64.0f);
    }
    y += 68.0f;
    float btn3W = (lw - 8.0f) / 3.0f;
    L.btnEqBypass = D2D1::RectF(lx, y, lx + btn3W, y + 20.0f);
    L.btnMono     = D2D1::RectF(lx + btn3W + 4.0f, y, lx + btn3W * 2.0f + 4.0f, y + 20.0f);
    L.btnDim      = D2D1::RectF(lx + (btn3W + 4.0f) * 2.0f, y, lx + lw, y + 20.0f);
    y += 24.0f;
    L.btnMr4Cal   = D2D1::RectF(lx, y, lx + lw, y + 19.0f);
    y += 22.0f;
    float nBtnW = (lw - 4.0f) * 0.5f;
    L.btnNoisePink = D2D1::RectF(lx, y, lx + nBtnW, y + 18.0f);
    L.btnNoiseGrey = D2D1::RectF(lx + nBtnW + 4.0f, y, lx + lw, y + 18.0f);
    y += 23.0f;

    float faderBottom = std::max(y + 80.0f, bodyBottom - 22.0f);
    L.faderTrack = D2D1::RectF(lx + 36.0f, y, lx + lw - 36.0f, faderBottom);

    float cx = L.centerConsole.left + 8.0f;
    float cw = (L.centerConsole.right - L.centerConsole.left) - 16.0f;
    float topRouteH = 24.0f;
    float rBtnW = (cw - 12.0f) / 3.0f;
    for (int r = 0; r < 3; ++r) {
        L.routeToggles[r] = D2D1::RectF(cx + r * (rBtnW + 6.0f), bodyTop + 6.0f, cx + r * (rBtnW + 6.0f) + rBtnW, bodyTop + 6.0f + topRouteH);
    }

    float patchW = 76.0f;
    float modW = std::max(180.0f, cw - patchW - 6.0f);
    float modsTop = bodyTop + 6.0f + topRouteH + 6.0f;
    float modGap = 4.0f;
    float modH = ((bodyBottom - modsTop) - 8.0f - modGap * 3.0f) / 4.0f;

    L.patchBayRect = D2D1::RectF(cx + modW + 6.0f, modsTop, cx + cw, bodyBottom - 8.0f);
    float pMidX = 0.5f * (L.patchBayRect.left + L.patchBayRect.right);
    L.patchMasterIn  = D2D1::RectF(pMidX - 16.0f, L.patchBayRect.top + 14.0f, pMidX + 16.0f, L.patchBayRect.top + 38.0f);
    L.patchMasterOut = D2D1::RectF(pMidX - 16.0f, L.patchBayRect.bottom - 38.0f, pMidX + 16.0f, L.patchBayRect.bottom - 14.0f);

    for (int m = 0; m < 4; ++m) {
        float my = modsTop + m * (modH + modGap);
        L.modPanels[m] = D2D1::RectF(cx, my, cx + modW, my + modH);
        L.modBypassBtns[m] = D2D1::RectF(cx + modW - 38.0f, my + 4.0f, cx + modW - 6.0f, my + 18.0f);
        float ym = my + modH * 0.5f;
        L.patchModJacks[m] = D2D1::RectF(pMidX - 16.0f, ym - 12.0f, pMidX + 16.0f, ym + 12.0f);

        float kAreaX = cx + 6.0f;
        float kAreaW = modW - 12.0f;
        static constexpr int modCols[4] = { 4, 6, 4, 4 };
        static constexpr int modPids[4][6] = {
            { 0, 1, 2, 3, -1, -1 },
            { 4, 5, 6, 7, 16, 17 },
            { 8, 9, 10, 11, -1, -1 },
            { 12, 13, 14, 15, -1, -1 }
        };
        int cols = modCols[m];
        float kw = kAreaW / static_cast<float>(cols);
        float headerH = 16.0f;
        float blockH = (m == 2) ? 56.0f : 49.0f;
        float ky = my + headerH + std::max(0.0f, ((modH - headerH) - blockH) * 0.5f);
        for (int k = 0; k < cols; ++k) {
            int pid = modPids[m][k];
            L.rackKnobs[pid] = D2D1::RectF(kAreaX + k * kw, ky, kAreaX + (k + 1) * kw, my + modH - 2.0f);
            if (m == 1) {
                float center = 0.5f * (L.rackKnobs[pid].left + L.rackKnobs[pid].right);
                L.rackSoloBtns[pid] = D2D1::RectF(center + 14.0f, L.rackKnobs[pid].top, center + 28.0f, L.rackKnobs[pid].top + 14.0f);
            }
        }
    }

    return L;
}

void Direct2DRenderer::render(const Master::AudioEngine& engine, int activeTool, float hoverWaveNorm, int activeDragParam, double viewStart, double viewEnd) {
    if (!createDeviceResources()) return;

    D2D1_SIZE_F sz = rt->GetSize();
    ConsoleLayout L = computeLayout(sz.width, sz.height);

    rt->BeginDraw();
    rt->Clear(hexColor(0xD4D7DC));

    auto drawMetalModule = [&](const D2D1_RECT_F& r, float rad, ID2D1Brush* fill, ID2D1Brush* border) {
        drawRoundedPanel(D2D1::RectF(r.left + 1.5f, r.top + 3.0f, r.right + 1.5f, r.bottom + 3.0f), rad, brShadowDeep, nullptr);
        if (fill == brGraphiteGradient) {
            brGraphiteGradient->SetStartPoint(D2D1::Point2F(r.left, r.top));
            brGraphiteGradient->SetEndPoint(D2D1::Point2F(r.left, r.bottom));
        }
        drawRoundedPanel(r, rad, fill, border, 1.0f);
        rt->DrawLine(D2D1::Point2F(r.left + rad, r.top + 1.0f), D2D1::Point2F(r.right - rad, r.top + 1.0f), brAluminumMid, 0.7f);
    };

    drawMetalModule(L.topToolbar, 6.0f, brGraphiteGradient, brDarkSlot);
    drawMetalModule(L.topWaveform, 7.0f, brDarkSlot, brAluminumMid);
    drawMetalModule(L.leftMaster, 8.0f, brGraphiteGradient, brDarkSlot);
    drawMetalModule(L.centerConsole, 8.0f, brGraphiteGradient, brDarkSlot);
    drawMetalModule(L.rightAnalyzers, 8.0f, brGraphiteGradient, brDarkSlot);

    // Top Editing Toolbar with Vector Icons + Labels
    drawText(L"HITHAND MASTER", D2D1::RectF(L.topToolbar.left + 10.0f, L.topToolbar.top, L.topToolbar.left + 124.0f, L.topToolbar.bottom), brDustyRose, false, true);
    drawToolIconButton(L.toolSel,     0, L"SEL",      activeTool == 0, brSkyLed,     brSkyGlow);
    drawToolIconButton(L.toolSplit,   1, L"CUT",      activeTool == 1, brNeonPulsar, brNeonPulsarGlow);
    drawToolIconButton(L.toolTrim,    2, L"TRIM",     false,           brAcidNeon,   brAcidGlow);
    drawToolIconButton(L.toolFadeIn,  3, L"FADE IN",  false,           brVioletLed,  brVioletGlow);
    drawToolIconButton(L.toolFadeOut, 4, L"FADE OUT", false,           brVioletLed,  brVioletGlow);
        bool undoFlashing = (undoFlashFrames > 0);
    if (undoFlashFrames > 0) --undoFlashFrames;
    drawToolIconButton(L.toolUndo, 5, undoFlashing ? L"UNDONE!" : L"UNDO", undoFlashing, brDustyRose, brNeonPulsarGlow);
    int actPreset = engine.getActivePresetSlot();
    const wchar_t* pLabels[4] = { L"P1", L"P2", L"P3", L"P4" };
    for (int p = 0; p < 4; ++p) {
        drawTactileButton(L.presetBtns[p], pLabels[p], actPreset == p, brGoldLed, brGoldGlow);
    }
        bool saveFlashing = (presetSaveFlashFrames > 0);
    if (presetSaveFlashFrames > 0) --presetSaveFlashFrames;
    drawTactileButton(L.presetSaveBtn, saveFlashing ? L"SAVED!" : L"SAVE", saveFlashing, saveFlashing ? brAcidNeon : brHotScarlet, saveFlashing ? brAcidGlow : brHotScarletGlow);

    float expProg = engine.getExportProgress();
    float infoLeft = L.presetSaveBtn.right + 10.0f;
    if (expProg > 0.001f) {
        D2D1_RECT_F progBg = D2D1::RectF(infoLeft, L.topToolbar.top + 4.0f, infoLeft + 150.0f, L.topToolbar.bottom - 4.0f);
        drawRoundedPanel(progBg, 4.0f, brDarkSlot, brAcidNeon, 1.0f);
        float fillW = std::clamp(expProg, 0.0f, 1.0f) * ((progBg.right - progBg.left) - 4.0f);
        rt->FillRectangle(D2D1::RectF(progBg.left + 2.0f, progBg.top + 2.0f, progBg.left + 2.0f + fillW, progBg.bottom - 2.0f), brAcidNeon);
        wchar_t pBuf[32];
        swprintf_s(pBuf, L"SAVING %.0f%%", expProg * 100.0f);
        drawText(pBuf, progBg, brChassisBg, true, true);
        infoLeft = progBg.right + 10.0f;
    }

    std::wstring wname = toWideSafe(engine.getLoadedFileName());
    drawText(wname + L"  [" + toWideSafe(engine.getDeviceName()) + L"]",
             D2D1::RectF(infoLeft, L.topToolbar.top, L.topToolbar.right - 10.0f, L.topToolbar.bottom),
             brCosmicSage, false, true);

    // Wide Multi-Color Dynamic Waveform
    float wfLeft = L.topWaveform.left + 10.0f;
    float wfRight = L.topWaveform.right - 10.0f;
    float wfTop = L.topWaveform.top + 8.0f;
    float wfBottom = L.topWaveform.bottom - 18.0f;
    float wfMidY = 0.5f * (wfTop + wfBottom);
    float wfHalfH = 0.46f * (wfBottom - wfTop);

    size_t wfBins = static_cast<size_t>(std::max(10.0f, wfRight - wfLeft));
    size_t totalFrames = engine.getTotalFrames();
    uint32_t rev = engine.getWaveRevision();
    double vSpan = std::max(0.001, viewEnd - viewStart);
    if (cachedMin.size() != wfBins || cachedFrames != totalFrames || cachedRevision != rev ||
        std::abs(cachedViewStart - viewStart) > 1e-6 || std::abs(cachedViewEnd - viewEnd) > 1e-6) {
        engine.copyWaveformPeaks(cachedMin, cachedMax, wfBins, viewStart, viewEnd);
        cachedFrames = totalFrames;
        cachedRevision = rev;
        cachedViewStart = viewStart;
        cachedViewEnd = viewEnd;
    }

    auto frameToScreenX = [&](size_t frame) -> float {
        double norm = static_cast<double>(frame) / static_cast<double>(std::max<size_t>(1, totalFrames));
        double rel = (norm - viewStart) / vSpan;
        return wfLeft + static_cast<float>(rel) * (wfRight - wfLeft);
    };

    size_t s0 = engine.getSelStart();
    size_t s1 = engine.getSelEnd();
    if (totalFrames > 0 && s1 > s0) {
        float sx0 = std::clamp(frameToScreenX(s0), wfLeft, wfRight);
        float sx1 = std::clamp(frameToScreenX(s1), wfLeft, wfRight);
        if (sx1 > sx0) {
            rt->FillRectangle(D2D1::RectF(sx0, wfTop, sx1, wfBottom), brNeonPulsarGlow);
            rt->DrawRectangle(D2D1::RectF(sx0, wfTop, sx1, wfBottom), brNeonPulsar, 1.0f);
        }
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

    size_t spFrame = engine.getSplitFrame();
    if (totalFrames > 0 && spFrame > 0 && spFrame < totalFrames) {
        float spX = frameToScreenX(spFrame);
        if (spX >= wfLeft && spX <= wfRight) {
            rt->DrawLine(D2D1::Point2F(spX, wfTop), D2D1::Point2F(spX, wfBottom), brNeonPulsar, 1.6f);
        }
    }
    if (hoverWaveNorm >= 0.0f && hoverWaveNorm <= 1.0f && totalFrames > 0) {
        float hx = wfLeft + hoverWaveNorm * (wfRight - wfLeft);
        rt->DrawLine(D2D1::Point2F(hx, wfTop), D2D1::Point2F(hx, wfBottom), (activeTool == 1) ? brNeonPulsar : brSkyLed, 1.2f);
    }
    if (totalFrames > 0) {
        float curX = frameToScreenX(engine.getPlayhead());
        if (curX >= wfLeft && curX <= wfRight) {
            rt->DrawLine(D2D1::Point2F(curX, wfTop), D2D1::Point2F(curX, wfBottom), brAcidNeon, 1.8f);
        }
    }
    if (vSpan < 0.995) {
        wchar_t zBuf[32];
        swprintf_s(zBuf, L"ZOOM: %.1fx", 1.0 / vSpan);
        drawText(zBuf, D2D1::RectF(wfRight - 84.0f, wfTop, wfRight - 4.0f, wfTop + 15.0f), brSkyLed, false, true);
    }

    const wchar_t* hintText = (activeTool == 1)
        ? L"CUT: select region, then CUT / Delete; click wave to place marker  |  Ctrl+T: Trim  |  Ctrl+Z: Undo"
        : L"SEL: Click = Seek, Drag = Select  |  Double-click = All  |  Right-click / Esc = Clear";
    drawText(hintText, D2D1::RectF(wfLeft + 4.0f, L.topWaveform.bottom - 17.0f, wfRight - 4.0f, L.topWaveform.bottom - 1.0f), brCosmicSage, false, true);

    // 4 Digital Mastering Telemetry Screens under the Audio Track
    const auto& bus = engine.getMasterBus();
    const auto& eq = bus.getEQ();
    const auto& fader = bus.getFader();
    const auto& rack = bus.getRack();

    double peakMaxLin = std::max(bus.getPeakLeft(), bus.getPeakRight());
    double peakDb = (peakMaxLin > 1e-9) ? 20.0 * std::log10(peakMaxLin) : -60.0;
    double rmsVal = bus.getRmsDb();
    double energyVal = bus.getEnergyPct();
    double punchVal = bus.getPunchDb();
    double lufsVal = bus.getLufs();

    wchar_t buf[256];
    auto drawDimmedPixelCard = [&](int idx, const wchar_t* title, const wchar_t* valText, float fillNorm, ID2D1SolidColorBrush* accentBr) {
        (void)accentBr;
        const D2D1_RECT_F& cr = L.telemetryCards[idx];
        drawMetalModule(cr, 5.0f, brNokiaAmberBg, brDarkSlot);

        // Subtle fine Nokia LCD pixel grid across the amber screen
        const float pxStep = 3.0f;
        for (float gx = cr.left + 5.0f; gx < cr.right - 5.0f; gx += pxStep) {
            for (float gy = cr.top + 4.0f; gy < cr.bottom - 10.0f; gy += pxStep) {
                rt->FillRectangle(D2D1::RectF(gx, gy, gx + 1.4f, gy + 1.4f), brNokiaAmberDim);
            }
        }

        drawText(title, D2D1::RectF(cr.left + 8.0f, cr.top + 2.0f, cr.right - 8.0f, cr.top + 16.0f), brNokiaAmberInk, false, true);
        drawText(valText, D2D1::RectF(cr.left + 8.0f, cr.top + 15.0f, cr.right - 8.0f, cr.bottom - 10.0f), brNokiaAmberInk, false, true);

        // Fine pixel-matrix level bar along the bottom of the LCD
        float bx0 = cr.left + 8.0f;
        float bw = (cr.right - cr.left) - 16.0f;
        float by = cr.bottom - 8.0f;
        constexpr int nPix = 56;
        float pw = (bw - (nPix - 1) * 1.0f) / nPix;
        int litPix = std::clamp(static_cast<int>(std::llround(fillNorm * nPix)), 0, nPix);
        for (int p = 0; p < nPix; ++p) {
            float px = bx0 + p * (pw + 1.0f);
            rt->FillRectangle(D2D1::RectF(px, by, px + pw, by + 3.2f), (p < litPix) ? brNokiaAmberInk : brNokiaAmberDim);
        }
    };

    swprintf_s(buf, L"PEAK %+.1f dB  |  RMS %.1f dB", peakDb, rmsVal);
    drawDimmedPixelCard(0, L"LOUDNESS // PEAK & RMS", buf, static_cast<float>(std::clamp((peakDb + 48.0) / 51.0, 0.0, 1.0)),
                        peakDb > -0.1 ? brHotScarlet : (peakDb > -3.0 ? brOrangeWarn : brCyanRetro));

    swprintf_s(buf, L"%.0f%%  (%s)", energyVal, energyVal > 75.0 ? L"HIGH DRIVE" : (energyVal > 40.0 ? L"BALANCED" : L"DYNAMIC"));
    drawDimmedPixelCard(1, L"ENERGY // TRACK DENSITY", buf, static_cast<float>(energyVal / 100.0), brGoldLed);

    swprintf_s(buf, L"%.1f dB  (%s)", punchVal, punchVal < 6.5 ? L"BRICKWALL" : (punchVal < 11.5 ? L"PUNCHY" : L"OPEN"));
    drawDimmedPixelCard(2, L"PUNCH // TRANSIENT CREST", buf, static_cast<float>(std::clamp(punchVal / 18.0, 0.0, 1.0)), brNeonPulsar);

    const wchar_t* platTag = L"QUIET / MASTER";
    if (lufsVal >= -9.5) platTag = L"CLUB / EDM -8";
    else if (lufsVal >= -12.5) platTag = L"APPLE / TIDAL -11";
    else if (lufsVal >= -15.5) platTag = L"SPOTIFY / YT -14";
    else if (lufsVal >= -18.5) platTag = L"BROADCAST -16";
    swprintf_s(buf, L"%.1f LUFS  [%s]", lufsVal, platTag);
    drawDimmedPixelCard(3, L"LUFS (BS.1770) // PLATFORMS", buf, static_cast<float>(std::clamp((lufsVal + 36.0) / 32.0, 0.0, 1.0)),
                        lufsVal > -7.5 ? brOrangeWarn : brAcidNeon);

    // Left Console Master Strip
    drawText(L"CONSOLE // MASTER STRIP", D2D1::RectF(L.leftMaster.left, L.leftMaster.top + 3.0f, L.leftMaster.right, L.leftMaster.top + 19.0f), brDustyRose, true, true);
    drawTactileButton(L.btnPlay, engine.isPlaying() ? L"PAUSE" : L"PLAY", engine.isPlaying(), brAcidNeon, brAcidGlow);
    drawTactileButton(L.btnStop, L"STOP", false, brHotScarlet, brNeonPulsarGlow);

    swprintf_s(buf, L"%+.1f", eq.getLowGain());
    drawRotaryKnob(L.knobEqLow, L"LOW", buf, (eq.getLowGain() + 15.0) / 30.0, true, eq.isBypassed(), brVioletLed, brVioletGlow);
    swprintf_s(buf, L"%+.1f", eq.getMidGain());
    drawRotaryKnob(L.knobEqMid, L"MID", buf, (eq.getMidGain() + 15.0) / 30.0, true, eq.isBypassed(), brSkyLed, brSkyGlow);
    swprintf_s(buf, L"%+.1f", eq.getHighGain());
    drawRotaryKnob(L.knobEqHigh, L"HIGH", buf, (eq.getHighGain() + 15.0) / 30.0, true, eq.isBypassed(), brNeonPulsar, brNeonPulsarGlow);

    double curSolo = bus.getEqSoloFreq();
    auto drawSoloBadge = [&](const D2D1_RECT_F& badgeRect, double targetHz) {
        bool isSolo = (std::abs(curSolo - targetHz) < 1.0);
        drawRoundedPanel(badgeRect, 3.0f, isSolo ? brSkyGlow : brButtonInactive, isSolo ? brSkyLed : brButtonBorder, 0.9f);
        drawText(L"S", badgeRect, isSolo ? brSkyLed : brButtonText, true, true);
    };
    auto drawStripSoloBadge = [&](const D2D1_RECT_F& badgeRect, double targetHz) {
        bool isSolo = (std::abs(curSolo - targetHz) < 1.0);
        drawRoundedPanel(badgeRect, 3.0f, isSolo ? brSkyGlow : brButtonInactive, isSolo ? brSkyLed : brButtonBorder, 0.9f);
        drawText(L"S", badgeRect, isSolo ? brSkyLed : brButtonText, true, true);
    };
    drawStripSoloBadge(L.stripSoloBtns[0], 85.0);
    drawStripSoloBadge(L.stripSoloBtns[1], 2200.0);
    drawStripSoloBadge(L.stripSoloBtns[2], 8500.0);

    drawTactileButton(L.btnEqBypass, eq.isBypassed() ? L"BYP" : L"EQ", !eq.isBypassed(), brSkyLed, brSkyGlow);
    drawTactileButton(L.btnMono, L"MONO", bus.isMono(), brNeonPulsar, brNeonPulsarGlow);
    drawTactileButton(L.btnDim,  L"DIM",  bus.isDim(),  brHotScarlet, brNeonPulsarGlow);
    drawTactileButton(L.btnMr4Cal, bus.isMr4Cal() ? L"MON REF: FLAT" : L"MON REF: OFF", bus.isMr4Cal(), brAcidNeon, brAcidGlow);
    int nMode = engine.getNoiseMode();
    drawTactileButton(L.btnNoisePink, L"PINK", nMode == 1, brNeonPulsar, brNeonPulsarGlow);
    drawTactileButton(L.btnNoiseGrey, L"GREY", nMode == 2, brCyanRetro,  brSkyGlow);

    double volDb = fader.getVolumeDb();
    float normPos = std::clamp(static_cast<float>((volDb - (-60.0)) / 66.0), 0.0f, 1.0f);
    float warnNorm  = static_cast<float>((-3.0 - (-60.0)) / 66.0);
    float unityNorm = static_cast<float>((0.0 - (-60.0)) / 66.0);
    float trackCenterX = 0.5f * (L.faderTrack.left + L.faderTrack.right);
    auto peakToNorm = [](double peak) {
        double db = peak > 1e-9 ? 20.0 * std::log10(peak) : -60.0;
        return static_cast<float>(std::clamp((db + 60.0) / 66.0, 0.0, 1.0));
    };
    const float stereoMeterNorm[2] = { peakToNorm(bus.getPeakLeft()), peakToNorm(bus.getPeakRight()) };

    constexpr int ledRows = 22;
    for (int r = 0; r < ledRows; ++r) {
        float t = static_cast<float>(r) / (ledRows - 1);
        float ly = L.faderTrack.bottom - t * (L.faderTrack.bottom - L.faderTrack.top);
        bool isOverZero = (t > unityNorm + 0.005f);
        bool isWarnZone = (!isOverZero && t >= warnNorm - 0.005f);

        ID2D1SolidColorBrush* dotBrush = isOverZero ? brHotScarlet : (isWarnZone ? brOrangeWarn : brSkyLed);
        ID2D1SolidColorBrush* glowBrush = isOverZero ? brHotScarletGlow : (isWarnZone ? brOrangeGlow : brSkyGlow);

        for (int channel = 0; channel < 2; ++channel) {
            bool isLit = t <= stereoMeterNorm[channel] + 0.01f;
            float lx = trackCenterX + (channel == 0 ? -22.0f : 22.0f);
            if (isLit) {
                rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(lx, ly), 2.8f, 2.8f), glowBrush);
                rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(lx, ly), 1.4f, 1.4f), dotBrush);
            } else {
                rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(lx, ly), 1.5f, 1.5f), brLedSocket);
            }
        }
    }

    drawRoundedPanel(D2D1::RectF(trackCenterX - 4.0f, L.faderTrack.top, trackCenterX + 4.0f, L.faderTrack.bottom), 3.0f, brDarkSlot, brAluminumDark, 1.0f);
    const double scaleDb[] = { 6.0, 0.0, -3.0, -6.0, -12.0, -24.0, -48.0, -60.0 };
    const wchar_t* scaleLabels[] = { L"+6", L"0", L"-3", L"-6", L"-12", L"-24", L"-48", L"-inf" };
    for (size_t i = 0; i < ARRAYSIZE(scaleDb); ++i) {
        float tickNorm = static_cast<float>((scaleDb[i] + 60.0) / 66.0);
        float tickY = L.faderTrack.bottom - tickNorm * (L.faderTrack.bottom - L.faderTrack.top);
        rt->DrawLine(D2D1::Point2F(trackCenterX - 8.0f, tickY), D2D1::Point2F(trackCenterX + 8.0f, tickY), brAluminumMid, 0.8f);
        D2D1_RECT_F tickLabel = D2D1::RectF(L.leftMaster.left + 5.0f, tickY - 5.0f, trackCenterX - 31.0f, tickY + 5.0f);
        drawText(scaleLabels[i], tickLabel, brCosmicSage, false, true);
    }

    float capY = L.faderTrack.bottom - normPos * (L.faderTrack.bottom - L.faderTrack.top);
    D2D1_RECT_F capRect = D2D1::RectF(trackCenterX - 15.0f, capY - 10.0f, trackCenterX + 15.0f, capY + 10.0f);
    drawRoundedPanel(D2D1::RectF(capRect.left + 1.0f, capRect.top + 2.0f, capRect.right + 1.0f, capRect.bottom + 2.0f), 4.0f, brShadowDeep, nullptr);
    brFaderCapGradient->SetStartPoint(D2D1::Point2F(trackCenterX, capRect.top));
    brFaderCapGradient->SetEndPoint(D2D1::Point2F(trackCenterX, capRect.bottom));
    drawRoundedPanel(capRect, 4.0f, brFaderCapGradient, brAluminumMid, 0.9f);
    drawRoundedPanel(D2D1::RectF(trackCenterX - 2.0f, capY - 6.0f, trackCenterX + 2.0f, capY + 6.0f), 1.5f, brDarkSlot, brAluminumDark, 0.6f);
    rt->DrawLine(D2D1::Point2F(trackCenterX - 12.0f, capY), D2D1::Point2F(trackCenterX + 12.0f, capY), brIndicator, 2.0f);

    swprintf_s(buf, L"%+.1f dB", volDb);
    drawText(buf, D2D1::RectF(L.leftMaster.left, L.faderTrack.bottom + 3.0f, L.leftMaster.right, L.leftMaster.bottom - 2.0f), brDustyRose, true, true);

    // Top Routing Switches + 4 Analog Mastering Modules
    bool r0 = rack.isRouteMsAfterEq();
    bool r1 = rack.isRouteSatBeforeComp();
    bool r2 = rack.isRouteMsLimLink();

    drawTactileButton(L.routeToggles[0], r0 ? L"CHAIN A: EQ -> M/S" : L"CHAIN A: M/S -> EQ", r0, brSkyLed, brSkyGlow);
    drawTactileButton(L.routeToggles[1], r1 ? L"CHAIN B: SAT -> CMP" : L"CHAIN B: CMP -> SAT", r1, brGoldLed, brGoldGlow);
    drawTactileButton(L.routeToggles[2], r2 ? L"LIMITER: M/S SPLIT" : L"LIMITER: STEREO LINK", r2, brNeonPulsar, brNeonPulsarGlow);

    const wchar_t* modNames[4] = {
        L"1 // PHASE & ELLIPTICAL M/S MATRIX",
        L"2 // PASSIVE-TUBE MASTERING EQ",
        L"3 // 3-BAND OPTO MULTICOMP",
        L"4 // IRON-TUBE SAT & TRUE-PEAK LIMITER"
    };
    const wchar_t* knobNames[18] = {
        L"M/S WIDTH", L"SIDE HPF", L"PHASE ROT", L"M/S BAL",
        L"SUB 65Hz",  L"BODY 300", L"PRES 3.8k", L"AIR 10.5k",
        L"LOW COMP",  L"MID COMP", L"HI COMP",   L"MIX",
        L"TUBE DRV",  L"IRON SAT", L"CEILING",   L"OUT TRIM",
        L"NOTCH LO",  L"NOTCH HI"
    };
    const bool knobBipolar[18] = {
        true, false, true, true,
        true, true,  true, true,
        false, false, false, false,
        false, false, false, true,
        false, false
    };
    ID2D1SolidColorBrush* modLed[4]  = { brVioletLed, brSkyLed, brVioletLed, brHotScarlet };
    ID2D1SolidColorBrush* modGlow[4] = { brVioletGlow, brSkyGlow, brVioletGlow, brHotScarletGlow };

    for (int m = 0; m < 4; ++m) {
        bool byp = rack.isModuleBypassed(m);
        drawRoundedPanel(D2D1::RectF(L.modPanels[m].left + 1.5f, L.modPanels[m].top + 2.5f, L.modPanels[m].right + 1.5f, L.modPanels[m].bottom + 2.5f), 6.0f, brShadowDeep, nullptr);
        brGraphiteGradient->SetStartPoint(D2D1::Point2F(L.modPanels[m].left, L.modPanels[m].top));
        brGraphiteGradient->SetEndPoint(D2D1::Point2F(L.modPanels[m].left, L.modPanels[m].bottom));
        drawRoundedPanel(L.modPanels[m], 6.0f, brGraphiteGradient, byp ? brPurpleNebula : modLed[m], byp ? 0.8f : 1.1f);
        rt->DrawLine(D2D1::Point2F(L.modPanels[m].left + 6.0f, L.modPanels[m].top + 1.0f), D2D1::Point2F(L.modPanels[m].right - 6.0f, L.modPanels[m].top + 1.0f), brAluminumMid, 0.7f);
        drawText(modNames[m], D2D1::RectF(L.modPanels[m].left + 10.0f, L.modPanels[m].top + 2.0f, L.modPanels[m].right - 44.0f, L.modPanels[m].top + 18.0f),
                 byp ? brCosmicSage : brDustyRose, false, true);
        drawTactileButton(L.modBypassBtns[m], byp ? L"BYP" : L"ON", !byp, modLed[m], modGlow[m]);

        static constexpr int modCols[4] = { 4, 6, 4, 4 };
        static constexpr int modPids[4][6] = {
            { 0, 1, 2, 3, -1, -1 },
            { 4, 5, 6, 7, 16, 17 },
            { 8, 9, 10, 11, -1, -1 },
            { 12, 13, 14, 15, -1, -1 }
        };
        int cols = modCols[m];
        for (int k = 0; k < cols; ++k) {
            int pid = modPids[m][k];
            double plain = rack.getParamPlain(pid);
            double norm = rack.getParamNormalized(pid);
            wchar_t vStr[32];
            if (pid == DSP::kMsWidth) swprintf_s(vStr, L"%.0f%%", plain);
            else if (pid == DSP::kSideHpfHz) swprintf_s(vStr, L"%.0fHz", plain);
            else if (pid == DSP::kPhaseDeg) swprintf_s(vStr, L"%+.0f\x00B0", plain);
            else if (pid == DSP::kNotchLoHz || pid == DSP::kNotchHiHz) {
                if (plain <= 20.0) swprintf_s(vStr, L"OFF");
                else if (plain >= 1000.0) swprintf_s(vStr, L"%.1fk", plain / 1000.0);
                else swprintf_s(vStr, L"%.0fHz", plain);
            }
            else if (pid >= DSP::kCompLow && pid <= DSP::kTapeSat) swprintf_s(vStr, L"%.0f%%", plain);
            else swprintf_s(vStr, L"%+.1fdB", plain);

            drawRotaryKnob(L.rackKnobs[pid], knobNames[pid], vStr, norm, knobBipolar[pid], byp, modLed[m], modGlow[m]);
            if (m == 1) {
                double nLoHz = rack.getParamPlain(DSP::kNotchLoHz);
                double nHiHz = rack.getParamPlain(DSP::kNotchHiHz);
                double eqFreqs[6] = { 65.0, 300.0, 3800.0, 10500.0, nLoHz > 20.0 ? nLoHz : 120.0, nHiHz > 100.0 ? nHiHz : 2500.0 };
                drawSoloBadge(L.rackSoloBtns[pid], eqFreqs[k]);
            }

            // 6 round Gain Reduction LEDs underneath each of the 3 compressor bands (LOW, MID, HI)
            if (m == 2 && k < 3) {
                double grDb = byp ? 0.0 : rack.getBandGrDb(k);
                int litLeds = std::clamp(static_cast<int>(std::llround((grDb / 6.0) * 6.0)), 0, 6);
                float kCx = 0.5f * (L.rackKnobs[pid].left + L.rackKnobs[pid].right);
                float ledY = L.rackKnobs[pid].top + 53.5f;
                float spacing = 6.2f;
                float startX = kCx - 2.5f * spacing;
                for (int d = 0; d < 6; ++d) {
                    // Light from right to left (standard GR meter direction)
                    bool on = (5 - d) < litLeds;
                    float lx = startX + d * spacing;
                    if (on) {
                        ID2D1SolidColorBrush* cLed = (d == 0) ? brHotScarlet : ((d <= 2) ? brOrangeWarn : brGoldLed);
                        ID2D1SolidColorBrush* cGlw = (d == 0) ? brHotScarletGlow : ((d <= 2) ? brOrangeGlow : brGoldGlow);
                        rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(lx, ledY), 2.8f, 2.8f), cGlw);
                        rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(lx, ledY), 1.45f, 1.45f), cLed);
                    } else {
                        rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(lx, ledY), 1.2f, 1.2f), brDarkSlot);
                    }
                }
            }
        }
    }

    // Reason-style Sequential Patchbay (Right side of Center Console — strict sequential order, zero crossing)
    drawRoundedPanel(D2D1::RectF(L.patchBayRect.left + 1.5f, L.patchBayRect.top + 2.5f, L.patchBayRect.right + 1.5f, L.patchBayRect.bottom + 2.5f), 6.0f, brShadowDeep, nullptr);
    drawRoundedPanel(L.patchBayRect, 6.0f, brDarkSlot, brAluminumDark, 1.0f);

    float pMidX = 0.5f * (L.patchBayRect.left + L.patchBayRect.right);
    D2D_POINT_2F ptIn  = D2D1::Point2F(pMidX, 0.5f * (L.patchMasterIn.top + L.patchMasterIn.bottom));
    D2D_POINT_2F ptOut = D2D1::Point2F(pMidX, 0.5f * (L.patchMasterOut.top + L.patchMasterOut.bottom));

    drawText(L"MSTR IN", D2D1::RectF(L.patchBayRect.left, L.patchBayRect.top + 1.0f, L.patchBayRect.right, L.patchBayRect.top + 13.0f), brCosmicSage, true, true);
    drawText(L"MSTR OUT", D2D1::RectF(L.patchBayRect.left, L.patchBayRect.bottom - 14.0f, L.patchBayRect.right, L.patchBayRect.bottom - 2.0f), brCosmicSage, true, true);

    drawPatchJack(ptIn, true, brAcidNeon);
    drawPatchJack(ptOut, true, brAcidNeon);

    int order[4] = { r0 ? 1 : 0, r0 ? 0 : 1, r1 ? 3 : 2, r1 ? 2 : 3 };
    D2D_POINT_2F modJackPt[4]{};
    bool modActive[4]{};
    for (int m = 0; m < 4; ++m) {
        modJackPt[m] = D2D1::Point2F(pMidX, 0.5f * (L.patchModJacks[m].top + L.patchModJacks[m].bottom));
        modActive[m] = !rack.isModuleBypassed(m);
        if (modActive[m]) {
            rt->DrawLine(D2D1::Point2F(L.modPanels[m].right, modJackPt[m].y), D2D1::Point2F(modJackPt[m].x - 7.0f, modJackPt[m].y), modLed[m], 2.0f);
        }
        drawPatchJack(modJackPt[m], modActive[m], modLed[m]);
    }

    D2D_POINT_2F prevPt = ptIn;
    ID2D1SolidColorBrush* prevBrush = brAcidNeon;
    int cableIdx = 0;
    for (int step = 0; step < 4; ++step) {
        int m = order[step];
        if (!modActive[m]) continue;
        float sag = ((cableIdx % 2) == 0) ? 16.0f : -16.0f;
        drawPatchCable(prevPt, modJackPt[m], sag, prevBrush);
        prevPt = modJackPt[m];
        prevBrush = modLed[m];
        ++cableIdx;
    }
    drawPatchCable(prevPt, ptOut, ((cableIdx % 2) == 0) ? 16.0f : -16.0f, prevBrush);

    // Right Retro Color Pixel Display
    float ax = L.rightAnalyzers.left + 10.0f;
    float aw = (L.rightAnalyzers.right - L.rightAnalyzers.left) - 20.0f;
    float ay = L.rightAnalyzers.top + 6.0f;

    float halfW = (aw - 6.0f) * 0.5f;
    D2D1_RECT_F specWin = D2D1::RectF(ax, ay + 16.0f, ax + halfW, ay + 148.0f);
    D2D1_RECT_F xyWin   = D2D1::RectF(ax + halfW + 6.0f, ay + 16.0f, ax + aw, ay + 148.0f);

    drawText(L"COLOR PIXEL SPEC", D2D1::RectF(specWin.left, ay, specWin.right, ay + 15.0f), brCyanRetro, true, true);
    drawText(L"MID / SIDE X-Y", D2D1::RectF(xyWin.left, ay, xyWin.right, ay + 15.0f), brCyanRetro, true, true);

    drawRoundedPanel(specWin, 4.0f, brDarkSlot, brLilacHighlight, 0.9f);
    drawRoundedPanel(xyWin, 4.0f, brDarkSlot, brLilacHighlight, 0.9f);

    std::array<float, Master::AudioEngine::kScopeSize> scope{};
    engine.copyScopeData(scope);

    constexpr int sCols = 36;
    constexpr int sRows = 24;
    float sInnerW = (specWin.right - specWin.left) - 6.0f;
    float sInnerH = (specWin.bottom - specWin.top) - 6.0f;
    float cellW = (sInnerW - (sCols - 1) * 1.0f) / sCols;
    float cellH = (sInnerH - (sRows - 1) * 1.0f) / sRows;

    // Real 36-band logarithmic Goertzel/DFT spectrum analyzer (25 Hz .. 19.5 kHz, Hann window, +3 dB/oct pink tilt)
    constexpr size_t nPairs = Master::AudioEngine::kScopeSize / 2;
    const double fs = static_cast<double>(std::max<uint32_t>(1, engine.getSampleRate()));
    constexpr double fMin = 25.0;
    constexpr double fMax = 19500.0;
    constexpr double twoPi = 6.283185307179586;

    for (int c = 0; c < sCols; ++c) {
        double t0 = static_cast<double>(c) / sCols;
        double t1 = static_cast<double>(c + 1) / sCols;
        double fLo = fMin * std::pow(fMax / fMin, t0);
        double fHi = fMin * std::pow(fMax / fMin, t1);
        double fCenter = std::sqrt(fLo * fHi);

        double omega = twoPi * fCenter / fs;
        double coeff = 2.0 * std::cos(omega);
        double q1 = 0.0, q2 = 0.0;
        double winNorm = 0.0;
        for (size_t n = 0; n < nPairs; ++n) {
            double hann = 0.5 * (1.0 - std::cos(twoPi * n / static_cast<double>(nPairs - 1)));
            double mono = 0.5 * (static_cast<double>(scope[n * 2]) + static_cast<double>(scope[n * 2 + 1]));
            double x = mono * hann;
            double q0 = coeff * q1 - q2 + x;
            q2 = q1;
            q1 = q0;
            winNorm += hann;
        }
        double mag = std::sqrt(std::max(0.0, q1 * q1 + q2 * q2 - q1 * q2 * coeff)) / std::max(1.0, winNorm * 0.5);
        // Apply +3 dB/oct pink-reference tilt so pink noise reads flat across the full spectrum
        double octFrom1k = std::log2(std::max(20.0, fCenter) / 1000.0);
        double tiltedMag = mag * std::pow(10.0, (octFrom1k * 3.0) / 20.0);
        double db = (tiltedMag > 1e-7) ? (20.0 * std::log10(tiltedMag * 6.5)) : -72.0;
        float lvl = static_cast<float>(std::clamp((db + 60.0) / 56.0, 0.0, 1.0));
        if (lvl >= peakHoldBars[c]) {
            peakHoldBars[c] = lvl;
            peakHoldTimers[c] = 28; // Freeze peak ridge for ~0.45 seconds so frequency slope is clearly readable
        } else if (peakHoldTimers[c] > 0) {
            --peakHoldTimers[c];
        } else {
            peakHoldBars[c] = std::max(0.0f, peakHoldBars[c] - 0.012f);
        }

        int litR = static_cast<int>(std::llround(lvl * sRows));
        int holdR = static_cast<int>(std::llround(peakHoldBars[c] * (sRows - 1)));
        for (int r = 0; r < sRows; ++r) {
            int fromBot = sRows - 1 - r;
            float px = specWin.left + 3.0f + c * (cellW + 1.0f);
            float py = specWin.top + 3.0f + r * (cellH + 1.0f);
            D2D1_RECT_F cell = D2D1::RectF(px, py, px + cellW, py + cellH);
            bool isHoldRidge = (holdR > 0 && fromBot == holdR);
            bool lit = (fromBot < litR) || isHoldRidge;
            ID2D1SolidColorBrush* br = brMatrixDark;
            if (isHoldRidge) {
                br = (fromBot >= sRows - 2) ? brHotScarlet : brAluminumLight; // Crisp peak-hold contour ridge
            } else if (lit) {
                if (fromBot >= sRows - 2) br = brHotScarlet;
                else if (fromBot >= sRows - 5) br = brOrangeWarn;
                else if (fromBot >= sRows - 9) br = brGoldLed;
                else if (fromBot >= sRows - 15) br = brAcidNeon;
                else br = brCyanRetro;
            }
            rt->FillRectangle(cell, br);
        }
    }

    for (int z = 0; z < 4; ++z) {
        int c0 = z * 9;
        int c1 = c0 + 8;
        float bestLvl = -1.0f;
        int bestCol = c0;
        for (int c = c0; c <= c1; ++c) {
            if (peakHoldBars[c] > bestLvl) {
                bestLvl = peakHoldBars[c];
                bestCol = c;
            }
        }
        double tMid = (static_cast<double>(bestCol) + 0.5) / sCols;
        double fBest = fMin * std::pow(fMax / fMin, tMid);
        double dbBest = -60.0 + bestLvl * 56.0;
        if (dbBest >= zonePeakDb[z] - 0.5 || zoneHoldTimers[z] <= 0) {
            zonePeakFreq[z] = fBest;
            zonePeakDb[z] = dbBest;
            zoneHoldTimers[z] = 35;
        } else {
            --zoneHoldTimers[z];
        }
    }

    if (activeDragParam == DSP::kNotchLoHz || activeDragParam == DSP::kNotchHiHz) {
        double hz = rack.getParamPlain(activeDragParam);
        if (hz > 20.0) {
            double t = std::clamp(std::log(hz / fMin) / std::log(fMax / fMin), 0.0, 1.0);
            float nx = specWin.left + 3.0f + static_cast<float>(t) * (sInnerW - 1.0f);
            float nyTop = specWin.top + 2.0f;
            float nyBot = specWin.bottom - 13.5f;
            rt->DrawLine(D2D1::Point2F(nx, nyTop), D2D1::Point2F(nx, nyBot), brSkyGlow, 6.0f);
            rt->DrawLine(D2D1::Point2F(nx, nyTop), D2D1::Point2F(nx, nyBot), brSkyLed, 2.0f);
            rt->DrawLine(D2D1::Point2F(nx - 4.0f, nyTop), D2D1::Point2F(nx, nyTop + 5.0f), brCyanRetro, 1.6f);
            rt->DrawLine(D2D1::Point2F(nx + 4.0f, nyTop), D2D1::Point2F(nx, nyTop + 5.0f), brCyanRetro, 1.6f);
        }
    }

    for (int z = 1; z < 4; ++z) {
        float divX = specWin.left + 3.0f + (z * 9) * (cellW + 1.0f) - 0.5f;
        rt->DrawLine(D2D1::Point2F(divX, specWin.top + 2.0f), D2D1::Point2F(divX, specWin.bottom - 13.0f), brPurpleNebula, 0.7f);
    }
    rt->FillRectangle(D2D1::RectF(specWin.left + 1.0f, specWin.bottom - 13.0f, specWin.right - 1.0f, specWin.bottom - 1.0f), brShadowDeep);
    float zW = (specWin.right - specWin.left - 4.0f) / 4.0f;
    for (int z = 0; z < 4; ++z) {
        wchar_t zStr[24];
        if (zonePeakDb[z] <= -55.0) swprintf_s(zStr, L"--");
        else if (zonePeakFreq[z] >= 1000.0) swprintf_s(zStr, L"%.1fk", zonePeakFreq[z] / 1000.0);
        else swprintf_s(zStr, L"%.0f", zonePeakFreq[z]);
        D2D1_RECT_F zr = D2D1::RectF(specWin.left + 2.0f + z * zW, specWin.bottom - 13.5f, specWin.left + 2.0f + (z + 1) * zW, specWin.bottom - 0.5f);
        drawText(zStr, zr, zonePeakDb[z] > -4.0 ? brHotScarlet : brGoldLed, true, true);
    }

    float xyCx = 0.5f * (xyWin.left + xyWin.right);
    float xyCy = 0.5f * (xyWin.top + xyWin.bottom);
    float xyRx = (xyWin.right - xyWin.left) * 0.44f;
    float xyRy = (xyWin.bottom - xyWin.top) * 0.44f;
    rt->DrawLine(D2D1::Point2F(xyCx - xyRx, xyCy), D2D1::Point2F(xyCx + xyRx, xyCy), brMatrixDark, 0.8f);
    rt->DrawLine(D2D1::Point2F(xyCx, xyCy - xyRy), D2D1::Point2F(xyCx, xyCy + xyRy), brMatrixDark, 0.8f);
    rt->DrawLine(D2D1::Point2F(xyCx - xyRx * 0.7f, xyCy - xyRy * 0.7f), D2D1::Point2F(xyCx + xyRx * 0.7f, xyCy + xyRy * 0.7f), brMatrixDark, 0.8f);
    rt->DrawLine(D2D1::Point2F(xyCx - xyRx * 0.7f, xyCy + xyRy * 0.7f), D2D1::Point2F(xyCx + xyRx * 0.7f, xyCy - xyRy * 0.7f), brMatrixDark, 0.8f);

    for (size_t i = 0; i + 1 < scope.size(); i += 4) {
        float l = scope[i];
        float r = scope[i + 1];
        float chPeak = std::max(std::abs(l), std::abs(r));
        float mid = (l + r) * 0.707f;
        float side = (l - r) * 0.707f;
        // Boost stereo Side axis display sensitivity so stereo field spreads naturally across the X-Y scope
        float xNorm = std::tanh(side * 2.8f);
        float yNorm = std::tanh(mid * 1.6f);
        float px = std::clamp(xyCx + xNorm * xyRx * 0.96f, xyWin.left + 3.0f, xyWin.right - 3.0f);
        float py = std::clamp(xyCy - yNorm * xyRy * 0.96f, xyWin.top + 3.0f, xyWin.bottom - 3.0f);

        ID2D1SolidColorBrush* ptCol = brCyanRetro;
        if (chPeak >= 0.98f || peakDb >= -0.1) ptCol = brHotScarlet;       // True digital clip / overload
        else if (chPeak >= 0.71f) ptCol = brOrangeWarn;                    // -3 .. 0 dBFS hot zone
        else if (std::abs(side) > std::abs(mid) * 0.85f) ptCol = brNeonPulsar; // Wide stereo energy
        else ptCol = brAcidNeon;

        float dotSz = (chPeak >= 0.98f) ? 2.0f : 1.35f;
        rt->FillRectangle(D2D1::RectF(px - dotSz, py - dotSz, px + dotSz, py + dotSz), ptCol);
    }

    ay = specWin.bottom + 8.0f;

    double corr = bus.getCorrelation();
    swprintf_s(buf, L"PHASE CORR: %+.2f  |  LIM GR: -%.1f dB", corr, rack.getGainReductionDb());
    drawText(buf, D2D1::RectF(ax, ay, ax + aw, ay + 14.0f), brCosmicSage, true, true);
    ay += 16.0f;

    constexpr int pCells = 45;
    float pW = (aw - (pCells - 1) * 1.0f) / pCells;
    int activePCell = std::clamp(static_cast<int>(std::llround((corr + 1.0) * 0.5 * (pCells - 1))), 0, pCells - 1);
    for (int p = 0; p < pCells; ++p) {
        float px = ax + p * (pW + 1.0f);
        D2D1_RECT_F pc = D2D1::RectF(px, ay, px + pW, ay + 5.0f);
        bool lit = (p == activePCell || p == pCells / 2);
        ID2D1SolidColorBrush* pb = (p == activePCell) ? (corr < 0.0 ? brHotScarlet : ((corr < 0.35) ? brOrangeWarn : brAcidNeon)) : (lit ? brCosmicSage : brMatrixDark);
        rt->FillRectangle(pc, pb);
    }
    ay += 11.0f;

    float meterBottom = std::max(ay + 56.0f, L.rightAnalyzers.bottom - 20.0f);
    float meterH = meterBottom - ay;
    float pxSize = 3.6f;
    float pxGap = 1.0f;
    int rowsPx = std::max(8, static_cast<int>((meterH + pxGap) / (pxSize + pxGap)));
    constexpr int colsPx = 6;
    float colTotalW = colsPx * pxSize + (colsPx - 1) * pxGap;

    auto drawSquarePixelMeter = [&](float centerX, double peakLin, const wchar_t* chName) {
        double db = (peakLin > 1e-9) ? 20.0 * std::log10(peakLin) : -60.0;
        float norm = static_cast<float>(std::clamp((db + 60.0) / 63.0, 0.0, 1.0));
        int litRows = static_cast<int>(std::llround(norm * rowsPx));
        float x0 = centerX - colTotalW * 0.5f;

        for (int r = 0; r < rowsPx; ++r) {
            int fromBot = rowsPx - 1 - r;
            float sy = ay + r * (pxSize + pxGap);
            bool lit = (fromBot < litRows);
            ID2D1SolidColorBrush* sb = brMatrixDark;
            if (lit) {
                float ratio = static_cast<float>(fromBot) / static_cast<float>(rowsPx);
                if (ratio >= 0.94f) sb = brHotScarlet;
                else if (ratio >= 0.86f) sb = brOrangeWarn;
                else if (ratio >= 0.68f) sb = brGoldLed;
                else if (ratio >= 0.35f) sb = brAcidNeon;
                else sb = brCyanRetro;
            }
            for (int c = 0; c < colsPx; ++c) {
                float sx = x0 + c * (pxSize + pxGap);
                rt->FillRectangle(D2D1::RectF(sx, sy, sx + pxSize, sy + pxSize), sb);
            }
        }
        drawText(chName, D2D1::RectF(centerX - 24.0f, meterBottom + 2.0f, centerX + 24.0f, meterBottom + 17.0f), brCosmicSage, true, true);
    };

    float colStep = aw / 4.0f;
    drawSquarePixelMeter(ax + colStep * 0.5f, bus.getPeakLeft(),  L"CH L");
    drawSquarePixelMeter(ax + colStep * 1.5f, bus.getPeakRight(), L"CH R");
    drawSquarePixelMeter(ax + colStep * 2.5f, bus.getPeakMid(),   L"MID");
    drawSquarePixelMeter(ax + colStep * 3.5f, bus.getPeakSide(),  L"SIDE");

    if (rt->EndDraw() == D2DERR_RECREATE_TARGET) discardDeviceResources();
}

}} // namespace HitHand::UI




























