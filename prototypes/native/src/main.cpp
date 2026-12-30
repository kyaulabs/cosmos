#include "previews.hpp"

static void writePreview(IWICImagingFactory *wic, IWICBitmap *bitmap, const wchar_t *filename);

static void previewTrayCard(const TraySummary &summary) {
    TrayCard card;
    auto image = renderTrayCard(card, summary, 192);
    writePreview(card.wic.Get(), image.Get(), L"preview/tray-card.png");
}

void App::preview(const wchar_t *filename, int width, int height) {
    if (storage.blocked || !storage.file.empty())
        throw profile::Invalid{};
    capture = true;
    drop();
    W = float(width);
    H = float(height);
    ComPtr<IWICBitmap> bitmap;
    require(wic->CreateBitmap(width, height, GUID_WICPixelFormat32bppPBGRA, WICBitmapCacheOnLoad, &bitmap));
    auto props = RenderTargetProperties(
        D2D1_RENDER_TARGET_TYPE_SOFTWARE,
        PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96, 96);
    require(d2->CreateWicBitmapRenderTarget(bitmap.Get(), props, &rt));
    bind();
    rt->BeginDraw();
    render();
    require(rt->EndDraw());
    writePreview(wic.Get(), bitmap.Get(), filename);
}
static void writePreview(IWICImagingFactory *wic, IWICBitmap *bitmap, const wchar_t *filename) {
    UINT width, height;
    require(bitmap->GetSize(&width, &height));
    ComPtr<IWICStream> stream;
    require(wic->CreateStream(&stream));
    require(stream->InitializeFromFilename(filename, GENERIC_WRITE));
    ComPtr<IWICBitmapEncoder> enc;
    require(wic->CreateEncoder(GUID_ContainerFormatPng, nullptr, &enc));
    require(enc->Initialize(stream.Get(), WICBitmapEncoderNoCache));
    ComPtr<IWICBitmapFrameEncode> frame;
    require(enc->CreateNewFrame(&frame, nullptr));
    require(frame->Initialize(nullptr));
    require(frame->SetSize(width, height));
    auto format = GUID_WICPixelFormat32bppBGRA;
    require(frame->SetPixelFormat(&format));
    require(frame->WriteSource(bitmap, nullptr));
    require(frame->Commit());
    require(enc->Commit());
}
void App::paint() {
    RECT r;
    GetClientRect(window, &r);
    if (!r.right || !r.bottom)
        return;
    auto size = SizeU(r.right, r.bottom);
    float scale = min({GetDpiForWindow(window) / 96.f, r.right / 1130.f, r.bottom / 720.f});
    if (!font || zoom != scale) {
        if (font) {
            for (auto &in : inputs)
                if (in.h)
                    SendMessageW(in.h, WM_SETFONT, 0, 0);
            DeleteObject(font);
        }
        font = CreateFontW(-int(roundf(14 * scale)), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                           DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                           DEFAULT_PITCH, uiFamily);
    }
    zoom = scale;
    W = r.right / zoom;
    H = r.bottom / zoom;
    if (!screen) {
        require(d2->CreateHwndRenderTarget(RenderTargetProperties(),
                                           HwndRenderTargetProperties(window, size), &screen));
        rt = screen;
        bind();
    } else {
        auto old = screen->GetPixelSize();
        if (old.width != size.width || old.height != size.height)
            screen->Resize(size);
    }
    rt->SetDpi(96 * zoom, 96 * zoom);
    rt->BeginDraw();
    render();
    if (rt->EndDraw() == D2DERR_RECREATE_TARGET) {
        drop();
        screen.Reset();
        repaint();
    }
}
void App::key(WPARAM code) {
    if (code == VK_ESCAPE) {
        if (menu)
            menu = false;
        else if (overlay != Closed)
            close();
        else if (reportId)
            showReport(0);
        else if (!inputs[0].value.empty())
            setInput(0, L"");
        else
            SetFocus(window);
    } else if (code == VK_TAB) {
        if (hits.empty())
            return;
        for (int i = 0; i < int(hits.size()); i++)
            if (hits[i].edit && hits[i].edit == GetFocus())
                focus = i;
        if (GetFocus() != window)
            SetFocus(window);
        int step = GetKeyState(VK_SHIFT) < 0 ? -1 : 1;
        int len = int(hits.size());
        focus = (len + focus + step) % len;
        keyboard = true;
        if (hits[focus].edit)
            invoke(focus);
    } else if (code == VK_RETURN || code == VK_SPACE) {
        if (keyboard && focus >= 0)
            invoke(focus);
        else if (code == VK_RETURN) {
            if (overlay == ServerForm)
                saveHost();
            else if (overlay == GroupForm)
                saveGroup();
            else if (overlay == ProfileForm)
                saveProfile();
            else if (overlay == ReportPolicy)
                applyPolicy();
            else if (overlay == InventoryTransfer)
                transferServers();
            else if (overlay == SharingOptions)
                saveSharing();
            else if (overlay == Closed && page == Preferences)
                checkPath(true);
        }
    } else if (overlay == Closed && code == 'F' && GetKeyState(VK_CONTROL) < 0 && page != Preferences &&
        (page != Security || (reportId && (reportTab == 0 || reportTab == 2)))) {
        auto hwnd = inputs[0].h;
        ShowWindow(hwnd, SW_SHOWNOACTIVATE);
        SetFocus(hwnd);
        SendMessageW(hwnd, EM_SETSEL, 0, -1);
    } else if (overlay == Closed && code == 'N' && GetKeyState(VK_CONTROL) < 0)
        hostForm();
    else if (overlay == Closed && code == VK_F5)
        page == Security ? checkSecurity() : refresh();
    else if (code == VK_DOWN || code == VK_UP || code == VK_NEXT || code == VK_PRIOR || code == VK_HOME ||
             code == VK_END) {
        int &pos = detailScrolling() ? detailScroll : scroll;
        pos += code == VK_DOWN    ? 1
               : code == VK_UP    ? -1
               : code == VK_NEXT  ? 7
               : code == VK_PRIOR ? -7
               : code == VK_HOME  ? -100000
                                  : 100000;
    }
    repaint();
}
static RECT initialBounds(const profile::WindowState &saved, RECT work, int dpi) {
    int availableW = work.right - work.left, availableH = work.bottom - work.top;
    int w = saved.width ? MulDiv(saved.width, dpi, saved.dpi) : min(availableW - 30, MulDiv(1440, dpi, 96));
    int h = saved.height ? MulDiv(saved.height, dpi, saved.dpi) : min(availableH - 28, MulDiv(920, dpi, 96));
    w = min(availableW, max(940, w));
    h = min(availableH, max(600, h));
    int x = work.left + (availableW - w) / 2, y = work.top + (availableH - h) / 2;
    return {x, y, x + w, y + h};
}

