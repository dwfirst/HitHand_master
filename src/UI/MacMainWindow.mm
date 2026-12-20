#import <Cocoa/Cocoa.h>
#import "MacRenderer.h"
#include <algorithm>
#include <memory>

using HitHand::Master::AudioEngine;
using HitHand::UI::MacLayout;
using HitHand::UI::MacRenderer;

static bool contains(CGRect rect, NSPoint point) {
    return CGRectContainsPoint(rect, CGPointMake(point.x, point.y));
}

static double defaultRackNorm(int id) {
    switch (id) {
        case HitHand::DSP::kMsWidth: return 1.25 / 2.65;
        case HitHand::DSP::kSideHpfHz: return 0.0;
        case HitHand::DSP::kPhaseDeg:
        case HitHand::DSP::kMsBalanceDb:
        case HitHand::DSP::kEqSubDb:
        case HitHand::DSP::kEqBodyDb:
        case HitHand::DSP::kEqPresDb:
        case HitHand::DSP::kEqAirDb:
        case HitHand::DSP::kOutTrimDb: return 0.5;
        case HitHand::DSP::kCompMix:
        case HitHand::DSP::kLimThreshDb: return 1.0;
        default: return 0.0;
    }
}

@interface MacConsoleView : NSView <NSDraggingDestination> {
@private
    AudioEngine* _engine;
    MacRenderer _renderer;
    NSTimer* _refreshTimer;
    int _activeTool;
    double _viewStart;
    double _viewEnd;
    size_t _selectionAnchor;
    BOOL _draggingSelection;
    BOOL _draggingFader;
    int _draggingRackKnob;
    CGFloat _knobDragStartY;
    double _knobDragStartValue;
}
- (instancetype)initWithEngine:(AudioEngine*)engine;
- (void)openAudio:(id)sender;
- (void)saveAudio:(id)sender;
- (void)saveAsAudio:(id)sender;
- (void)togglePlayback:(id)sender;
- (void)selectAudioDevice:(id)sender;
@end

@implementation MacConsoleView

- (instancetype)initWithEngine:(AudioEngine*)engine {
    self = [super initWithFrame:NSMakeRect(0, 0, 1440, 900)];
    if (self) {
        _engine = engine;
        _viewStart = 0.0;
        _viewEnd = 1.0;
        _draggingRackKnob = -1;
        [self registerForDraggedTypes:@[NSPasteboardTypeFileURL]];
        _refreshTimer = [NSTimer scheduledTimerWithTimeInterval:1.0 / 30.0
                                                         target:self selector:@selector(refreshConsole:)
                                                       userInfo:nil repeats:YES];
    }
    return self;
}

- (void)dealloc {
    [_refreshTimer invalidate];
}

- (BOOL)acceptsFirstResponder { return YES; }
- (BOOL)becomeFirstResponder { return YES; }

- (void)refreshConsole:(NSTimer*)timer {
    (void)timer;
    [self setNeedsDisplay:YES];
}

- (void)drawRect:(NSRect)dirtyRect {
    (void)dirtyRect;
    CGContextRef context = [[NSGraphicsContext currentContext] CGContext];
    _renderer.render(context, self.bounds.size, *_engine, _activeTool, _viewStart, _viewEnd);
}

- (void)openAudio:(id)sender {
    (void)sender;
    NSOpenPanel* panel = [NSOpenPanel openPanel];
    panel.allowedFileTypes = @[@"wav", @"wave", @"aif", @"aiff", @"mp3", @"m4a", @"caf"];
    panel.allowsMultipleSelection = NO;
    panel.canChooseDirectories = NO;
    [panel beginWithCompletionHandler:^(NSModalResponse response) {
        if (response != NSModalResponseOK) return;
        const char* path = panel.URL.fileSystemRepresentation;
        if (!_engine->loadFile(path)) {
            NSAlert* alert = [[NSAlert alloc] init];
            alert.messageText = @"Unable to open this audio file.";
            alert.informativeText = @"HitHand Master supports WAV, AIFF, MP3, AAC, and CoreAudio-compatible audio.";
            [alert runModal];
            return;
        }
        _viewStart = 0.0;
        _viewEnd = 1.0;
        [self setNeedsDisplay:YES];
    }];
}

