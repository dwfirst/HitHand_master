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

Direct2DRenderer::~Direct2DRenderer() {
    shutdown();
}

bool Direct2DRenderer::init(HWND hwnd) {
    targetHwnd = hwnd;
    if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &factory))) return false;
    if (FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), reinterpret_cast<IUnknown**>(&writeFactory)))) return false;

    writeFactory->CreateTextFormat(L"Consolas", nullptr, DWRITE_FONT_WEIGHT_BOLD, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 12.0f, L"en-us", &fontMain);
    writeFactory->CreateTextFormat(L"Consolas", nullptr, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 10.0f, L"en-us", &fontSmall);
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

    rt->CreateSolidColorBrush(hexColor(0x212F3E), &brDeepSpace);
    rt->CreateSolidColorBrush(hexColor(0x5A4B6E), &brPurpleNebula);
    rt->CreateSolidColorBrush(hexColor(0x8B75AB), &brLilacHighlight);
    rt->CreateSolidColorBrush(hexColor(0x94AE95), &brCosmicSage);
    rt->CreateSolidColorBrush(hexColor(0xF06FCF), &brNeonPulsar);
    rt->CreateSolidColorBrush(hexColor(0xE9A0A1), &brDustyRose);
    rt->CreateSolidColorBrush(hexColor(0x132218), &brSwampBg);
    rt->CreateSolidColorBrush(hexColor(0x36BA01), &brMatrixGreen);
    rt->CreateSolidColorBrush(hexColor(0x009A22), &brMatrixDark);
    rt->CreateSolidColorBrush(hexColor(0x00FF2B), &brAcidNeon);
    rt->CreateSolidColorBrush(hexColor(0xFF4646), &brHotScarlet);
    rt->CreateSolidColorBrush(hexColor(0xCE3F3C), &brSignalRed);
    rt->CreateSolidColorBrush(hexColor(0x2B2F36), &brMasterGrey);
    rt->CreateSolidColorBrush(hexColor(0x88919E), &brFaderCap);
    rt->CreateSolidColorBrush(hexColor(0x18232E), &brDarkSlot);
    return true;
}

void Direct2DRenderer::discardDeviceResources() {
    safeRelease(brDarkSlot);
    safeRelease(brFaderCap);
    safeRelease(brMasterGrey);
    safeRelease(brSignalRed);
    safeRelease(brHotScarlet);
    safeRelease(brAcidNeon);
    safeRelease(brMatrixDark);
    safeRelease(brMatrixGreen);
    safeRelease(brSwampBg);
    safeRelease(brDustyRose);
    safeRelease(brNeonPulsar);
    safeRelease(brCosmicSage);
    safeRelease(brLilacHighlight);
    safeRelease(brPurpleNebula);
    safeRelease(brDeepSpace);
    safeRelease(rt);
}

void Direct2DRenderer::resize(UINT width, UINT height) {
    if (rt && width > 0 && height > 0) {
        rt->Resize(D2D1::SizeU(width, height));
    }
}

