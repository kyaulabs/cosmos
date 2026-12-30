#include "../src/main.cpp"
#include <cassert>
#include <cstdio>
#include "profile.hpp"
#include "window.hpp"
#include "server_edits.hpp"
#include "lists.hpp"
#include "transfer.hpp"
#include "sharing.hpp"

static void checkTrayMenu(App &app, bool preview) {
    TrayMenu menu;
    HIGHCONTRASTW contrast{sizeof(contrast)};
    SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(contrast), &contrast, 0);
    bool custom = menu.theme(144);
    assert(custom == !(contrast.dwFlags & HCF_HIGHCONTRASTON));
    assert(menu.populate(custom, false, true));
    assert(GetMenuDefaultItem(menu.handle, FALSE, 0) == 1);
    assert(GetMenuState(menu.handle, 2, MF_BYCOMMAND) & MF_DISABLED);
    assert(GetMenuState(menu.handle, 3, MF_BYCOMMAND) & MF_CHECKED);
    if (!custom)
        return;
    assert(GetMenuItemCount(menu.handle) == 5);
    app.tray.activeMenu = &menu;
    int width = 294, height = 291;
    auto dc = CreateCompatibleDC(nullptr);
    BITMAPINFO info{};
    info.bmiHeader = {sizeof(BITMAPINFOHEADER), width, -height, 1, 32};
    void *bits = nullptr;
    auto bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
    assert(bitmap && bits);
    auto old = SelectObject(dc, bitmap);
    int y = 0;
    for (UINT id = 1; id <= 5; ++id) {
        MEASUREITEMSTRUCT measure{};
        measure.CtlType = ODT_MENU;
        measure.itemID = id;
        assert(SendMessageW(app.window, WM_MEASUREITEM, 0, LPARAM(&measure)));
        assert(measure.itemWidth == 294 && measure.itemHeight == (id == 1 || id == 5 ? 69u : 51u));
        MENUITEMINFOW item{sizeof(item)};
        wchar_t label[64]{};
        item.fMask = MIIM_FTYPE | MIIM_STRING;
        item.dwTypeData = label;
        item.cch = 64;
        assert(GetMenuItemInfoW(menu.handle, id, FALSE, &item));
        assert((item.fType & MFT_OWNERDRAW) && wstring(label) == TrayMenu::labels[id - 1]);
        DRAWITEMSTRUCT draw{};
        draw.CtlType = ODT_MENU;
        draw.itemID = id;
        draw.hwndItem = HWND(menu.handle);
        draw.itemState = id == 2 ? ODS_DISABLED : id == 3 ? ODS_CHECKED | ODS_SELECTED : 0;
        draw.hDC = dc;
        draw.rcItem = {0, y, width, y + int(measure.itemHeight)};
        assert(SendMessageW(app.window, WM_DRAWITEM, 0, LPARAM(&draw)));
        assert(GetPixel(dc, 1, y + 12) == RGB(20, 23, 35));
        if (id == 3)
            assert(GetPixel(dc, 12, y + 24) == RGB(51, 43, 84));
        y = draw.rcItem.bottom;
    }
    assert(y == height);
    if (preview) {
        GdiFlush();
        auto region = menu.frameRegion(0, 0, width, height);
        assert(region);
        for (int row = 0; row < height; row++)
            for (int x = 0; x < width; x++) {
                auto &pixel = static_cast<unsigned *>(bits)[row * width + x];
                pixel = PtInRegion(region, x, row) ? pixel | 0xff000000 : 0;
            }
        DeleteObject(region);
        ComPtr<IWICBitmap> image;
        require(app.wic->CreateBitmapFromHBITMAP(bitmap, nullptr, WICBitmapUsePremultipliedAlpha, &image));
        writePreview(app.wic.Get(), image.Get(), L"build/tray-menu.png");
    }
    SelectObject(dc, old);
    DeleteObject(bitmap);
    DeleteDC(dc);
    app.tray.activeMenu = nullptr;
    TrayMenu fallback;
    assert(fallback.populate(false, true, false));
    assert(!(GetMenuState(fallback.handle, 2, MF_BYCOMMAND) & MF_DISABLED));
    assert(!(GetMenuState(fallback.handle, 3, MF_BYCOMMAND) & MF_CHECKED));
}