- (void)saveAudio:(id)sender {
    (void)sender;
    const std::string currentPath = _engine->getLoadedFilePath();
    if (currentPath.empty()) {
        [self saveAsAudio:nil];
        return;
    }
    NSString* path = [NSString stringWithUTF8String:currentPath.c_str()];
    NSString* extension = path.pathExtension.lowercaseString;
    const int preset = [extension isEqualToString:@"mp3"] ? 3 :
                       ([extension isEqualToString:@"m4a"] ? 1 : 1);
    if (!_engine->saveMasterFormatted(currentPath, preset)) {
        NSAlert* alert = [[NSAlert alloc] init];
        alert.messageText = @"The master could not be exported.";
        alert.informativeText = @"Check the destination file format and available disk space.";
        [alert runModal];
    }
}

- (void)saveAsAudio:(id)sender {
    (void)sender;
    NSSavePanel* panel = [NSSavePanel savePanel];
    panel.allowedFileTypes = @[@"wav", @"m4a", @"mp3"];
    panel.nameFieldStringValue = @"HitHand_Master.wav";

    NSPopUpButton* formats = [[NSPopUpButton alloc] initWithFrame:NSMakeRect(0, 0, 250, 26) pullsDown:NO];
    [formats addItemsWithTitles:@[@"WAV 16-bit / 44.1 kHz", @"WAV 24-bit / 48 kHz",
                                  @"WAV 32-bit Float / 96 kHz", @"AAC 256 kbps", @"MP3 320 kbps"]];
    panel.accessoryView = formats;
    [panel beginWithCompletionHandler:^(NSModalResponse response) {
        if (response != NSModalResponseOK) return;
        int preset = static_cast<int>(formats.indexOfSelectedItem);
        NSString* extension = panel.URL.pathExtension.lowercaseString;
        NSString* finalPath = panel.URL.path;
        if (preset == 3 && ![extension isEqualToString:@"m4a"])
            finalPath = [[finalPath stringByDeletingPathExtension] stringByAppendingPathExtension:@"m4a"];
        else if (preset == 4 && ![extension isEqualToString:@"mp3"])
            finalPath = [[finalPath stringByDeletingPathExtension] stringByAppendingPathExtension:@"mp3"];
        else if (preset <= 2 && ![extension isEqualToString:@"wav"])
            finalPath = [[finalPath stringByDeletingPathExtension] stringByAppendingPathExtension:@"wav"];
        if (preset == 3) preset = 1;
        else if (preset == 4) preset = 3;
        const std::string path = finalPath.fileSystemRepresentation;
        if (!_engine->saveMasterFormatted(path, preset)) {
            NSAlert* alert = [[NSAlert alloc] init];
            alert.messageText = @"The master could not be exported.";
            alert.informativeText = @"The selected audio encoder may not be available on this Mac.";
            [alert runModal];
        }
        [self setNeedsDisplay:YES];
    }];
}

- (void)togglePlayback:(id)sender {
    (void)sender;
    _engine->togglePlay();
    [self setNeedsDisplay:YES];
}

- (void)selectAudioDevice:(id)sender {
    const NSInteger index = [sender tag];
    if (!_engine->selectAudioDriver(static_cast<int>(index))) {
        NSAlert* alert = [[NSAlert alloc] init];
        alert.messageText = @"The selected audio device could not be opened.";
        [alert runModal];
    }
    [self setNeedsDisplay:YES];
}

- (void)keyDown:(NSEvent*)event {
    NSString* chars = event.charactersIgnoringModifiers.lowercaseString;
    const NSEventModifierFlags modifiers = event.modifierFlags & NSEventModifierFlagDeviceIndependentFlagsMask;
    const BOOL command = (modifiers & NSEventModifierFlagCommand) != 0;
    if (command && [chars isEqualToString:@"o"]) { [self openAudio:nil]; return; }
    if (command && [chars isEqualToString:@"s"]) {
        if (modifiers & NSEventModifierFlagShift) [self saveAsAudio:nil]; else [self saveAudio:nil];
        return;
    }
    if (command && [chars isEqualToString:@"t"]) {
        _engine->trimToSelection();
        _viewStart = 0;
        _viewEnd = 1;
        return;
    }
    if (command && [chars isEqualToString:@"z"]) { _engine->undoEdit(); return; }
    if ([event.characters isEqualToString:@" "]) { _engine->togglePlay(); return; }
    if (event.keyCode == 51 || event.keyCode == 117) { _engine->cutSelection(); return; }
    if (event.keyCode == 53) { _engine->setSelection(0, 0); _draggingSelection = NO; return; }
    [super keyDown:event];
}