ConsoleLayout Direct2DRenderer::computeLayout(float w, float h) const {
    ConsoleLayout L{};
    const float beam = 11.0f;
    const float topH = std::clamp(h * 0.24f, 110.0f, 190.0f);
    const float leftW = 124.0f;
    const float rightW = leftW * 2.0f; // 248 px (2x of left strip)

    L.topWaveform = D2D1::RectF(0.0f, 0.0f, w, topH);
    L.hDivider = D2D1::RectF(0.0f, topH, w, topH + beam);

    float bodyTop = topH + beam;
    float bodyBottom = std::max(bodyTop + 120.0f, h);

    L.leftMaster = D2D1::RectF(0.0f, bodyTop, leftW, bodyBottom);
    L.vDividerLeft = D2D1::RectF(leftW, bodyTop, leftW + beam, bodyBottom);

    float rightStart = std::max(leftW + beam + 180.0f, w - rightW);
    L.vDividerRight = D2D1::RectF(rightStart - beam, bodyTop, rightStart, bodyBottom);
    L.rightAnalyzers = D2D1::RectF(rightStart, bodyTop, w, bodyBottom);
    L.centerPlugins = D2D1::RectF(leftW + beam, bodyTop, rightStart - beam, bodyBottom);

    // Left Master Strip controls
    float lx = 10.0f;
    float lw = leftW - 20.0f;
    float y = bodyTop + 26.0f;

    L.btnPlay = D2D1::RectF(lx, y, lx + lw * 0.48f, y + 22.0f);
    L.btnStop = D2D1::RectF(lx + lw * 0.52f, y, lx + lw, y + 22.0f);
    y += 30.0f;

    L.btnEqLow = D2D1::RectF(lx, y, lx + lw, y + 20.0f); y += 24.0f;
    L.btnEqMid = D2D1::RectF(lx, y, lx + lw, y + 20.0f); y += 24.0f;
    L.btnEqHigh = D2D1::RectF(lx, y, lx + lw, y + 20.0f); y += 24.0f;
    L.btnEqBypass = D2D1::RectF(lx, y, lx + lw, y + 20.0f); y += 28.0f;

    L.btnMono = D2D1::RectF(lx, y, lx + lw * 0.48f, y + 22.0f);
    L.btnDim = D2D1::RectF(lx + lw * 0.52f, y, lx + lw, y + 22.0f);
    y += 34.0f;

    float faderBottom = std::max(y + 60.0f, bodyBottom - 24.0f);
    L.faderTrack = D2D1::RectF(lx + 18.0f, y, lx + lw - 18.0f, faderBottom);

    // Center 3 VST3 Plugin Slots
    float cx = L.centerPlugins.left + 18.0f;
    float cw = std::max(120.0f, (L.centerPlugins.right - L.centerPlugins.left) - 36.0f);
    float cy = bodyTop + 34.0f;
    float slotH = std::max(54.0f, (bodyBottom - cy - 36.0f) / 3.0f - 10.0f);

    for (int i = 0; i < 3; ++i) {
        float sy = cy + i * (slotH + 10.0f);
        L.slotRects[i] = D2D1::RectF(cx, sy, cx + cw, sy + slotH);
        L.slotBypassRects[i] = D2D1::RectF(cx + cw - 74.0f, sy + 10.0f, cx + cw - 10.0f, sy + 32.0f);
    }

    return L;
}

void Direct2DRenderer::drawText(const std::wstring& text, const D2D1_RECT_F& rect, ID2D1SolidColorBrush* brush, bool center, bool smallFont) {
    IDWriteTextFormat* fmt = smallFont ? fontSmall : fontMain;
    if (!fmt || !rt || !brush) return;
    fmt->SetTextAlignment(center ? DWRITE_TEXT_ALIGNMENT_CENTER : DWRITE_TEXT_ALIGNMENT_LEADING);
    fmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    rt->DrawText(text.c_str(), static_cast<UINT32>(text.size()), fmt, rect, brush);
}

