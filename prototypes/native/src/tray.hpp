#pragma once
#include "model.hpp"
#ifdef _WIN32
#include <shellapi.h>
#endif
#include <optional>

enum class Badge { Clear, Attention, Offline };
struct TraySummary {
    bool operator==(const TraySummary &) const = default;
    Badge badge = Badge::Clear;
    int online = 0, offline = 0, issues = 0, updates = 0, paused = 0, total = 0;
    TraySummary(const Fleet &f, bool countUpdates) {
        add(f, countUpdates);
    }
    void add(const Fleet &f, bool countUpdates) {
        total += int(f.hosts.size());
        for (auto &h : f.hosts) {
            if (h.paused) {
                ++paused;
                continue;
            }
            if (h.state == State::Offline) {
                ++offline;
                continue;
            }
            if (!h.online()) {
                if (h.state != State::Pending)
                    ++issues;
                continue;
            }
            ++online;
            issues += h.issues();
            if (!h.reason.empty() || !h.packageNote.empty())
                ++issues;
            if (h.currentPackages())
                updates += int(h.packages.size());
        }
        if (offline)
            badge = Badge::Offline;
        else if (issues || (updates && countUpdates))
            badge = Badge::Attention;
    }
    wstring tooltipBody() const {
        auto text = L"Online: " + to_wstring(online) + L"/" + to_wstring(total);
        if (paused)
            text += L" (" + to_wstring(paused) + L" paused)";
        return text + L"\nIssue: " + to_wstring(issues) + L"\nUpdates: " + to_wstring(updates);
    }
    // Explorer takes one string. Plasma receives the title separately.
    wstring tip() const { return L"COSMOS\n" + tooltipBody(); }
};

#include "tray_card.hpp"

// A successful first sample establishes the baseline. Compare only consecutive
// available values, so an SSH failure cannot masquerade as a service recovery.
inline wstring changes(const Host &before, const Host &after, bool packages, bool includeUpdates) {
    if (packages) {
        if (!after.packageNote.empty())
            return before.packageNote.empty() ? after.packageNote : L"";
        if (!before.packageNote.empty())
            return L"Repository checks are working again.";
        if (includeUpdates && before.lastPackages && after.packages.size() > before.packages.size())
            return to_wstring(after.packages.size()) + L" package updates available.";
        return L"";
    }
    if (before.state != after.state) {
        if (after.state == State::Offline)
            return L"Offline. The SSH endpoint is unreachable.";
        if (after.state == State::Access)
            return after.reason;
        if (after.state == State::Error)
            return after.reason;
        if (after.online() && before.state != State::Pending)
            return L"Back online. SSH checks have resumed.";
    }
    if (!before.online() || !after.online())
        return L"";
    vector<wstring> failed, restored;
    for (auto &u : after.units)
        for (auto &old : before.units)
            if (old.name == u.name) {
                if (u.issue() && !old.issue())
                    failed.push_back(u.name);
                if (old.issue() && u.good())
                    restored.push_back(u.name);
            }
    wstring bodyText;
    if (!failed.empty())
        bodyText = L"Needs attention · " + join(failed);
    if (!restored.empty())
        bodyText += (bodyText.empty() ? L"" : L"\n") + wstring(L"Recovered · ") + join(restored);
    if (bodyText.empty() && after.reason != before.reason)
        bodyText = after.reason;
    return bodyText;
}

