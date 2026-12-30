#pragma once
namespace security {
using P = Protection;
constexpr const wchar_t *titles[] = {L"Failed units", L"Pending configuration", L"Kernel baseline",
                                    L"AppArmor", L"Audit logging", L"System clock", L"Log volume", L"Firewall loader"};
inline Color tint(const P &p, int i) {
    return p[i] < 0 ? muted : p.review(i) ? gold : mint;
}
inline wstring result(const P &p, int i, bool detail = false, bool debian = false) {
    if (detail && i == P::Pacnew) {
        if (p.filesPartial && p[i] < 0)
            return L"Incomplete search of /etc";
        if (p.filesRestricted && !p.filesPartial && p[i] >= 0)
            return to_wstring(p[i]) + (debian ? L" dpkg files" : L" .pacnew") + L" · accessible folders in /etc";
    }
    if (p[i] < 0)
        return detail ? L"Check unavailable to this account" : L"Unverified";
    auto number = to_wstring(p[i]);
    switch (i) {
    case P::Failed:
        return number + (detail ? (p[i] == 1 ? L" failed systemd unit" : L" failed systemd units") : L"");
    case P::Pacnew:
        if (debian)
            return number + (p[i] == 1 ? L" dpkg file" : L" dpkg files") + (detail ? L" in /etc" : L"");
        return number + (detail ? (p[i] == 1 ? L" readable .pacnew file in /etc" : L" readable .pacnew files in /etc") : L" .pacnew");
    case P::Baseline:
        return number + (detail ? L" of 7 settings meet this server’s policy" : L" / 7");
    case P::Armor:
        return p[i] ? (detail ? L"Kernel support enabled and service active" : L"Active") : L"Inactive";
    case P::Audit:
        return p[i] ? (detail ? L"auditd is active" : L"Active") : L"Inactive";
    case P::Synced:
        return p[i] ? L"Synchronized" : L"Unsynchronized";
    case P::Logs:
        return (detail ? L"Filesystem containing /var/log is " : L"") + number + L"% full";
    default:
        return p[i] ? (detail ? L"nftables started successfully. Live rules unverified." : L"Loaded")
                    : L"Inactive or failed";
    }
}
inline wstring count(const Host &h) {
    return h.journalAvailable ? to_wstring(h.sshEvents.size()) + (h.journalLimited ? L"+" : L"") : L"—";
}
inline void card(App &a, RegionF r) {
    a.fill(r, panel, 12);
    a.outline(r, border, 12);
}
inline void tag(App &a, float x, float y, float w, const wstring &s, Color c) {
    a.fill(at(x, y, w, 26), mix(panel, c, .13f), 6);
    a.text(s, x, y - 1, w, 26, 13, c, 600, Center);
}
inline wstring summary(int n) {
    if (n == 0)
        return L"No alerts";
    return to_wstring(n) + (n == 1 ? L" item to review" : L" items to review");
}
} // namespace security

#include "assessment.hpp"
#include "report.hpp"

inline void App::checkButton(const Host &h, const wstring &key, float x, float y) {
    bool active = checkReply.valid() && profiles.current.id == jobProfile && h.id == jobHost && key == activeCheck;
    if (!h.online() || h.busy || !queuedCheck.empty() || scanRequested) {
        auto label = h.paused ? L"Paused" : !h.online() ? L"Offline" : active ? L"Refreshing…"
                   : !queuedCheck.empty() ? L"Queued…" : L"Busy…";
        text(label, x, y, 120, 32, 14, active ? purple : muted, 600, Center);
        return;
    }
    action(x, y, 120, L"Refresh", Refresh, [this, id = h.id, key] {
        if (client()) {
            requestRefresh(id,key);
            return;
        }
        auto *host = fleet().get(id);
        if (!host || !host->online() || host->busy || scanRequested || !queuedCheck.empty())
            return;
        if (!live) {
            if (key == L"packages")
                host->lastPackages = host->packageAttempt = wallNow();
            else
                host->checkTimes[key] = wallNow();
            toast(L"Demo check refreshed");
            return;
        }
        queuedHost = id;
        queuedCheck = key;
        repaint();
    }, 3, 32);
}

