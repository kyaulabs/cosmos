#pragma once
#include "views.hpp"
#include "security.hpp"
#include "profiles.hpp"
#include "sharing_panel.hpp"
#ifndef _WIN32
#include "wayland/desktop.hpp"
#endif

inline void App::settings() {
    float x = railW + margin, y = H < 800 ? 110.f : 126.f, w = W - margin - x;
    if (!client())
        action(x + w - 154, y - 66, 154, L"Save settings", Check, [this] { checkPath(true); }, 1);
    else
        action(x + w - 154, y - 66, 154, L"Sync now", Refresh, [this] { session().nextSync = 0; }, 1);
    action(x + w - 326, y - 66, 160, L"Tray & alerts", Settings, [this] { setOverlay(TrayOptions); });
    action(x + w - 463, y - 66, 125, L"Sync", Globe, [this] { beginSharing(); }, server() || client() ? 3 : 0);
    bool shortWindow = H < 800;
    float connection = shortWindow ? 260.f : 314.f;
    fill(at(x, y, w, connection), panel, 12);
    outline(at(x, y, w, connection), border, 12);
    float a = x + 26;
    if (client()) {
        const auto &state = session();
        const auto &endpoint = remote().link;
        icon(Padlock,a + 11,y + 36,23,purple);
        text(L"COSMOS client",a + 36,y + 18,w - 270,34,19,white,600);
        action(x + w - 180,y + 16,154,L"Connection",Settings,[this] { beginSharing(); });
        text(endpoint.address + L"  ·  TCP " + to_wstring(endpoint.port),a,y + 73,w - 60,32,19,body,600);
        text(state.status,a,y + 113,w - 66,32,15,state.linked ? mint : gold,600);
        text(state.lastSync ? L"Last sync   " + age(state.lastSync) : L"Waiting for the first sync",a,y + 150,w - 60,28,14,muted);
        text(L"For this profile, the server runs SSH checks and saves results. Reports stay in memory here.",
             a,y + connection - 56,w - 60,28,14,body);
        y += connection + (shortWindow ? 14 : 18);
        fill(at(x,y,w,150),panel,12);
        outline(at(x,y,w,150),border,12);
        icon(Pulse,a+11,y+32,23,cyan);
        text(L"Monitoring",a+37,y+14,w-80,34,19,white,600);
        text(state.lastSync ? state.mirror.label.name + L"   ·   " + to_wstring(state.mirror.fleet.hosts.size()) + L" servers"
                      : L"No reports received yet",a,y+56,w-60,28,15,body);
        text(L"Manage this inventory and its schedules on the COSMOS server.",a,y+93,w-60,26,14,muted);
        y += 150 + (shortWindow ? 14 : 18);
    } else {
    icon(Terminal, a + 11, y + 36, 23, purple);
#ifdef _WIN32
    action(x + w - 201, y + 16, 175, L"Import / Export", FolderIcon, [this] { transferForm(); });
    text(L"MSYS2 connection", a + 37, y + 18, w - 80, 34, 19, white, 600);
    text(L"COSMOS uses the SSH config, known hosts and YubiKey agent in your login shell.", a, y + 57,
         w - 60, 24, 14, muted);
    text(L"Installation folder", a, y + 94, 230, 23, 14, body, 600);
    input(6, a, y + 124, w - 304, L"C:\\msys64");
    action(x + w - 264, y + 125, 108, L"Browse", FolderIcon, [this] { browse(); });
    action(x + w - 146, y + 125, 120, L"Check path", None, [this] { checkPath(false); });
    text(pathInfo.empty() ? L"Choose the root folder containing usr\\bin\\ssh.exe." : pathInfo, a, y + 169,
         w - 55, 22, 13,
         pathInfo.empty() ? muted
         : okPath         ? mint
                          : pink);
#else
    bool packaged = desktop::packagedLauncher();
    action(x + w - (packaged ? 201 : 365), y + 16, 175, L"Import / Export", FolderIcon,
           [this] { transferForm(); });
    if (!packaged)
        action(x + w - 178, y + 16, 152, L"Install icon", Box, [this] {
            auto error = desktop::configure(false);
            toast(error ? wide(error) : L"COSMOS launcher and icon installed.");
        });
    text(L"Linux connection", a + 37, y + 18, w - 80, 34, 19, white, 600);
    text(L"COSMOS uses your existing SSH configuration, known hosts and login shell.", a, y + 57, w - 60,
         24, 14, muted);
    text(L"SSH executable", a, y + 94, 230, 23, 14, body, 600);
    input(6, a, y + 124, w - 212, L"/bin/ssh");
    action(x + w - 171, y + 125, 145, L"Check tools", Check, [this] { checkPath(false); });
    text(pathInfo.empty() ? L"Use an absolute path to an OpenSSH-compatible client." : pathInfo, a, y + 169,
         w - 55, 22, 13,
         pathInfo.empty() ? muted
         : okPath         ? mint
                          : pink);
#endif
    float shellX = a + (shortWindow ? 112 : 0), shellY = y + (shortWindow ? 204 : 240);
    text(L"Login shell", a, shortWindow ? shellY + 7 : y + 208, 108, 22, 14, body, 600);
    action(
        shellX, shellY, 104, L"fish", Terminal,
        [this] {
            proposed.fish = true;
            pathInfo.clear();
        },
        proposed.fish ? 3 : 0);
    action(
        shellX + 115, shellY, 104, L"bash", Terminal,
        [this] {
            proposed.fish = false;
            pathInfo.clear();
        },
        !proposed.fish ? 3 : 0);
    text(L"Used locally for SSH. The remote account keeps its own shell.", shellX + 244, shellY,
         x + w - shellX - 270, 36, 13.5f, muted);
    y += connection + (shortWindow ? 14 : 18);
    fill(at(x, y, w, 230), panel, 12);
    outline(at(x, y, w, 230), border, 12);
    icon(Pulse, a + 11, y + 32, 23, cyan);
    text(L"Monitoring", a + 37, y + 14, w - 80, 34, 19, white, 600);
    float right = x + w - 26;
    if (server()) {
        text(listener.listening() ? L"Server   ·   TLS on port " + to_wstring(link.port) : syncStatus,
             a + 200,y + 14,w - 258,34,14,listener.listening() ? mint : gold,600,End);
    } else {
    text(live ? L"Demo mode" : L"Demo mode   ·   All SSH checks paused", right - 354, y + 14,
         298, 34, 14, live ? body : purple, 500, End);
    fill(at(right - 43, y + 21, 43, 22), live ? 0x393e53 : purple, 11);
    circle(right - (live ? 32 : 11), y + 32, 8, live ? white : 0x241b45);
    hit(at(right - 145, y + 12, 147, 39), [this] { changeMode(); });
    }
    text(L"SSH, services and routine security", a, y + 62, 320, 28, 14, body, 600);
    float b = x + w - 26 - (75.f * updateIntervals.size() - 8);
    for (int n : serviceIntervals) {
        action(b, y + 57, 106, to_wstring(n / 60) + L" min", None,
               [this, n] { proposed.seconds = n; }, proposed.seconds == n ? 3 : 0);
        b += 112;
    }
    auto hoursRow = [&](float top, int Prefs::*setting) {
        line(a, top - 10, x + w - 26, top - 10, border);
        float left = x + w - 26 - (75.f * updateIntervals.size() - 8);
        for (int hours : updateIntervals) {
            auto label = hours == 168 ? L"Weekly" : hours == 24 ? L"Daily" : to_wstring(hours) + L"h";
            action(left, top, 67, label, None, [this, setting, hours] { proposed.*setting = hours; },
                   proposed.*setting == hours ? 3 : 0);
            left += 75;
        }
    };
    text(L"Extended security checks", a, y + 110, w - 504, 23, 14, body, 600);
    text(L"Kernel baseline, AppArmor, auditd and pending files", a, y + 132, w - 504, 23, 13, muted);
    hoursRow(y + 115, &Prefs::securityHours);
    text(L"Package updates", a, y + 176, w - 504, 32, 14, body, 600);
    hoursRow(y + 173, &Prefs::updateHours);
    y += 230 + (shortWindow ? 14 : 18);
    }
    fill(at(x, y, w, 68), panel, 12);
    outline(at(x, y, w, 68), border, 12);
    text(L"Row height", a, y + 14, 112, 38, 14, body, 600);
    action(
        a + 108, y + 15, 110, L"Default", None,
        [this] {
            compact = false;
            persist();
        },
        !compact ? 3 : 0);
    action(
        a + 228, y + 15, 110, L"Compact", None,
        [this] {
            compact = true;
            persist();
        },
        compact ? 3 : 0);
    float s = x + w - 376;
    text(L"Artwork", s, y + 14, 110, 38, 14, body, 600);
    action(
        s + 101, y + 15, 118, L"Planets", Globe,
        [this] {
            plain = false;
            persist();
        },
        !plain ? 3 : 0);
    action(
        s + 231, y + 15, 118, L"Minimal", Server,
        [this] {
            plain = true;
            persist();
        },
        plain ? 3 : 0);
}
inline void App::transferPanel() {
    float x = floorf((W - 596) / 2), y = floorf((H - 484) / 2), a = x + 28;
    fill(at(x, y, 596, 484), panel, 14);
    outline(at(x, y, 596, 484), border, 14);
    text(L"Transfer servers", a, y + 18, 460, 38, 23, white, 600);
    icon(Close, x + 557, y + 37, 18, body);
    hit(at(x + 536, y + 16, 42, 42), [this] { close(); });
    for (bool out : {true, false})
        action(a + (out ? 0 : 137), y + 71, 126, out ? L"Export" : L"Import", None, [this, out] {
            exporting = out;
            setOverlay(InventoryTransfer);
        }, exporting == out ? 3 : 0);
    text(profiles.current.name + L"   ·   " + to_wstring(real.hosts.size()) + L" servers", a + 285, y + 71, 255, 38, 14, muted, 500, End);
    text(exporting ? L"Encrypt this profile’s servers and groups. Settings stay here."
                   : L"Add new servers paused. Duplicates are skipped. Settings stay here.",
         a, y + 122, 540, 26, 14, body);
    text(L"Server file   ·   ~/ means your home folder", a, y + 168, 540, 24, 14, body, 600);
    input(9, a, y + 197, 540, L"~/servers.cosmosx");
    text(L"Passphrase", a, y + 256, 257, 23, 14, body, 600);
    input(10, a, y + 285, exporting ? 262.f : 540.f, exporting ? L"At least 12 characters" : L"File passphrase");
    if (exporting) {
        text(L"Confirm passphrase", a + 278, y + 256, 262, 23, 14, body, 600);
        input(11, a + 278, y + 285, 262, L"Repeat passphrase");
    }
    text(exporting ? L"Use a new filename. You’ll need this passphrase on the other computer."
                   : L"Only import files from someone you trust. Review servers before resuming.",
         a, y + 340, 540, 24, 13, muted);
    text(problem, a, y + 372, 540, 25, 13, pink);
    action(a + 246, y + 417, 108, L"Cancel", None, [this] { close(); });
    action(a + 366, y + 417, 174, exporting ? L"Export servers" : L"Import servers", None,
           [this] { transferServers(); }, 1);
}

