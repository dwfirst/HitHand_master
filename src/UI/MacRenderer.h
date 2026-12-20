#pragma once
#include "../AudioEngine/AudioEngine.h"
#import <Cocoa/Cocoa.h>
#include <CoreGraphics/CoreGraphics.h>
#include <array>

namespace HitHand { namespace UI {

struct MacLayout {
    CGRect waveform{};
    CGRect play{};
    CGRect stop{};
    CGRect fader{};
    CGRect eq[3]{};
    CGRect tools[6]{};
    CGRect presets[4]{};
    CGRect savePreset{};
    CGRect rackKnobs[18]{};
    CGRect panels[3]{};
};

class MacRenderer {
public:
    MacLayout computeLayout(CGSize size) const;
    void render(CGContextRef context, CGSize size, const Master::AudioEngine& engine,
                int activeTool, double viewStart, double viewEnd) const;
};

}} // namespace HitHand::UI
