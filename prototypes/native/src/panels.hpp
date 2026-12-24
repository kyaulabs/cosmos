#pragma once
#include "views.hpp"
#include "security.hpp"
#include "profiles.hpp"
#ifndef _WIN32
#include "wayland/desktop.hpp"
#endif

inline void App::settings() {
    float x = railW + margin, y = H < 800 ? 110.f : 126.f, w = W - margin - x;
    action(x + w - 154, y - 66, 154, L"Save settings", Check, [this] { checkPath(true); }, 1);
    action(x + w - 326, y - 66, 160, L"Tray & alerts", Settings, [this] { setOverlay(TrayOptions); });
    text(storage.blocked   ? L"Session only"
         : storage.unsaved ? L"Unsaved"
                           : L"Local profile",
         x + w - 466, y - 66, 120, 38, 13, muted, 400, End);
    bool shortWindow = H < 800;
    float connection = shortWindow ? 260.f : 314.f;
    fill(at(x, y, w, connection), panel, 12);
    outline(at(x, y, w, connection), border, 12);
    float a = x + 26;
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
    action(x + w - 365, y + 16, 175, L"Import / Export", FolderIcon, [this] { transferForm(); });
    action(x + w - 178, y + 16, 152, L"Install icon", Box, [this] {
        auto error = desktop::configure(false);
        toast(error ? wide(error) : L"Plasma launcher and Dolphin icon installed.");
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
    text(live ? L"Demo mode" : L"Demo mode   ·   All SSH checks paused", right - 354, y + 14,
         298, 34, 14, live ? body : purple, 500, End);
    fill(at(right - 43, y + 21, 43, 22), live ? 0x393e53 : purple, 11);
    circle(right - (live ? 32 : 11), y + 32, 8, live ? white : 0x241b45);
    hit(at(right - 145, y + 12, 147, 39), [this] { changeMode(); });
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
    text(L"Kernel baseline, AppArmor, auditd and .pacnew", a, y + 132, w - 504, 23, 13, muted);
    hoursRow(y + 115, &Prefs::securityHours);
    text(L"Package updates", a, y + 176, w - 504, 32, 14, body, 600);
    hoursRow(y + 173, &Prefs::updateHours);
    y += 230 + (shortWindow ? 14 : 18);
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
    float x = floorf((W - 576) / 2), y = floorf((H - 522) / 2), a = x + 30;
    fill(at(x, y, 576, 522), panel, 14);
    outline(at(x, y, 576, 522), 0x393d53, 14);
    text(L"Tray & alerts", a, y + 20, 435, 38, 23, white, 600);
    icon(Close, x + 538, y + 38, 18, body);
    hit(at(x + 518, y + 18, 40, 40), [this] { close(); });
    text(L"Close or minimize to keep COSMOS running in the system tray.", a, y + 73, 519, 24, 14, body);
    text(L"Right-click the icon and choose Exit COSMOS to quit.", a, y + 98, 519, 24, 14, muted);
    for (int i = 0; i < 3; i++) {
        float m = y + 161 + i * 49;
        if (!trayImages[i]) {
#ifdef _WIN32
            auto source = Tray::makeIcon(Badge(i), 40);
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
            trayImages[i] = trayIcon(i, 40);
#endif
        }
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
    line(a, y + 300.5f, x + 546, y + 300.5f, border);
    auto toggle = [&](float top, wstring name, bool value, Action fn) {
        text(name, a, top, 419, 36, 14, white, 500);
        fill(at(x + 502, top + 8, 43, 22), value ? purple : 0x393e53, 11);
        circle(x + (value ? 534 : 513), top + 19, 8, value ? 0x241b45 : white);
        hit(at(a, top, 516, 38), fn);
    };
    toggle(y + 313, L"Notify on live status changes", tray.enabled, [this] { toggleAlerts(); });
    toggle(y + 359, L"Include pending updates in the badge and alerts", tray.includeUpdates, [this] {
        tray.includeUpdates = !tray.includeUpdates;
        persist();
        tray.sync(traySummary());
    });
    text(!problem.empty() ? problem
                          : L"Demo servers affect the badge only. System settings control banners.",
         a, y + 407, 517, 25, 13, muted);
    action(a, y + 455, 184, L"Test notification", Pulse, [this] {
        problem = tray.test() ? L"Test sent. Check your notification settings if hidden."
                              : L"The notification service is unavailable.";
    });
    action(x + 436, y + 455, 110, L"Done", Check, [this] { close(); }, 1);
}
inline vector<IconLabel> inspectorGroups(const Fleet &fleet, const Host &host) {
    vector<IconLabel> groups;
    for (auto &g : fleet.groups)
        if (host.groups.contains(g.id))
            groups.push_back(groupLabel(g));
    if (host.inGroup(wireguardGroup))
        groups.push_back({SpiralGate, wireguardColor, L"WireGuard"});
    return groups;
}

// Keep each glyph next to its name. Reserve space for every group in at most
// three rows, including the optional tunnel, even at the smallest window size.
inline float drawInspectorGroups(Canvas &canvas, const vector<IconLabel> &groups, float right, float y) {
    if (groups.empty())
        return y;
    constexpr int available = 378, gap = 24, inset = 21;
    const int count = int(groups.size()), columns = (count + 2) / 3;
    const int cap = (available + gap) / columns - gap;
    vector<int> widths;
    for (auto &g : groups)
        widths.push_back(min(cap, inset + canvas.measure(g.name, 14, 500) + 1));
    for (int first = 0; first < count;) {
        int next = first + 1, width = widths[first];
        while (next < count && width + gap + widths[next] <= available)
            width += gap + widths[next++];
        float left = right - width;
        for (int i = first; i < next; ++i) {
            if (i != first)
                canvas.text(L"/", left - gap, y, gap, 32, 13, faint, 400, Center);
            auto &g = groups[i];
            canvas.icon(g.glyph, left + 7, y + 16, 14, g.tint, 1.8f);
            canvas.text(g.name, left + inset, y, float(widths[i] - inset), 32, 14, white, 500, End);
            left += widths[i] + gap;
        }
        first = next;
        if (first < count)
            y += 24;
    }
    return y;
}

inline void App::inspector() {
    Host *current = fleet().get(selected);
    if (!current)
        return;
    Host &h = *current;
    float w = 536, x = W - w, a = x + 28, end = W - 28;
    hit(at(0, 0, x, H), [this] { close(); });
    fill(at(x, 0, w, H), 0x121522);
    line(x + .5f, 0, x + .5f, H, 0x313449);
    icon(Left, a + 7, 34, 16, body, 2);
    text(L"Back", a + 20, 19, 80, 28, 14, body, 500);
    hit(at(a - 4, 13, 104, 40), [this] { close(); });
    action(end - 36, 15, 36, L"", Close, [this] { close(); }, 0, 36);
    avatar(h.art, a + 28, 103, 66);
    float titleWidth = w - (h.onWireguard() ? 250 : 220);
    text(h.name, a + 76, 65, titleWidth, 40, 26, white, 600);
    text(h.address, a + 77, 105, titleWidth + 10, 27, 13.5f, h.addressTint(false),
         h.online() && !h.onWireguard() ? 600 : 400, Start, true);
    if (h.onWireguard())
        tunnelStatus(h, end - 98, 95, 98);
    else {
        circle(end - 78, 95, 4, h.tint());
        text(h.status(), end - 65, 82, 65, 25, 14, h.tint(), 600);
    }
    auto tabs = [&](float top) {
        const wstring names[] = {
            L"Services  " + to_wstring(h.watch.size()),
            L"Updates  " + (h.currentPackages() ? to_wstring(h.packages.size()) : L"—"),
            L"SSH activity  " + (h.journalAvailable ? to_wstring(h.sshEvents.size()) +
                                                   (h.journalLimited ? L"+" : L"") : L"—"),
            L"Security"};
        constexpr Icon icons[] = {Pulse, Box, Terminal, Shield};
        constexpr int stops[] = {0, 110, 230, 380, 480};
        line(a, top + 45, end, top + 45, border);
        for (int i = 0; i < 4; ++i) {
            float x = a + stops[i], width = float(stops[i + 1] - stops[i]);
            auto r = at(x, top, width, 44);
            Color tint = i == section ? purple : hot(r) ? white : muted;
            icon(icons[i], x + 10, top + 21, 18, tint, 2);
            text(names[i], x + 24, top, width - 25, 41, 13.5f, tint, 600);
            hit(r, [this, i] { section = i; detailScroll = 0; });
            if (i == section)
                fill(at(x, top + 43, width - 9, 3), purple, 1);
        }
    };
    if (section == 3) {
        tabs(144);
        securityPanel(h, 208);
        return;
    }
    action(a, 151, 122, L"Refresh", Refresh, [this] { refresh(selected); });
    action(a + 132, 151, 118, h.paused ? L"Resume" : L"Pause", h.paused ? Play : Pause,
           [this] { togglePause(selected); });
    action(end - 165, 151, 114, L"Edit", Edit, [this] { hostForm(selected); });
    action(end - 40, 151, 40, L"", Trash, [this] { setOverlay(RemoveServer); }, 2);
    float y = 211;
    auto info = [&](const wstring &title, const wstring &value, Color c = white) {
        text(title, a, y, 158, 32, 14, muted);
        text(value, a + 161, y, w - 217, 32, 14, c, 500, End);
        y += 34;
    };
    auto groups = inspectorGroups(fleet(), h);
    if (groups.empty())
        info(L"Groups", L"Ungrouped");
    else {
        text(L"Groups", a, y, 100, 32, 14, muted);
        y = drawInspectorGroups(*this, groups, end, y) + 34;
    }
    auto system = osLabel(h.os);
    if (system.glyph != None)
        icon(system.glyph, end - measure(system.name, 14, 500) - 14, y + 16, 17, system.tint);
    info(L"Operating system", system.name);
    info(L"Running kernel", h.kernel);
    info(L"SSH destination",
         (h.user.empty() ? L"" : h.user + L"@") + h.address + (h.port.empty() ? L"" : L"  ·  " + h.port),
         h.wireguard.empty() ? white : h.addressTint(false));
    if (!h.wireguard.empty()) {
        bool active = h.onWireguard();
        info(active ? L"WireGuard · active" : L"WireGuard fallback", h.wireguard, h.addressTint(true));
    }
    info(L"Last successful check", h.lastGood ? age(h.lastGood) : L"Never");
    y += 12;
    if (!h.reason.empty() || h.paused) {
        text(h.paused ? L"Monitoring paused. Values below are from the last check." : h.reason, a, y,
             w - 56, 30, 13, gold);
        y += 38;
    }
    tabs(y);
    y += 57;
    if (section == 2) {
        text(!h.online() ? L"Last known SSH activity   ·   UTC"
             : !h.journalAvailable ? L"Journal unavailable. Check systemd-journal access."
             : h.journalLimited ? L"Latest 200 events   ·   Last 24 hours   ·   UTC"
                                : L"Authentication events   ·   Last 24 hours   ·   UTC",
             a, y, w - 60, 24, 13, muted);
        y += 31;
    } else if (section == 1) {
        wstring source = L"Arch repositories";
        if (!h.aurWarning.empty())
            source += L"   ·   " + h.aurWarning;
        else if (!h.helper().empty())
            source += L" + AUR (" + h.helper() + L")";
        text(!h.packageNote.empty() ? h.packageNote
             : h.lastPackages       ? source + L"   ·   " + age(h.lastPackages)
                                    : L"Waiting for checkupdates…",
             a, y, w - 60, 24, 13, muted);
        y += 31;
    } else {
        text(!h.online() ? L"Last known systemd states"
                         : L"systemd units   ·   " + to_wstring(h.issues()) + L" with issues",
             a, y, w - 60, 24, 13, muted);
        y += 31;
    }
    int size = section == 2 ? int(h.sshEvents.size()) : section ? int(h.packages.size()) : int(h.units.size());
    int capacity = max(1, int((H - y - 28) / 46));
    detailLimit = max(0, size - capacity);
    detailScroll = std::clamp(detailScroll, 0, detailLimit);
    if (!size) {
        text(section == 2 ? (h.journalAvailable ? L"No matching SSH events." : L"No journal data.")
             : section ? (h.currentPackages() ? L"No package updates available." : L"No package data.")
             : h.watch.empty() ? L"No services selected."
                               : L"Waiting for a service check…",
             a, y + 22, w - 56, 30, 15, body, 500, Center);
    }
    for (int j = detailScroll; j < min(size, capacity + detailScroll); j++) {
        float m = y + 22 + 46 * (j - detailScroll);
        if (section == 2) {
            auto &event = h.sshEvents[j];
            text(event.time, a, m - 13, 78, 26, 13, muted, 400, Start, true);
            text(event.kind, a + 86, m - 13, 102, 26, 13.5f, gold, 500);
            text(event.address, a + 190, m - 13, w - 246, 26, 12, body, 400, End, true);
        } else if (section == 1) {
            auto &p = h.packages[j];
            packageLabel(p, a, m, 195);
            text(p.from + L" → " + p.to, a + 200, m - 13, w - 256, 26, 12.5f, body, 400, End, true);
        } else {
            auto &u = h.units[j];
            auto col = !h.online() ? muted : u.good() ? mint : u.issue() ? pink : muted;
            circle(a + 5, m, 3.5f, col);
            text(u.name + L".service", a + 21, m - 13, 276, 26, 13.5f, body, 400, Start, true);
            text(u.status() + (u.active == L"active" && u.sub == L"exited" ? L" (exited)" : L""), end - 168,
                 m - 13, 168, 25, 14, col, 500, End);
        }
        line(a, m + 22.5f, end, m + 22.5f, border);
    }
    if (detailLimit) {
        float hh = capacity * 46.f, len = hh * capacity / size;
        fill(at(W - 11, y + (hh - len) * detailScroll / detailLimit, 4, len), 0x535972, 2);
    }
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
    auto back = [this] {
        if (overlay == RemoveServer)
            showHost(selected);
        else
            close();
    };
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
            icon(groupIcons[g.icon], ax + 18, ay + 17, 16, groupColors[g.icon]);
            text(g.name == L"Virtual machines" ? L"VM" : g.name, ax + 35, ay, 86, 33, 13, on ? white : body,
                 500);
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
        edit(8, L"AUR helper", a + 406, bottom - 210, 174, L"Auto-detect");
        text(L"Separate services with commas.", a, bottom - 135, 380, 22, 13, muted);
        text(L"paru, yay or none", a + 406, bottom - 135, 174,
             22, 13, muted);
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
                    close();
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
        fill(at(0, 0, W, H), 0x04050c, 0, .69f);
        if (overlay == Inspector)
            inspector();
        else if (overlay == Workspace || overlay == ProfileForm || overlay == RemoveProfile)
            profilePanel();
        else if (overlay == SecurityDetails)
            securityDetails();
        else if (overlay == TrayOptions)
            trayOptions();
        else if (overlay == InventoryTransfer)
            transferPanel();
        else
            dialog();
    }
#ifdef _WIN32
    bool maximized = window && IsZoomed(window);
#endif
    if (overlay != Inspector) {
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
        float x = (overlay == Inspector ? W - 536 : W) / 2 - 193;
        fill(at(x, H - 74, 386, 46), 0x282540, 9);
        outline(at(x, H - 74, 386, 46), 0x584c89, 9);
        icon(warning ? Warning : CheckCircle, x + 24, H - 51, 19, warning ? gold : mint);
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