// Exercise the real non-client frame as well as the owner-drawn rows.
static void checkPopupFrame(App &app) {
    static bool rounded = false;
    app.tray.owner = app.window;
    auto inspect = [](HWND hwnd, LPARAM) -> BOOL {
        wchar_t name[40]{};
        GetClassNameW(hwnd, name, 40);
        if (wcscmp(name, L"#32768") || !IsWindowVisible(hwnd))
            return TRUE;
        auto region = CreateRectRgn(0, 0, 0, 0);
        RECT box{};
        if (GetWindowRgn(hwnd, region) == COMPLEXREGION && GetRgnBox(region, &box)) {
            int mid = (box.left + box.right) / 2;
            rounded = box.left > 0 && box.top > 0 && !PtInRegion(region, box.left, box.top) &&
                      PtInRegion(region, mid, box.top) && !PtInRegion(region, box.right - 1, box.bottom - 1);
        }
        DeleteObject(region);
        return FALSE;
    };
    static WNDENUMPROC probe = inspect;
    auto timer = SetTimer(app.window, 63, 350, [](HWND owner, UINT, UINT_PTR id, DWORD) {
        KillTimer(owner, id);
        EnumThreadWindows(GetCurrentThreadId(), probe, 0);
        EndMenu();
    });
    assert(timer);
    app.tray.menu({350, 420}, true);
    KillTimer(app.window, timer);
    app.tray.owner = nullptr;
    assert(rounded);
    puts("Native popup frame has rounded, inset corners.");
}