- (void)mouseDown:(NSEvent*)event {
    [self.window makeFirstResponder:self];
    const NSPoint point = [self convertPoint:event.locationInWindow fromView:nil];
    const MacLayout layout = _renderer.computeLayout(self.bounds.size);
    if (contains(layout.waveform, point)) {
        const double ratio = std::clamp((point.x - CGRectGetMinX(layout.waveform) - 10) /
            std::max(1.0, CGRectGetWidth(layout.waveform) - 20), 0.0, 1.0);
        const size_t total = _engine->getTotalFrames();
        _selectionAnchor = static_cast<size_t>((_viewStart + ratio * (_viewEnd - _viewStart)) * total);
        _engine->setPlayhead(_selectionAnchor);
        _engine->setSelection(_selectionAnchor, _selectionAnchor);
        _draggingSelection = YES;
        return;
    }
    if (contains(layout.play, point)) { _engine->togglePlay(); return; }
    if (contains(layout.stop, point)) { _engine->stop(); return; }
    for (int i = 0; i < 6; ++i) {
        if (!contains(layout.tools[i], point)) continue;
        _activeTool = i;
        switch (i) {
            case 1: _engine->splitAtPlayhead(); break;
            case 2: _engine->trimToSelection(); _viewStart = 0; _viewEnd = 1; break;
            case 3: _engine->applyFadeIn(); break;
            case 4: _engine->applyFadeOut(); break;
            case 5: _engine->undoEdit(); break;
            default: break;
        }
        return;
    }
    for (int i = 0; i < 4; ++i) {
        if (!contains(layout.presets[i], point)) continue;
        _engine->loadPresetSlot(i);
        _engine->savePresetSlot(-1);
        return;
    }
    if (contains(layout.savePreset, point)) {
        int slot = _engine->getActivePresetSlot();
        if (slot < 0 || slot > 3) slot = 0;
        _engine->savePresetSlot(-1);
        _engine->savePresetSlot(slot);
        return;
    }
    if (contains(layout.fader, point)) {
        _draggingFader = YES;
        [self mouseDragged:event];
        return;
    }
    for (int i = 0; i < 18; ++i) {
        if (!contains(layout.rackKnobs[i], point)) continue;
        _draggingRackKnob = i;
        _knobDragStartY = point.y;
        _knobDragStartValue = _engine->getMasterBus().getRack().getParamNormalized(i);
        return;
    }
    for (int i = 0; i < 3; ++i) {
        if (!contains(layout.eq[i], point)) continue;
        auto& eq = _engine->getMasterBus().getEQ();
        if (event.clickCount > 1) {
            if (i == 0) eq.setLowShelf(85.0, 0);
            if (i == 1) eq.setMidBell(2200.0, 0, 1.1);
            if (i == 2) eq.setHighShelf(8500.0, 0);
        } else {
            const double amount = (point.y > CGRectGetMidY(layout.eq[i])) ? 1.0 : -1.0;
            if (i == 0) eq.setLowShelf(85.0, std::clamp(eq.getLowGain() + amount, -15.0, 15.0));
            if (i == 1) eq.setMidBell(2200.0, std::clamp(eq.getMidGain() + amount, -15.0, 15.0), 1.1);
            if (i == 2) eq.setHighShelf(8500.0, std::clamp(eq.getHighGain() + amount, -15.0, 15.0));
        }
        return;
    }
}

- (void)mouseDragged:(NSEvent*)event {
    const NSPoint point = [self convertPoint:event.locationInWindow fromView:nil];
    if (_draggingSelection) {
        const MacLayout layout = _renderer.computeLayout(self.bounds.size);
        const double ratio = std::clamp((point.x - CGRectGetMinX(layout.waveform) - 10) /
            std::max(1.0, CGRectGetWidth(layout.waveform) - 20), 0.0, 1.0);
        const size_t frame = static_cast<size_t>((_viewStart + ratio * (_viewEnd - _viewStart)) *
                                                  _engine->getTotalFrames());
        _engine->setSelection(_selectionAnchor, frame);
    } else if (_draggingFader) {
        const MacLayout layout = _renderer.computeLayout(self.bounds.size);
        const double norm = std::clamp((point.y - CGRectGetMinY(layout.fader)) /
                                        std::max(1.0, CGRectGetHeight(layout.fader)), 0.0, 1.0);
        _engine->getMasterBus().getFader().setVolumeDb(norm * 66.0 - 60.0);
    } else if (_draggingRackKnob >= 0) {
        const double sensitivity = (event.modifierFlags & NSEventModifierFlagShift) ? 0.0015 : 0.006;
        const double value = std::clamp(_knobDragStartValue +
            (_knobDragStartY - point.y) * sensitivity, 0.0, 1.0);
        _engine->getMasterBus().getRack().setParamNormalized(_draggingRackKnob, value);
    }
}