inline void App::trayOptions() {
    float x = floorf((W - 576) / 2), y = floorf((H - 572) / 2), a = x + 30;
    fill(at(x, y, 576, 572), panel, 14);
    outline(at(x, y, 576, 572), 0x393d53, 14);
    text(L"Tray & alerts", a, y + 20, 435, 38, 23, white, 600);
    icon(Close, x + 538, y + 38, 18, body);
    hit(at(x + 518, y + 18, 40, 40), [this] { close(); });
#ifndef _WIN32
    if (!tray.installed) {
        text(L"Minimize to keep monitoring. Closing the window quits COSMOS.", a, y + 73, 519, 24, 14, body);
        text(L"For a tray icon on GNOME, enable the AppIndicator extension.", a, y + 98, 519, 24, 14, muted);
    } else
#endif
    {
        text(L"Close or minimize to keep COSMOS running in the system tray.", a, y + 73, 519, 24, 14, body);
        text(L"Use Exit COSMOS in the tray menu to quit.", a, y + 98, 519, 24, 14, muted);
    }
    auto toggle = [&](float top, wstring name, bool value, Action fn) {
        text(name, a, top, 419, 36, 14, white, 500);
        fill(at(x + 502, top + 8, 43, 22), value ? purple : 0x393e53, 11);
        circle(x + (value ? 534 : 513), top + 19, 8, value ? 0x241b45 : white);
        hit(at(a, top, 516, 38), fn);
    };
    auto changeStyle = [this](bool mono, bool black) {
        tray.monochrome = mono;
        tray.blackIcon = black;
        trayImages = {};
        saveTrayStyle();
        tray.sync(traySummary());
        repaint();
    };
    toggle(y + 137, L"Monochrome tray icon", tray.monochrome, [this, changeStyle] {
        changeStyle(!tray.monochrome, tray.blackIcon);
    });
    if (tray.monochrome) {
#ifdef _WIN32
        for (bool black : {false, true}) {
            float left = x + (black ? 385 : 293);
            bool activeInk = black == tray.blackIcon;
            auto box = at(left, y + 140, 86, 32);
            fill(box, activeInk ? 0x30294a : 0x10121e, 7);
            outline(box, activeInk ? 0x665288 : border, 7);
            circle(left + 17, y + 156, 6, black ? 0 : 0xffffff);
            if (black)
                circle(left + 17, y + 156, 6, muted, 1);
            text(black ? L"Black" : L"White", left + 30, y + 140, 54, 32, 14,
                 activeInk ? purple : body, 600);
            hit(box, [changeStyle, black] { changeStyle(true, black); });
        }
#else
        circle(x + 338, y + 156, 6, tray.theme.foreground());
        if (tray.theme.darkInk())
            circle(x + 338, y + 156, 6, muted, 1);
        text(L"System color", x + 353, y + 140, 123, 32, 14, body, 500);
#endif
    }
    for (int i = 0; i < 3; i++) {
        float m = y + 211 + i * 49;
        if (!trayImages[i]) {
#ifdef _WIN32
            auto source = Tray::makeIcon(Badge(i), 40, tray.iconInk());
            if (source) {
                ComPtr<IWICBitmap> bitmap;
                ComPtr<IWICFormatConverter> rgba;
                if (SUCCEEDED(wic->CreateBitmapFromHICON(source, &bitmap)) &&
                    SUCCEEDED(wic->CreateFormatConverter(&rgba)) &&
                    SUCCEEDED(rgba->Initialize(bitmap.Get(), GUID_WICPixelFormat32bppPBGRA,
                                               WICBitmapDitherTypeNone, nullptr, 0,
                                               WICBitmapPaletteTypeCustom)))
                    rt->CreateBitmapFromWicBitmap(rgba.Get(), &trayImages[i]);
                DestroyIcon(source);
            }
#else
            trayImages[i] = trayIcon(i, 40, tray.iconTint());
#endif
        }
#ifdef _WIN32
        if (tray.iconInk() == TrayInk::Black)
#else
        if (tray.monochrome && tray.theme.darkInk())
#endif
            fill(at(a - 3, m - 20, 40, 40), white, 8);
        if (trayImages[i])
            draw(trayImages[i], at(a, m - 17, 34, 34));
        text(i == 0   ? L"Clear"
             : i == 1 ? L"Attention"
                      : L"Offline",
             a + 52, m - 14, 96, 28, 15,
             i == 0   ? white
             : i == 1 ? 0xffd152
                      : pink,
             600);
        text(i == 0   ? L"No current alerts"
             : i == 1 ? (tray.includeUpdates ? L"Access, service or update issues"
                                             : L"Access, service or check issues")
                      : L"At least one SSH endpoint is unreachable",
             a + 159, m - 14, 356, 28, 14, body);
    }
    line(a, y + 350.5f, x + 546, y + 350.5f, border);
    toggle(y + 363, L"Notify on live status changes", tray.enabled, [this] { toggleAlerts(); });
    toggle(y + 409, L"Include pending updates in the badge and alerts", tray.includeUpdates, [this] {
        tray.includeUpdates = !tray.includeUpdates;
        persist();
        tray.sync(traySummary());
    });
    text(!problem.empty() ? problem
                          : L"Demo servers affect the badge only. System settings control banners.",
         a, y + 457, 517, 25, 13, muted);
    action(a, y + 505, 184, L"Test notification", Pulse, [this] {
        problem = tray.test() ? L"Test sent. Check your notification settings if hidden."
                              : L"The notification service is unavailable.";
    });
    action(x + 436, y + 505, 110, L"Done", Check, [this] { close(); }, 1);
}

