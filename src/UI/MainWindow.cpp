#include "MainWindow.h"
#include <windowsx.h>
#include <commdlg.h>
#include <shlobj.h>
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
    ID_MSTR_EQ_BYP = 3002,
    ID_MSTR_MONO = 3003,
    ID_MSTR_DIM = 3004,
    ID_MSTR_VST_BYP = 3005,
    ID_SLOT_LOAD_1 = 4001,
    ID_SLOT_LOAD_2 = 4002,
    ID_SLOT_LOAD_3 = 4003,
    ID_SLOT_SET_DIR = 4010,
    ID_SLOT_RESCAN = 4011,
    ID_POPUP_BROWSE = 5001,
    ID_POPUP_UNLOAD = 5002,
    ID_POPUP_SET_DIR = 5003,
    ID_POPUP_CATALOG_BASE = 6000,
    ID_AUDIO_PANEL = 7001,
    ID_AUDIO_WIN_FALLBACK = 7002,
    ID_AUDIO_ASIO_BASE = 7100
};

bool ptInRectF(float x, float y, const D2D1_RECT_F& r) {
    return x >= r.left && x <= r.right && y >= r.top && y <= r.bottom;
}

std::string wideToUtf8(const wchar_t* wstr) {
    if (!wstr || !*wstr) return {};
    int len = WideCharToMultiByte(CP_UTF8, 0, wstr, -1, nullptr, 0, nullptr, nullptr);
    std::string out(len > 0 ? len - 1 : 0, '\0');
    if (len > 1) WideCharToMultiByte(CP_UTF8, 0, wstr, -1, out.data(), len, nullptr, nullptr);
    return out;
}

std::wstring utf8ToWide(const std::string& str) {
    if (str.empty()) return {};
    int len = MultiByteToWideChar(CP_UTF8, 0, str.c_str(), -1, nullptr, 0);
    std::wstring out(len > 0 ? len - 1 : 0, L'\0');
    if (len > 1) MultiByteToWideChar(CP_UTF8, 0, str.c_str(), -1, out.data(), len);
    return out;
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
        L"HitHand Master // 64-Bit Analog Mastering Console",
        WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
        CW_USEDEFAULT, CW_USEDEFAULT, 1220, 700,
        nullptr, nullptr, hInstance, this
    );
    if (!hwnd) return false;
    if (engine) engine->setHostWindow(hwnd);

    WNDCLASSEXW pwc{};
    pwc.cbSize = sizeof(WNDCLASSEXW);
    pwc.lpfnWndProc = DefWindowProcW;
    pwc.hInstance = hInstance;
    pwc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    pwc.hbrBackground = CreateSolidBrush(RGB(18, 26, 34));
    pwc.lpszClassName = L"HitHandPluginCanvasClass";
    RegisterClassExW(&pwc);

    pluginHostHwnd = CreateWindowExW(
        0,
        pwc.lpszClassName,
        nullptr,
        WS_CHILD | WS_CLIPCHILDREN,
        0, 0, 100, 100,
        hwnd, nullptr, hInstance, nullptr
    );

    DragAcceptFiles(hwnd, TRUE);
    buildMainMenu();
    if (!renderer.init(hwnd)) return false;
    updatePluginHostBounds();

    SetTimer(hwnd, 1, 16, nullptr);
    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);
    return true;
}

void MainWindow::updatePluginHostBounds() {
    if (!hwnd || !pluginHostHwnd) return;
    RECT rc{};
    GetClientRect(hwnd, &rc);
    ConsoleLayout L = renderer.computeLayout(static_cast<float>(rc.right), static_cast<float>(rc.bottom));
    int px = static_cast<int>(L.pluginViewArea.left) + 2;
    int py = static_cast<int>(L.pluginViewArea.top) + 2;
    int pw = std::max(10, static_cast<int>(L.pluginViewArea.right - L.pluginViewArea.left) - 4);
    int ph = std::max(10, static_cast<int>(L.pluginViewArea.bottom - L.pluginViewArea.top) - 4);
    MoveWindow(pluginHostHwnd, px, py, pw, ph, TRUE);

    if (engine) {
        auto& vst = engine->getMasterBus().getVST3();
        if (vst.getSlot(activePluginSlot).loaded && vst.getSlot(activePluginSlot).hasEditor) {
            ShowWindow(pluginHostHwnd, SW_SHOW);
            vst.resizeSlotEditor(activePluginSlot, pw, ph);
        } else {
            ShowWindow(pluginHostHwnd, SW_HIDE);
        }
    }
}