- (void)mouseUp:(NSEvent*)event {
    (void)event;
    _draggingSelection = NO;
    _draggingFader = NO;
    _draggingRackKnob = -1;
}

- (void)rightMouseDown:(NSEvent*)event {
    const NSPoint point = [self convertPoint:event.locationInWindow fromView:nil];
    const MacLayout layout = _renderer.computeLayout(self.bounds.size);
    if (contains(layout.waveform, point)) _engine->setSelection(0, 0);
    for (int i = 0; i < 3; ++i) {
        if (!contains(layout.eq[i], point)) continue;
        auto& eq = _engine->getMasterBus().getEQ();
        if (i == 0) eq.setLowShelf(85.0, 0);
        if (i == 1) eq.setMidBell(2200.0, 0, 1.1);
        if (i == 2) eq.setHighShelf(8500.0, 0);
    }
    auto& rack = _engine->getMasterBus().getRack();
    for (int i = 0; i < 18; ++i)
        if (contains(layout.rackKnobs[i], point)) rack.setParamNormalized(i, defaultRackNorm(i));
}

- (void)scrollWheel:(NSEvent*)event {
    const NSPoint point = [self convertPoint:event.locationInWindow fromView:nil];
    const MacLayout layout = _renderer.computeLayout(self.bounds.size);
    if (contains(layout.waveform, point)) {
        const double span = _viewEnd - _viewStart;
        if (event.modifierFlags & NSEventModifierFlagShift) {
            const double shift = -event.scrollingDeltaY * span * 0.02;
            _viewStart = std::clamp(_viewStart + shift, 0.0, 1.0 - span);
            _viewEnd = _viewStart + span;
        } else {
            const double relative = std::clamp((point.x - CGRectGetMinX(layout.waveform)) /
                                                 CGRectGetWidth(layout.waveform), 0.0, 1.0);
            const double cursor = _viewStart + relative * span;
            const double newSpan = std::clamp(span * (event.scrollingDeltaY > 0 ? 0.9 : 1.1),
                                              1.0 / 32.0, 1.0);
            _viewStart = std::clamp(cursor - relative * newSpan, 0.0, 1.0 - newSpan);
            _viewEnd = _viewStart + newSpan;
        }
        return;
    }
    const double direction = event.scrollingDeltaY > 0 ? 1.0 : -1.0;
    for (int i = 0; i < 18; ++i)
        if (contains(layout.rackKnobs[i], point)) {
            auto& rack = _engine->getMasterBus().getRack();
            rack.setParamNormalized(i, std::clamp(rack.getParamNormalized(i) + direction * 0.03, 0.0, 1.0));
            return;
        }
}

- (NSDragOperation)draggingEntered:(id<NSDraggingInfo>)sender {
    return [sender.draggingPasteboard canReadObjectForClasses:@[[NSURL class]]
                                                      options:@{NSPasteboardURLReadingFileURLsOnlyKey: @YES}]
        ? NSDragOperationCopy : NSDragOperationNone;
}

- (BOOL)performDragOperation:(id<NSDraggingInfo>)sender {
    NSArray<NSURL*>* urls = [sender.draggingPasteboard readObjectsForClasses:@[[NSURL class]]
                                                                      options:@{NSPasteboardURLReadingFileURLsOnlyKey: @YES}];
    if (urls.count == 0 || !_engine->loadFile(urls.firstObject.fileSystemRepresentation)) return NO;
    _viewStart = 0;
    _viewEnd = 1;
    [self setNeedsDisplay:YES];
    return YES;
}

@end

@interface MacApplicationDelegate : NSObject <NSApplicationDelegate> {
@private
    AudioEngine* _engine;
    NSWindow* _window;
    MacConsoleView* _console;
}
@end

@implementation MacApplicationDelegate