#ifdef _WIN32
#include "tray_popup.hpp"
#include "tray_menu.hpp"
struct Tray : TrayStyle {
    static constexpr UINT event = WM_APP + 41, restore = WM_APP + 42;
    UINT recreated = RegisterWindowMessageW(L"TaskbarCreated");
    HWND owner = nullptr;
    bool installed = false, enabled = true, includeUpdates = true, hinted = false;
    HICON iconHandle = nullptr, large = nullptr;
    Badge shown = Badge::Clear;
    TrayPopup hover;
    TrayMenu *activeMenu = nullptr;
    std::optional<TraySummary> previous;
    Tick retry = 0;
    NOTIFYICONDATAW data() const {
        NOTIFYICONDATAW n = {};
        n.cbSize = sizeof(n);
        n.hWnd = owner;
        n.uID = 1;
        return n;
    }
    // Keep a transparent background and render the SVG directly at taskbar resolution.
    static bool blackhole(unsigned *pixels, int size, TrayInk ink) {
        ComPtr<ID2D1Factory> factory;
        ComPtr<IWICImagingFactory> wic;
        ComPtr<IWICBitmap> bitmap;
        ComPtr<ID2D1RenderTarget> target;
        ComPtr<ID2D1SolidColorBrush> brush;
        ComPtr<ID2D1PathGeometry> path;
        LogoPen pen;
        auto props = RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_SOFTWARE,
            PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96, 96);
        if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, factory.GetAddressOf())) ||
            FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic))) ||
            FAILED(wic->CreateBitmap(size, size, GUID_WICPixelFormat32bppPBGRA, WICBitmapCacheOnLoad, &bitmap)) ||
            FAILED(factory->CreateWicBitmapRenderTarget(bitmap.Get(), props, &target)) ||
            FAILED(target->CreateSolidColorBrush(ColorF(ink == TrayInk::White ? 0xffffffu : 0u), &brush)) ||
            FAILED(factory->CreatePathGeometry(&path)) || FAILED(path->Open(&pen.sink)))
            return false;
        pen.sink->SetFillMode(D2D1_FILL_MODE_WINDING);
        wordmark::traceBlackhole(pen);
        if (FAILED(pen.sink->Close()))
            return false;
        float scale = size / wordmark::blackholeSize;
        target->BeginDraw();
        target->Clear(ColorF(0u, 0.f));
        target->SetTransform(Matrix3x2F::Scale(scale, scale));
        target->FillGeometry(path.Get(), brush.Get());
        return SUCCEEDED(target->EndDraw()) &&
               SUCCEEDED(bitmap->CopyPixels(nullptr, size * 4, size * size * 4, reinterpret_cast<BYTE *>(pixels)));
    }
    // Load the native icon frame directly. Windows can fail to load both a
    // sized icon and the shared copy with ERROR_NOT_ENOUGH_MEMORY even when
    // the embedded frame is available. The caller owns the returned HICON.
    static HICON embeddedIcon(int size) {
        auto module = GetModuleHandleW(nullptr);
        auto bits = [module](HRSRC resource) -> BYTE * {
            auto data = resource ? LoadResource(module, resource) : nullptr;
            return data ? static_cast<BYTE *>(LockResource(data)) : nullptr;
        };
        auto group = bits(FindResourceW(module, MAKEINTRESOURCEW(1), RT_GROUP_ICON));
        if (!group)
            return nullptr;
        int id = LookupIconIdFromDirectoryEx(group, TRUE, size, size, LR_DEFAULTCOLOR);
        auto frame = id ? FindResourceW(module, MAKEINTRESOURCEW(id), RT_ICON) : nullptr;
        auto pixels = bits(frame);
        if (!pixels)
            return nullptr;
        return CreateIconFromResourceEx(pixels, SizeofResource(module, frame), TRUE,
                                        0x00030000, size, size, LR_DEFAULTCOLOR);
    }
    // Composite an antialiased disc and dark separation ring into the actual
    // 32-bit icon at the taskbar's small-icon resolution.
    static HICON makeIcon(Badge badge, int size, TrayInk ink = TrayInk::Color) {
        auto base = embeddedIcon(size);
        if (!base)
            base = HICON(LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(1), IMAGE_ICON, size, size,
                                    LR_DEFAULTCOLOR));
        if (!base || (badge == Badge::Clear && ink == TrayInk::Color))
            return base;
        BITMAPINFO info = {};
        info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        info.bmiHeader.biWidth = size;
        info.bmiHeader.biHeight = -size;
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = 32;
        info.bmiHeader.biCompression = BI_RGB;
        unsigned *pixels = nullptr;
        auto dc = CreateCompatibleDC(nullptr);
        HBITMAP image =
            CreateDIBSection(dc, &info, DIB_RGB_COLORS, reinterpret_cast<void **>(&pixels), nullptr, 0);
        if (!image || !dc) {
            if (dc)
                DeleteDC(dc);
            if (image)
                DeleteObject(image);
            return base;
        }
        auto old = SelectObject(dc, image);
        ZeroMemory(pixels, size * size * 4);
        if (ink == TrayInk::Color || !blackhole(pixels, size, ink))
            DrawIconEx(dc, 0, 0, base, size, size, 0, nullptr, DI_NORMAL);
        GdiFlush();
        SelectObject(dc, old);
        DeleteDC(dc);
        float center = .756f * size;
        Color color = badge == Badge::Offline ? 0xff334a : 0xffce24;
        for (int y = 0; badge != Badge::Clear && y < size; y++)
            for (int x = 0; x < size; x++) {
                float d = hypotf(x + .5f - center, y + .5f - center);
                auto &pix = pixels[y * size + x];
                auto over = [&](Color rgb, float coverage) {
                    float a = std::clamp(coverage + .5f, 0.f, 1.f);
                    unsigned out = 0;
                    for (int k : {0, 8, 16, 24}) {
                        float prev = float((pix >> k) & 255), src = float(((0xff000000 | rgb) >> k) & 255);
                        out |= unsigned(prev * (1 - a) + src * a + .5f) << k;
                    }
                    pix = out;
                };
                over(0x10121e, size * .25f - d);
                over(color, size * .193f - d);
            }
        vector<BYTE> zeros(((size + 15) / 16) * 2 * size);
        HBITMAP mask = CreateBitmap(size, size, 1, 1, zeros.data());
        ICONINFO icon = {TRUE, 0, 0, mask, image};
        HICON composed = mask ? CreateIconIndirect(&icon) : nullptr;
        DeleteObject(mask);
        DeleteObject(image);
        if (!composed)
            return base;
        DestroyIcon(base);
        return composed;
    }
    void remove() {
        hover.close();
        if (installed) {
            auto n = data();
            Shell_NotifyIconW(NIM_DELETE, &n);
        }
        installed = false;
        if (iconHandle)
            DestroyIcon(iconHandle);
        if (large)
            DestroyIcon(large);
        iconHandle = large = nullptr;
    }
    ~Tray() { remove(); }
    void sync(const Fleet &f, bool force = false) { sync(TraySummary(f, includeUpdates), force); }
    void sync(const TraySummary &summary, bool force = false) {
        if (!owner || (!force && !installed && now() < retry))
            return;
        auto tip = summary.tip();
        if (!force && installed && previous == summary && shownInk == iconInk())
            return;
        auto n = data();
        n.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
        n.uCallbackMessage = event;
        wcscpy_s(n.szTip, tip.substr(0, 127).c_str());
        auto fresh = makeIcon(summary.badge, GetSystemMetricsForDpi(SM_CXSMICON, GetDpiForSystem()), iconInk());
        if (!fresh)
            return;
        n.hIcon = fresh;
        bool added = !installed;
        if (!Shell_NotifyIconW(added ? NIM_ADD : NIM_MODIFY, &n)) {
            if (added || !Shell_NotifyIconW(NIM_ADD, &n)) {
                DestroyIcon(fresh);
                installed = false;
                retry = now() + 5000;
                return;
            }
            added = true;
        }
        if (added) {
            n.uVersion = NOTIFYICON_VERSION_4;
            Shell_NotifyIconW(NIM_SETVERSION, &n);
        }
        if (iconHandle)
            DestroyIcon(iconHandle);
        iconHandle = fresh;
        shownInk = iconInk();
        previous = summary;
        hover.update(summary);
        shown = summary.badge;
        installed = true;
    }
    bool balloon(const wstring &title, const wstring &message) {
        if (!installed || message.empty())
            return false;
        auto n = data();
        n.uFlags = NIF_INFO;
        wcscpy_s(n.szInfoTitle, title.substr(0, 63).c_str());
        wcscpy_s(n.szInfo, message.substr(0, 255).c_str());
        if (!large)
            large = makeIcon(Badge::Clear, GetSystemMetrics(SM_CXICON));
        n.hBalloonIcon = large;
        n.dwInfoFlags = (large ? NIIF_USER | NIIF_LARGE_ICON : NIIF_INFO) | NIIF_RESPECT_QUIET_TIME;
        return Shell_NotifyIconW(NIM_MODIFY, &n) != FALSE;
    }
    bool test() {
        return balloon(L"COSMOS · Test notification", L"Tray notifications are connected. This is a test.");
    }
    int menu(POINT pos, bool canRefresh) {
        if (activeMenu)
            return 0;
        TrayMenu popup;
        auto source = WindowFromPoint(pos);
        bool custom = popup.theme(GetDpiForWindow(source ? source : owner));
        if (!popup.handle || !popup.populate(custom, canRefresh, enabled))
            return 0;
        activeMenu = &popup;
        SetForegroundWindow(owner);
        int id = TrackPopupMenu(popup.handle, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_BOTTOMALIGN,
                                pos.x, pos.y, 0, owner, nullptr);
        activeMenu = nullptr;
        PostMessageW(owner, WM_NULL, 0, 0);
        if (!id) {
            auto n = data();
            Shell_NotifyIconW(NIM_SETFOCUS, &n);
        }
        return id;
    }
};

#else
#include "wayland/status.hpp"
#endif