inline void App::showDetails(int id, int key) {
    selected = id;
    detailKey = key;
    detailScroll = 0;
    setOverlay(SecurityDetails);
}

inline void App::securityDetails() {
    using namespace security;
    auto *host = fleet().get(selected);
    if (!host)
        return;
    bool kernel = detailKey == P::Baseline, files = detailKey == P::Pacnew;
    const auto &p = scanned ? scan : host->protection;
    float width = 780, height = 536, x = floorf((W - width) / 2), y = floorf((H - height) / 2);
    float a = x + 28, end = x + width - 28, bottom = y + height;
    card(*this, at(x, y, width, height));
    icon(kernel ? Chip : files ? FolderIcon : Pulse, a + 13, y + 39, 24, purple);
    text(files ? (host->debian() ? L"Pending dpkg files" : L"Pending .pacnew files") : kernel ? L"Kernel baseline" : L"Failed systemd units",
         a + 40, y + 19, 502, 38, 23, white, 600);
    auto key = P::key(detailKey);
    checkButton(*host, key, end - 166, y + 21);
    text(host->name + L"   ·   " + (scanned ? L"On-demand search" :
         age(host->checkStamp(key, detailKey == P::Failed ? host->lastGood : host->securityAttempt))) +
         (host->online() ? L"" : L"   ·   Last known results"), a, y + 63, width - 60, 24, 14, muted);
    auto back = [this] { close(); };
    icon(Close, end - 9, y + 37, 18, body);
    hit(at(end - 30, y + 16, 44, 42), back);
    kernelHelp = -1;
    if (kernel) {
        static constexpr const wchar_t *help[][2] = {
            {L"At 1, reading the kernel log requires elevated privileges.",
             L"This keeps diagnostics out of ordinary user accounts."},
            {L"At 2, the kernel hides addresses printed with %pK,",
             L"even from privileged users."},
            {L"Helps prevent overwriting another user’s file when",
             L"creating a file in a shared sticky directory."},
            {L"Helps prevent writes to another user’s named pipe when",
             L"creating a file in a shared sticky directory."},
            {L"At 0, privileged programs normally leave no crash dumps",
             L"that could expose sensitive data."},
            {L"Both 1 and 2 block unprivileged BPF calls. Only 2 lets",
             L"an administrator lift the restriction without rebooting."},
            {L"At 1, TCP uses SYN cookies when the SYN queue fills.",
             L"This helps the server withstand SYN floods."},
        };
        static_assert(std::size(help) == P::keys.size());
        float hx = a + 270;
        text(L"SETTING", a, y + 105, 300, 26, 12, muted, 600);
        text(L"EXPECTED", a + 302, y + 105, 91, 26, 12, muted, 600, Center);
        text(L"ACTUAL", a + 398, y + 105, 88, 26, 12, muted, 600, Center);
        text(L"EXCEPTION", a + 491, y + 105, 108, 26, 12, muted, 600, Center);
        for (size_t i = 0; i < P::keys.size(); ++i) {
            float top = y + 136 + float(i) * 46;
            int value = p.observed[i], allowed = host->accepted[i];
            bool mismatch = value >= 0 && value != P::defaults[i], accepted = allowed >= 0 && allowed == value;
            line(a, top, end, top, border);
            text(P::keys[i], a, top, 255, 46, 13, body, 400, Start, true);
            bool over = hot(at(hx - 15, top + 8, 30, 30));
            if (over)
                kernelHelp = int(i);
            circle(hx, top + 23, 8, over ? purple : faint, 1.4f);
            text(L"?", hx - 9, top + 12, 18, 21, 13, over ? white : muted, 600, Center);
            text(to_wstring(P::defaults[i]), a + 302, top, 91, 46, 15, body, 500, Center);
            text(value < 0 ? L"—" : to_wstring(value), a + 398, top, 88, 46, 15,
                 value < 0 ? muted : accepted ? purple : mismatch ? gold : mint, 600, Center);
            text(allowed >= 0 ? to_wstring(allowed) : L"—", a + 491, top, 108, 46, 15,
                 allowed >= 0 ? purple : muted, 600, Center);
            bool reset = allowed >= 0;
            if (!client() && (reset || (mismatch && host->online())))
                action(end - 102, top + 7, 102, reset ? L"Reset" : L"Accept", None,
                       [this, i, reset, value] {
                           auto *target = fleet().get(selected);
                           if (!target || (!reset && (!target->online() || target->protection.observed[i] != value)))
                               return;
                           target->accepted[i] = reset ? -1 : value;
                           target->compareKernel();
                           persist();
                       }, reset ? 0 : 3, 32);
        }
        text(client() ? L"Manage baseline exceptions on the COSMOS server."
                      : L"Accept only the displayed value for this server. This leaves the server unchanged.",
             a, bottom - 59, 596, 36, 13, muted);
        if (kernelHelp >= 0) {
            float tx = hx - 28, ty = y + 136 + kernelHelp * 46 - 59;
            fill(at(tx, ty + 4, 404, 64), 0x070910, 9, .6f);
            fill(at(tx, ty, 404, 64), 0x24273a, 9);
            outline(at(tx, ty, 404, 64), 0x645989, 9);
            for (int j = 0; j < 2; ++j)
                text(help[kernelHelp][j], tx + 15, ty + 10 + j * 21, 374, 21, 14, white);
        }
    } else {
        const auto &items = files ? p.pendingFiles : p.failedUnits;
        bool partial = files ? p.filesPartial : p[P::Failed] > int(items.size());
        bool missing = p[detailKey] < 0 || (p[detailKey] > 0 && items.empty());
        text(files ? (scanned ? L"LOCAL FILES" : L"FILES IN /etc") : L"UNIT NAME",
             a, y + 103, 300, 26, 12, muted, 600);
        text(to_wstring(items.size()) + (partial ? L" found   ·   Partial" : L" found"),
             end - 205, y + 103, 205, 26, 13, partial ? gold : body, 600, End);
        line(a, y + 134, end, y + 134, border);
        // Wrap long names instead of relying on the renderer’s single-line ellipsis.
        constexpr int rows = 9;
        int index = 0;
        detailScroll = max(detailScroll, 0);
        for (auto &name : items) {
            for (size_t offset = 0; offset < name.size(); ++index) {
                size_t next = offset;
                for (int widthLeft = 76; widthLeft > 0 && next < name.size();) {
                    auto ch = name[next++];
                    widthLeft -= ch < 128 ? 1 : 2;
#ifdef _WIN32
                    if (IS_HIGH_SURROGATE(ch) && next < name.size())
                        ++next;
#endif
                }
                int slot = index - detailScroll;
                if (slot >= 0 && slot < rows) {
                    float top = y + 140 + 34 * slot;
                    if (!offset)
                        icon(files ? FolderIcon : Warning, a + 12, top + 17, 17, files ? purple : gold);
                    text(name.substr(offset, next - offset), a + 35, top, width - 112, 34, 13, body, 400, Start, true);
                }
                offset = next;
            }
        }
        detailLimit = max(0, index - rows);
        if (detailScroll > detailLimit) {
            detailScroll = detailLimit;
            repaint();
        }
        if (detailLimit)
            fill(at(end - 4, y + 140 + 306.f * detailScroll / index, 4, 306.f * rows / index), 0x535972, 2);
        if (items.empty())
            text(files && partial ? L"Search incomplete. No files confirmed." :
                 missing ? L"No details available. Select Refresh to retry." :
                 files && p.filesRestricted ? L"No pending files in accessible folders." :
                 files ? L"No pending files found." : L"No failed units.",
                 a, y + 245, width - 56, 36, 16, muted, 500, Center);
        text(partial ? (files ? L"Partial results. Some folders could not be searched or the search reached a limit."
                              : L"The unit list is incomplete. Select Refresh to retry.")
             : files && p.filesRestricted ? L"Some folders were skipped because your SSH account cannot access them."
             : files ? L"Only file paths visible to your SSH account are shown." :
                       L"Includes failed units outside your monitored services.",
             a, bottom - 88, width - 56, 22, 13, partial ? gold : muted);
        if (!client() && files && live && host->online() && !host->busy && queuedCheck.empty()) {
            if (scanRequested)
                text(L"Searching local disks…", a, bottom - 55, 236, 34, 14, purple);
            else
                action(a, bottom - 57, 201, L"Search local disks", Find, [this] { scanRequested = true; }, 3);
        }
    }
    action(end - 103, bottom - 57, 103, L"Done", Check, back, 1);
}