static LRESULT CALLBACK windowProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    auto *self = reinterpret_cast<App *>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (msg == WM_NCCREATE) {
        self = static_cast<App *>(reinterpret_cast<CREATESTRUCTW *>(lp)->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, LONG_PTR(self));
        self->window = hwnd;
    }
    if (!self)
        return DefWindowProcW(hwnd, msg, wp, lp);
    auto &a = *self;
    if (msg == a.tray.recreated && msg != 0) {
        a.tray.hover.close();
        a.tray.installed = false;
        a.tray.sync(a.traySummary(), true);
        return 0;
    }
    switch (msg) {
    case WM_ENTERIDLE:
        if (wp == MSGF_MENU && a.tray.activeMenu)
            a.tray.activeMenu->roundFrame(HWND(lp));
        break;
    case WM_MEASUREITEM:
        if (!wp && lp && a.tray.activeMenu &&
            a.tray.activeMenu->measure(*reinterpret_cast<MEASUREITEMSTRUCT *>(lp)))
            return TRUE;
        break;
    case WM_DRAWITEM:
        if (!wp && lp && a.tray.activeMenu &&
            a.tray.activeMenu->draw(*reinterpret_cast<DRAWITEMSTRUCT *>(lp)))
            return TRUE;
        break;
    case Tray::restore:
        a.reveal();
        return 0;
    case Tray::event: {
        auto action = LOWORD(lp);
        if (action == NIN_POPUPOPEN) {
            a.tray.hover.open(hwnd, {GET_X_LPARAM(wp), GET_Y_LPARAM(wp)},
                              a.traySummary());
            return 0;
        }
        if (action == NIN_POPUPCLOSE || action == WM_CONTEXTMENU || action == NIN_SELECT ||
            action == NIN_KEYSELECT || action == NIN_BALLOONUSERCLICK)
            a.tray.hover.close();
        if (action == NIN_SELECT || action == NIN_KEYSELECT) {
            if (a.tray.installed && IsWindowVisible(hwnd) && !IsIconic(hwnd))
                a.hideToTray();
            else
                a.reveal();
        } else if (action == NIN_BALLOONUSERCLICK)
            a.reveal();
        if (action == WM_CONTEXTMENU) {
            POINT pt{GET_X_LPARAM(wp), GET_Y_LPARAM(wp)};
            if (pt.x == -1 && pt.y == -1)
                GetCursorPos(&pt);
            int choice = a.tray.menu(pt, a.fleet().canRefresh() && !a.verifying);
            if (choice == 1)
                a.reveal();
            if (choice == 2)
                a.refresh();
            if (choice == 3)
                a.toggleAlerts();
            if (choice == 4)
                a.tray.test();
            if (choice == 5)
                DestroyWindow(hwnd);
        }
        return 0;
    }
    case WM_CLOSE:
        if (a.tray.installed)
            a.hideToTray();
        else
            DestroyWindow(hwnd);
        return 0;
    case WM_SYSCOMMAND:
        if ((wp & 0xfff0) == SC_MINIMIZE && a.tray.installed) {
            a.hideToTray();
            return 0;
        }
        break;
    case WM_ENDSESSION:
        if (wp)
            DestroyWindow(hwnd);
        return 0;
    case WM_NCCALCSIZE:
        if (wp && IsZoomed(hwnd)) {
            MONITORINFO m = {sizeof(m)};
            GetMonitorInfoW(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST), &m);
            reinterpret_cast<NCCALCSIZE_PARAMS *>(lp)->rgrc[0] = m.rcWork;
        }
        return 0;
    case WM_GETMINMAXINFO: {
        auto m = reinterpret_cast<MINMAXINFO *>(lp);
        m->ptMinTrackSize = {940, 600};
        return 0;
    }
    case WM_NCHITTEST: {
        POINT p{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
        ScreenToClient(hwnd, &p);
        RECT r;
        GetClientRect(hwnd, &r);
        if (!IsZoomed(hwnd)) {
            bool l = p.x < 6, t = p.y < 6, b = p.y >= r.bottom - 6, right = p.x >= r.right - 6;
            if (t)
                return l ? HTTOPLEFT : right ? HTTOPRIGHT : HTTOP;
            if (b)
                return l ? HTBOTTOMLEFT : right ? HTBOTTOMRIGHT : HTBOTTOM;
            if (l || right)
                return l ? HTLEFT : HTRIGHT;
        }
        if (p.y < 37 * a.zoom && p.x < r.right - 138 * a.zoom && a.overlay == Closed)
            return HTCAPTION;
        return HTCLIENT;
    }
    case WM_DPICHANGED: {
        auto r = reinterpret_cast<RECT *>(lp);
        SetWindowPos(hwnd, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER);
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;
    case WM_EXITSIZEMOVE:
        a.flushWindow();
        break;
    case WM_SIZE:
        if (wp == SIZE_RESTORED && IsWindowVisible(hwnd) && !IsIconic(hwnd) && !IsZoomed(hwnd))
            a.rememberSize(LOWORD(lp), HIWORD(lp), GetDpiForWindow(hwnd));
        a.repaint();
        return 0;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        BeginPaint(hwnd, &ps);
        try {
            a.paint();
        } catch (...) {
            EndPaint(hwnd, &ps);
            MessageBoxW(hwnd, L"Direct2D could not render this window.", L"COSMOS", MB_ICONERROR);
            PostQuitMessage(2);
            return 0;
        }
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_CTLCOLOREDIT:
        SetBkColor(HDC(wp), RGB(16, 19, 31));
        SetTextColor(HDC(wp), RGB(242, 244, 252));
        return LRESULT(a.editBrush);
    case WM_COMMAND: {
        int i = LOWORD(wp) - 500;
        if (i < 0 || i >= int(a.inputs.size()))
            break;
        if (HIWORD(wp) == EN_CHANGE) {
            auto h = HWND(lp);
            wstring value(GetWindowTextLengthW(h) + 1, 0);
            value.resize(GetWindowTextW(h, value.data(), int(value.size())));
            a.inputs[i].value = value;
            if (i >= 10 && !value.empty())
                transfer::clear(value.data(), value.size() * sizeof(wchar_t));
            if (!i)
                a.scroll = 0;
            if (i == 6)
                a.pathInfo.clear();
            a.problem.clear();
        }
        if (HIWORD(wp) == EN_SETFOCUS) {
            a.keyboard = false;
            a.menu = false;
        }
        a.repaint();
        return 0;
    }
    case WM_TIMER:
        a.tray.hover.checkPointer();
        a.update();
        if (!a.tray.installed && a.windowState.hidden)
            a.reveal();
        return 0;
    case WM_MOUSEMOVE: {
        a.px = GET_X_LPARAM(lp) / a.zoom;
        a.py = GET_Y_LPARAM(lp) / a.zoom;
        TRACKMOUSEEVENT tracking = {sizeof(tracking), TME_LEAVE, hwnd, 0};
        TrackMouseEvent(&tracking);
        SetCursor(LoadCursorW(nullptr, a.locate(a.px, a.py) >= 0 ? IDC_HAND : IDC_ARROW));
        a.repaint();
        return 0;
    }
    case WM_MOUSELEAVE:
        a.px = a.py = -10;
        a.repaint();
        return 0;
    case WM_LBUTTONDOWN:
        a.keyboard = false;
        a.focus = -1;
        SetFocus(hwnd);
        SetCapture(hwnd);
        a.pressed = a.locate(GET_X_LPARAM(lp) / a.zoom, GET_Y_LPARAM(lp) / a.zoom);
        a.repaint();
        return 0;
    case WM_LBUTTONUP: {
        ReleaseCapture();
        int n = a.locate(GET_X_LPARAM(lp) / a.zoom, GET_Y_LPARAM(lp) / a.zoom);
        if (n == a.pressed && n >= 0) {
            bool open = a.menu;
            a.invoke(n);
            if (open)
                a.menu = false;
        } else
            a.menu = false;
        a.pressed = -1;
        a.repaint();
        return 0;
    }
    case WM_MOUSEWHEEL: {
        int steps = GET_WHEEL_DELTA_WPARAM(wp) / 120;
        if (a.detailScrolling())
            a.detailScroll -= steps * 3;
        else if (a.overlay == Closed)
            a.scroll -= steps * 3;
        a.repaint();
        return 0;
    }
    case WM_DESTROY:
        KillTimer(hwnd, 1);
        a.flushWindow();
        a.tray.remove();
        a.abandon();
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}
int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR command, int show) {
    if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED)))
        return 1;
    int result = 0;
    try {
        App app;
        app.init();
        if (wstring(command) == L"--preview") {
            previews(app);
        } else {
            monitor::Handle single(CreateMutexW(nullptr, FALSE, L"Local\\CosmosMonitor.9ED64A82"));
            if (single.h && GetLastError() == ERROR_ALREADY_EXISTS) {
                for (int i = 0; i < 25; i++) {
                    if (HWND previous = FindWindowW(L"CosmosMonitor", L"COSMOS")) {
                        DWORD pid = 0;
                        GetWindowThreadProcessId(previous, &pid);
                        AllowSetForegroundWindow(pid);
                        PostMessageW(previous, Tray::restore, 0, 0);
                        return 0;
                    }
                    Sleep(40);
                }
                return 1;
            }
            app.copyInvitation = [&app](const wstring &code) {
                size_t size = (code.size()+1) * sizeof(wchar_t);
                auto memory = GlobalAlloc(GMEM_MOVEABLE, size);
                if (!memory)
                    return false;
                void *target = GlobalLock(memory);
                if (target) {
                    memcpy(target,code.c_str(),size);
                    GlobalUnlock(memory);
                }
                bool ok = false;
                if (target && OpenClipboard(app.window)) {
                    ok = EmptyClipboard() && SetClipboardData(CF_UNICODETEXT,memory);
                    CloseClipboard();
                }
                if (!ok)
                    GlobalFree(memory);
                return ok;
            };
            if (!app.openProfile(profile::directory()))
                MessageBoxW(nullptr,
                            L"COSMOS could not open %LOCALAPPDATA%\\COSMOS\\profile.cosmos.\n"
                            L"Your existing file will be left intact. This session starts in Demo "
                            L"and changes will not be saved.",
                            L"COSMOS", MB_OK | MB_ICONWARNING);
            WNDCLASSEXW c = {sizeof(c)};
            c.hInstance = instance;
            c.lpfnWndProc = windowProc;
            c.lpszClassName = L"CosmosMonitor";
            c.hIcon = LoadIconW(instance, MAKEINTRESOURCE(1));
            c.hIconSm = c.hIcon;
            c.hCursor = LoadCursorW(nullptr, IDC_ARROW);
            if (!RegisterClassExW(&c))
                return 2;
            RECT work{0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)};
            SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
            auto r = initialBounds(app.windowState, work, GetDpiForSystem());
            auto hwnd =
                CreateWindowExW(0, c.lpszClassName, L"COSMOS", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                                r.left, r.top, r.right - r.left, r.bottom - r.top, nullptr, nullptr, instance, &app);
            if (!hwnd)
                return 3;
            app.tray.owner = hwnd;
            app.tray.sync(app.traySummary(), true);
            BOOL dark = TRUE;
            DwmSetWindowAttribute(hwnd, 20, &dark, sizeof(dark));
            SetWindowPos(hwnd, nullptr, 0, 0, 0, 0,
                         SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
            if (!app.windowState.hidden || !app.tray.installed) {
                ShowWindow(hwnd, show);
                app.rememberHidden(false);
                UpdateWindow(hwnd);
            }
            SetTimer(hwnd, 1, 100, nullptr);
            MSG m;
            while (GetMessageW(&m, nullptr, 0, 0) > 0) {
                auto k = m.wParam;
                if (m.message == WM_KEYDOWN && m.hwnd != hwnd && k == 'A' && GetKeyState(VK_CONTROL) < 0) {
                    SendMessageW(m.hwnd, EM_SETSEL, 0, -1);
                    continue;
                }
                if (m.message == WM_KEYDOWN &&
                    (m.hwnd == hwnd || k == VK_ESCAPE || k == VK_TAB || k == VK_RETURN || k == VK_F5 ||
                     (GetKeyState(VK_CONTROL) < 0 && (k == 'F' || k == 'N')))) {
                    app.key(k);
                    continue;
                }
                TranslateMessage(&m);
                DispatchMessageW(&m);
            }
            result = int(m.wParam);
        }
    } catch (...) {
        result = 4;
    }
    CoUninitialize();
    return result;
}
