#pragma once

// Let Windows handle menu placement, tracking, keyboard navigation and dismissal.
// Keep the item strings on the HMENU for accessibility, even when COSMOS draws them.
struct TrayMenu : Canvas {
    static constexpr const wchar_t *labels[] = {L"Open COSMOS", L"Check now", L"Notifications",
                                                L"Test notification", L"Exit COSMOS"};
    static constexpr UINT count = UINT(std::size(labels));
    HMENU handle = CreatePopupMenu();
    HBRUSH background = nullptr;
    ComPtr<ID2D1DCRenderTarget> target;
    UINT dpi = 96;
    HWND framed = nullptr;

    HRGN frameRegion(int left, int top, int right, int bottom) const {
        int diameter = MulDiv(20, dpi, 96);
        return CreateRoundRectRgn(left, top, right + 1, bottom + 1, diameter, diameter);
    }
    // Win32 draws a non-client frame outside the owner-drawn rows. Clip that
    // frame off the tracked menu window without replacing native menu input.
    void roundFrame(HWND window) {
        if (!background || !window || framed == window || !target)
            return;
        RECT bounds{};
        if (!GetWindowRect(window, &bounds) || GetWindowThreadProcessId(window, nullptr) != GetCurrentThreadId())
            return;
        POINT origin{};
        if (!ClientToScreen(window, &origin))
            return;
        int inset = max(2, MulDiv(2, dpi, 96));
        int dx = max<LONG>(inset, origin.x - bounds.left);
        int dy = max<LONG>(inset, origin.y - bounds.top);
        int w = bounds.right - bounds.left, h = bounds.bottom - bounds.top;
        if (w <= 2 * dx || h <= 2 * dy)
            return;
        auto shape = frameRegion(dx, dy, w - dx, h - dy);
        if (!shape)
            return;
        framed = window;
        if (!SetWindowRgn(window, shape, TRUE)) {
            framed = nullptr;
            DeleteObject(shape);
        }
    }

    ~TrayMenu() {
        if (handle)
            DestroyMenu(handle);
        if (background)
            DeleteObject(background);
    }
    bool theme(UINT scale) {
        HIGHCONTRASTW contrast{sizeof(contrast)};
        if (SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(contrast), &contrast, 0) &&
            (contrast.dwFlags & HCF_HIGHCONTRASTON))
            return false;
        dpi = scale ? scale : 96;
        try {
            init();
            auto props = RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT,
                PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE), float(dpi), float(dpi));
            require(d2->CreateDCRenderTarget(&props, &target));
            rt = target;
            bind();
        } catch (const std::exception &) {
            return false;
        }
        MENUINFO info{sizeof(info)};
        info.fMask = MIM_BACKGROUND | MIM_STYLE;
        info.dwStyle = MNS_NOCHECK;
        background = info.hbrBack = CreateSolidBrush(RGB(20, 23, 35));
        return background && SetMenuInfo(handle, &info);
    }
    bool populate(bool custom, bool canRefresh, bool notifications) {
        for (UINT id = 1; id <= count; ++id) {
            if (!custom && id == 5)
                AppendMenuW(handle, MF_SEPARATOR, 0, nullptr);
            MENUITEMINFOW item{sizeof(item)};
            item.fMask = MIIM_ID | MIIM_FTYPE | MIIM_STRING | MIIM_STATE;
            item.wID = id;
            item.dwTypeData = const_cast<wchar_t *>(labels[id - 1]);
            item.fType = custom ? MFT_OWNERDRAW : MFT_STRING;
            if (id == 2 && !canRefresh)
                item.fState |= MFS_DISABLED;
            if (id == 3 && notifications)
                item.fState |= MFS_CHECKED;
            if (!InsertMenuItemW(handle, UINT(-1), TRUE, &item))
                return false;
        }
        SetMenuDefaultItem(handle, 1, FALSE);
        return true;
    }
    bool measure(MEASUREITEMSTRUCT &item) const {
        if (item.CtlType != ODT_MENU || !item.itemID || item.itemID > count)
            return false;
        item.itemWidth = MulDiv(196, dpi, 96);
        item.itemHeight = MulDiv(item.itemID == 1 || item.itemID == 5 ? 46 : 34, dpi, 96);
        return true;
    }
    void paintItem(UINT id, UINT state, float w, float h) {
        bool disabled = (state & (ODS_DISABLED | ODS_GRAYED)) != 0;
        bool selected = !disabled && (state & ODS_SELECTED);
        float y = h / 2 + (id == 1 ? -1.f : id == 5 ? 1.f : 0.f);
        clear(panel);
        if (id == 1 || id == 5)
            fill(at(10, id == 1 ? h - 2 : 1, w - 20, 1), 0x303449);
        if (selected)
            fill(at(4, y - 16, w - 8, 32), 0x332b54, 6);
        Color color = disabled ? faint : id == 5 && !selected ? 0xffa6b4 : white;
        Color glyph = disabled ? faint : id == 5 ? pink : selected ? 0xcbbcff : body;
        if (id == 1) {
            float side = logo->GetSize().height;
            rt->DrawBitmap(logo.Get(), at(11, y - 10, 20, 20), 1, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR,
                           at(0, 0, side, side));
        } else if (id == 3) {
            path({{15, y + 4}, {16.5f, y + 1}, {17, y - 3}, {18.5f, y - 5}, {21, y - 6},
                  {23.5f, y - 5}, {25, y - 3}, {25.5f, y + 1}, {27, y + 4}, {15, y + 4}}, glyph, 1.4f);
            line(20, y + 6.5f, 22, y + 6.5f, glyph, 1.5f);
            if (state & ODS_CHECKED)
                icon(Check, w - 20, y, 17, purple, 2.5f);
        } else if (id == 5) {
            circle(21, y + 1, 6, glyph, 1.5f);
            fill(at(18, y - 6, 6, 4), selected ? 0x332b54 : panel);
            line(21, y - 7, 21, y, glyph, 1.6f);
        } else
            icon(id == 2 ? Refresh : Pulse, 21, y, 17, glyph, 2);
        text(labels[id - 1], 40, y - 16, w - 64, 32, 14, color, id == 1 ? 600 : 400);
    }
    bool draw(const DRAWITEMSTRUCT &item) {
        if (item.CtlType != ODT_MENU || item.hwndItem != HWND(handle) || !item.itemID ||
            item.itemID > count || !target)
            return false;
        if (SUCCEEDED(target->BindDC(item.hDC, &item.rcItem))) {
            auto bounds = target->GetSize();
            target->BeginDraw();
            try {
                paintItem(item.itemID, item.itemState, bounds.width, bounds.height);
            } catch (const std::exception &) {
                target->EndDraw();
                return false;
            }
            if (SUCCEEDED(target->EndDraw()))
                return true;
        }
        return false;
    }
};