inline void App::activityChart(const Host &h, RegionF area) {
    using namespace security;
    float x = area.left + 20, y = area.top, w = area.right - x - 20, height = area.bottom - y;
    card(*this, area);
    bool detail = reportTab == 5;
    float end = x + w - (detail ? 136 : 20);
    text(L"SSH activity", x, y + 10, end - x - 75, 28, 16, white, 600);
    text(L"Last 24h", end - 80, y + 10, 80, 28, 13, muted, 500, End);
    if (detail)
        checkButton(h, L"journal", x + w - 120, y + 8);
    else {
        icon(Right, x + w - 5, y + 25, 16, purple);
        hit(area, [this] { openTab(5); });
    }
    if (!h.journalAvailable || !h.online()) {
        text(h.online() ? L"Journal unavailable" : L"Last known activity", x, y + 40, w, 28, 14, muted);
        return;
    }
    std::array<int, 24> buckets{};
    std::map<wstring, int> sources;
    Tick current = wallNow();
    int peak = 0;
    for (auto &e : h.sshEvents) {
        if (e.expired(current))
            continue;
        int bin = live ? int((current - e.occurred) / 3600000) : int(std::stoul(e.time.substr(0, 2)));
        if (bin >= 0 && bin < 24)
            ++buckets[live ? 23 - bin : bin];
        peak = max(peak, ++sources[e.address]);
    }
    text(count(h) + (h.sshEvents.size() == 1 ? L" event" : L" events") + L"   ·   " +
         to_wstring(sources.size()) + (sources.size() == 1 ? L" source" : L" sources"), x, y + 38, w, 24, 14, body);
    float bottom = area.bottom - (height >= 190 ? 70 : height < 120 ? 12 : 32);
    float span = bottom - y - (height < 120 ? 62 : 74);
    int high = max(1, *std::max_element(buckets.begin(), buckets.end()));
    if (span >= 8) {
        for (int i = 0; i < 24; ++i) {
            float bar = max(3.f, span * buckets[i] / high);
            fill(at(x + i * w / 24, bottom - bar, w / 24 - 4, bar),
                 !buckets[i] ? 0x343851 : buckets[i] == high ? gold : purple, 2);
        }
    }
    if (height >= 120) {
        text(L"24h ago", x, bottom + 3, 82, 22, 12, muted);
        text(L"12h ago", x, bottom + 3, w, 22, 12, muted, 400, Center);
        text(L"Now", x, bottom + 3, w, 22, 12, muted, 400, End);
    }
    if (height >= 190) {
        text(L"Most from one IP   " + to_wstring(peak), x, area.bottom - 39, w - 98, 26, 13, body);
        text(L"See events", x + w - 96, area.bottom - 39, 96, 26, 13, purple, 600, End);
    }
}

