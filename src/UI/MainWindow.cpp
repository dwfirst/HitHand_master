#include "MainWindow.h"
#include <windowsx.h>
#include <commdlg.h>
#include <algorithm>
#include <cmath>
#include <filesystem>

namespace fs = std::filesystem;

namespace HitHand { namespace UI {

namespace {
enum MenuCmd : WORD {
    ID_FILE_OPEN = 1001,
    ID_FILE_SAVE = 1002,
    ID_FILE_TEST = 1003,
    ID_FILE_EXIT = 1004,
    ID_TRANS_PLAY = 2001,
    ID_TRANS_STOP = 2002,
    ID_MSTR_RESET_EQ = 3001,
    ID_MSTR_RESET_RACK = 3002,
    ID_MSTR_EQ_BYP = 3003,
    ID_MSTR_MONO = 3004,
    ID_MSTR_DIM = 3005,
    ID_AUDIO_PANEL = 7001,
    ID_AUDIO_WIN_FALLBACK = 7002,
    ID_AUDIO_ASIO_BASE = 7100
};

bool ptInRectF(float x, float y, const D2D1_RECT_F& r) {
    return x >= r.left && x <= r.right && y >= r.top && y <= r.bottom;
}

std::string wideToUtf8(const wchar_t* wstr) {
    if (!wstr || !*wstr) return {};
    int len = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, wstr, -1, nullptr, 0, nullptr, nullptr);
    if (len <= 1) return {};
    std::string out(static_cast<size_t>(len), '\0');
    int written = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, wstr, -1, out.data(), len, nullptr, nullptr);
    if (written == 0) return {};
    out.resize(static_cast<size_t>(written - 1));
    return out;
}

std::wstring utf8ToWide(const std::string& str) {
    if (str.empty()) return {};
    int len = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, str.c_str(), -1, nullptr, 0);
    if (len <= 1) return {};
    std::wstring out(static_cast<size_t>(len), L'\0');
    int written = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, str.c_str(), -1, out.data(), len);
    if (written == 0) return {};
    out.resize(static_cast<size_t>(written - 1));
    return out;
}

double getDefaultRackNorm(int pid) {
    switch (pid) {
        case DSP::kMsWidth:     return 1.25 / 2.65; // 100%
        case DSP::kSideHpfHz:   return 0.0;         // 15 Hz
        case DSP::kPhaseDeg:    return 0.5;         // 0 deg
        case DSP::kMsBalanceDb: return 0.5;         // 0.0 dB
        case DSP::kEqSubDb:
        case DSP::kEqBodyDb:
        case DSP::kEqPresDb:
        case DSP::kEqAirDb:     return 0.5;         // 0.0 dB
        case DSP::kCompMix:     return 1.0;         // 100%
        case DSP::kLimThreshDb: return 1.0;         // 0.0 dB
        case DSP::kOutTrimDb:   return 0.5;         // 0.0 dB
        default:                return 0.0;
    }
}
double getEqKnobSoloFreq(int stripIdx, int rackPid, Master::AudioEngine* engine = nullptr) {
    if (stripIdx == 0) return 85.0;
    if (stripIdx == 1) return 2200.0;
    if (stripIdx == 2) return 8500.0;
    if (rackPid == DSP::kEqSubDb)  return 65.0;
    if (rackPid == DSP::kEqBodyDb) return 300.0;
    if (rackPid == DSP::kEqPresDb) return 3800.0;
    if (rackPid == DSP::kEqAirDb)  return 10500.0;
    if (rackPid == DSP::kNotchLoHz) return (engine && engine->getMasterBus().getRack().getParamPlain(DSP::kNotchLoHz) > 20.0) ? engine->getMasterBus().getRack().getParamPlain(DSP::kNotchLoHz) : 120.0;
    if (rackPid == DSP::kNotchHiHz) return (engine && engine->getMasterBus().getRack().getParamPlain(DSP::kNotchHiHz) > 100.0) ? engine->getMasterBus().getRack().getParamPlain(DSP::kNotchHiHz) : 2500.0;
    return 0.0;
}
} // namespace

MainWindow::~MainWindow() { renderer.shutdown(); }