void MainWindow::switchActivePluginSlot(int slotIndex) {
    if (!engine || slotIndex < 0 || slotIndex >= 3) return;
    auto& vst = engine->getMasterBus().getVST3();
    if (activePluginSlot != slotIndex) {
        vst.detachSlotEditor(activePluginSlot);
        activePluginSlot = slotIndex;
        if (vst.getSlot(activePluginSlot).loaded) {
            vst.attachSlotEditor(activePluginSlot, pluginHostHwnd);
        }
    }
    updatePluginHostBounds();
    InvalidateRect(hwnd, nullptr, FALSE);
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
    AppendMenuW(hMaster, MF_STRING, ID_MSTR_RESET_EQ, L"&Reset 3-Band EQ");
    AppendMenuW(hMaster, MF_STRING, ID_MSTR_EQ_BYP, L"Toggle &EQ Bypass");
    AppendMenuW(hMaster, MF_STRING, ID_MSTR_MONO, L"Toggle &MONO (-3 dB)");
    AppendMenuW(hMaster, MF_STRING, ID_MSTR_DIM, L"Toggle &DIM (-20 dB)");
    AppendMenuW(hMaster, MF_STRING, ID_MSTR_VST_BYP, L"Toggle &All VST3 Bypass");
    AppendMenuW(hMenuBar, MF_POPUP, reinterpret_cast<UINT_PTR>(hMaster), L"&Master");

    HMENU hSlots = CreatePopupMenu();
    AppendMenuW(hSlots, MF_STRING, ID_SLOT_LOAD_1, L"Load VST3 &Slot 1...");
    AppendMenuW(hSlots, MF_STRING, ID_SLOT_LOAD_2, L"Load VST3 &Slot 2...");
    AppendMenuW(hSlots, MF_STRING, ID_SLOT_LOAD_3, L"Load VST3 &Slot 3...");
    AppendMenuW(hSlots, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(hSlots, MF_STRING, ID_SLOT_SET_DIR, L"Set Custom VST3 &Folder...");
    AppendMenuW(hSlots, MF_STRING, ID_SLOT_RESCAN, L"&Rescan VST3 Plugins");
    AppendMenuW(hMenuBar, MF_POPUP, reinterpret_cast<UINT_PTR>(hSlots), L"&Slots");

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
        case WM_SIZE:
            renderer.resize(LOWORD(lParam), HIWORD(lParam));
            updatePluginHostBounds();
            return 0;
        case WM_TIMER:
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        case WM_PAINT: {
            PAINTSTRUCT ps{};
            BeginPaint(hwnd, &ps);
            if (engine) renderer.render(*engine, activePluginSlot, activeEditTool);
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
            if (wParam == VK_SPACE && engine) { engine->togglePlay(); return 0; }
            if ((GetKeyState(VK_CONTROL) & 0x8000) && wParam == 'O') { openWavDialog(); return 0; }
            if ((GetKeyState(VK_CONTROL) & 0x8000) && wParam == 'S') { saveWavDialog(); return 0; }
            if ((GetKeyState(VK_CONTROL) & 0x8000) && wParam == 'Z' && engine) { engine->undoEdit(); return 0; }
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
            draggingFader = false;
            scrubbingWave = false;
            draggingKnob = -1;
            ReleaseCapture();
            return 0;
        case WM_MOUSEWHEEL: {
            POINT pt{ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
            ScreenToClient(hwnd, &pt);
            handleMouseWheel(pt.x, pt.y, GET_WHEEL_DELTA_WPARAM(wParam));
            return 0;
        }
        case WM_DESTROY:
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
        fs::path p(filePath);
        std::string ext = p.extension().string();
        std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);
        if (ext == ".wav") {
            if (!engine->loadFile(wideToUtf8(filePath))) {
                MessageBoxW(hwnd, L"Unsupported WAV format.", L"HitHand Master", MB_ICONWARNING);
            }
        } else if (ext == ".vst3") {
            auto& vst = engine->getMasterBus().getVST3();
            vst.detachSlotEditor(activePluginSlot);
            vst.loadPlugin(activePluginSlot, wideToUtf8(filePath), pluginHostHwnd);
            updatePluginHostBounds();
        }
    }
    DragFinish(hDrop);
    InvalidateRect(hwnd, nullptr, FALSE);
}

void MainWindow::handleCommand(WORD cmdId) {
    if (!engine) return;
    auto& bus = engine->getMasterBus();
    auto& vst = bus.getVST3();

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
    if (cmdId >= ID_POPUP_CATALOG_BASE) {
        size_t idx = cmdId - ID_POPUP_CATALOG_BASE;
        const auto& cat = vst.getDiscoveredPlugins();
        if (idx < cat.size()) {
            vst.detachSlotEditor(activePluginSlot);
            activePluginSlot = static_cast<int>(activePopupSlot);
            vst.loadPlugin(activePopupSlot, cat[idx].path, pluginHostHwnd);
            updatePluginHostBounds();
        }
        return;
    }
    switch (cmdId) {
        case ID_FILE_OPEN: openWavDialog(); break;
        case ID_FILE_SAVE: saveWavDialog(); break;
        case ID_FILE_TEST: engine->loadTestSignal(); break;
        case ID_FILE_EXIT: DestroyWindow(hwnd); break;
        case ID_TRANS_PLAY: engine->togglePlay(); break;
        case ID_TRANS_STOP: engine->stop(); break;
        case ID_MSTR_RESET_EQ:
            bus.getEQ().setLowShelf(40.0, 0.0);
            bus.getEQ().setMidBell(2500.0, 0.0, 0.404);
            bus.getEQ().setHighShelf(14000.0, 0.0);
            break;
        case ID_MSTR_EQ_BYP: bus.getEQ().setBypass(!bus.getEQ().isBypassed()); break;
        case ID_MSTR_MONO: bus.setMono(!bus.isMono()); break;
        case ID_MSTR_DIM: bus.setDim(!bus.isDim()); break;
        case ID_MSTR_VST_BYP: vst.setGlobalBypass(!vst.isGlobalBypassed()); break;
        case ID_SLOT_LOAD_1: openVstDialog(0); break;
        case ID_SLOT_LOAD_2: openVstDialog(1); break;
        case ID_SLOT_LOAD_3: openVstDialog(2); break;
        case ID_SLOT_SET_DIR: selectCustomVstFolder(); break;
        case ID_SLOT_RESCAN: vst.rescanPlugins(); break;
        case ID_POPUP_BROWSE: openVstDialog(activePopupSlot); break;
        case ID_POPUP_UNLOAD:
            vst.unloadPlugin(activePopupSlot);
            updatePluginHostBounds();
            break;
        case ID_POPUP_SET_DIR: selectCustomVstFolder(); break;
    }
}

void MainWindow::showSlotPopupMenu(size_t slotIndex, int screenX, int screenY) {
    if (!engine) return;
    activePopupSlot = slotIndex;
    HMENU hPop = CreatePopupMenu();
    const auto& cat = engine->getMasterBus().getVST3().getDiscoveredPlugins();

    if (cat.empty()) {
        AppendMenuW(hPop, MF_STRING | MF_GRAYED, 0, L"(No VST3 plugins cached - set folder below)");
    } else {
        size_t limit = std::min<size_t>(cat.size(), 45);
        for (size_t i = 0; i < limit; ++i) {
            std::wstring wname = utf8ToWide(cat[i].name);
            AppendMenuW(hPop, MF_STRING, ID_POPUP_CATALOG_BASE + static_cast<WORD>(i), wname.c_str());
        }
    }
    AppendMenuW(hPop, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(hPop, MF_STRING, ID_POPUP_BROWSE, L"Browse .vst3 File...");
    AppendMenuW(hPop, MF_STRING, ID_POPUP_SET_DIR, L"Set Permanent VST3 Folder...");
    if (engine->getMasterBus().getVST3().getSlot(slotIndex).loaded) {
        AppendMenuW(hPop, MF_STRING, ID_POPUP_UNLOAD, L"Unload Slot");
    }

    TrackPopupMenu(hPop, TPM_LEFTALIGN | TPM_TOPALIGN, screenX, screenY, 0, hwnd, nullptr);
    DestroyMenu(hPop);
}

void MainWindow::selectCustomVstFolder() {
    if (!engine) return;
    BROWSEINFOW bi{};
    bi.hwndOwner = hwnd;
    bi.lpszTitle = L"Select Permanent VST3 Plugins Directory";
    bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
    PIDLIST_ABSOLUTE pidl = SHBrowseForFolderW(&bi);
    if (pidl) {
        wchar_t pathBuf[MAX_PATH] = {};
        if (SHGetPathFromIDListW(pidl, pathBuf)) {
            engine->getMasterBus().getVST3().setCustomSearchDir(wideToUtf8(pathBuf));
        }
        CoTaskMemFree(pidl);
    }
}

void MainWindow::handleDoubleClick(int x, int y) {
    if (!engine) return;
    RECT rc{};
    GetClientRect(hwnd, &rc);
    ConsoleLayout L = renderer.computeLayout(static_cast<float>(rc.right), static_cast<float>(rc.bottom));
    float fx = static_cast<float>(x);
    float fy = static_cast<float>(y);
    auto& bus = engine->getMasterBus();

    if (ptInRectF(fx, fy, L.knobEqLow))  { bus.getEQ().setLowShelf(40.0, 0.0); return; }
    if (ptInRectF(fx, fy, L.knobEqMid))  { bus.getEQ().setMidBell(2500.0, 0.0, 0.404); return; }
    if (ptInRectF(fx, fy, L.knobEqHigh)) { bus.getEQ().setHighShelf(14000.0, 0.0); return; }
    if (ptInRectF(fx, fy, L.faderTrack)) { bus.getFader().setVolumeDb(0.0); return; }
}

void MainWindow::handleMouseDown(int x, int y, bool rightButton) {
    if (!engine) return;
    RECT rc{};
    GetClientRect(hwnd, &rc);
    ConsoleLayout L = renderer.computeLayout(static_cast<float>(rc.right), static_cast<float>(rc.bottom));
    float fx = static_cast<float>(x);
    float fy = static_cast<float>(y);
    auto& bus = engine->getMasterBus();
    auto& vst = bus.getVST3();

    if (!rightButton) {
        if (ptInRectF(fx, fy, L.toolSel))     { activeEditTool = 0; return; }
        if (ptInRectF(fx, fy, L.toolSplit))   { activeEditTool = 1; engine->splitAtPlayhead(); return; }
        if (ptInRectF(fx, fy, L.toolTrim))    { engine->trimToSelection(); return; }
        if (ptInRectF(fx, fy, L.toolFadeIn))  { engine->applyFadeIn(); return; }
        if (ptInRectF(fx, fy, L.toolFadeOut)) { engine->applyFadeOut(); return; }
        if (ptInRectF(fx, fy, L.toolUndo))    { engine->undoEdit(); return; }
    }

    if (!rightButton && ptInRectF(fx, fy, L.topWaveform)) {
        float wfLeft = L.topWaveform.left + 10.0f;
        float wfRight = L.topWaveform.right - 10.0f;
        float ratio = std::clamp((fx - wfLeft) / std::max(1.0f, wfRight - wfLeft), 0.0f, 1.0f);
        size_t target = static_cast<size_t>(ratio * engine->getTotalFrames());
        engine->setPlayhead(target);
        if (activeEditTool == 1) {
            engine->splitAtPlayhead();
        } else {
            scrubbingWave = true;
            selAnchorFrame = target;
            engine->setSelection(target, target);
        }
        return;
    }

    if (!rightButton && ptInRectF(fx, fy, L.btnPlay)) { engine->togglePlay(); return; }
    if (!rightButton && ptInRectF(fx, fy, L.btnStop)) { engine->stop(); return; }
    if (!rightButton && ptInRectF(fx, fy, L.btnEqBypass)) { bus.getEQ().setBypass(!bus.getEQ().isBypassed()); return; }
    if (!rightButton && ptInRectF(fx, fy, L.btnMono)) { bus.setMono(!bus.isMono()); return; }
    if (!rightButton && ptInRectF(fx, fy, L.btnDim)) { bus.setDim(!bus.isDim()); return; }

    if (!rightButton) {
        if (ptInRectF(fx, fy, L.knobEqLow))  { draggingKnob = 0; knobDragStartY = y; knobDragStartVal = bus.getEQ().getLowGain(); return; }
        if (ptInRectF(fx, fy, L.knobEqMid))  { draggingKnob = 1; knobDragStartY = y; knobDragStartVal = bus.getEQ().getMidGain(); return; }
        if (ptInRectF(fx, fy, L.knobEqHigh)) { draggingKnob = 2; knobDragStartY = y; knobDragStartVal = bus.getEQ().getHighGain(); return; }
    } else {
        if (ptInRectF(fx, fy, L.knobEqLow))  { bus.getEQ().setLowShelf(40.0, 0.0); return; }
        if (ptInRectF(fx, fy, L.knobEqMid))  { bus.getEQ().setMidBell(2500.0, 0.0, 0.404); return; }
        if (ptInRectF(fx, fy, L.knobEqHigh)) { bus.getEQ().setHighShelf(14000.0, 0.0); return; }
    }

    D2D1_RECT_F faderHit = D2D1::RectF(L.faderTrack.left - 16.0f, L.faderTrack.top - 14.0f, L.faderTrack.right + 16.0f, L.faderTrack.bottom + 14.0f);
    if (ptInRectF(fx, fy, faderHit)) {
        if (rightButton) bus.getFader().setVolumeDb(0.0);
        else { draggingFader = true; updateFaderFromY(fy); }
        return;
    }

    if (!rightButton && ptInRectF(fx, fy, L.vstActiveBypass)) {
        vst.setBypass(activePluginSlot, !vst.isBypassed(activePluginSlot));
        return;
    }

    for (int i = 0; i < 3; ++i) {
        if (ptInRectF(fx, fy, L.vstTabButtons[i])) {
            if (rightButton || !vst.getSlot(i).loaded) {
                switchActivePluginSlot(i);
                POINT pt{ x, y };
                ClientToScreen(hwnd, &pt);
                showSlotPopupMenu(i, pt.x, pt.y);
            } else {
                switchActivePluginSlot(i);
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

    if (draggingKnob >= 0) {
        double sens = (GetKeyState(VK_SHIFT) & 0x8000) ? 0.015 : 0.06;
        double newVal = std::clamp(knobDragStartVal + (knobDragStartY - y) * sens, -6.0, 6.0);
        auto& eq = engine->getMasterBus().getEQ();
        if (draggingKnob == 0) eq.setLowShelf(40.0, newVal);
        else if (draggingKnob == 1) eq.setMidBell(2500.0, newVal, 0.404);
        else if (draggingKnob == 2) eq.setHighShelf(14000.0, newVal);
        return;
    }

    if (draggingFader) {
        updateFaderFromY(static_cast<float>(y));
    } else if (scrubbingWave) {
        float wfLeft = L.topWaveform.left + 10.0f;
        float wfRight = L.topWaveform.right - 10.0f;
        float ratio = std::clamp((static_cast<float>(x) - wfLeft) / std::max(1.0f, wfRight - wfLeft), 0.0f, 1.0f);
        size_t cur = static_cast<size_t>(ratio * engine->getTotalFrames());
        if (GetKeyState(VK_SHIFT) & 0x8000) {
            engine->setSelection(selAnchorFrame, cur);
        } else {
            engine->setPlayhead(cur);
        }
    }
}

void MainWindow::handleMouseWheel(int x, int y, short delta) {
    if (!engine) return;
    RECT rc{};
    GetClientRect(hwnd, &rc);
    ConsoleLayout L = renderer.computeLayout(static_cast<float>(rc.right), static_cast<float>(rc.bottom));
    float fx = static_cast<float>(x);
    float fy = static_cast<float>(y);
    double step = (GetKeyState(VK_SHIFT) & 0x8000) ? 0.1 : 0.5;
    double dir = (delta > 0) ? step : -step;
    auto& bus = engine->getMasterBus();

    if (ptInRectF(fx, fy, L.knobEqLow))  bus.getEQ().setLowShelf(40.0, std::clamp(bus.getEQ().getLowGain() + dir, -6.0, 6.0));
    else if (ptInRectF(fx, fy, L.knobEqMid))  bus.getEQ().setMidBell(2500.0, std::clamp(bus.getEQ().getMidGain() + dir, -6.0, 6.0), 0.8);
    else if (ptInRectF(fx, fy, L.knobEqHigh)) bus.getEQ().setHighShelf(14000.0, std::clamp(bus.getEQ().getHighGain() + dir, -6.0, 6.0));
    else if (ptInRectF(fx, fy, L.leftMaster)) bus.getFader().setVolumeDb(bus.getFader().getVolumeDb() + dir);
}

void MainWindow::updateFaderFromY(float y) {
    RECT rc{};
    GetClientRect(hwnd, &rc);
    ConsoleLayout L = renderer.computeLayout(static_cast<float>(rc.right), static_cast<float>(rc.bottom));
    float norm = 1.0f - std::clamp((y - L.faderTrack.top) / std::max(1.0f, L.faderTrack.bottom - L.faderTrack.top), 0.0f, 1.0f);
    engine->getMasterBus().getFader().setVolumeDb(-60.0 + norm * 66.0);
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
        }
    }
}

void MainWindow::saveWavDialog() {
    wchar_t fileBuf[MAX_PATH] = L"HitHand_Master_24bit.wav";
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = hwnd;
    ofn.lpstrFilter = L"24-Bit WAV Audio (*.wav)\0*.wav\0";
    ofn.lpstrFile = fileBuf;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrDefExt = L"wav";
    ofn.Flags = OFN_OVERWRITEPROMPT;
    if (GetSaveFileNameW(&ofn) && engine) {
        engine->saveMasterFile(wideToUtf8(fileBuf));
    }
}

void MainWindow::openVstDialog(size_t slotIndex) {
    wchar_t fileBuf[MAX_PATH] = {};
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = hwnd;
    ofn.lpstrFilter = L"VST3 Plugins (*.vst3)\0*.vst3\0All Files (*.*)\0*.*\0";
    ofn.lpstrFile = fileBuf;
    ofn.nMaxFile = MAX_PATH;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    if (GetOpenFileNameW(&ofn) && engine) {
        auto& vst = engine->getMasterBus().getVST3();
        vst.detachSlotEditor(activePluginSlot);
        activePluginSlot = static_cast<int>(slotIndex);
        vst.loadPlugin(slotIndex, wideToUtf8(fileBuf), pluginHostHwnd);
        updatePluginHostBounds();
    }
}

}} // namespace HitHand::UI