- (void)applicationDidFinishLaunching:(NSNotification*)notification {
    (void)notification;
    _engine = new AudioEngine;
    if (!_engine->init(48000, 512)) {
        NSAlert* alert = [[NSAlert alloc] init];
        alert.messageText = @"HitHand Master could not initialize CoreAudio.";
        [alert runModal];
        [NSApp terminate:nil];
        return;
    }
    _engine->loadPresetSlot(-1);
    _console = [[MacConsoleView alloc] initWithEngine:_engine];
    _window = [[NSWindow alloc] initWithContentRect:NSMakeRect(80, 80, 1440, 900)
                                          styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable |
                                                    NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskResizable
                                            backing:NSBackingStoreBuffered defer:NO];
    _window.title = @"HitHand Master";
    _window.minSize = NSMakeSize(1040, 600);
    _console.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
    _window.contentView = _console;
    [self buildMenu];
    [_window center];
    [_window makeKeyAndOrderFront:nil];
    [NSApp activateIgnoringOtherApps:YES];
}

- (void)buildMenu {
    NSMenu* menu = [[NSMenu alloc] initWithTitle:@"Main Menu"];
    NSMenuItem* appItem = [[NSMenuItem alloc] init];
    [menu addItem:appItem];
    NSMenu* appMenu = [[NSMenu alloc] initWithTitle:@"HitHand Master"];
    [appMenu addItemWithTitle:@"About HitHand Master" action:@selector(orderFrontStandardAboutPanel:)
                keyEquivalent:@""];
    [appMenu addItem:[NSMenuItem separatorItem]];
    [appMenu addItemWithTitle:@"Quit HitHand Master" action:@selector(terminate:)
                keyEquivalent:@"q"];
    appItem.submenu = appMenu;

    NSMenuItem* fileItem = [[NSMenuItem alloc] init];
    [menu addItem:fileItem];
    NSMenu* fileMenu = [[NSMenu alloc] initWithTitle:@"File"];
    NSMenuItem* open = [fileMenu addItemWithTitle:@"Open…" action:@selector(openAudio:)
                                    keyEquivalent:@"o"];
    NSMenuItem* save = [fileMenu addItemWithTitle:@"Save" action:@selector(saveAudio:)
                                    keyEquivalent:@"s"];
    NSMenuItem* saveAs = [fileMenu addItemWithTitle:@"Save As…" action:@selector(saveAsAudio:)
                                      keyEquivalent:@"S"];
    open.target = _console; save.target = _console; saveAs.target = _console;
    [fileMenu addItem:[NSMenuItem separatorItem]];
    NSMenuItem* play = [fileMenu addItemWithTitle:@"Play / Pause" action:@selector(togglePlayback:)
                                    keyEquivalent:@" "];
    play.target = _console;
    fileItem.submenu = fileMenu;

    NSMenuItem* audioItem = [[NSMenuItem alloc] init];
    [menu addItem:audioItem];
    NSMenu* audioMenu = [[NSMenu alloc] initWithTitle:@"Audio Output"];
    const auto devices = HitHand::ASIO::ASIOHost::enumerateAsioDrivers();
    for (size_t i = 0; i < devices.size(); ++i) {
        NSMenuItem* device = [audioMenu addItemWithTitle:[NSString stringWithUTF8String:devices[i].name.c_str()]
                                                   action:@selector(selectAudioDevice:) keyEquivalent:@""];
        device.target = _console;
        device.tag = static_cast<NSInteger>(i);
        if (static_cast<int>(i) == _engine->getActiveDriverIndex()) device.state = NSControlStateValueOn;
    }
    audioItem.submenu = audioMenu;
    NSApp.mainMenu = menu;
}

- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication*)sender {
    (void)sender;
    return YES;
}

- (void)applicationWillTerminate:(NSNotification*)notification {
    (void)notification;
    if (_engine) {
        _engine->savePresetSlot(-1);
        _engine->shutdown();
        delete _engine;
        _engine = nullptr;
    }
}
@end
int main(int argc, const char* argv[]) {
    (void)argc;
    (void)argv;
    @autoreleasepool {
        NSApplication* app = NSApplication.sharedApplication;
        app.activationPolicy = NSApplicationActivationPolicyRegular;
        MacApplicationDelegate* delegate = [[MacApplicationDelegate alloc] init];
        app.delegate = delegate;
        [app run];
    }
    return 0;
}