inline void App::serverPanel(const Host &h, float top, float bottom) {
    float tx = railW + margin, right = W - margin, w = right - tx;
    bool updates = reportTab == 7;
    float step = H < 800 ? 40.f : 48.f;
    float y = top;
    security::card(*this, at(tx, y, w, bottom - y));
    int n = updates ? int(h.packages.size()) : int(h.units.size());
    icon(updates ? Box : Pulse, tx + 26, y + 26, 19, purple);
    text(wstring(updates ? L"Package updates" : L"Services") + L"   ·   " + to_wstring(n),
         tx + 46, y, w - 206, 52, 18, white, 600);
    if (updates || !h.watch.empty())
        checkButton(h, updates ? L"packages" : L"services", right - 140, y + 25);
    wstring source = h.debian() ? L"Debian · local APT indexes" : L"Arch repositories";
    if (!h.aurWarning.empty())
        source += L"   ·   " + h.aurWarning;
    else if (!h.helper().empty())
        source += L" + AUR (" + h.helper() + L")";
    wstring note = updates ? (!h.packageNote.empty() ? h.packageNote : h.lastPackages ?
                             source : h.debian() ? L"Waiting for APT…" : L"Waiting for checkupdates…")
                          : L"systemd units   ·   " + to_wstring(h.issues()) + L" with issues";
    if (!updates && h.servicesChecked() && !h.watch.empty())
        note += L"   ·   " + age(h.servicesChecked());
    text(h.online() ? note : L"Last known results   ·   " + note, tx + 20, y + 45, w - 180, 26, 14, muted);
    y += 82;
    int rows = max(1, int((bottom - y - 6) / step));
    limit = max(0, n - rows);
    scroll = std::clamp(scroll, 0, limit);
    if (!n)
        text(updates ? (h.currentPackages() ? L"No package updates available." : L"No package data.")
             : h.watch.empty() ? L"No services selected." : L"Waiting for a service check…",
             tx + 20, y + 22, w - 40, 30, 15, body, 500, Center);
    for (int i = scroll; i < min(n, rows + scroll); ++i) {
        line(tx + 20, y, right - 20, y, border);
        if (updates) {
            auto &p = h.packages[i];
            float label = w * .43f - 26;
            if (p.aur)
                label = min(label, measure(p.name, 14, 600) + 66.f);
            packageLabel(p, tx + 20, y + step / 2, label);
            text(p.from + L" → " + p.to, tx + w * .43f, y, w * .57f - 20, step, 13, body, 400, End, true);
        } else {
            auto &u = h.units[i];
            auto c = !h.online() ? muted : u.good() ? mint : u.issue() ? pink : muted;
            circle(tx + 24, y + step / 2, 3.5f, c);
            text(u.name + L".service", tx + 40, y, w - 208, step, 14, body, 400, Start, true);
            text(u.status() + (u.active == L"active" && u.sub == L"exited" ? L" (exited)" : L""),
                 right - 173, y, 153, step, 14, c, 500, End);
        }
        y += step;
    }
    if (limit)
        fill(at(right - 7, top + 82 + step * rows * scroll / n, 3, step * rows * rows / n), 0x535972, 2);
}

