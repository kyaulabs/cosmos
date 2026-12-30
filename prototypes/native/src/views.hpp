#pragma once
#include "app.hpp"
#include "version.h"
#include <string_view>

struct IconLabel {
    Icon glyph;
    Color tint;
    wstring name;
};

inline IconLabel groupLabel(const Group &group) {
    return {groupIcons[group.icon], groupColors[group.icon],
            group.name == L"Virtual machines" ? L"VM" : group.name};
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

inline IconLabel osLabel(const wstring &os) {
    if (os == L"Arch Linux")
        return {Arch, 0x42b6ed, os};
    if (os == L"Debian" || os.starts_with(L"Debian ")) {
        auto version = os.find_first_of(L"0123456789");
        return {Debian, 0xff507d, version == os.npos ? L"Debian" :
                L"Debian " + os.substr(version, os.find_first_not_of(L"0123456789.", version) - version)};
    }
    return {None, 0, os.empty() ? L"—" : os};
}

inline void App::action(float x, float y, float w, const wstring &label, Icon symbol, Action fn, int style,
                        float h) {
    auto r = at(x, y, w, h);
    bool over = hot(r);
    Color base = style == 1 ? 0xab98ff : style == 2 ? 0x3c2331 : style == 3 ? 0x302949 : panel;
    Color fg = style == 1 ? 0x1b1435 : style == 2 ? pink : style == 3 ? purple : white;
    fill(r, over ? mix(base, white, .085f) : base, 7);
    if (style != 1)
        outline(r, over ? 0x555c78 : style == 2 ? 0x603243 : style == 3 ? 0x58497b : 0x34384b, 7);
    if (symbol != None)
        icon(symbol, label.empty() ? x + w / 2 : x + 19, y + h / 2, 18, style ? fg : body, 2);
    float pad = symbol == None ? 0.f : 23.f;
    text(label, x + pad, y - 1, w - pad, h, 14, fg, 600, Center);
    hit(r, fn);
}
inline void App::packageLabel(const Package &p, float x, float y, float width) {
    if (p.aur) {
        fill(at(x + width - 48, y - 10, 39, 20), 0x302949, 5);
        text(L"AUR", x + width - 48, y - 11, 39, 21, 11, purple, 600, Center);
        width -= 54;
    }
    text(p.name, x, y - 13, width, 26, 14, white, 600);
}
inline void App::input(int i, float x, float y, float w, wstring hint, bool search) {
    auto &in = inputs[i];
    wstring mask;
    if (i >= 10)
        mask.assign(in.value.size(), L'•');
    const auto &display = i >= 10 ? mask : in.value;
    float height = search ? 36.f : 40.f;
    float extra = search ? 36.f : 12.f;
    auto r = at(x, y, w, height);
    fill(r, field, 7);
#ifdef _WIN32
    bool focused = window && in.h && in.h == GetFocus() && !blocking;
#else
    bool focused = editing == i && !blocking && !verifying;
#endif
    outline(r, focused ? purple : hot(r) ? 0x4b526b : 0x303548, 7);
    if (search)
        icon(Find, x + 17, y + 18, 17, muted, 2);
    float ww = w - extra - (search ? 32 : 12);
#ifdef _WIN32
    if (!blocking && window && !verifying) {
        if (!editHandle(i))
            return;
        if (in.value.empty() && !focused) {
            ShowWindow(in.h, SW_HIDE);
        } else {
            int fh = int(roundf(21 * zoom));
            RECT old{};
            GetWindowRect(in.h, &old);
            MapWindowPoints(nullptr, window, reinterpret_cast<POINT *>(&old), 2);
            int left = int(roundf((x + extra) * zoom)), top = int(roundf((y + height / 2 - 9.f) * zoom)),
                width = int(ww * zoom);
            if (left != old.left || top != old.top || width != old.right - old.left ||
                fh != old.bottom - old.top)
                SetWindowPos(in.h, nullptr, left, top, width, fh, SWP_NOZORDER | SWP_NOACTIVATE);
            SendMessageW(in.h, WM_SETFONT, WPARAM(font), FALSE);
            ShowWindow(in.h, SW_SHOWNOACTIVATE);
        }
        in.visible = true;
        hit(r, [this, i] { edit(i); });
        if (!capture)
            hits.back().edit = in.h;
    }
    if ((in.value.empty() && !focused) || blocking || capture || verifying)
#else
    if (!blocking && !verifying && !capture) {
        in.visible = true;
        hit(r, [this, i] { edit(i); });
        hits.back().edit = i;
    }
    if (focused) {
        clip(at(x + extra, y, ww, height));
        int cursor = measure(display.substr(0, caret)), other = measure(display.substr(0, anchor));
        float base = x + extra - max(0.f, cursor - ww + 3);
        fill(at(base + min(cursor, other), y + 7, float(abs(cursor - other)), height - 14), 0x44386b);
        text(display, base, y - 1, float(measure(display) + 4), height, 14);
        line(base + cursor, y + 10, base + cursor, y + height - 10, purple, 1.4f);
        unclip();
    } else
#endif
        text(display.empty() ? hint : display, x + extra, y - 1, ww, height, 14,
             in.value.empty() ? faint : white);
    if (search && !in.value.empty()) {
        icon(Close, x + w - 17, y + height / 2, 16, body);
        hit(at(x + w - 32, y, 32, height), [this] {
            setInput(0, L"");
            scroll = 0;
        });
    }
}
inline void App::sidebar() {
    fill(at(0, 0, railW, H), rail);
    int packageCount = 0;
    for (auto &h : fleet().hosts)
        if (h.currentPackages())
            packageCount += int(h.packages.size());
    auto nav = [&](float y, Icon ic, const wstring &s, bool active, Color c, Action fn, int n = -1) {
        auto r = at(14, y, railW - 28, 42);
        if (active || hot(r))
            fill(r, active ? 0x292443 : hover, 8);
        if (active)
            fill(at(14, y + 11, 3, 20), purple, 1.5f);
        icon(ic, 37, y + 21, 19, active && ic != SpiralGate ? purple : c, 1.85f);
        text(s, 58, y - 1, railW - 78 - (n >= 0 ? 32 : 0), 42, 14.5f, active ? 0xc8baff : body,
             active ? 600 : 500);
        if (n >= 0) {
            if (ic == Box)
                fill(at(railW - 59, y + 10, 34, 22), 0x2b2646, 6);
            text(to_wstring(n), railW - 59, y - 1, 34, 42, 13, ic == Box ? purple : muted, 500, Center);
        }
        hit(r, fn);
    };
    float step = H < 800 ? 43.f : 47.f;
    float start = H < 800 ? 82.f : 100.f;
    float gy = start + step * 5 + 70;
    int groupCount = int(fleet().groups.size()) + 1;
    float gstep = min(44.f, (H - gy - 85) / groupCount);
    float bottom = gy + gstep * groupCount;
    if (!plain && H - bottom > 172) {
        float sh = min(railW * 1.3625f, (H - bottom - 76) * 1.22f);
        clip(at(0, bottom, railW, H - bottom));
        stars(at(0, H - 76 - sh, railW, sh));
        for (int i = 0; i < 35; i++)
            fill(at(0, bottom + i, railW, 1), rail, 0, 1 - i / 35.f);
        unclip();
    }
    line(railW - .5f, 0, railW - .5f, H, border);
    drawLogo(at(26, H < 800 ? 20.f : 28.f, 152, 40.75f));
    nav(start, Overview, L"Overview", page == Dashboard, muted, [this] { go(Dashboard); });
    nav(start + step, Server, L"Servers", page == Inventory && !groupId, muted, [this] { go(Inventory); });
    nav(start + step * 2, Pulse, L"Services", page == Services, muted, [this] { go(Services); });
    nav(start + step * 3, Box, L"Updates", page == Updates, muted, [this] { go(Updates); }, packageCount);
    nav(start + step * 4, Shield, L"Security", page == Security, muted, [this] { go(Security); });
    line(22, gy - 52.5f, railW - 22, gy - 52.5f, border);
    text(L"SERVER GROUPS", 26, gy - 40, 146, 30, 11.5f, faint, 600);
    auto r = at(railW - 53, gy - 40, 32, 30);
    if (!client()) {
        if (hot(r))
            fill(r, hover, 6);
        icon(Plus, railW - 37, gy - 25, 17, body, 2);
        hit(r, [this] { groupForm(false); });
    }
    for (auto &g : fleet().groups) {
        int n = 0;
        for (auto &h : fleet().hosts)
            n += h.groups.contains(g.id);
        auto label = groupLabel(g);
        nav(gy, label.glyph, label.name, g.id == (page == Security && !reportId ? securityGroup : groupId), label.tint,
            [this, id = g.id] { chooseGroup(id); }, n);
        gy += gstep;
    }
    int routes = 0;
    for (auto &h : fleet().hosts)
        routes += h.inGroup(wireguardGroup);
    nav(gy, SpiralGate, L"WireGuard", (page == Security && !reportId ? securityGroup : groupId) == wireguardGroup, wireguardColor,
        [this] { chooseGroup(wireguardGroup); }, routes);
    line(20, H - 72.5f, railW - 20, H - 72.5f, border);
    nav(H - 57, Settings, L"Settings", page == Preferences, muted, [this] { go(Preferences); });
    text(L"v" COSMOS_WIDE(COSMOS_VERSION), railW - 100, H - 58, 70, 42, 12, faint, 400, End);
}
inline wstring age(Tick t) {
    if (!t)
        return L"Pending";
    Tick current = wallNow();
    auto sec = current > t ? (current - t) / 1000 : 0;
    if (sec < 5)
        return L"Just now";
    if (sec < 60)
        return to_wstring(sec) + L"s ago";
    if (sec < 3600)
        return to_wstring(sec / 60) + L"m ago";
    return to_wstring(sec / 3600) + L"h ago";
}
inline void App::header() {
    float x = railW + margin, end = W - margin;
    wstring title[] = {L"Overview", L"Servers", L"Services", L"Updates", L"Settings", L"Security"};
    if (groupId)
        title[Inventory] = groupId == wireguardGroup ? L"WireGuard" : groupLabel(*fleet().group(groupId)).name;
    float y = H < 800 ? 48.f : 58.f;
    float badgeX = x + (groupId ? 260 : page == Dashboard ? 158 : 138);
    text(title[page], x, y - 6, badgeX - x - 8, 48, 30, white, 600);
    float width = min(184.f, end - badgeX - (groupId > 0 ? 342.f : 330.f));
    width = max(116.f, width);
    auto r = at(badgeX, y + 3, width, 34);
    fill(r, hot(r) ? 0x282841 : live ? 0x132c2a : 0x201e35, 7);
    Color tint = live ? mint : purple;
    icon(client() ? Globe : live ? Layers : Flask, badgeX + 16, y + 20, 15, tint, 2);
    text(client() ? remote().name : live ? profiles.current.name : L"Profiles  ·  Demo",
         badgeX + 32, y + 5, width - 60, 28, 14, tint, 600);
    icon(Down, badgeX + width - 16, y + 20, 12, tint, 2);
    hit(r, [this] { detailScroll = 0; setOverlay(Workspace); });
    if (client() && page != Preferences) {
        float left = badgeX + width + 18;
        const auto &state = session();
        bool busy = state.sending || !state.requested.key.empty();
        text(state.linked ? remote().link.address + L"   ·   Synced " + lower(age(state.lastSync)) :
             state.lastSync ? L"Offline   ·   Last sync " + lower(age(state.lastSync)) : state.status,
             left, y, end - left - 170, 40, 14, state.linked ? mint : gold, 500, End);
        if (busy)
            text(L"Requesting…", end - 146, y, 146, 40, 14, purple, 600, Center);
        else if (!state.linked)
            action(end - 146, y, 146, L"Reconnect", Refresh, [this] { session().nextSync = 0; }, 3, 40);
        else
            action(end - 146, y, 146, L"Refresh", Refresh, [this] {
                if (page == Security && !reportId) checkSecurity(); else refresh(reportId);
            }, 1, 40);
        return;
    }
    if (page == Preferences)
        return;
    if (page <= Inventory) {
        action(end - 138, y, 138, L"Add server", Plus, [this] { hostForm(); }, 1, 40);
        end -= 150;
    }
    if (groupId > 0) {
        action(end - 128, y, 128, L"Edit group", Edit, [this] { groupForm(true); }, 0, 40);
        end -= 140;
    }
    if (page == Security && reportId) {
        auto *h = fleet().get(reportId);
        if (!h)
            return;
        float a = end - 40;
        action(a, y, 40, L"", Trash, [this] { selected = reportId; setOverlay(RemoveServer); }, 2, 40);
        a -= 94;
        action(a, y, 84, L"Edit", Edit, [this] { hostForm(reportId); }, 0, 40);
        a -= 118;
        action(a, y, 108, h->paused ? L"Resume" : L"Pause", h->paused ? Play : Pause,
               [this] { togglePause(reportId); }, 0, 40);
        float settingsWidth = a - badgeX - width < 316 ? 40.f : 132.f;
        a -= settingsWidth + 10;
        action(a, y, settingsWidth, settingsWidth == 40 ? L"" : L"Customize", Filter, [this] { customize(); }, 0, 40);
        action(a - 138, y, 128, L"Refresh", Refresh, [this] { refresh(reportId); }, 1, 40);
        return;
    }
    if (page == Security) {
        action(end - 150, y, 150, L"Check now", Refresh, [this] { checkSecurity(); }, 1, 40);
        end -= 160;
    } else
        action(end - 40, y, 40, L"", Refresh, [this] { refresh(); }, 0, 40);
    if (groupId || end - badgeX < width + 242)
        return;
    Tick last = 0;
    bool checking = false;
    for (auto &h : fleet().hosts) {
        if (reportId ? reportId != h.id : securityGroup && !h.inGroup(securityGroup))
            continue;
        last = max(last, h.checked);
        checking |= h.busy;
    }
    if (last || checking)
        text(checking ? L"Checking…" : L"Last check   " + (capture ? L"12s ago" : age(last)), end - 230,
             y - 1, 174, 40, 13, muted, 400, End);
}
inline void App::summary(float top) {
    int total = int(fleet().hosts.size()), online = 0, issues = 0, updates = 0, ms = 0, checked = 0;
    for (auto &h : fleet().hosts)
        if (h.online()) {
            online++;
            ms += h.elapsed;
            issues += h.issues();
            if (h.currentPackages()) {
                updates += int(h.packages.size());
                checked++;
            }
        }
    float x = railW + margin, gap = 16, w = (W - x - margin - 3 * gap) / 4, h = H < 800 ? 98.f : 112.f;
    const Color colors[] = {mint, pink, purple, cyan};
    const Icon symbols[] = {Server, Pulse, Box, Clock};
    const wstring labels[] = {L"Servers online", L"Service issues", L"Available updates",
                              L"Avg. check time"};
    const wstring values[] = {to_wstring(online), online ? to_wstring(issues) : L"—",
                              checked ? to_wstring(updates) : L"—",
                              online ? to_wstring(ms / online) : L"—"};
    for (int i = 0; i < 4; i++, x += w + gap) {
        auto r = at(x, top, w, h);
        fill(r, hot(r) ? hover : panel, 12);
        outline(r, hot(r) ? 0x424960 : border, 12);
        float labelY = top + h * .265f, metricY = top + h * .665f;
        icon(symbols[i], x + 29, labelY, 19, colors[i], 2);
        text(labels[i], x + 47, labelY - 14, w - 55, 27, 14, body, 500);
        float numW = values[i].size() * 19.8f;
        text(values[i], x + 19, metricY - 25, w - 30, 46, 33, white, 600);
        if (i == 0 || (i == 3 && online))
            text(i == 0 ? L"/ " + to_wstring(total) : L"ms", x + 25 + numW, metricY - 16, 65, 36, 17, muted,
                 500);
        float cw = min(w * .41f, w - (i == 3 ? 143.f : 120.f));
        if (!live)
            chart(i, x + w - cw - 21, metricY - 15, cw, 25, colors[i]);
        else if (i == 2)
            text(to_wstring(checked) + L" checked", x + w - 112, metricY - 12, 94, 26, 12, muted, 500, End);
        hit(r, [this, i] {
            if (i == 0) {
                go(Inventory);
                filter = 1;
            }
            if (i == 1) {
                go(Services);
                filter = 1;
            }
            if (i == 2)
                go(Updates);
            if (i == 3) {
                go(Inventory);
                sort = 5;
                reverse = true;
            }
        });
    }
}
// Compare numeric runs without converting them to a fixed-width integer.
inline bool versionLess(std::wstring_view a, std::wstring_view b) {
    auto digits = [](std::wstring_view &s) {
        auto part = s.substr(0, s.find_first_not_of(L"0123456789"));
        s.remove_prefix(part.size());
        while (!part.empty() && part.front() == L'0')
            part.remove_prefix(1);
        return part;
    };
    auto epoch = [&](std::wstring_view &s) {
        auto rest = s, n = digits(rest);
        if (rest.empty() || rest.front() != L':')
            return std::wstring_view{};
        s = rest.substr(1);
        return n;
    };
    auto lhs = epoch(a), rhs = epoch(b);
    if (lhs != rhs)
        return lhs.size() != rhs.size() ? lhs.size() < rhs.size() : lhs < rhs;
    while (!a.empty() && !b.empty()) {
        if (a.front() >= L'0' && a.front() <= L'9' && b.front() >= L'0' && b.front() <= L'9') {
            lhs = digits(a);
            rhs = digits(b);
            if (lhs != rhs)
                return lhs.size() != rhs.size() ? lhs.size() < rhs.size() : lhs < rhs;
        } else {
            if (a.front() != b.front())
                return a.front() < b.front();
            a.remove_prefix(1);
            b.remove_prefix(1);
        }
    }
    return a.empty() && !b.empty();
}
inline RegionF pointerHintBounds(const App &app, float width, float height) {
    float x = std::clamp(app.px - width / 2, 4.f, app.W - width - 4);
    return at(x, max(4.f, app.py - 10 - height), width, height);
}

inline void textHint(App &app, wstring hint, float maxWidth) {
    if (hint.empty())
        return;
    float width = min(maxWidth, app.measure(hint, 13) + 28.f);
    vector<wstring> lines;
    while (!hint.empty()) {
        size_t n = hint.size();
        while (n > 1 && app.measure(hint.substr(0, n), 13) > width - 24)
            n = n * 3 / 4;
        lines.push_back(hint.substr(0, n));
        hint.erase(0, n);
    }
    auto box = pointerHintBounds(app, width, 14 + 18.f * lines.size());
    app.fill(box, 0x272b40, 7);
    app.outline(box, 0x444a69, 7);
    float y = box.top + 7;
    for (const auto &part : lines) {
        app.text(part, box.left + 12, y, width - 24, 18, 13, white);
        y += 18;
    }
}

#include "hardware_view.hpp"

inline void App::list(float top) {
    struct Row {
        Host *h;
        int item;
        hardware::Topology layout{};
    };
    vector<Row> rows;
    bool hosts = page <= Inventory;
    bool machines = page == Inventory && hardwareView;
    auto query = lower(trim(inputs[0].value));
    for (auto &h : fleet().hosts) {
        if (groupId && !h.inGroup(groupId))
            continue;
        wstring key = h.name + L" " + h.address + L" " + h.os + L" " + h.kernel;
        if (machines)
            key += L" " + h.hardware.cpu;
        if (!h.wireguard.empty())
            key += L" WireGuard " + h.wireguard;
        for (auto &g : fleet().groups)
            if (h.groups.contains(g.id)) {
                key += L" " + g.name;
                auto label = groupLabel(g);
                if (label.name != g.name)
                    key += L" " + label.name;
            }
        auto matches = [&](const wstring &extra) {
            return query.empty() || lower(key + L" " + extra).find(query) != wstring::npos;
        };
        if (hosts) {
            if (!matches(join(h.watch)))
                continue;
            if ((filter == 1 && !h.online()) || (filter == 2 && h.state != State::Offline) ||
                (filter == 3 && (!h.online() || !h.issues())) ||
                (filter == 4 && (!h.currentPackages() || h.packages.empty())) || (filter == 5 && !h.paused))
                continue;
            rows.push_back({&h, 0});
            if (machines)
                rows.back().layout = hardware::topology(fleet(), h);
        } else if (page == Services) {
            for (int i = 0; i < int(h.units.size()); i++) {
                auto &u = h.units[i];
                if (!matches(u.name))
                    continue;
                if ((filter == 1 && (!u.issue() || !h.online())) ||
                    (filter == 2 && (!u.good() || !h.online())) || (filter == 3 && u.load != L"not-found"))
                    continue;
                rows.push_back({&h, i});
            }
        } else if (h.currentPackages())
            for (int i = 0; i < int(h.packages.size()); i++) {
                if (matches(h.packages[i].name))
                    rows.push_back({&h, i});
            }
    }
    if (hosts && sort < 0) {
        // Resolve by name so recreated groups work even when their numeric IDs change.
        int remote = 0, local = 0, metal = 0, vm = 0;
        for (auto &group : fleet().groups) {
            auto name = lower(group.name);
            if (name == L"remote")
                remote = group.id;
            else if (name == L"local")
                local = group.id;
            else if (name == L"bare metal" || name == L"baremetal")
                metal = group.id;
            else if (name == L"virtual machines" || name == L"vm")
                vm = group.id;
        }
        auto rank = [&](const Host &h) {
            int location = h.inGroup(remote) ? 0 : h.inGroup(local) ? 1 : 2;
            int hardware = h.inGroup(metal) ? 0 : h.inGroup(vm) ? 1 : 2;
            return location * 3 + hardware;
        };
        std::stable_sort(rows.begin(), rows.end(), [&](Row a, Row b) {
            int left = rank(*a.h), right = rank(*b.h);
            return left != right ? left < right : lower(a.h->name) < lower(b.h->name);
        });
    } else if (sort >= 0)
        std::stable_sort(rows.begin(), rows.end(), [&](Row a, Row b) {
            if (reverse)
                std::swap(a, b);
            const auto &l = *a.h, &r = *b.h;
            if (machines && sort >= 2 && sort <= 4)
                return a.layout.values[sort - 2] < b.layout.values[sort - 2];
            if (machines && sort > 0)
                return hardware::less(l.hardware, r.hardware, sort);
            if (!hosts && sort == 1)
                return lower(l.name) < lower(r.name);
            if (page == Services) {
                auto &u = l.units[a.item], &v = r.units[b.item];
                switch (sort) {
                case 0:
                    return lower(u.name) < lower(v.name);
                case 2:
                    return (l.online() ? u.status() : L"Stale") < (r.online() ? v.status() : L"Stale");
                case 3:
                    return u.detail() < v.detail();
                default:
                    return l.servicesChecked() > r.servicesChecked();
                }
            }
            if (page == Updates) {
                auto &p = l.packages[a.item], &q = r.packages[b.item];
                switch (sort) {
                case 0:
                    return lower(p.name) < lower(q.name);
                case 2:
                    return versionLess(p.from, q.from);
                case 3:
                    return versionLess(p.to, q.to);
                default:
                    return l.lastPackages > r.lastPackages;
                }
            }
            switch (sort) {
            case 0:
                return lower(l.name) < lower(r.name);
            case 1:
                return l.status() < r.status();
            case 2:
                return l.groups < r.groups;
            case 3:
                return l.kernel < r.kernel;
            case 4:
                return l.issues() < r.issues();
            case 5:
                return l.elapsed < r.elapsed;
            default:
                return l.packages.size() < r.packages.size();
            }
        });
    float x = railW + margin, w = W - margin - x, end = x + w;
    float tools = H < 800 ? 57.f : 68.f, cy = top + tools / 2;
    float head = top + tools, base = head + 38,
          rh = hosts     ? (compact ? 48.f : std::clamp(floorf((H - base - 26) / 8), 56.f, 72.f))
               : compact ? 42.f
                         : 55.f;
    if (machines)
        rh = max(rh, w - 42 < 770 ? 74.f : 60.f);
    else if (hosts && std::any_of(rows.begin(), rows.end(), [](auto &row) { return !row.h->wireguard.empty(); }))
        rh = max(rh, 60.f);
    int capacity = max(1, int((H - base - 22) / rh));
    limit = max(0, int(rows.size()) - capacity);
    scroll = std::clamp(scroll, 0, limit);
    float bottom = base + rh * min(capacity, max(1, int(rows.size())));
    if (rows.empty())
        bottom = min(H - 22, base + 260);
    fill(at(x, top, w, bottom - top + 4), panel, 12);
    outline(at(x, top, w, bottom - top + 4), border, 12);
    text(hosts              ? L"Servers"
         : page == Services ? L"Service checks"
                            : L"Package updates",
         x + 21, cy - 17, 230, 34, 18, white, 600);
    float countX = x + (hosts ? 97 : page == Services ? 161 : 202);
    float countW = rows.size() > 99 ? 44.f : 30.f;
    fill(at(countX, cy - 11, countW, 23), 0x25293b, 7);
    text(to_wstring(rows.size()), countX, cy - 12, countW, 23, 13, body, 600, Center);
    if (page == Inventory) {
        for (bool hw : {false, true}) {
            float left = countX + countW + 20 + (hw ? 104 : 0);
            auto r = at(left, cy - 17, hw ? 117.f : 99.f, 34);
            Color c = machines == hw ? purple : hot(r) ? white : muted;
            if (machines == hw || hot(r))
                fill(r, machines == hw ? 0x302949 : hover, 7);
            icon(hw ? Chip : Pulse, left + 18, cy, 17, c);
            text(hw ? L"Hardware" : L"Status", left + 33, cy - 17, 83, 33, 14, c, 600);
            hit(r, [this, hw] {
                hardwareView = hw;
                sort = -1;
                scroll = 0;
                reverse = menu = false;
            });
        }
    }
    float filterW = page == Updates ? 0.f : filter ? 152.f : 105.f;
    // Leave space for the Status and Hardware tabs at minimum window width.
    float searchWidth = page == Inventory ? min(226.f, end - filterW - countX - countW - 275) : 226.f;
    float sx = end - searchWidth - 20 - filterW;
    input(0, sx, cy - 18, searchWidth,
          searchWidth < 120 ? L"" : searchWidth < 172 ? L"Search" : hosts ? L"Search servers…"
          : page == Services ? L"Search services…"
                             : L"Search packages…",
          true);
    vector<wstring> options =
        hosts ? vector<wstring>{L"All servers", L"Online",       L"Offline",
                                L"With issues", L"With updates", L"Paused"}
              : vector<wstring>{L"All states", L"With issues", L"Active", L"Not installed"};
    auto filterR = at(end - filterW - 10, cy - 18, filterW - 10, 36);
    if (filterW)
        action(
            filterR.left, filterR.top, filterW - 10, filter ? options[filter] : L"Filter", Filter,
            [this] { menu = !menu; }, filter ? 3 : 0, 36);
    fill(at(x + 1, head, w - 2, 38), 0x191d2b);
    line(x + 1, head + .5f, end - 1, head + .5f, border);
    line(x + 1, base - .5f, end - 1, base - .5f, border);
    float u = w - 42;
    auto col = [&](float f) { return x + 21 + u * f; };
    auto label = [&](wstring s, float a, float b, int k) {
        float xx = col(a), ww = (b - a) * u;
        auto rect = at(xx, head, ww, 38);
        bool tight = machines && u < 890;
        if (sort == k)
            s += tight ? (reverse ? L"↓" : L"↑") : (reverse ? L"  ↓" : L"  ↑");
        text(s, xx, head - 1, ww - 3, 38, tight ? 10.f : 11.5f, sort == k ? purple : hot(rect) ? white : muted, 600);
        hit(rect, [this, k] {
            reverse = sort == k && !reverse;
            sort = k;
            scroll = 0;
        });
    };
    auto hw = hardware::columns(u);
    wstring modelHint;
    if (machines) {
        constexpr const wchar_t *titles[] = {L"SERVER", L"CPU MODEL", L"SOCKETS", L"CORES",
                                            L"THREADS", L"RAM", L"DISKS", L"CAPACITY"};
        for (int i = 0; i < 8; ++i)
            label(titles[i], hw[i] / u, hw[i + 1] / u, i);
    } else if (hosts) {
        label(L"SERVER", 0, .211f, 0);
        label(L"STATUS", .211f, .32f, 1);
        label(L"GROUPS", .32f, .452f, 2);
        label(L"OS / KERNEL", .452f, .627f, 3);
        label(L"SERVICES", .627f, .737f, 4);
        label(L"UPDATES", .737f, .833f, 6);
        label(sort == 5 ? L"CHECK TIME" : L"LAST 36 CHECKS", .833f, 1, 5);
    } else {
        bool sv = page == Services;
        label(sv ? L"UNIT" : L"PACKAGE", 0, .258f, 0);
        label(L"SERVER", .258f, .47f, 1);
        label(sv ? L"STATE" : L"INSTALLED", .47f, .667f, 2);
        label(sv ? L"SUBSTATE" : L"AVAILABLE", .667f, .86f, 3);
        label(L"CHECKED", .86f, 1, 4);
    }
    for (int j = scroll; j < int(rows.size()) && j < scroll + capacity; j++) {
        auto &h = *rows[j].h;
        float y = base + (j - scroll) * rh, m = y + rh / 2;
        auto r = at(x + 2, y + 1, w - 4, rh - 2);
        if (hot(r))
            fill(r, hover, 5);
        if (j > scroll)
            line(x + 1, y + .5f, end - 1, y + .5f, border);
        if (machines)
            hardware::row(*this, h, rows[j].layout, col(0), hw, m, modelHint);
        else if (hosts) {
            avatar(h.art, col(0) + 17, m, compact ? 34.f : 40.f);
            bool dual = !h.wireguard.empty();
            float tx = col(0) + 46, tw = .211f * u - 51;
            text(h.name, tx, m - (dual ? 29 : 21), tw, 22, 15, white, 600);
            text(h.address, tx, m + (dual ? -8 : 1), tw, 19, 12.3f,
                 h.addressTint(false), h.online() && !h.onWireguard() ? 600 : 400, Start, true);
            if (dual)
                text(h.wireguard, tx, m + 10, tw, 18, 12, h.addressTint(true), h.onWireguard() ? 600 : 400, Start, true);
            float a = col(.211f);
            Color c = h.tint();
            if (h.onWireguard() && !h.busy)
                tunnelStatus(h, a, m, .109f * u);
            else {
                circle(a + 5, m, 7, c, 0, .09f);
                circle(a + 5, m, 4, c);
                text(h.busy ? L"Checking" : h.status(), a + 18, m - 13, .109f * u - 18, 25, 13.5f, c, 500);
            }
            float g = col(.32f);
            int k = 0;
            for (auto &grp : fleet().groups)
                if (h.groups.contains(grp.id) && k < 2) {
                    float gy = h.groups.size() == 1 ? m : m + (k ? 10 : -10);
                    auto tag = groupLabel(grp);
                    icon(tag.glyph, g + 7, gy, 14, tag.tint, 1.8f);
                    auto &name = tag.name;
                    if (k && h.groups.size() > 2)
                        name = L"+" + to_wstring(h.groups.size() - 1) + L" more";
                    text(name, g + 21, gy - 11, .132f * u - 24, 21, 12.5f, k ? muted : body, 500);
                    k++;
                }
            if (!k)
                text(L"—", g, m - 11, 28, 22, 14, faint);
            float os = col(.452f);
            auto system = osLabel(h.os);
            icon(system.glyph, os + 7, m - 9, 17, system.tint);
            text(system.name, os + (system.glyph == None ? 0 : 21), m - 21, .175f * u - 24,
                 22, 13.5f, body, 500);
            text(h.kernel, os, m + 1, .175f * u - 7, 20, 11.6f, muted, 400, Start, true);
            float s = col(.627f), p = col(.737f), z = col(.833f);
            if (!h.online() || h.units.empty())
                text(L"—", s, m - 13, 38, 26, 14, faint);
            else {
                int known = 0;
                for (auto &item : h.units)
                    known += item.load != L"not-found";
                Color sc = h.issues() ? pink : h.healthy() == known && known ? mint : gold;
                icon(sc == mint ? CheckCircle : Warning, s + 8, m, 16, sc, 2);
                text(to_wstring(h.healthy()) + L" / " + to_wstring(known), s + 23, m - 13, .11f * u - 24,
                     25, 14, sc == mint ? body : sc, 500);
            }
            if (!h.currentPackages())
                text(L"—", p, m - 12, 40, 24, 14, faint);
            else if (h.packages.empty())
                icon(h.aurWarning.empty() ? CheckCircle : Warning, p + 8, m, 16,
                     h.aurWarning.empty() ? mint : gold, 2);
            else {
                icon(Box, p + 8, m, 16, purple, 1.9f);
                text(to_wstring(h.packages.size()), p + 22, m - 13, .096f * u - 22, 25, 14, purple, 600);
            }
            if (sort == 5)
                text(h.online() ? to_wstring(h.elapsed) + L" ms" : L"—", z, m - 12, 100, 24, 13, body);
            else {
                float step = (end - z - 47) / 36;
                for (int b = 0; b < 36; b++) {
                    int point = b + int(h.history.size()) - 36;
                    int value = point >= 0 ? h.history[point] : -1;
                    fill(at(z + step * b, m - 10, max(1.1f, step - 1.4f), 20),
                         value < 0    ? 0x2c3041
                         : value == 1 ? 0x48c6a6
                         : value == 0 ? pink
                                      : gold,
                         1);
                }
            }
        } else {
            auto i = rows[j].item;
            avatar(h.art, col(.258f) + 12, m, 27);
            text(h.name, col(.258f) + 34, m - 13, .212f * u - 40, 25, 14, body, 500);
            if (page == Services) {
                auto &s = h.units[i];
                text(s.name + L".service", col(0), m - 13, .258f * u - 8, 26, 13.5f, white, 400, Start,
                     true);
                auto c = !h.online() ? muted : s.good() ? mint : s.issue() ? pink : muted;
                circle(col(.47f) + 4, m, 3.5f, c);
                text(h.online() ? s.status() : L"Stale", col(.47f) + 17, m - 13, .197f * u - 17, 25, 14, c,
                     500);
                text(s.detail(), col(.667f), m - 13, .193f * u, 26, 13, body, 400, Start, true);
            } else {
                auto &p = h.packages[i];
                icon(Box, col(0) + 9, m, 17, purple);
                packageLabel(p, col(0) + 27, m, .258f * u - 32);
                text(p.from, col(.47f), m - 13, .197f * u - 6, 26, 13, muted, 400, Start, true);
                text(p.to, col(.667f), m - 13, .193f * u - 6, 26, 13, mint, 600, Start, true);
            }
            text(age(page == Services ? h.servicesChecked() : h.lastPackages), col(.86f), m - 13, .14f * u - 23, 26,
                 13, muted);
        }
        icon(Right, end - 24, m, 15, hot(r) ? purple : faint, 2);
        hit(r, [this, id = h.id, machines] { showReport(id, machines ? 8 : page == Updates ? 7 : 6); });
    }
    if (rows.empty()) {
        bool empty = fleet().hosts.empty();
        icon(empty ? Server : Find, x + w / 2, base + 60, 32, purple);
        text(empty && client() ? (session().linked ? L"No servers in this profile" : L"Waiting for the COSMOS server")
             : empty ? L"Add your first server" : L"No matching results", x, base + 86, w, 31, 19, white, 600,
             Center);
        text(empty && client() ? (session().linked ? L"Manage servers on the connected computer." : session().status)
             : empty           ? L"Enter a Linux host or SSH alias to start monitoring."
             : page == Updates ? L"Only successful repository checks appear here."
                               : L"Try another search or filter.",
             x, base + 123, w, 24, 14, muted, 400, Center);
        if (empty && !client())
            action(x + w / 2 - 72, base + 165, 144, L"Add server", Plus, [this] { hostForm(); }, 1);
    }
    if (limit) {
        float len = (bottom - base) * capacity / rows.size();
        fill(at(end - 6, base + scroll * (bottom - base - len) / limit, 4, len), 0x4b526e, 2);
    }
    if (!menu && !modelHint.empty())
        textHint(*this, std::move(modelHint), u);
    if (menu && filterW) {
        float fy = filterR.bottom + 6, fx = end - 196;
        fill(at(fx, fy, 176, options.size() * 36.f + 12), 0x202435, 9);
        outline(at(fx, fy, 176, options.size() * 36.f + 12), 0x444862, 9);
        for (int i = 0; i < int(options.size()); i++) {
            auto r = at(fx + 6, fy + 6 + i * 36, 164, 36);
            if (hot(r) || i == filter)
                fill(r, 0x33304c, 6);
            text(options[i], fx + 16, r.top, 126, 35, 14, i == filter ? purple : white, 500);
            if (i == filter)
                icon(Check, fx + 151, r.top + 18, 16, purple);
            hit(r, [this, i] {
                filter = i;
                menu = false;
                scroll = 0;
            });
        }
    }
}