inline void App::securityFleet() {
    using namespace security;
    float x = railW + margin, w = W - x - margin, top = H < 800 ? 106.f : 122.f;
    int inView = 0, review = 0, failed = 0, events = 0, unknown = 0, peak = 1;
    bool failedKnown = false, sshKnown = false, limited = false;
    struct Counts { int issues, unknown; };
    std::map<int, Counts> counts;
    Tick current = wallNow();
    vector<const Host *> rows;
    for (auto &h : fleet().hosts) {
        if (securityGroup && !h.inGroup(securityGroup))
            continue;
        ++inView;
        auto &p = h.protection;
        auto totals = assess(h, reportPrefs(), current).totals;
        counts[h.id] = {totals[Review], totals[Unknown]};
        bool attention = h.online() && totals[Review];
        if (h.online()) {
            review += attention;
            if (p[P::Failed] >= 0) {
                failedKnown = true;
                failed += p[P::Failed];
            }
            unknown += totals[Unknown];
            if (h.journalAvailable) {
                sshKnown = true;
                events += int(h.sshEvents.size());
                peak = max(peak, int(h.sshEvents.size()));
                limited |= h.journalLimited;
            }
        }
        if ((filter == 1 && !attention) ||
            (filter == 2 && h.online() && !totals[Unknown] && h.journalAvailable))
            continue;
        rows.push_back(&h);
    }
    auto rank = [&](const Host &h) {
        return !h.online() ? 3 : counts[h.id].issues ? 0 :
               counts[h.id].unknown || !h.journalAvailable ? 1 : 2;
    };
    auto key = [&](const Host &h) {
        if (sort == 1)
            return rank(h);
        if (!h.online())
            return -1;
        if (sort == 2)
            return h.journalAvailable ? int(h.sshEvents.size()) : -1;
        return h.protection[sort == 3 ? P::Failed : sort == 4 ? P::Pacnew : sort == 5 ? P::Baseline : P::Loader];
    };
    std::stable_sort(rows.begin(), rows.end(), [&](auto a, auto b) {
        if (sort < 0) {
            if (rank(*a) != rank(*b))
                return rank(*a) < rank(*b);
            if (counts[a->id].issues != counts[b->id].issues)
                return counts[a->id].issues > counts[b->id].issues;
        } else {
            if (reverse)
                std::swap(a, b);
            if (sort && key(*a) != key(*b))
                return key(*a) < key(*b);
        }
        return lower(a->name) < lower(b->name);
    });
    const wchar_t *metric[] = {L"Servers to review", L"Failed units", L"SSH events   ·   24h", L"Unverified checks"};
    const wstring total[] = {to_wstring(review) + L" / " + to_wstring(inView),
                             failedKnown ? to_wstring(failed) : L"—",
                             sshKnown ? to_wstring(events) + (limited ? L"+" : L"") : L"—",
                             to_wstring(unknown)};
    float width = (w - 48) / 4, height = H < 800 ? 86.f : 108.f;
    for (int i = 0; i < 4; ++i) {
        float left = x + i * (width + 16);
        auto r = at(left, top, width, height);
        card(*this, r);
        icon(i == 0 ? Server : i == 1 ? Warning : i == 2 ? Terminal : Find,
             left + 27, top + 26, 18, i < 2 ? gold : i == 2 ? purple : muted);
        text(metric[i], left + 47, top + 9, width - 52, 32, 14, body, 500);
        text(total[i], left + 19, top + height - 55, width - 28, 48, 29, white, 600);
    }
    top += height + 20;
    card(*this, at(x, top, w, H - top - 25));
    text(L"Security by server", x + 22, top + 12, w - 448, 36, 19, white, 600);
    if (securityGroup) {
        auto *group = fleet().group(securityGroup);
        action(x + 215, top + 14, min(214.f, w - 626), group ? group->name : L"WireGuard", Close,
               [this] { chooseGroup(0); }, 3, 33);
    }
    const wchar_t *choices[] = {L"All servers", L"Needs review", L"Incomplete"};
    for (int i = 0; i < 3; ++i) {
        float left = x + w - 398 + 127 * i;
        action(left, top + 14, 120, choices[i], None, [this, i] { filter = i; scroll = 0; },
               filter == i ? 3 : 0, 33);
    }
    top += 61;
    fill(at(x + 1, top, w - 2, 40), 0x1a1d2c);
    bool mixed = std::any_of(rows.begin(), rows.end(), [](auto h) { return h->debian(); });
    const wchar_t *names[] = {L"SERVER", L"STATUS", L"SSH EVENTS", L"FAILED UNITS",
                              mixed ? L"CONFIG" : L".PACNEW", L"BASELINE", L"NFTABLES"};
    constexpr float columns[] = {0, .185f, .33f, .46f, .60f, .71f, .835f, 1};
    auto col = [&](int i) { return x + 20 + (w - 40) * columns[i]; };
    for (int i = 0; i < 7; ++i) {
        auto r = at(col(i), top, col(i + 1) - col(i), 40);
        text(wstring(names[i]) + (sort == i ? reverse ? L"  ↓" : L"  ↑" : L""),
             col(i), top, r.right - r.left, 40, 11.5f, sort == i ? purple : hot(r) ? white : muted, 600);
        hit(r, [this, i] { reverse = sort == i && !reverse; sort = i; scroll = 0; });
    }
    top += 40;
    float available = H - top - 70;
    float rh = std::clamp(floorf(available / 8), 44.f, 64.f);
    int capacity = max(1, int(available / rh));
    limit = max(0, int(rows.size()) - capacity);
    scroll = std::clamp(scroll, 0, limit);
    wstring hint;
    float hintX = 0, hintY = 0;
    for (int i = scroll; i < min(int(rows.size()), scroll + capacity); ++i) {
        auto &h = *rows[i];
        float y = top + rh * (i - scroll), mid = y + rh / 2;
        auto row = at(x + 1, y, w - 2, rh);
        if (hot(row))
            fill(row, 0x201e33);
        line(x + 1, y, x + w - 1, y, border);
        avatar(h.art, col(0) + 16, mid, 34);
        bool badge = monitor::quantumBadge(h, reportPrefs(), current);
        text(h.name, col(0) + 43, y, col(1) - col(0) - (badge ? 80 : 52), rh, 14, white, 600);
        if (badge) {
            float bx = col(1) - 24;
            icon(Quantum, bx, mid, 20, 0x58eba9, 1.65f);
            if (hot(at(bx - 13, mid - 13, 26, 26))) {
                hintX = bx - 18;
                hintY = mid - 51;
                hint = L"Post-Quantum Safe";
            }
        }
        auto label = !h.online() ? h.status() : rank(h) == 0 ? L"Review" : rank(h) == 1 ? L"Partial" : L"No alerts";
        tag(*this, col(1), mid - 13, 94, label, rank(h) == 0 ? gold : rank(h) == 2 ? mint : muted);
        bool visible = h.online() && h.journalAvailable;
        text(visible ? count(h) : L"—", col(2), y, 48, rh, 14, body, 600);
        float bar = col(3) - col(2) - 58;
        if (visible && bar > 0) {
            fill(at(col(2) + 41, mid - 2, bar, 5), 0x31364d, 2);
            if (!h.sshEvents.empty())
                fill(at(col(2) + 41, mid - 2, bar * float(h.sshEvents.size()) / peak, 5), purple, 2);
        }
        for (int k = 3; k <= 6; ++k) {
            int fieldId = k == 6 ? int(P::Loader) : k - 3;
            int v = h.protection[fieldId];
            auto value = !h.online() || v < 0 ? L"—" : k < 5 ? to_wstring(v) : result(h.protection, fieldId);
            text(value, col(k), y, col(k + 1) - col(k) - (k == 6 ? 16 : 3), rh, 13.5f,
                 !h.online() || v < 0 ? muted : h.protection.review(fieldId) ? gold : k >= 5 ? mint : body, 500);
        }
        icon(Right, x + w - 24, mid, 16, hot(row) ? purple : muted);
        hit(row, [this, id = h.id] { showReport(id); });
    }
    if (limit) {
        float len = available * capacity / float(rows.size());
        fill(at(x + w - 8, top + scroll * (available - len) / limit, 4, len), 0x535972, 2);
    }
    if (!hint.empty()) {
        float size = float(measure(hint, 13, 500)) + 28;
        fill(at(hintX, hintY, size, 33), 0x213039, 7);
        outline(at(hintX, hintY, size, 33), 0x34735e, 7);
        text(hint, hintX + 12, hintY, size - 20, 33, 13, mint, 500);
    }
    if (rows.empty())
        text(fleet().hosts.empty() ? L"Add a server to start monitoring." : L"No servers match this filter.",
             x, top + 24, w, 32, 16, body, 500, Center);
    text(L"Totals use available online checks. Select a server to open its report.",
         x + 21, H - 66, w - 42, 36, 13, muted);
}