inline void App::dialog() {
    bool host = overlay == ServerForm, grp = overlay == GroupForm;
    bool detailsOnly = host && !needsVerification();
    int groupRows = max(1, (int(fleet().groups.size()) + 3) / 4);
    float w = host ? 636.f : 540.f, h = host   ? 574.f + (groupRows - 1) * 40
                                        : grp  ? 336.f
                                               : 234.f;
    float x = floorf((W - w) / 2), y = floorf((H - h) / 2), a = x + 28, end = x + w - 28, bottom = y + h;
    fill(at(x, y, w, h), panel, 15);
    outline(at(x, y, w, h), 0x393d53, 15);
    wstring title = host                      ? (draft.id ? L"Edit server" : L"Add server")
                    : grp                     ? (groupDraft.id ? L"Edit group" : L"New group")
                    : overlay == RemoveServer ? L"Remove server?"
                                              : L"Remove group?";
    text(title, a, y + 20, w - 110, 37, 23, white, 600);
    auto back = [this] { close(); };
    icon(Close, end - 8, y + 36, 19, body);
    hit(at(end - 28, y + 15, 40, 40), back);
    if (host) {
        text(detailsOnly ? L"Only a change to the hostname, IP or SSH alias requires a new SSH test."
             : live      ? L"Verify SSH access before monitoring this server."
                         : L"Demo data   ·   This form simulates SSH. Turn off Demo in Settings to connect.",
             a, y + 60, w - 56, 25, 14, muted);
        auto edit = [&](int i, const wstring &label, float X, float Y, float width, wstring hint) {
            text(label, X, Y, width, 23, 13.5f, body, 600);
            input(i, X, Y + 30, width, hint);
        };
        edit(1, L"Display name", a, y + 103, 220, L"polaris");
        edit(2, L"Hostname, IP or SSH alias", a + 236, y + 103, 344, L"polaris.example.net");
        edit(3, L"SSH user", a, y + 190, 174, L"From SSH config");
        edit(4, L"Port", a + 190, y + 190, 92, L"Default");
        edit(7, L"WireGuard IP  ·  optional", a + 298, y + 190, 282, L"Fallback if unreachable");
        icon(SpiralGate, end - 12, y + 201, 17, wireguardColor);
        text(L"Groups", a, y + 278, 200, 22, 14, body, 600);
        if (!trim(inputs[7].value).empty())
            text(L"WireGuard group added automatically", a + 165, y + 278, 415, 22, 13,
                 wireguardColor, 500, End);
        int k = 0;
        for (auto &g : fleet().groups) {
            float ax = a + 147 * (k % 4), ay = y + 308 + 40 * (k / 4);
            auto r = at(ax, ay, 139, 34);
            bool on = draft.groups.contains(g.id);
            fill(r, on ? 0x2d2848 : hot(r) ? hover : field, 6);
            outline(r, on ? purple : border, 6);
            auto label = groupLabel(g);
            icon(label.glyph, ax + 18, ay + 17, 16, label.tint);
            text(label.name, ax + 35, ay, 86, 33, 13, on ? white : body, 500);
            if (on)
                icon(Check, ax + 123, ay + 17, 14, purple, 2);
            if (!verifying)
                hit(r, [this, id = g.id] {
                    if (!draft.groups.erase(id))
                        draft.groups.insert(id);
                });
            k++;
        }
        if (!k)
            text(L"No groups yet. Create a group in the sidebar.", a, y + 307, 520, 36, 14, muted);
        edit(5, L"Services to watch", a, bottom - 210, 390, L"sshd, nftables, docker");
        text(L"Separate services with commas.", a, bottom - 135, 380, 22, 13, muted);
        if (draft.debian()) {
            text(L"Package source", a + 406, bottom - 210, 174, 22, 14, body, 600);
            text(L"Debian APT", a + 406, bottom - 178, 174, 30, 14, white);
            text(L"Local indexes", a + 406, bottom - 135, 174, 22, 13, muted);
        } else {
            edit(8, L"AUR helper", a + 406, bottom - 210, 174, L"Auto-detect");
            text(L"Arch only · paru or yay", a + 406, bottom - 135, 174, 22, 13, muted);
        }
        if (verifying)
            text(live ? L"Testing SSH… Touch your YubiKey if prompted." : L"Simulating the SSH check…", a,
                 bottom - 99, w - 56, 24, 14, cyan);
    } else if (grp) {
        text(L"Group name", a, y + 75, 340, 22, 14, body, 600);
        input(1, a, y + 104, w - 56, L"Production");
        text(L"Icon", a, y + 157, 200, 22, 14, body, 600);
        for (int i = 0; i < 8; i++) {
            auto r = at(a + 61 * i, y + 187, 52, 42);
            fill(r, groupDraft.icon == i ? 0x322c4c : hot(r) ? hover : field, 6);
            outline(r, groupDraft.icon == i ? purple : border, 6);
            icon(groupIcons[i], r.left + 26, r.top + 21, 21, groupColors[i]);
            hit(r, [this, i] { groupDraft.icon = i; });
        }
        if (groupDraft.id)
            action(a, bottom - 61, 112, L"Remove", Trash, [this] { setOverlay(RemoveGroup); }, 2);
    } else {
        bool server = overlay == RemoveServer;
        text(server ? fleet().get(selected)->name : groupDraft.name, a, y + 69, w - 56, 26, 16, white, 600);
        text(server ? L"Stop monitoring and remove this local record only."
                    : L"Remove this label from all servers. The servers stay in COSMOS.",
             a, y + 106, w - 56, 28, 14, muted);
    }
    if (!problem.empty())
        text(problem, a, bottom - (host ? 101 : 103), w - 56, 31, 13.5f, pink, 500);
    float width = host ? 176.f : 137.f;
    action(end - width - 109, bottom - 61, 99, L"Cancel", None, back);
    if (verifying) {
        fill(at(end - width, bottom - 61, width, 38), 0x302c48, 7);
        text(L"Checking…", end - width, bottom - 61, width, 38, 14, purple, 600, Center);
    } else
        action(
            end - width, bottom - 61, width,
            host   ? (detailsOnly ? L"Save changes" : L"Test SSH & save")
            : grp  ? L"Save group"
                   : L"Remove",
            host   ? (detailsOnly ? Check : Terminal)
            : grp  ? Check
                   : Trash,
            [this] {
                if (overlay == ServerForm)
                    saveHost();
                else if (overlay == GroupForm)
                    saveGroup();
                else if (overlay == RemoveServer) {
                    if (live && jobProfile == profiles.current.id && jobHost == selected)
                        abandon();
                    std::erase_if(fleet().hosts, [this](auto &h) { return h.id == selected; });
                    persist();
                    showReport(0);
                    toast(L"Server removed.");
                } else {
                    fleet().removeGroup(groupDraft.id);
                    persist();
                    go(Inventory);
                    toast(L"Group removed.");
                }
            },
            host || grp ? 1 : 2);
}
inline void App::render() {
    hits.clear();
    for (auto &in : inputs)
        in.visible = false;
    clear(bg);
    blocking = overlay != Closed;
    sidebar();
    header();
    if (page == Preferences)
        settings();
    else if (page == Security) {
        if (auto *h = fleet().get(reportId))
            securityReport(*h);
        else
            securityFleet();
    } else {
        float top = H < 800 ? 109.f : 126.f;
        if (page == Dashboard) {
            summary(top);
            top += H < 800 ? 115 : 136;
        }
        list(top);
    }
    if (overlay != Closed) {
        blocking = false;
        if (overlay != ReportPicker)
            fill(at(0, 0, W, H), 0x04050c, 0, .69f);
        if (overlay == Workspace || overlay == ProfileForm || overlay == RemoveProfile)
            profilePanel();
        else if (overlay == SecurityDetails)
            securityDetails();
        else if (overlay == ReportFinding || overlay == ReportPolicy || overlay == ReportPicker || overlay == ReportScope)
            reportOverlay();
        else if (overlay == TrayOptions)
            trayOptions();
        else if (overlay == InventoryTransfer)
            transferPanel();
        else if (overlay == SharingOptions)
            sharingPanel();
        else
            dialog();
    }
#ifdef _WIN32
    bool maximized = window && IsZoomed(window);
#endif
    {
        for (int i = 0; i < 3; i++) {
            float x = W - 138 + 46 * i;
            auto r = at(x, 0, 46, 34);
            if (hot(r))
                fill(r, i == 2 ? 0xc42b42 : hover);
            icon(i == 0   ? Minus
                 : i == 1 ? (maximized ? Restore : Maximize)
                          : Close,
                 x + 23, 17, 16, hot(r) ? white : muted, 1.5f);
            hit(r, [this, i] {
#ifdef _WIN32
                if (i == 2)
                    PostMessageW(window, WM_CLOSE, 0, 0);
                else if (i == 0)
                    hideToTray();
                else
                    ShowWindow(window, IsZoomed(window) ? SW_RESTORE : SW_MAXIMIZE);
#else
                if(windowAction) windowAction(i);
#endif
            });
        }
    }
#ifdef _WIN32
    for (auto &in : inputs)
        if (in.h && !in.visible)
            ShowWindow(in.h, SW_HIDE);
#else
    if (editing >= 0 && !inputs[editing].visible)
        editing = -1;
#endif
    if (keyboard && focus >= 0 && focus < int(hits.size()))
        outline(hits[focus].r, purple, 6, 2);
    bool warning = storage.blocked || storage.unsaved || cacheFailed;
    if ((warning || notifyUntil > now()) && overlay != ServerForm && overlay != GroupForm) {
        float x = W / 2 - 193;
        fill(at(x, H - 74, 386, 46), 0x282540, 9);
        outline(at(x, H - 74, 386, 46), 0x584c89, 9);
        bool alert = warning || noticeWarning;
        icon(alert ? Warning : CheckCircle, x + 24, H - 51, 19, alert ? gold : mint);
        wstring message = storage.blocked   ? L"Profile unavailable. Changes are temporary."
                          : storage.unsaved ? L"Unsaved changes. Check local storage."
                          : cacheFailed     ? L"Could not save monitoring results."
                                            : notice;
#ifndef _WIN32
        if (storage.protectionFailed)
            message = storage.blocked ? L"Profile locked. Changes are temporary."
                                      : L"Encryption unavailable. Changes not saved.";
#endif
        text(message, x + 44, H - 75, 332, 46, 14, white, 500);
    }
}
