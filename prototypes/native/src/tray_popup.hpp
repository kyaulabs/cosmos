#pragma once

// A separate, premultiplied surface keeps the tray usable while the main
// window is hidden, minimized or repainting on a different DPI monitor.
inline ComPtr<IWICBitmap> renderTrayCard(TrayCard &card, const TraySummary &summary, UINT dpi) {
    card.init();
    ComPtr<IWICBitmap> image;
    require(card.wic->CreateBitmap(MulDiv(TrayCard::width, dpi, 96), MulDiv(TrayCard::height, dpi, 96),
                                   GUID_WICPixelFormat32bppPBGRA, WICBitmapCacheOnLoad, &image));
    auto props = RenderTargetProperties(
        D2D1_RENDER_TARGET_TYPE_SOFTWARE,
        PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), float(dpi), float(dpi));
    require(card.d2->CreateWicBitmapRenderTarget(image.Get(), props, &card.rt));
    card.bind();
    card.rt->BeginDraw();
    card.rt->Clear(ColorF(0u, 0.f));
    card.paint(summary);
    require(card.rt->EndDraw());
    return image;
}

struct TrayPopup {
    HWND window = nullptr;
    RECT anchor{};
    Tick opened = 0;
    void close() {
        if (window)
            DestroyWindow(window);
        window = nullptr;
    }
    ~TrayPopup() { close(); }

    static POINT position(RECT icon, RECT work, SIZE size, int gap) {
        LONG x = (icon.left + icon.right - size.cx) / 2;
        LONG y = icon.top - gap - size.cy;
        if (y < work.top)
            y = icon.bottom + gap;
        return {std::clamp(x, work.left, max(work.left, work.right - size.cx)),
                std::clamp(y, work.top, max(work.top, work.bottom - size.cy))};
    }
    bool draw(const TraySummary &summary) {
        MONITORINFO info{sizeof(MONITORINFO)};
        if (!GetMonitorInfoW(MonitorFromRect(&anchor, MONITOR_DEFAULTTONEAREST), &info))
            return false;
        UINT dpi = GetDpiForWindow(window);
        TrayCard card;
        auto image = renderTrayCard(card, summary, dpi);
        UINT w, h;
        require(image->GetSize(&w, &h));
        SIZE size{LONG(w), LONG(h)};
        POINT dst = position(anchor, info.rcWork, size, MulDiv(8, dpi, 96)), src{};
        BITMAPINFO bitmap{};
        bitmap.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bitmap.bmiHeader.biWidth = size.cx;
        bitmap.bmiHeader.biHeight = -size.cy;
        bitmap.bmiHeader.biPlanes = 1;
        bitmap.bmiHeader.biBitCount = 32;
        void *pixels = nullptr;
        auto dc = CreateCompatibleDC(nullptr);
        if (!dc)
            return false;
        auto dib = CreateDIBSection(dc, &bitmap, DIB_RGB_COLORS, &pixels, nullptr, 0);
        bool ok = false;
        if (dib && SUCCEEDED(image->CopyPixels(nullptr, w * 4, w * h * 4, static_cast<BYTE *>(pixels)))) {
            auto old = SelectObject(dc, dib);
            BLENDFUNCTION blend{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
            ok = UpdateLayeredWindow(window, nullptr, &dst, &size, dc, &src, 0, &blend, ULW_ALPHA) != FALSE;
            SelectObject(dc, old);
        }
        if (dib)
            DeleteObject(dib);
        DeleteDC(dc);
        return ok;
    }
    void update(const TraySummary &summary) {
        if (window) {
            try {
                if (draw(summary))
                    return;
            } catch (const std::exception &) {
                // A transient graphics failure must not take down monitoring.
            }
            close();
        }
    }
    void open(HWND owner, POINT pt, const TraySummary &summary) {
        close();
        NOTIFYICONIDENTIFIER id{sizeof(NOTIFYICONIDENTIFIER), owner, 1};
        if (!owner || FAILED(Shell_NotifyIconGetRect(&id, &anchor)))
            anchor = {pt.x - 12, pt.y - 12, pt.x + 12, pt.y + 12};
        opened = now();
        window = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TOPMOST |
                                     WS_EX_TRANSPARENT,
                                 L"Static", L"COSMOS status", WS_POPUP, anchor.left, anchor.top, 1, 1,
                                 nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
        update(summary);
        if (window)
            ShowWindow(window, SW_SHOWNOACTIVATE);
    }
    void checkPointer() {
        // Explorer can lose a close callback when the overflow flyout disappears.
        POINT cursor;
        if (window && now() - opened > 500 && GetCursorPos(&cursor) && !PtInRect(&anchor, cursor))
            close();
    }
};