bool MainWindow::create(HINSTANCE hInstance, Master::AudioEngine* enginePtr, int nCmdShow) {
    engine = enginePtr;

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(WNDCLASSEXW);
    wc.style = CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS;
    wc.lpfnWndProc = &MainWindow::staticWndProc;
    wc.hInstance = hInstance;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    HICON hIco = LoadIconW(hInstance, MAKEINTRESOURCEW(101));
    if (!hIco) hIco = LoadIconW(nullptr, IDI_APPLICATION);
    wc.hIcon = hIco;
    wc.hIconSm = hIco;
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    wc.lpszClassName = L"HitHandMasterConsoleClass";
    RegisterClassExW(&wc);

    hwnd = CreateWindowExW(
        WS_EX_ACCEPTFILES,
        wc.lpszClassName,
        L"HitHand Master // 64-Bit Pure DSP Mastering Console",
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT, 1240, 740,
        nullptr, nullptr, hInstance, this
    );
    if (!hwnd) return false;
    if (engine) engine->setHostWindow(hwnd);

    DragAcceptFiles(hwnd, TRUE);
    buildMainMenu();
    if (!renderer.init(hwnd)) return false;

    SetTimer(hwnd, 1, 16, nullptr);
    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);
    return true;
}

void MainWindow::buildMainMenu() {
    HMENU hMenuBar = CreateMenu();

    HMENU hFile = CreatePopupMenu();
    AppendMenuW(hFile, MF_STRING, ID_FILE_OPEN, L"&Open Audio WAV...\tCtrl+O");
    AppendMenuW(hFile, MF_STRING, ID_FILE_SAVE, L"&Save 24-Bit Master WAV...\tCtrl+S");
    AppendMenuW(hFile, MF_STRING, ID_FILE_TEST, L"Generate &Reference Tone");
    AppendMenuW(hFile, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(hFile, MF_STRING, ID_FILE_EXIT, L"E&xit\tAlt+F4");
    AppendMenuW(hMenuBar, MF_POPUP, reinterpret_cast<UINT_PTR>(hFile), L"&File");

    HMENU hTrans = CreatePopupMenu();
    AppendMenuW(hTrans, MF_STRING, ID_TRANS_PLAY, L"&Play / Pause\tSpace");
    AppendMenuW(hTrans, MF_STRING, ID_TRANS_STOP, L"&Stop & Rewind");
    AppendMenuW(hMenuBar, MF_POPUP, reinterpret_cast<UINT_PTR>(hTrans), L"&Transport");

    HMENU hAudio = CreatePopupMenu();
    auto asioDrivers = ASIO::ASIOHost::enumerateAsioDrivers();
    int activeIdx = engine ? engine->getActiveDriverIndex() : -1;
    for (size_t i = 0; i < asioDrivers.size(); ++i) {
        UINT flags = MF_STRING | ((activeIdx == static_cast<int>(i)) ? MF_CHECKED : 0);
        std::wstring wdrv = L"ASIO: " + utf8ToWide(asioDrivers[i].name);
        AppendMenuW(hAudio, flags, ID_AUDIO_ASIO_BASE + static_cast<WORD>(i), wdrv.c_str());
    }
    if (!asioDrivers.empty()) AppendMenuW(hAudio, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(hAudio, MF_STRING | ((activeIdx == -1) ? MF_CHECKED : 0), ID_AUDIO_WIN_FALLBACK, L"Windows 24-Bit Direct Out (Fallback)");
    AppendMenuW(hAudio, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(hAudio, MF_STRING, ID_AUDIO_PANEL, L"Open ASIO &Control Panel...");
    AppendMenuW(hMenuBar, MF_POPUP, reinterpret_cast<UINT_PTR>(hAudio), L"&Audio");

    HMENU hMaster = CreatePopupMenu();
    AppendMenuW(hMaster, MF_STRING, ID_MSTR_RESET_EQ, L"&Reset Console 3-Band EQ");
    AppendMenuW(hMaster, MF_STRING, ID_MSTR_RESET_RACK, L"Reset &All 4 Mastering Modules");
    AppendMenuW(hMaster, MF_STRING, ID_MSTR_EQ_BYP, L"Toggle &EQ Bypass");
    AppendMenuW(hMaster, MF_STRING, ID_MSTR_MONO, L"Toggle &MONO (-3 dB)");
    AppendMenuW(hMaster, MF_STRING, ID_MSTR_DIM, L"Toggle &DIM (-20 dB)");
    AppendMenuW(hMenuBar, MF_POPUP, reinterpret_cast<UINT_PTR>(hMaster), L"&Master");

    SetMenu(hwnd, hMenuBar);
}

int MainWindow::runMessageLoop() {
    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return static_cast<int>(msg.wParam);
}

LRESULT CALLBACK MainWindow::staticWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    MainWindow* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        self = static_cast<MainWindow*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
    self = reinterpret_cast<MainWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (self) return self->handleMessage(msg, wParam, lParam);
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

LRESULT MainWindow::handleMessage(UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_GETMINMAXINFO: {
            auto* mmi = reinterpret_cast<MINMAXINFO*>(lParam);
            mmi->ptMinTrackSize.x = 1040;
            mmi->ptMinTrackSize.y = 600;
            return 0;
        }
        case WM_SIZE:
            if (wParam != SIZE_MINIMIZED) {
                renderer.resize(LOWORD(lParam), HIWORD(lParam));
            }
            return 0;
        case WM_TIMER:
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        case WM_PAINT: {
            PAINTSTRUCT ps{};
            BeginPaint(hwnd, &ps);
            if (engine) renderer.render(*engine, activeEditTool, hoverWaveNorm, draggingRackKnob, viewStart, viewEnd);
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_DROPFILES:
            handleDropFiles(reinterpret_cast<HDROP>(wParam));
            return 0;
        case WM_COMMAND:
            handleCommand(LOWORD(wParam));
            return 0;
        case WM_KEYDOWN:
            if (wParam == VK_SPACE && engine && (lParam & (1LL << 30)) == 0) { engine->togglePlay(); return 0; }
            if ((GetKeyState(VK_CONTROL) & 0x8000) && wParam == 'O') { openWavDialog(); return 0; }
            if ((GetKeyState(VK_CONTROL) & 0x8000) && wParam == 'S') { saveWavDialog(); return 0; }
            if ((GetKeyState(VK_CONTROL) & 0x8000) && wParam == 'T' && engine) {
                engine->trimToSelection();
                resetWaveView();
                return 0;
            }
            if ((GetKeyState(VK_CONTROL) & 0x8000) && wParam == 'Z' && engine) {
                engine->undoEdit();
                renderer.triggerUndoFlash();
                clampWaveView();
                return 0;
            }
            if (wParam == VK_DELETE && engine) {
                engine->cutSelection();
                clampWaveView();
                return 0;
            }
            if (wParam == VK_ESCAPE && engine) {
                engine->setSelection(0, 0);
                scrubbingWave = false;
                if (GetCapture() == hwnd) ReleaseCapture();
                return 0;
            }
            break;
        case WM_LBUTTONDBLCLK:
            handleDoubleClick(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
            return 0;
        case WM_LBUTTONDOWN:
            SetCapture(hwnd);
            handleMouseDown(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam), false);
            return 0;
        case WM_RBUTTONDOWN:
            handleMouseDown(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam), true);
            return 0;
        case WM_MOUSEMOVE:
            handleMouseMove(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
            return 0;
        case WM_LBUTTONUP:
            if ((draggingStripKnob >= 0 || draggingRackKnob >= 0) && ((GetKeyState(VK_MENU) & 0x8000) || (GetKeyState(VK_CONTROL) & 0x8000))) {
                if (engine) engine->getMasterBus().setEqSoloFreq(0.0);
            }
            draggingFader = false;
            scrubbingWave = false;
            draggingStripKnob = -1;
            draggingRackKnob = -1;
            ReleaseCapture();
            return 0;
        case WM_MOUSEWHEEL: {
            POINT pt{ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
            ScreenToClient(hwnd, &pt);
            handleMouseWheel(pt.x, pt.y, GET_WHEEL_DELTA_WPARAM(wParam));
            return 0;
        }
        case WM_DESTROY:
            if (engine) engine->savePresetSlot(-1);
            KillTimer(hwnd, 1);
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

void MainWindow::handleDropFiles(HDROP hDrop) {
    if (!engine) { DragFinish(hDrop); return; }
    wchar_t filePath[MAX_PATH] = {};
    if (DragQueryFileW(hDrop, 0, filePath, MAX_PATH) > 0) {
        if (!engine->loadFile(wideToUtf8(filePath))) {
            MessageBoxW(hwnd, L"Unsupported WAV format.", L"HitHand Master", MB_ICONWARNING);
        } else {
            resetWaveView();
        }
    }
    DragFinish(hDrop);
    InvalidateRect(hwnd, nullptr, FALSE);
}

void MainWindow::handleCommand(WORD cmdId) {
    if (!engine) return;
    auto& bus = engine->getMasterBus();
    auto& rack = bus.getRack();

    if (cmdId >= ID_AUDIO_ASIO_BASE) {
        engine->selectAudioDriver(static_cast<int>(cmdId - ID_AUDIO_ASIO_BASE), hwnd);
        buildMainMenu();
        DrawMenuBar(hwnd);
        return;
    }
    if (cmdId == ID_AUDIO_WIN_FALLBACK) {
        engine->selectAudioDriver(-1, hwnd);
        buildMainMenu();
        DrawMenuBar(hwnd);
        return;
    }
    if (cmdId == ID_AUDIO_PANEL) {
        engine->openAsioControlPanel();
        return;
    }
    switch (cmdId) {
        case ID_FILE_OPEN: openWavDialog(); break;
        case ID_FILE_SAVE: saveWavDialog(); break;
        case ID_FILE_TEST: engine->loadTestSignal(); resetWaveView(); break;
        case ID_FILE_EXIT: DestroyWindow(hwnd); break;
        case ID_TRANS_PLAY: engine->togglePlay(); break;
        case ID_TRANS_STOP: engine->stop(); break;
        case ID_MSTR_RESET_EQ:
            bus.getEQ().setLowShelf(85.0, 0.0);
            bus.getEQ().setMidBell(2200.0, 0.0, 1.1);
            bus.getEQ().setHighShelf(8500.0, 0.0);
            break;
        case ID_MSTR_RESET_RACK:
            for (int p = 0; p < DSP::kNumRackParams; ++p) {
                rack.setParamNormalized(p, getDefaultRackNorm(p));
            }
            rack.reset();
            break;
        case ID_MSTR_EQ_BYP: bus.getEQ().setBypass(!bus.getEQ().isBypassed()); break;
        case ID_MSTR_MONO: bus.setMono(!bus.isMono()); break;
        case ID_MSTR_DIM: bus.setDim(!bus.isDim()); break;
    }
}

void MainWindow::handleDoubleClick(int x, int y) {
    if (!engine) return;
    RECT rc{};
    GetClientRect(hwnd, &rc);
    ConsoleLayout L = renderer.computeLayout(static_cast<float>(rc.right), static_cast<float>(rc.bottom));
    float fx = static_cast<float>(x);
    float fy = static_cast<float>(y);
    if (ptInRectF(fx, fy, L.topWaveform)) {
        engine->setSelection(0, engine->getTotalFrames());
        resetWaveView();
        return;
    }
    auto& bus = engine->getMasterBus();
    auto& rack = bus.getRack();

    if (ptInRectF(fx, fy, L.knobEqLow))  { bus.getEQ().setLowShelf(85.0, 0.0); return; }
    if (ptInRectF(fx, fy, L.knobEqMid))  { bus.getEQ().setMidBell(2200.0, 0.0, 1.1); return; }
    if (ptInRectF(fx, fy, L.knobEqHigh)) { bus.getEQ().setHighShelf(8500.0, 0.0); return; }
    if (ptInRectF(fx, fy, L.faderTrack)) { bus.getFader().setVolumeDb(0.0); return; }

    for (int p = 0; p < 18; ++p) {
        if (ptInRectF(fx, fy, L.rackKnobs[p])) {
            rack.setParamNormalized(p, getDefaultRackNorm(p));
            return;
        }
    }
}

void MainWindow::handleMouseDown(int x, int y, bool rightButton) {
    if (!engine) return;
    RECT rc{};
    GetClientRect(hwnd, &rc);
    ConsoleLayout L = renderer.computeLayout(static_cast<float>(rc.right), static_cast<float>(rc.bottom));
    float fx = static_cast<float>(x);
    float fy = static_cast<float>(y);
    if (rightButton) {
        engine->setSelection(0, 0);
        if (ptInRectF(fx, fy, L.topWaveform)) return;
    }
    auto& bus = engine->getMasterBus();
    auto& rack = bus.getRack();

    if (!rightButton) {
        if (ptInRectF(fx, fy, L.toolSel))     { activeEditTool = 0; return; }
        if (ptInRectF(fx, fy, L.toolSplit))   { activeEditTool = 1; engine->splitAtPlayhead(); clampWaveView(); return; }
        if (ptInRectF(fx, fy, L.toolTrim))    { engine->trimToSelection(); resetWaveView(); return; }
        if (ptInRectF(fx, fy, L.toolFadeIn))  { engine->applyFadeIn(); return; }
        if (ptInRectF(fx, fy, L.toolFadeOut)) { engine->applyFadeOut(); return; }
        if (ptInRectF(fx, fy, L.toolUndo))    { engine->undoEdit();
                renderer.triggerUndoFlash(); clampWaveView(); return; }
        if (ptInRectF(fx, fy, L.toolSave)) {
            std::string cur = engine->getLoadedFilePath();
            if (!cur.empty()) {
                int preset = 1;
                if (cur.size() >= 4) {
                    std::string ext = cur.substr(cur.size() - 4);
                    for (auto& c : ext) c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
                    if (ext == ".mp3") preset = 3;
                }
                auto progCb = [&](float) {
                    renderer.render(*engine, activeEditTool, hoverWaveNorm, draggingRackKnob, viewStart, viewEnd);
                    UpdateWindow(hwnd);
                };
                engine->saveMasterFormatted(cur, preset, progCb);
            } else {
                saveWavDialog();
            }
            return;
        }
        if (ptInRectF(fx, fy, L.toolSaveAs))  { saveWavDialog(); return; }
    }
        for (int p = 0; p < 4; ++p) {
        if (ptInRectF(fx, fy, L.presetBtns[p])) {
            if (!rightButton) {
                engine->loadPresetSlot(p);
                engine->savePresetSlot(-1);
            }
            return;
        }
    }
    if (!rightButton && ptInRectF(fx, fy, L.presetSaveBtn)) {
        int slot = engine->getActivePresetSlot();
        if (slot < 0 || slot > 3) slot = 0;
        engine->savePresetSlot(-1);
        engine->savePresetSlot(slot);
        renderer.triggerPresetSaveFlash();
        InvalidateRect(hwnd, nullptr, FALSE);
        return;
    }
    if (!rightButton && ptInRectF(fx, fy, L.topToolbar)) {
    }

    if (!rightButton && ptInRectF(fx, fy, L.topWaveform)) {
        float wfLeft = L.topWaveform.left + 10.0f;
        float wfRight = L.topWaveform.right - 10.0f;
        float ratio = std::clamp((fx - wfLeft) / std::max(1.0f, wfRight - wfLeft), 0.0f, 1.0f);
        const double audioNorm = viewStart + ratio * (viewEnd - viewStart);
        size_t target = static_cast<size_t>(audioNorm * engine->getTotalFrames());
        engine->setPlayhead(target);
        if (activeEditTool == 1) {
            engine->setSelection(0, 0);
            engine->splitAtPlayhead();
        } else {
            scrubbingWave = true;
            selAnchorFrame = target;
            engine->setSelection(target, target);
        }
        return;
    }

    if (!rightButton && ptInRectF(fx, fy, L.btnPlay))     { engine->togglePlay(); return; }
    if (!rightButton && ptInRectF(fx, fy, L.btnStop))     { engine->stop(); return; }
    if (!rightButton && ptInRectF(fx, fy, L.btnEqBypass)) { bus.getEQ().setBypass(!bus.getEQ().isBypassed()); return; }
    if (!rightButton && ptInRectF(fx, fy, L.btnMono))     { bus.setMono(!bus.isMono()); return; }
    if (!rightButton && ptInRectF(fx, fy, L.btnDim))      { bus.setDim(!bus.isDim()); return; }
    if (!rightButton && ptInRectF(fx, fy, L.btnMr4Cal))    { bus.setMr4Cal(!bus.isMr4Cal()); return; }
    if (!rightButton && ptInRectF(fx, fy, L.btnNoisePink)) { engine->setNoiseMode(engine->getNoiseMode() == 1 ? 0 : 1); return; }
    if (!rightButton && ptInRectF(fx, fy, L.btnNoiseGrey)) { engine->setNoiseMode(engine->getNoiseMode() == 2 ? 0 : 2); return; }

    if (!rightButton) {
        D2D1_RECT_F stripEqRects[3] = { L.knobEqLow, L.knobEqMid, L.knobEqHigh };
        for (int s = 0; s < 3; ++s) {
            double fHz = getEqKnobSoloFreq(s, -1, engine);
            if (ptInRectF(fx, fy, L.stripSoloBtns[s])) {
                bus.setEqSoloFreq(std::abs(bus.getEqSoloFreq() - fHz) < 1.0 ? 0.0 : fHz);
                return;
            }
            if (ptInRectF(fx, fy, stripEqRects[s])) {
                draggingStripKnob = s;
                knobDragStartY = y;
                knobDragStartVal = (s == 0) ? bus.getEQ().getLowGain() : ((s == 1) ? bus.getEQ().getMidGain() : bus.getEQ().getHighGain());
                if ((GetKeyState(VK_MENU) & 0x8000) || (GetKeyState(VK_CONTROL) & 0x8000)) bus.setEqSoloFreq(fHz);
                return;
            }
        }
    } else {
        if (ptInRectF(fx, fy, L.knobEqLow))  { bus.getEQ().setLowShelf(85.0, 0.0); return; }
        if (ptInRectF(fx, fy, L.knobEqMid))  { bus.getEQ().setMidBell(2200.0, 0.0, 1.1); return; }
        if (ptInRectF(fx, fy, L.knobEqHigh)) { bus.getEQ().setHighShelf(8500.0, 0.0); return; }
    }

    if (ptInRectF(fx, fy, L.faderTrack)) {
        if (rightButton) bus.getFader().setVolumeDb(0.0);
        else { draggingFader = true; updateFaderFromY(fy); }
        return;
    }

    for (int m = 0; m < 4; ++m) {
        if (!rightButton && (ptInRectF(fx, fy, L.modBypassBtns[m]) || ptInRectF(fx, fy, L.patchModJacks[m]))) {
            rack.setModuleBypass(m, !rack.isModuleBypassed(m));
            return;
        }
    }

    if (!rightButton) {
        if (ptInRectF(fx, fy, L.routeToggles[0])) { rack.setRouteMsAfterEq(!rack.isRouteMsAfterEq()); return; }
        if (ptInRectF(fx, fy, L.routeToggles[1])) { rack.setRouteSatBeforeComp(!rack.isRouteSatBeforeComp()); return; }
        if (ptInRectF(fx, fy, L.routeToggles[2])) { rack.setRouteMsLimLink(!rack.isRouteMsLimLink()); return; }
    }

    for (int p = 0; p < 18; ++p) {
        double fHz = getEqKnobSoloFreq(-1, p, engine);
        if (!rightButton && fHz > 0.0) {
            if (ptInRectF(fx, fy, L.rackSoloBtns[p])) {
                bus.setEqSoloFreq(std::abs(bus.getEqSoloFreq() - fHz) < 1.0 ? 0.0 : fHz);
                return;
            }
        }
        if (ptInRectF(fx, fy, L.rackKnobs[p])) {
            if (rightButton) {
                rack.setParamNormalized(p, getDefaultRackNorm(p));
            } else {
                draggingRackKnob = p;
                knobDragStartY = y;
                knobDragStartVal = rack.getParamNormalized(p);
                if (fHz > 0.0 && ((GetKeyState(VK_MENU) & 0x8000) || (GetKeyState(VK_CONTROL) & 0x8000))) {
                    bus.setEqSoloFreq(fHz);
                }
            }
            return;
        }
    }
}

void MainWindow::handleMouseMove(int x, int y) {
    if (!engine) return;
    RECT rc{};
    GetClientRect(hwnd, &rc);
    ConsoleLayout L = renderer.computeLayout(static_cast<float>(rc.right), static_cast<float>(rc.bottom));

    if (draggingStripKnob >= 0) {
        double sens = (GetKeyState(VK_SHIFT) & 0x8000) ? 0.015 : 0.06;
        double newVal = std::clamp(knobDragStartVal + (knobDragStartY - y) * sens, -15.0, 15.0);
        auto& eq = engine->getMasterBus().getEQ();
        if (draggingStripKnob == 0) eq.setLowShelf(85.0, newVal);
        else if (draggingStripKnob == 1) eq.setMidBell(2200.0, newVal, 1.1);
        else if (draggingStripKnob == 2) eq.setHighShelf(8500.0, newVal);
        return;
    }

    if (draggingRackKnob >= 0) {
        double sens = (GetKeyState(VK_SHIFT) & 0x8000) ? 0.0015 : 0.006;
        double newNorm = std::clamp(knobDragStartVal + (knobDragStartY - y) * sens, 0.0, 1.0);
        auto& r = engine->getMasterBus().getRack();
        r.setParamNormalized(draggingRackKnob, newNorm);
        if ((draggingRackKnob == DSP::kNotchLoHz || draggingRackKnob == DSP::kNotchHiHz) && engine->getMasterBus().getEqSoloFreq() > 15.0) {
            double hz = r.getParamPlain(draggingRackKnob);
            if (hz > 20.0) engine->getMasterBus().setEqSoloFreq(hz);
        }
        return;
    }

    if (ptInRectF(static_cast<float>(x), static_cast<float>(y), L.topWaveform)) {
        float wfLeft = L.topWaveform.left + 10.0f;
        float wfRight = L.topWaveform.right - 10.0f;
        hoverWaveNorm = std::clamp((static_cast<float>(x) - wfLeft) / std::max(1.0f, wfRight - wfLeft), 0.0f, 1.0f);
    } else {
        hoverWaveNorm = -1.0f;
    }
    if (draggingFader) {
        updateFaderFromY(static_cast<float>(y));
    } else if (scrubbingWave) {
        float wfLeft = L.topWaveform.left + 10.0f;
        float wfRight = L.topWaveform.right - 10.0f;
        float ratio = std::clamp((static_cast<float>(x) - wfLeft) / std::max(1.0f, wfRight - wfLeft), 0.0f, 1.0f);
        const double audioNorm = viewStart + ratio * (viewEnd - viewStart);
        size_t cur = static_cast<size_t>(audioNorm * engine->getTotalFrames());
        engine->setSelection(selAnchorFrame, cur);
    }
}

void MainWindow::handleMouseWheel(int x, int y, short delta) {
    if (!engine) return;
    RECT rc{};
    GetClientRect(hwnd, &rc);
    ConsoleLayout L = renderer.computeLayout(static_cast<float>(rc.right), static_cast<float>(rc.bottom));
    float fx = static_cast<float>(x);
    float fy = static_cast<float>(y);
    double dir = (delta > 0) ? 1.0 : -1.0;
    if (ptInRectF(fx, fy, L.topWaveform)) {
        float wfLeft = L.topWaveform.left + 10.0f;
        float wfRight = L.topWaveform.right - 10.0f;
        double rel = std::clamp(static_cast<double>(fx - wfLeft) / std::max(1.0f, wfRight - wfLeft), 0.0, 1.0);
        double span = viewEnd - viewStart;
        if (GetKeyState(VK_SHIFT) & 0x8000) {
            double shift = -dir * span * 0.20;
            if (viewStart + shift < 0.0) shift = -viewStart;
            if (viewEnd + shift > 1.0) shift = 1.0 - viewEnd;
            viewStart += shift;
            viewEnd += shift;
        } else {
            double cursorNorm = viewStart + rel * span;
            double factor = (delta > 0) ? 0.75 : (1.0 / 0.75);
            double newSpan = std::clamp(span * factor, 1.0 / 32.0, 1.0);
            double newStart = cursorNorm - rel * newSpan;
            double newEnd = newStart + newSpan;
            if (newStart < 0.0) { newStart = 0.0; newEnd = newSpan; }
            if (newEnd > 1.0) { newEnd = 1.0; newStart = std::max(0.0, 1.0 - newSpan); }
            viewStart = newStart;
            viewEnd = newEnd;
        }
        InvalidateRect(hwnd, nullptr, FALSE);
        return;
    }
    double fine = (GetKeyState(VK_SHIFT) & 0x8000) ? 0.25 : 1.0;
    auto& bus = engine->getMasterBus();
    auto& rack = bus.getRack();

    if (ptInRectF(fx, fy, L.knobEqLow))  { bus.getEQ().setLowShelf(85.0, std::clamp(bus.getEQ().getLowGain() + dir * 0.5 * fine, -15.0, 15.0)); return; }
    if (ptInRectF(fx, fy, L.knobEqMid))  { bus.getEQ().setMidBell(2500.0, std::clamp(bus.getEQ().getMidGain() + dir * 0.5 * fine, -15.0, 15.0), 0.404); return; }
    if (ptInRectF(fx, fy, L.knobEqHigh)) { bus.getEQ().setHighShelf(8500.0, std::clamp(bus.getEQ().getHighGain() + dir * 0.5 * fine, -15.0, 15.0)); return; }

    for (int p = 0; p < 18; ++p) {
        if (ptInRectF(fx, fy, L.rackKnobs[p])) {
            rack.setParamNormalized(p, std::clamp(rack.getParamNormalized(p) + dir * 0.03 * fine, 0.0, 1.0));
            return;
        }
    }

    if (ptInRectF(fx, fy, L.leftMaster)) {
        bus.getFader().setVolumeDb(bus.getFader().getVolumeDb() + dir * 0.5 * fine);
    }
}

void MainWindow::updateFaderFromY(float y) {
    RECT rc{};
    GetClientRect(hwnd, &rc);
    ConsoleLayout L = renderer.computeLayout(static_cast<float>(rc.right), static_cast<float>(rc.bottom));
    float norm = 1.0f - std::clamp((y - L.faderTrack.top) / std::max(1.0f, L.faderTrack.bottom - L.faderTrack.top), 0.0f, 1.0f);
    engine->getMasterBus().getFader().setVolumeDb(-60.0 + norm * 66.0);
}

void MainWindow::resetWaveView() {
    viewStart = 0.0;
    viewEnd = 1.0;
}

void MainWindow::clampWaveView() {
    constexpr double minSpan = 1.0 / 32.0;
    const double span = std::clamp(viewEnd - viewStart, minSpan, 1.0);
    viewStart = std::clamp(viewStart, 0.0, 1.0 - span);
    viewEnd = viewStart + span;
}

void MainWindow::openWavDialog() {
    wchar_t fileBuf[MAX_PATH] = {};
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = hwnd;
    ofn.lpstrFilter = L"WAV Audio (*.wav)\0*.wav\0All Files (*.*)\0*.*\0";
    ofn.lpstrFile = fileBuf;
    ofn.nMaxFile = MAX_PATH;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    if (GetOpenFileNameW(&ofn) && engine) {
        if (!engine->loadFile(wideToUtf8(fileBuf))) {
            MessageBoxW(hwnd, L"Could not decode this WAV file.", L"HitHand Master", MB_ICONWARNING);
        } else {
            resetWaveView();
        }
    }
}

void MainWindow::saveWavDialog() {
    wchar_t fileBuf[MAX_PATH] = L"HitHand_Master_24bit.wav";
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = hwnd;
    ofn.lpstrFilter =
        L"WAV 24-bit / 48 kHz (*.wav)\0*.wav\0"
        L"WAV 16-bit / 44.1 kHz (*.wav)\0*.wav\0"
        L"WAV 32-bit Float / 96 kHz (*.wav)\0*.wav\0"
        L"MP3 320 kbps / 44.1 kHz (*.mp3)\0*.mp3\0";
    ofn.nFilterIndex = 1;
    ofn.lpstrFile = fileBuf;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrDefExt = L"wav";
    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
    if (GetSaveFileNameW(&ofn) && engine) {
        int preset = (ofn.nFilterIndex == 2) ? 0 : ((ofn.nFilterIndex == 3) ? 2 : ((ofn.nFilterIndex == 4) ? 3 : 1));
        std::string outPath = wideToUtf8(fileBuf);
        if (preset == 3 && outPath.size() >= 4 && outPath.substr(outPath.size() - 4) == ".wav") {
            outPath.replace(outPath.size() - 4, 4, ".mp3");
        }
        auto progCb = [&](float) {
            renderer.render(*engine, activeEditTool, hoverWaveNorm, draggingRackKnob, viewStart, viewEnd);
            UpdateWindow(hwnd);
        };
        engine->saveMasterFormatted(outPath, preset, progCb);
    }
}

}double getEqKnobSoloFreq(int stripIdx, int rackPid, Master::AudioEngine* engine = nullptr) {
    if (stripIdx == 0) return 85.0;
    if (stripIdx == 1) return 2200.0;
    if (stripIdx == 2) return 8500.0;
    if (rackPid == DSP::kEqSubDb)  return 65.0;
    if (rackPid == DSP::kEqBodyDb) return 300.0;
    if (rackPid == DSP::kEqPresDb) return 3800.0;
    if (rackPid == DSP::kEqAirDb)  return 10500.0;
    if (rackPid == DSP::kNotchLoHz) return (engine && engine->getMasterBus().getRack().getParamPlain(DSP::kNotchLoHz) > 20.0) ? engine->getMasterBus().getRack().getParamPlain(DSP::kNotchLoHz) : 120.0;
    if (rackPid == DSP::kNotchHiHz) return (engine && engine->getMasterBus().getRack().getParamPlain(DSP::kNotchHiHz) > 100.0) ? engine->getMasterBus().getRack().getParamPlain(DSP::kNotchHiHz) : 2500.0;
    return 0.0;
}
} // namespace HitHand::UI



