// Hidden native window, real EDIT controls and the application's event handlers.
// No network requests or credentials. Use an isolated synthetic profile.
int main(int argc, char **argv) {
    require(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED));
    {
        checkProfiles();
        {
            ScratchProfile folder;
            checkWindowState(folder.dir);
            assert(GetFileAttributesW((folder.dir + L"\\profile.cosmos").c_str()) == INVALID_FILE_ATTRIBUTES);
            profile::WindowState saved{1440, 1118};
            auto r = initialBounds(saved, {-2000, 40, -80, 1240}, 96);
            assert(r.left == -1760 && r.top == 81 && r.right == -320 && r.bottom == 1199);
            r = initialBounds(saved, {0, 0, 1280, 720}, 96);
            assert(!r.left && !r.top && r.right == 1280 && r.bottom == 720);
            r = initialBounds(saved, {0, 0, 3840, 2160}, 144);
            assert(r.right - r.left == 2160 && r.bottom - r.top == 1677);
            assert(saved.width == 1440 && saved.height == 1118);
        }

        ScratchProfile scratch;
        App app;
        assert(app.openProfile(scratch.dir));
        app.init();
        for (bool mono : {false, true}) {
            for (int weight : {400, 600}) {
                auto *format = app.textFormat(14, weight, mono);
                wchar_t name[128]{};
                require(format->GetFontFamilyName(name, 128));
                if (mono) {
                    assert(wstring(name).starts_with(L"Operator Mono"));
                    assert(format->GetFontStyle() == DWRITE_FONT_STYLE_ITALIC);
                } else {
                    assert(wstring(name) == L"Neo Sans Pro");
                    assert(format->GetFontWeight() == (weight == 600 ? 700 : 400));
                }
            }
        }
        assert(app.typefaces.cut[0].weight != app.typefaces.cut[1].weight ||
               app.typefaces.cut[0].family != app.typefaces.cut[1].family);
        assert(app.typefaces.typography && app.typefaces.typography->GetFontFeatureCount() == 2);
        puts("Neo Sans Pro Regular/Bold and Operator Mono Medium/Bold Italic selected.");
        WNDCLASSW c = {};
        c.lpfnWndProc = windowProc;
        c.hInstance = GetModuleHandleW(nullptr);
        c.lpszClassName = L"CosmosTests";
        const auto windowClass = RegisterClassW(&c);
        if (!windowClass)
            fprintf(stderr, "Cannot register COSMOS test window (Win32 error %lu)\n", GetLastError());
        assert(windowClass);
        auto hwnd = CreateWindowExW(0, c.lpszClassName, L"Test", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, 0,
                                    0, 1440, 920, nullptr, nullptr, c.hInstance, &app);
        assert(hwnd);
        if (argc == 2 && std::string(argv[1]) == "--menu-frame")
            checkPopupFrame(app);
        checkServerEdits();
        checkTrayMenu(app, argc == 2 && std::string(argv[1]) == "--menu-preview");
        auto render = [&] {
            app.paint();
            assert(!app.hits.empty());
        };
        auto click = [&](float x, float y) {
            assert(app.locate(x, y) >= 0);
            auto coords = MAKELPARAM(int(x * app.zoom), int(y * app.zoom));
            SendMessageW(hwnd, WM_LBUTTONDOWN, MK_LBUTTON, coords);
            SendMessageW(hwnd, WM_LBUTTONUP, 0, coords);
            render();
        };
        auto type = [&](int i, const wchar_t *s) {
            assert(app.inputs[i].h);
            SetWindowTextW(app.inputs[i].h, s);
            assert(app.inputs[i].value == s);
        };
        checkLists(app, render);
        checkIntervals();
        checkTransfer();
        render();
        click(85, 166);
        assert(app.page == Inventory);
        click(app.W - 58, 75);
        assert(app.overlay == ServerForm);
        if (!app.inputs[1].h || GetFocus() != app.inputs[1].h) {
            fputs("Add server did not focus Display name.\n", stderr);
            return 1;
        }
        for (auto ch : wstring(L"example"))
            SendMessageW(GetFocus(), WM_CHAR, ch, 0);
        assert(app.inputs[1].value == L"example");
        app.key(VK_TAB);
        render();
        assert(GetFocus() == app.inputs[2].h);
        type(2, L"example.invalid");
        type(5, L"sshd, docker.service");
        click(app.W / 2 - 240, app.H / 2 + 37);
        click(app.W / 2 + 190, app.H / 2 + 245);
        assert(app.verifying);
        app.mockAt = 1;
        app.update();
        render();
        assert(!app.problem.empty() && app.demo.hosts.size() == 8);
        type(2, L"example.test");
        app.key(VK_RETURN);
        app.mockAt = 1;
        app.update();
        render();
        assert(app.demo.hosts.size() == 9 && app.overlay == Closed && app.reportId == app.selected);
        {
            App reopened;
            assert(reopened.openProfile(scratch.dir));
            assert(reopened.demo.get(app.selected) && reopened.demo.get(app.selected)->name == L"example");
        }
        Host *h = app.fleet().get(app.selected);
        assert(h && h->groups.contains(1) && h->watch.size() == 2 && h->watch[1] == L"docker");
        click(app.W - 226, 78);
        assert(h->paused);
        click(app.W - 226, 78);
        assert(!h->paused);
        click(app.W - 120, 78);
        assert(app.overlay == ServerForm);
        type(1, L"example-2");
        app.key(VK_RETURN);
        assert(!app.verifying && !app.mockAt && app.overlay == Closed && app.reportId == app.selected);
        render();
        assert(app.demo.hosts.size() == 9 && h->name == L"example-2");
        app.hostForm(h->id);
        type(2, L"changed.invalid");
        app.saveHost();
        assert(app.verifying);
        app.mockAt = 1;
        app.update();
        assert(!app.problem.empty() && h->address == L"example.test");
        type(2, L"example.test");
        app.saveHost();
        assert(!app.verifying && app.overlay == Closed && app.reportId == app.selected);
        render();
        click(app.W - 48, 78);
        assert(app.overlay == RemoveServer);
        click(app.W / 2 + 193, app.H / 2 + 77);
        assert(app.demo.hosts.size() == 8);
        click(187, 380);
        assert(app.overlay == GroupForm);
        type(1, L"Lab");
        app.key(VK_RETURN);
        render();
        assert(app.fleet().groups.size() == 5 && app.groupId);
        click(app.W - 248, 74);
        assert(app.overlay == GroupForm);
        click(app.W / 2 - 190, app.H / 2 + 126);
        assert(app.overlay == RemoveGroup);
        click(app.W / 2 + 185, app.H / 2 + 77);
        assert(app.demo.groups.size() == 4);
        click(86, app.H - 37);
        assert(app.page == Preferences);
        click(app.W - 226, 78);
        assert(app.overlay == TrayOptions);
        for (auto &icon : app.trayImages) {
            if (!icon)
                fprintf(stderr, "Missing tray preview %td (Win32 error %lu, GDI %lu, USER %lu)\n",
                        std::addressof(icon) - std::addressof(app.trayImages[0]), GetLastError(),
                        GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS),
                        GetGuiResources(GetCurrentProcess(), GR_USEROBJECTS));
            assert(icon);
        }
        auto clickStyle = [&](float offset) { click(app.W / 2 + offset, app.H / 2 - 131); };
        assert(!app.tray.monochrome);
        clickStyle(235);
        assert(app.tray.monochrome && !app.tray.blackIcon);
        clickStyle(120);
        assert(app.tray.monochrome && app.tray.blackIcon);
        click(app.W / 2 + 235, app.H / 2 + 95);
        assert(!app.tray.enabled);
        {
            App reopened;
            assert(reopened.openProfile(scratch.dir) && !reopened.tray.enabled);
            assert(reopened.tray.monochrome && reopened.tray.blackIcon);
            assert(reopened.demo.hosts.size() == 8 && reopened.demo.groups.size() == 4);
            assert(reopened.demo.nextHost == 10 && reopened.demo.nextGroup == 6);
        }
        clickStyle(30);
        assert(app.tray.monochrome && !app.tray.blackIcon);
        clickStyle(235);
        assert(!app.tray.monochrome);
        click(app.W / 2 + 235, app.H / 2 + 95);
        assert(app.tray.enabled);
        click(app.W / 2 + 210, app.H / 2 + 238);
        assert(app.overlay == Closed);
        click(443, 382);
        assert(!app.proposed.fish);
        click(542, 740);
        click(app.W - 83, 740);
        {
            App reopened;
            assert(reopened.openProfile(scratch.dir) && reopened.prefs.fish && reopened.plain &&
                   reopened.compact);
        }
        click(430, 740);
        click(app.W - 211, 740);
        click(321, 382);
        assert(app.proposed.fish);
        // The path check only needs regular files. Never launch a process from the fixture.
        wstring usr = scratch.dir + L"\\usr", bin = usr + L"\\bin";
        assert(CreateDirectoryW(usr.c_str(), nullptr) && CreateDirectoryW(bin.c_str(), nullptr));
        for (auto name : {L"\\ssh.exe", L"\\bash.exe"}) {
            monitor::Handle placeholder(CreateFileW((bin + name).c_str(), GENERIC_WRITE, 0, nullptr,
                                                    CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr));
            assert(placeholder.h != INVALID_HANDLE_VALUE);
        }
        type(6, scratch.dir.c_str());
        click(443, 382);
        click(app.W - 95, 533);
        click(app.W - 245, 592);
        click(app.W - 105, 77);
        {
            App reopened;
            assert(app.okPath && reopened.openProfile(scratch.dir));
            assert(reopened.prefs.root == scratch.dir && !reopened.prefs.fish &&
                   reopened.prefs.seconds == 1800 && reopened.prefs.securityHours == 12);
        }
        assert(DeleteFileW((bin + L"\\ssh.exe").c_str()) && DeleteFileW((bin + L"\\bash.exe").c_str()));
        assert(RemoveDirectoryW(bin.c_str()) && RemoveDirectoryW(usr.c_str()));
        click(91, 123);
        assert(app.page == Dashboard);
        click(app.W - 80, 294);
        assert(app.menu);
        click(app.W - 148, 419);
        assert(app.filter == 2);
        type(0, L"umbra");
        render();
        click(352, 396);
        assert(app.overlay == Closed && app.reportId == app.selected && app.selected == 6);
        app.showReport(0);
        render();
        click(463, 76);
        assert(app.overlay == Workspace);
        assert(app.profiles.current.name == L"Default" && !app.live);
        app.close();
        app.go(Preferences);
        render();
        click(app.W - app.margin - 45, app.H < 800 ? 416.f : 490.f);
        app.go(Dashboard);
        assert(app.live && app.fleet().hosts.empty());
        Fleet fixture;
        Host sample;
        sample.state = State::Online;
        sample.units.push_back({L"nginx", L"loaded", L"failed", L"failed"});
        sample.lastPackages = 1;
        sample.packages.resize(144);
        fixture.hosts.push_back(sample);
        if (TraySummary(fixture, true).tip() != L"COSMOS\nOnline: 1/1\nIssue: 1\nUpdates: 144") {
            fputs("Unexpected Windows tray tooltip.\n", stderr);
            return 1;
        }
        sample.paused = true;
        fixture.hosts.push_back(sample);
        assert(TraySummary(fixture, false).tip() ==
               L"COSMOS\nOnline: 1/2 (1 paused)\nIssue: 1\nUpdates: 144");
        auto fleet = examples();
        SendMessageW(hwnd, Tray::event, MAKELPARAM(80, 60), NIN_POPUPOPEN);
        auto card = app.tray.hover.window;
        assert(card && IsWindowVisible(card) && GetForegroundWindow() != card);
        auto styles = GetWindowLongPtrW(card, GWL_EXSTYLE);
        assert((styles & WS_EX_NOACTIVATE) && (styles & WS_EX_TRANSPARENT) && (styles & WS_EX_LAYERED));
        RECT bounds{};
        assert(GetWindowRect(card, &bounds));
        assert(bounds.right - bounds.left == MulDiv(TrayCard::width, GetDpiForWindow(card), 96));
        SendMessageW(hwnd, Tray::event, 0, NIN_POPUPCLOSE);
        assert(!app.tray.hover.window && !IsWindow(card));
        RECT work{-1600, 30, 0, 1080};
        auto point = TrayPopup::position({-24, 0, 0, 30}, work, {336, 165}, 8);
        assert(point.x == -336 && point.y == 38);
        point = TrayPopup::position({-1600, 1080, -1576, 1104}, work, {336, 165}, 8);
        assert(point.x == -1600 && point.y == 907);
        assert(TraySummary(fleet, true).badge == Badge::Offline);
        auto &down = *fleet.get(6);
        auto up = down;
        up.state = State::Online;
        up.reason.clear();
        assert(!changes(up, down, false, true).empty());
        assert(!changes(down, up, false, true).empty());
        assert(changes(down, down, false, true).empty());
        down.paused = true;
        assert(TraySummary(fleet, false).badge == Badge::Attention);
        auto bad = *fleet.get(3);
        auto good = bad;
        mockCheck(good, 6);
        assert(!changes(bad, good, false, true).empty());
        assert(!changes(good, bad, false, true).empty());
        assert(!changes(bad, good, true, true).empty());
        assert(changes(bad, good, true, false).empty());
        assert(changes(bad, bad, false, true).empty());
        fleet.get(3)->paused = fleet.get(7)->paused = true;
        assert(TraySummary(fleet, false).badge == Badge::Clear);
        assert(TraySummary(fleet, true).badge == Badge::Attention);
        // Check the tray, preview and balloon sizes without relying on the
        // fallback loader. Each call must return an independently owned icon.
        for (int size : {16, 20, 24, 32, 40, 48}) {
            auto first = Tray::embeddedIcon(size);
            auto second = Tray::embeddedIcon(size);
            assert(first && second && first != second);
            ICONINFO info = {};
            BITMAP frame = {};
            assert(GetIconInfo(first, &info));
            assert(GetObjectW(info.hbmColor, sizeof(frame), &frame));
            assert(frame.bmWidth == size && frame.bmHeight == size);
            DeleteObject(info.hbmColor);
            DeleteObject(info.hbmMask);
            DestroyIcon(first);
            DestroyIcon(second);
        }
        for (int size : {16, 20, 24, 32, 48})
            for (auto state : {Badge::Clear, Badge::Attention, Badge::Offline}) {
                auto icon = Tray::makeIcon(state, size);
                if (!icon)
                    fprintf(stderr, "Cannot create %d px tray icon (Win32 error %lu)\n", size, GetLastError());
                assert(icon);
                ICONINFO info = {};
                assert(GetIconInfo(icon, &info));
                auto dc = CreateCompatibleDC(nullptr);
                auto old = SelectObject(dc, info.hbmColor);
                auto value = GetPixel(dc, size * 3 / 4, size * 3 / 4);
                if (state == Badge::Offline)
                    assert(value == RGB(255, 51, 74));
                if (state == Badge::Attention)
                    assert(value == RGB(255, 206, 36));
                SelectObject(dc, old);
                DeleteDC(dc);
                DeleteObject(info.hbmColor);
                DeleteObject(info.hbmMask);
                DestroyIcon(icon);
            }
        puts("Tray priority, transitions, deduplication and badge pixels passed.");
        for (int size : {16, 20, 24, 32, 48, 64})
            for (auto style : {TrayInk::White, TrayInk::Black})
                for (auto badge : {Badge::Clear, Badge::Attention, Badge::Offline}) {
                    auto icon = Tray::makeIcon(badge, size, style);
                    ComPtr<IWICBitmap> image;
                    assert(icon && SUCCEEDED(app.wic->CreateBitmapFromHICON(icon, &image)));
                    vector<unsigned> pixels(size * size);
                    assert(SUCCEEDED(image->CopyPixels(nullptr, 4 * size, 4 * size * size,
                                                       reinterpret_cast<BYTE *>(pixels.data()))));
                    checkTrayInk(pixels.data(), size, style, badge);
                    DestroyIcon(icon);
                }
        // Exercise the native notification callback off screen without registering a real icon.
        assert(!app.tray.owner);
        app.tray.installed = app.tray.hinted = true;
        SetWindowPos(hwnd, nullptr, -32000, -32000, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        SendMessageW(hwnd, Tray::event, 0, NIN_SELECT);
        assert(IsWindowVisible(hwnd));
        // The desktop can constrain a real resize, even for an offscreen window.
        assert(SetWindowPos(hwnd, nullptr, 0, 0, 980, 640, SWP_NOMOVE | SWP_NOACTIVATE | SWP_NOZORDER));
        RECT client{};
        assert(GetClientRect(hwnd, &client));
        SendMessageW(hwnd, WM_EXITSIZEMOVE, 0, 0);
        auto resized = app.storage.loadWindow();
        assert(resized.width == client.right && resized.height == client.bottom);
        // Cover a taller display independently of the desktop running this test.
        SendMessageW(hwnd, WM_SIZE, SIZE_RESTORED, MAKELPARAM(1440, 1118));
        SendMessageW(hwnd, WM_SIZE, SIZE_MAXIMIZED, MAKELPARAM(1920, 1200));
        SendMessageW(hwnd, WM_SIZE, SIZE_MINIMIZED, 0);
        assert(app.windowState.width == 1440 && app.windowState.height == 1118);
        SendMessageW(hwnd, Tray::event, 0, NIN_SELECT);
        if (IsWindowVisible(hwnd)) {
            fputs("Second primary tray click left the window visible.\n", stderr);
            return 1;
        }
        assert(app.storage.loadWindow().hidden);
        SendMessageW(hwnd, Tray::event, 0, NIN_KEYSELECT);
        assert(IsWindowVisible(hwnd) && !app.storage.loadWindow().hidden);
        SendMessageW(hwnd, Tray::event, 0, NIN_BALLOONUSERCLICK);
        SendMessageW(hwnd, Tray::restore, 0, 0);
        assert(IsWindowVisible(hwnd));
        SendMessageW(hwnd, Tray::event, 0, NIN_KEYSELECT);
        assert(!IsWindowVisible(hwnd));
        app.tray.installed = false;
        puts("Primary tray activation toggles. Notifications and second launches only restore.");
        if (argc == 2 && std::string(argv[1]) == "--tray") {
            auto &tray = app.tray;
            tray.owner = hwnd;
            tray.hinted = true;
            tray.sync(app.demo, true);
            if (!tray.installed) {
                puts("Explorer tray unavailable.");
                return 2;
            }
            assert(tray.shown == Badge::Offline);
            tray.sync(fleet);
            assert(tray.shown == Badge::Attention);
            tray.sync(app.real);
            assert(tray.shown == Badge::Clear);
            SendMessageW(hwnd, WM_CLOSE, 0, 0);
            assert(IsWindow(hwnd) && !IsWindowVisible(hwnd) && tray.installed);
            if (!tray.test()) {
                puts("Shell declined test notification.");
                return 3;
            }
            puts("Explorer accepted registration, badge transitions, close to tray and a test "
                 "notification.");
            Sleep(2500);
        }
        DestroyWindow(hwnd);
        assert(!app.tray.installed);
    }
    checkSharing();
    checkSharedSession();
    CoUninitialize();
    puts("Native form, validation, CRUD, pause, filter, shell and mode tests passed.");
}