void Direct2DRenderer::render(const Master::AudioEngine& engine) {
    if (!createDeviceResources()) return;

    D2D1_SIZE_F sz = rt->GetSize();
    ConsoleLayout L = computeLayout(sz.width, sz.height);

    rt->BeginDraw();

    rt->FillRectangle(L.topWaveform, brDarkSlot);
    rt->FillRectangle(L.leftMaster, brMasterGrey);
    rt->FillRectangle(L.centerPlugins, brDeepSpace);
    rt->FillRectangle(L.rightAnalyzers, brSwampBg);

    rt->FillRectangle(L.hDivider, brPurpleNebula);
    rt->FillRectangle(L.vDividerLeft, brPurpleNebula);
    rt->FillRectangle(L.vDividerRight, brPurpleNebula);
    rt->DrawRectangle(L.hDivider, brLilacHighlight, 1.0f);
    rt->DrawRectangle(L.vDividerLeft, brLilacHighlight, 1.0f);
    rt->DrawRectangle(L.vDividerRight, brLilacHighlight, 1.0f);

    float wfLeft = L.topWaveform.left + 12.0f;
    float wfRight = L.topWaveform.right - 12.0f;
    float wfTop = L.topWaveform.top + 24.0f;
    float wfBottom = L.topWaveform.bottom - 10.0f;
    float wfMidY = 0.5f * (wfTop + wfBottom);
    float wfHalfH = 0.46f * (wfBottom - wfTop);

    D2D1_RECT_F wfHeader = D2D1::RectF(wfLeft, 3.0f, wfRight, 22.0f);
    std::string fname = engine.getLoadedFileName();
    std::wstring wname(fname.begin(), fname.end());
    drawText(L"TRACK // " + wname + L"  [" + toWideSafe(engine.getDeviceName()) + L"]", wfHeader, brCosmicSage, false, true);
    rt->DrawLine(D2D1::Point2F(wfLeft, wfMidY), D2D1::Point2F(wfRight, wfMidY), brMatrixDark, 1.0f);

    size_t wfBins = static_cast<size_t>(std::max(10.0f, wfRight - wfLeft));
    size_t totalFrames = engine.getTotalFrames();
    if (cachedMin.size() != wfBins || cachedFrames != totalFrames) {
        engine.copyWaveformPeaks(cachedMin, cachedMax, wfBins);
        cachedFrames = totalFrames;
    }

    for (size_t i = 0; i < cachedMin.size(); ++i) {
        float x = wfLeft + static_cast<float>(i);
        float y1 = wfMidY - cachedMax[i] * wfHalfH;
        float y2 = wfMidY - cachedMin[i] * wfHalfH;
        if (std::abs(y2 - y1) < 1.0f) y2 = y1 + 1.0f;
        rt->DrawLine(D2D1::Point2F(x, y1), D2D1::Point2F(x, y2), brMatrixGreen, 1.0f);
    }

    if (totalFrames > 0) {
        float ratio = static_cast<float>(engine.getPlayhead()) / static_cast<float>(totalFrames);
        float curX = wfLeft + ratio * (wfRight - wfLeft);
        rt->DrawLine(D2D1::Point2F(curX, wfTop), D2D1::Point2F(curX, wfBottom), brAcidNeon, 1.5f);
    }

    const auto& bus = engine.getMasterBus();
    const auto& eq = bus.getEQ();
    const auto& fader = bus.getFader();

    drawText(L"MASTER [EQ:WHEEL]", D2D1::RectF(L.leftMaster.left, L.leftMaster.top + 4.0f, L.leftMaster.right, L.leftMaster.top + 22.0f), brDustyRose, true, true);

    auto drawBtn = [&](const D2D1_RECT_F& r, const std::wstring& label, bool active, ID2D1SolidColorBrush* activeBr) {
        rt->FillRectangle(r, active ? activeBr : brDarkSlot);
        rt->DrawRectangle(r, brCosmicSage, 1.0f);
        drawText(label, r, active ? brSwampBg : brCosmicSage, true, true);
    };

    drawBtn(L.btnPlay, engine.isPlaying() ? L"PAUSE" : L"PLAY", engine.isPlaying(), brAcidNeon);
    drawBtn(L.btnStop, L"STOP", false, brSignalRed);

    wchar_t buf[512];
    swprintf_s(buf, L"LOW %+.1fdB", eq.getLowGain());
    drawBtn(L.btnEqLow, buf, std::abs(eq.getLowGain()) > 0.05 && !eq.isBypassed(), brCosmicSage);
    swprintf_s(buf, L"MID %+.1fdB", eq.getMidGain());
    drawBtn(L.btnEqMid, buf, std::abs(eq.getMidGain()) > 0.05 && !eq.isBypassed(), brCosmicSage);
    swprintf_s(buf, L"HI  %+.1fdB", eq.getHighGain());
    drawBtn(L.btnEqHigh, buf, std::abs(eq.getHighGain()) > 0.05 && !eq.isBypassed(), brCosmicSage);
    drawBtn(L.btnEqBypass, eq.isBypassed() ? L"EQ: BYP" : L"EQ: ON", eq.isBypassed(), brNeonPulsar);
    drawBtn(L.btnMono, L"MONO", bus.isMono(), brNeonPulsar);
    drawBtn(L.btnDim, L"DIM", bus.isDim(), brHotScarlet);

    for (int dbMark : { 0, -6, -12, -24, -40 }) {
        float mNorm = static_cast<float>((dbMark - (-60.0)) / 66.0);
        float mY = L.faderTrack.bottom - mNorm * (L.faderTrack.bottom - L.faderTrack.top);
        rt->DrawLine(D2D1::Point2F(L.faderTrack.left - 6.0f, mY), D2D1::Point2F(L.faderTrack.left - 1.0f, mY), brCosmicSage, 1.0f);
        rt->DrawLine(D2D1::Point2F(L.faderTrack.right + 1.0f, mY), D2D1::Point2F(L.faderTrack.right + 6.0f, mY), brCosmicSage, 1.0f);
    }
    float trackCenterX = 0.5f * (L.faderTrack.left + L.faderTrack.right);
    rt->FillRectangle(D2D1::RectF(trackCenterX - 3.0f, L.faderTrack.top, trackCenterX + 3.0f, L.faderTrack.bottom), brDarkSlot);
    rt->DrawRectangle(L.faderTrack, brCosmicSage, 0.8f);

    double volDb = fader.getVolumeDb();
    float normPos = std::clamp(static_cast<float>((volDb - (-60.0)) / (6.0 - (-60.0))), 0.0f, 1.0f);
    float capY = L.faderTrack.bottom - normPos * (L.faderTrack.bottom - L.faderTrack.top);

    D2D1_RECT_F capRect = D2D1::RectF(L.faderTrack.left - 8.0f, capY - 10.0f, L.faderTrack.right + 8.0f, capY + 10.0f);
    rt->FillRectangle(capRect, brFaderCap);
    rt->DrawRectangle(capRect, brDustyRose, 1.0f);
    rt->DrawLine(D2D1::Point2F(capRect.left + 2.0f, capY), D2D1::Point2F(capRect.right - 2.0f, capY), brNeonPulsar, 2.0f);

    swprintf_s(buf, L"%+.1f dB", volDb);
    drawText(buf, D2D1::RectF(L.leftMaster.left, L.faderTrack.bottom + 2.0f, L.leftMaster.right, L.leftMaster.bottom - 2.0f), brDustyRose, true, true);

    const auto& vst = bus.getVST3();
    drawText(L"MASTERING INSERT RACK // 3x VST3 CHAIN (64-BIT)",
        D2D1::RectF(L.centerPlugins.left + 18.0f, L.centerPlugins.top + 6.0f, L.centerPlugins.right - 18.0f, L.centerPlugins.top + 26.0f),
        brLilacHighlight, false, false);

    for (size_t i = 0; i < 3; ++i) {
        const auto& slot = vst.getSlot(i);
        bool byp = vst.isBypassed(i);
        rt->FillRectangle(L.slotRects[i], brDarkSlot);
        rt->DrawRectangle(L.slotRects[i], slot.loaded && !byp ? brLilacHighlight : brPurpleNebula, 1.5f);

        std::wstring sname(slot.name.begin(), slot.name.end());
        swprintf_s(buf, L"SLOT %zu // ", i + 1);
        D2D1_RECT_F titleR = D2D1::RectF(L.slotRects[i].left + 12.0f, L.slotRects[i].top + 8.0f, L.slotBypassRects[i].left - 8.0f, L.slotRects[i].top + 30.0f);
        drawText(std::wstring(buf) + sname, titleR, slot.loaded ? brDustyRose : brCosmicSage, false, false);

        std::wstring subInfo = slot.loaded ? L"Status: Loaded (Click slot to load .vst3)" : L"Status: Empty (Click slot to browse .vst3)";
        D2D1_RECT_F subR = D2D1::RectF(L.slotRects[i].left + 12.0f, L.slotRects[i].top + 30.0f, L.slotRects[i].right - 12.0f, L.slotRects[i].bottom - 6.0f);
        drawText(subInfo, subR, brCosmicSage, false, true);

        drawBtn(L.slotBypassRects[i], byp ? L"BYPASS" : L"ACTIVE", byp, brNeonPulsar);
    }

    float ax = L.rightAnalyzers.left + 12.0f;
    float aw = (L.rightAnalyzers.right - L.rightAnalyzers.left) - 24.0f;
    float ay = L.rightAnalyzers.top + 6.0f;

    drawText(L"CRT ANALYZER // L-R / PHASE", D2D1::RectF(ax, ay, ax + aw, ay + 18.0f), brMatrixGreen, true, true);
    ay += 24.0f;

    float scopeH = 95.0f;
    D2D1_RECT_F scopeBox = D2D1::RectF(ax, ay, ax + aw, ay + scopeH);
    rt->DrawRectangle(scopeBox, brMatrixDark, 1.2f);
    float scMidY = ay + scopeH * 0.5f;
    rt->DrawLine(D2D1::Point2F(ax, scMidY), D2D1::Point2F(ax + aw, scMidY), brMatrixDark, 0.8f);

    std::array<float, Master::AudioEngine::kScopeSize> scope{};
    engine.copyScopeData(scope);
    for (size_t i = 1; i < scope.size(); ++i) {
        float x0 = ax + (static_cast<float>(i - 1) / (scope.size() - 1)) * aw;
        float x1 = ax + (static_cast<float>(i) / (scope.size() - 1)) * aw;
        float y0 = std::clamp(scMidY - scope[i - 1] * (scopeH * 0.45f), ay + 2.0f, ay + scopeH - 2.0f);
        float y1 = std::clamp(scMidY - scope[i] * (scopeH * 0.45f), ay + 2.0f, ay + scopeH - 2.0f);
        rt->DrawLine(D2D1::Point2F(x0, y0), D2D1::Point2F(x1, y1), brAcidNeon, 1.3f);
    }
    ay += scopeH + 14.0f;

    double corr = bus.getCorrelation();
    swprintf_s(buf, L"PHASE CORR: %+.2f", corr);
    drawText(buf, D2D1::RectF(ax, ay, ax + aw, ay + 16.0f), brCosmicSage, true, true);
    ay += 18.0f;

    rt->DrawRectangle(D2D1::RectF(ax, ay, ax + aw, ay + 12.0f), brMatrixDark, 1.0f);
    float corrCenter = ax + aw * 0.5f;
    float corrPos = corrCenter + static_cast<float>(corr) * (aw * 0.48f);
    rt->DrawLine(D2D1::Point2F(corrCenter, ay), D2D1::Point2F(corrCenter, ay + 12.0f), brCosmicSage, 1.0f);
    rt->FillRectangle(D2D1::RectF(corrPos - 3.0f, ay + 1.0f, corrPos + 3.0f, ay + 11.0f), corr < 0.0 ? brHotScarlet : brAcidNeon);
    ay += 22.0f;

    float meterBottom = std::max(ay + 50.0f, L.rightAnalyzers.bottom - 24.0f);
    float meterH = meterBottom - ay;
    float barW = 28.0f;
    auto drawMeter = [&](float bx, double peakLin, const wchar_t* chName) {
        rt->DrawRectangle(D2D1::RectF(bx, ay, bx + barW, meterBottom), brMatrixDark, 1.2f);
        double db = (peakLin > 1e-9) ? 20.0 * std::log10(peakLin) : -60.0;
        float norm = static_cast<float>(std::clamp((db + 60.0) / 60.0, 0.0, 1.0));
        float fillTop = meterBottom - norm * meterH;
        ID2D1SolidColorBrush* barBrush = (db > -1.0) ? brHotScarlet : ((db > -6.0) ? brSignalRed : brMatrixGreen);
        if (norm > 0.005f) {
            rt->FillRectangle(D2D1::RectF(bx + 2.0f, fillTop, bx + barW - 2.0f, meterBottom - 1.0f), barBrush);
        }
        for (int mDb : { -3, -6, -12, -24, -40 }) {
            float mNorm = static_cast<float>((mDb + 60.0) / 60.0);
            float mY = meterBottom - mNorm * meterH;
            rt->DrawLine(D2D1::Point2F(bx - 4.0f, mY), D2D1::Point2F(bx + barW + 4.0f, mY), brMatrixDark, 0.9f);
        }
        drawText(chName, D2D1::RectF(bx - 6.0f, meterBottom + 2.0f, bx + barW + 6.0f, meterBottom + 18.0f), brCosmicSage, true, true);
    };

    drawMeter(ax + aw * 0.28f - barW * 0.5f, bus.getPeakLeft(), L"CH L");
    drawMeter(ax + aw * 0.72f - barW * 0.5f, bus.getPeakRight(), L"CH R");

    if (rt->EndDraw() == D2DERR_RECREATE_TARGET) discardDeviceResources();
}

}} // namespace HitHand::UI



