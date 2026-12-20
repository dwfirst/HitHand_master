#import "MacRenderer.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <cstdint>

namespace HitHand { namespace UI {
namespace {
CGColorRef color(CGFloat r, CGFloat g, CGFloat b, CGFloat a = 1.0) {
    const uint32_t key = (static_cast<uint32_t>(r * 255) << 24) |
                         (static_cast<uint32_t>(g * 255) << 16) |
                         (static_cast<uint32_t>(b * 255) << 8) |
                         static_cast<uint32_t>(a * 255);
    static std::map<uint32_t, CGColorRef> colors;
    auto found = colors.find(key);
    if (found != colors.end()) return found->second;
    const CGFloat values[] = {static_cast<CGFloat>((key >> 24) & 0xFF) / 255.0,
                              static_cast<CGFloat>((key >> 16) & 0xFF) / 255.0,
                              static_cast<CGFloat>((key >> 8) & 0xFF) / 255.0,
                              static_cast<CGFloat>(key & 0xFF) / 255.0};
    CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
    CGColorRef result = CGColorCreate(space, values);
    CGColorSpaceRelease(space);
    colors.emplace(key, result);
    return result;
}

void panel(CGContextRef ctx, CGRect rect, CGColorRef background) {
    CGPathRef path = CGPathCreateWithRoundedRect(rect, 7.0, 7.0, nullptr);
    CGContextAddPath(ctx, path);
    CGContextSetFillColorWithColor(ctx, background);
    CGContextFillPath(ctx);
    CGContextSetStrokeColorWithColor(ctx, color(0.13, 0.14, 0.16));
    CGContextSetLineWidth(ctx, 1.0);
    CGContextAddPath(ctx, path);
    CGContextStrokePath(ctx);
    CGPathRelease(path);
}

void text(CGContextRef ctx, const char* value, CGPoint point, CGFloat size, CGColorRef ink) {
    CFStringRef string = CFStringCreateWithCString(kCFAllocatorDefault, value, kCFStringEncodingUTF8);
    CTFontRef font = CTFontCreateWithName(CFSTR("Menlo-Bold"), size, nullptr);
    const void* keys[] = {kCTFontAttributeName, kCTForegroundColorAttributeName};
    const void* values[] = {font, ink};
    CFDictionaryRef attributes = CFDictionaryCreate(kCFAllocatorDefault, keys, values, 2,
                                                      &kCFTypeDictionaryKeyCallBacks,
                                                      &kCFTypeDictionaryValueCallBacks);
    CFAttributedStringRef attributed = CFAttributedStringCreate(kCFAllocatorDefault, string, attributes);
    CTLineRef line = CTLineCreateWithAttributedString(attributed);
    CGContextSetTextPosition(ctx, point.x, point.y);
    CTLineDraw(line, ctx);
    CFRelease(line);
    CFRelease(attributed);
    CFRelease(attributes);
    CFRelease(font);
    CFRelease(string);
}

CGRect rect(float x, float y, float width, float height, float canvasHeight) {
    return CGRectMake(x, canvasHeight - y - height, width, height);
}

CGColorRef aluminum() { return color(0.27, 0.29, 0.32); }
CGColorRef dark() { return color(0.09, 0.10, 0.12); }
CGColorRef amber() { return color(0.72, 0.56, 0.30); }
CGColorRef ink() { return color(0.10, 0.08, 0.04); }
CGColorRef accent() { return color(0.91, 0.62, 0.27); }
}

MacLayout MacRenderer::computeLayout(CGSize size) const {
    MacLayout layout{};
    const CGFloat w = size.width, h = size.height, pad = 12.0;
    const CGFloat toolbarY = 10.0, toolbarH = 32.0;
    layout.waveform = rect(pad, toolbarY + toolbarH + 10, w - 2 * pad, 110, h);
    const CGFloat bodyTop = 214.0;
    layout.panels[0] = rect(pad, bodyTop, 180, h - bodyTop - pad, h);
    layout.panels[2] = rect(w - 300 - pad, bodyTop, 300, h - bodyTop - pad, h);
    layout.panels[1] = rect(200, bodyTop, w - 200 - 300 - 2 * pad, h - bodyTop - pad, h);
    layout.play = rect(24, bodyTop + 26, 72, 28, h);
    layout.stop = rect(106, bodyTop + 26, 72, 28, h);
    for (int i = 0; i < 3; ++i)
        layout.eq[i] = rect(20 + i * 57, bodyTop + 80, 52, 65, h);
    layout.fader = rect(42, bodyTop + 178, 96, std::max<CGFloat>(80, h - bodyTop - 205), h);
    for (int i = 0; i < 6; ++i)
        layout.tools[i] = rect(150 + i * 68, 16, 62, 22, h);
    for (int i = 0; i < 4; ++i)
        layout.presets[i] = rect(w - 178 + i * 31, 16, 27, 22, h);
    layout.savePreset = rect(w - 54, 16, 42, 22, h);
    const CGFloat centerX = 212, centerW = w - 212 - 326;
    for (int i = 0; i < 18; ++i) {
        int group = i < 4 ? 0 : (i < 8 || i >= 16 ? 1 : (i < 12 ? 2 : 3));
        int column = i >= 16 ? i - 12 : i % 4;
        CGFloat panelY = bodyTop + 56 + group * 64;
        CGFloat cols = group == 1 ? 6.0 : 4.0;
        layout.rackKnobs[i] = rect(centerX + 8 + column * (centerW - 20) / cols,
                                  panelY + 12, (centerW - 24) / cols, 48, h);
    }
    return layout;
}

void MacRenderer::render(CGContextRef ctx, CGSize size, const Master::AudioEngine& engine,
                         int activeTool, double viewStart, double viewEnd) const {
    const CGFloat w = size.width, h = size.height;
    const MacLayout layout = computeLayout(size);
    const CGFloat bodyTop = 214.0;
    CGColorRef chassis = color(0.81, 0.82, 0.83), graphite = aluminum();
    CGColorRef white = color(0.89, 0.90, 0.92), gray = color(0.62, 0.65, 0.68);
    CGColorRef blue = color(0.42, 0.72, 0.89), purple = color(0.70, 0.58, 0.84);
    CGColorRef amberBg = amber(), amberInk = ink();
    CGContextSetFillColorWithColor(ctx, chassis);
    CGContextFillRect(ctx, CGRectMake(0, 0, w, h));
    panel(ctx, rect(10, 10, w - 20, 32, h), graphite);
    text(ctx, "HITHAND MASTER", CGPointMake(22, h - 30), 11, white);
    const char* toolNames[] = {"SEL", "CUT", "TRIM", "FADE IN", "FADE OUT", "UNDO"};
    for (int i = 0; i < 6; ++i) {
        CGRect r = layout.tools[i];
        panel(ctx, r, i == activeTool ? accent() : dark());
        text(ctx, toolNames[i], CGPointMake(r.origin.x + 7, r.origin.y + 7), 8, i == activeTool ? ink() : white);
    }
    const char* presetLabels[] = {"P1", "P2", "P3", "P4"};
    for (int i = 0; i < 4; ++i) {
        CGRect r = layout.presets[i];
        panel(ctx, r, engine.getActivePresetSlot() == i ? accent() : dark());
        text(ctx, presetLabels[i], CGPointMake(r.origin.x + 5, r.origin.y + 7), 8, white);
    }
    panel(ctx, layout.savePreset, dark());
    text(ctx, "SAVE", CGPointMake(layout.savePreset.origin.x + 4, layout.savePreset.origin.y + 7), 7, white);

    panel(ctx, layout.waveform, dark());
    const CGFloat waveLeft = layout.waveform.origin.x + 10;
    const CGFloat waveMid = layout.waveform.origin.y + layout.waveform.size.height * 0.52;
    const CGFloat waveWidth = layout.waveform.size.width - 20;
    std::vector<float> mins, maxs;
    engine.copyWaveformPeaks(mins, maxs, static_cast<size_t>(std::max<CGFloat>(1, waveWidth)),
                             viewStart, viewEnd);
    CGContextSetStrokeColorWithColor(ctx, blue);
    CGContextSetLineWidth(ctx, 1);
    CGContextBeginPath(ctx);
    for (size_t i = 0; i < mins.size(); ++i) {
        CGFloat x = waveLeft + static_cast<CGFloat>(i);
        CGContextMoveToPoint(ctx, x, waveMid + mins[i] * 38);
        CGContextAddLineToPoint(ctx, x, waveMid + maxs[i] * 38);
    }
    CGContextStrokePath(ctx);
    const size_t total = engine.getTotalFrames();
    if (total > 0) {
        CGFloat x = waveLeft + (engine.getPlayhead() / static_cast<CGFloat>(total) - viewStart) /
            std::max(0.001, viewEnd - viewStart) * waveWidth;
        CGContextSetStrokeColorWithColor(ctx, accent());
        CGContextMoveToPoint(ctx, x, layout.waveform.origin.y + 5);
        CGContextAddLineToPoint(ctx, x, layout.waveform.origin.y + layout.waveform.size.height - 5);
        CGContextStrokePath(ctx);
    }
    char track[256];
    std::snprintf(track, sizeof(track), "%s  //  %s  //  %u Hz",
                  engine.getLoadedFileName().c_str(), engine.getDeviceName().c_str(), engine.getSampleRate());
    text(ctx, track, CGPointMake(layout.waveform.origin.x + 10, layout.waveform.origin.y + 8), 8, gray);

    const char* meterLabels[] = {"LOUDNESS // PEAK & RMS", "ENERGY // TRACK DENSITY",
                                 "PUNCH // TRANSIENT CREST", "LUFS (BS.1770) // PLATFORMS"};
    const double values[] = {engine.getMasterBus().getRmsDb(), engine.getMasterBus().getEnergyPct(),
                             engine.getMasterBus().getPunchDb(), engine.getMasterBus().getLufs()};
    for (int i = 0; i < 4; ++i) {
        CGFloat x = 12 + i * ((w - 30) / 4);
        CGRect card = rect(x, 168, (w - 42) / 4, 38, h);
        panel(ctx, card, amberBg);
        char value[64];
        std::snprintf(value, sizeof(value), i == 1 ? "%.1f%%" : "%.1f", values[i]);
        text(ctx, meterLabels[i], CGPointMake(x + 7, card.origin.y + 20), 6.5, amberInk);
        text(ctx, value, CGPointMake(x + 7, card.origin.y + 6), 11, amberInk);
    }

    panel(ctx, layout.panels[0], graphite);
    panel(ctx, layout.panels[1], graphite);
    panel(ctx, layout.panels[2], graphite);
    text(ctx, "MASTER STRIP // OUTPUT", CGPointMake(22, h - layout.panels[0].origin.y - 20), 8, white);
    const CGRect buttons[] = {layout.play, layout.stop};
    const char* playback[] = {engine.isPlaying() ? "PAUSE" : "PLAY", "STOP"};
    for (int i = 0; i < 2; ++i) {
        panel(ctx, buttons[i], dark());
        text(ctx, playback[i], CGPointMake(buttons[i].origin.x + 12, buttons[i].origin.y + 8), 8, white);
    }
    const char* eqLabels[] = {"LOW", "MID", "HIGH"};
    const double eqValues[] = {engine.getMasterBus().getEQ().getLowGain(),
                               engine.getMasterBus().getEQ().getMidGain(),
                               engine.getMasterBus().getEQ().getHighGain()};
    for (int i = 0; i < 3; ++i) {
        CGRect r = layout.eq[i];
        CGContextSetFillColorWithColor(ctx, dark());
        CGContextFillEllipseInRect(ctx, CGRectInset(r, 8, 8));
        CGContextSetStrokeColorWithColor(ctx, accent());
        CGContextStrokeEllipseInRect(ctx, CGRectInset(r, 8, 8));
        char val[32];
        std::snprintf(val, sizeof(val), "%+.1f dB", eqValues[i]);
        text(ctx, eqLabels[i], CGPointMake(r.origin.x + 10, r.origin.y + 3), 7, white);
        text(ctx, val, CGPointMake(r.origin.x + 7, r.origin.y + 15), 6, gray);
    }
    CGContextSetStrokeColorWithColor(ctx, gray);
    CGContextSetLineWidth(ctx, 3);
    CGContextMoveToPoint(ctx, CGRectGetMidX(layout.fader), CGRectGetMinY(layout.fader));
    CGContextAddLineToPoint(ctx, CGRectGetMidX(layout.fader), CGRectGetMaxY(layout.fader));
    CGContextStrokePath(ctx);
    const double fader = engine.getMasterBus().getFader().getVolumeDb();
    CGFloat knobY = CGRectGetMinY(layout.fader) + (fader + 60.0) / 66.0 * layout.fader.size.height;
    CGContextSetFillColorWithColor(ctx, accent());
    CGContextFillRect(ctx, CGRectMake(layout.fader.origin.x + 12, knobY - 5, layout.fader.size.width - 24, 10));
    char faderText[40];
    std::snprintf(faderText, sizeof(faderText), "MASTER FADER  %+.1f dB", fader);
    text(ctx, faderText, CGPointMake(25, CGRectGetMinY(layout.fader) - 16), 7, white);

    text(ctx, "SEQUENTIAL MASTERING RACK // MACHINED ALUMINUM", CGPointMake(220, h - layout.panels[1].origin.y - 20), 8, white);
    const char* modules[] = {"M/S MATRIX + SIDE HPF", "4-BAND EQ + NOTCH", "MULTIBAND COMPRESSOR", "TUBE / TAPE / LIMITER"};
    const char* knobNames[] = {"M/S WIDTH", "SIDE HPF", "PHASE ROT", "M/S BAL",
                               "SUB 65Hz", "BODY 300", "PRES 3.8k", "AIR 10.5k",
                               "LOW COMP", "MID COMP", "HI COMP", "MIX",
                               "TUBE DRV", "IRON SAT", "CEILING", "OUT TRIM",
                               "NOTCH LO", "NOTCH HI"};
    const int parameterIds[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17};
    for (int i = 0; i < 4; ++i) {
        CGRect r = rect(212, bodyTop + 60 + i * 64, w - 212 - 326, 58, h);
        panel(ctx, r, dark());
        text(ctx, modules[i], CGPointMake(r.origin.x + 8, r.origin.y + r.size.height - 15), 7, white);
    }
    const auto& rack = engine.getMasterBus().getRack();
    for (int i = 0; i < 18; ++i) {
        const int id = parameterIds[i];
        const CGRect r = layout.rackKnobs[id];
        const CGPoint center = CGPointMake(CGRectGetMidX(r), CGRectGetMidY(r) + 3);
        const CGFloat radius = std::min<CGFloat>(13, CGRectGetWidth(r) * 0.19);
        CGContextSetFillColorWithColor(ctx, color(0.19, 0.20, 0.22));
        CGContextFillEllipseInRect(ctx, CGRectMake(center.x - radius, center.y - radius,
                                                    radius * 2, radius * 2));
        CGContextSetStrokeColorWithColor(ctx, rack.isModuleBypassed(id < 4 ? 0 :
            (id < 8 || id >= 16 ? 1 : (id < 12 ? 2 : 3))) ? gray : accent());
        CGContextSetLineWidth(ctx, 1.5);
        CGContextStrokeEllipseInRect(ctx, CGRectMake(center.x - radius, center.y - radius,
                                                       radius * 2, radius * 2));
        const double norm = rack.getParamNormalized(id);
        const CGFloat angle = (0.75 + norm * 1.5) * 3.14159265358979323846;
        CGContextSetStrokeColorWithColor(ctx, white);
        CGContextSetLineWidth(ctx, 1.4);
        CGContextMoveToPoint(ctx, center.x, center.y);
        CGContextAddLineToPoint(ctx, center.x + std::cos(angle) * radius * 0.72,
                                center.y + std::sin(angle) * radius * 0.72);
        CGContextStrokePath(ctx);
        char value[32];
        const double plain = rack.getParamPlain(id);
        if (id == 0) std::snprintf(value, sizeof(value), "%.0f%%", plain);
        else if (id == 1) std::snprintf(value, sizeof(value), "%.0fHz", plain);
        else if (id == 2) std::snprintf(value, sizeof(value), "%+.0fdeg", plain);
        else if (id == 16 || id == 17) {
            if (plain < 20.0) std::snprintf(value, sizeof(value), "OFF");
            else std::snprintf(value, sizeof(value), "%.0fHz", plain);
        } else if (id >= 8 && id <= 14) std::snprintf(value, sizeof(value), "%.0f%%", plain);
        else std::snprintf(value, sizeof(value), "%+.1fdB", plain);
        const CGFloat labelX = std::max(CGRectGetMinX(r), center.x - CGRectGetWidth(r) * 0.48);
        text(ctx, knobNames[id], CGPointMake(labelX, CGRectGetMinY(r) + 2), 5.3, gray);
        text(ctx, value, CGPointMake(labelX, CGRectGetMinY(r) + 10), 5.5, white);
    }
    text(ctx, "STEREO ANALYZERS", CGPointMake(w - 292, h - layout.panels[2].origin.y - 20), 8, white);
    CGRect scope = rect(w - 286, 260, 272, h - 470, h);
    panel(ctx, scope, dark());
    std::array<float, Master::AudioEngine::kScopeSize> samples{};
    engine.copyScopeData(samples);
    CGContextSetStrokeColorWithColor(ctx, purple);
    CGContextBeginPath(ctx);
    const CGFloat mid = CGRectGetMidY(scope);
    for (size_t i = 0; i < samples.size(); i += 4) {
        CGFloat x = scope.origin.x + (static_cast<CGFloat>(i) / samples.size()) * scope.size.width;
        CGFloat y = mid + samples[i] * scope.size.height * 0.35;
        if (i == 0) CGContextMoveToPoint(ctx, x, y); else CGContextAddLineToPoint(ctx, x, y);
    }
    CGContextStrokePath(ctx);
}

}} // namespace HitHand::UI
