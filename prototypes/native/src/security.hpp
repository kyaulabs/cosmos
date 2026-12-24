#pragma once
namespace security {
using P = Protection;
constexpr const wchar_t *titles[] = {L"Failed units", L"Pending configuration", L"Kernel baseline",
                                    L"AppArmor", L"Audit logging", L"System clock", L"Log volume", L"Firewall loader"};
inline Color tint(const P &p, int i) {
    return p[i] < 0 ? muted : p.review(i) ? gold : mint;
}
inline wstring result(const P &p, int i, bool detail = false) {
    if (p[i] < 0)
        return detail ? L"Check unavailable to this account" : L"Unverified";
    auto number = to_wstring(p[i]);
    switch (i) {
    case P::Failed:
        return number + (detail ? (p[i] == 1 ? L" failed systemd unit" : L" failed systemd units") : L"");
    case P::Pacnew:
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
inline wstring status(const Host &h) {
    if (!h.online())
        return h.status();
    if (h.protection.attention())
        return L"Review";
    return h.protection.unknown() || !h.journalAvailable ? L"Partial" : L"No alerts";
}
inline wstring summary(int n) {
    if (n == 0)
        return L"No alerts";
    return to_wstring(n) + (n == 1 ? L" item to review" : L" items to review");
}
} // namespace security

inline void App::showDetails(int id, int key) {
    selected = id;
    detailKey = key;
    fromInspector = overlay == Inspector;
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
    text(files ? L"Pending .pacnew files" : kernel ? L"Kernel baseline" : L"Failed systemd units",
         a + 40, y + 19, 568, 38, 23, white, 600);
    text(host->name + L"   ·   " + (scanned ? L"On-demand search" :
         age(detailKey == P::Failed ? host->lastGood : host->securityAttempt)) +
         (host->online() ? L"" : L"   ·   Last known results"), a, y + 63, width - 60, 24, 14, muted);
    auto back = [this] {
        if (fromInspector) showHost(selected, 3);
        else close();
    };
    icon(Close, end - 9, y + 37, 18, body);
    hit(at(end - 30, y + 16, 44, 42), back);
    if (kernel) {
        text(L"SETTING", a, y + 105, 300, 26, 12, muted, 600);
        text(L"EXPECTED", a + 302, y + 105, 91, 26, 12, muted, 600, Center);
        text(L"ACTUAL", a + 398, y + 105, 88, 26, 12, muted, 600, Center);
        text(L"EXCEPTION", a + 491, y + 105, 108, 26, 12, muted, 600, Center);
        for (size_t i = 0; i < P::keys.size(); ++i) {
            float top = y + 136 + float(i) * 46;
            int value = p.observed[i], allowed = host->accepted[i];
            bool mismatch = value >= 0 && value != P::defaults[i], accepted = allowed >= 0 && allowed == value;
            line(a, top, end, top, border);
            text(P::keys[i], a, top, 302, 46, 13, body, 400, Start, true);
            text(to_wstring(P::defaults[i]), a + 302, top, 91, 46, 15, body, 500, Center);
            text(value < 0 ? L"—" : to_wstring(value), a + 398, top, 88, 46, 15,
                 value < 0 ? muted : accepted ? purple : mismatch ? gold : mint, 600, Center);
            text(allowed >= 0 ? to_wstring(allowed) : L"—", a + 491, top, 108, 46, 15,
                 allowed >= 0 ? purple : muted, 600, Center);
            bool reset = allowed >= 0;
            if (reset || (mismatch && host->online()))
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
        text(L"Accept only the displayed value for this server. This leaves the server unchanged.",
             a, bottom - 59, 596, 36, 13, muted);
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
            text(missing ? L"No details available. Run Check now to refresh." :
                 files ? L"No pending files found." : L"No failed units.",
                 a, y + 245, width - 56, 36, 16, muted, 500, Center);
        text(partial ? (files ? L"Partial results. Some folders could not be searched or the search reached a limit."
                              : L"The unit list is incomplete. Run Check now to refresh.")
             : files ? L"Only file paths visible to your SSH account are shown." :
                       L"Includes failed units outside your monitored services.",
             a, bottom - 88, width - 56, 22, 13, partial ? gold : muted);
        if (files && live && host->online() && !host->paused) {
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
    text(L"SSH activity", x, y + 10, w - 95, 28, 16, white, 600);
    text(L"Last 24h", x + w - 100, y + 10, 80, 28, 13, muted, 500, End);
    icon(Right, x + w - 5, y + 25, 16, purple);
    hit(area, [this, id = h.id] { showHost(id, 2); });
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

inline void App::securityPanel(const Host &h, float y) {
    using namespace security;
    const auto &p = h.protection;
    float x = W - 508, w = 480;
    const int review = p.attention(), unknown = p.unknown(), passed = P::Count - review - unknown;
    text(h.online() ? (unknown == P::Count ? L"Checks unavailable" : security::summary(review)) : h.status(),
         x, y, 292, 36, 21, white, 600);
    text(h.online() ? L"Routine  " + age(h.lastGood) : L"Last success  " + age(h.lastGood),
         x + 270, y - 4, 210, 21, 12, muted, 400, End);
    text(L"Extended  " + age(h.securityAttempt), x + 270, y + 15, 210, 21, 12, muted, 400, End);
    for (int i = 0; i < P::Count; ++i)
        fill(at(x + i * 60, y + 44, 56, 6), !h.online() ? faint : i < passed ? mint :
             i < passed + review ? gold : 0x565d76, 3);
    if (h.online()) {
        text(to_wstring(passed) + L" passed", x, y + 55, 104, 24, 13, mint, 600);
        text(to_wstring(review) + L" review", x + 106, y + 55, 98, 24, 13, gold, 600);
        text(to_wstring(unknown) + L" unverified", x + 204, y + 55, 180, 24, 13, muted, 600);
    } else
        text(L"Last known results   ·   Monitoring is not current", x, y + 55, w, 24, 13, muted);
    float row = std::clamp((H - y - 350) / float(P::Count), 29.f, 46.f);
    float top = y + 92;
    card(*this, at(x, top, w, row * float(P::Count)));
    int index = 0;
    for (bool priority : {true, false})
        for (int i = 0; i < P::Count; ++i) {
            if (priority != p.review(i))
                continue;
            float m = top + row * index++;
            Color c = h.online() ? tint(p, i) : muted;
            if (index > 1)
                line(x + 17, m, x + w - 17, m, border);
            icon(p[i] < 0 ? Find : priority ? Warning : CheckCircle, x + 26, m + row / 2, 17, c);
            text(titles[i], x + 48, m, 220, row, 14, body, 500);
            text(result(p, i), x + 270, m, 170, row, 14, c, 600, End);
            if (i <= P::Baseline) {
                icon(Right, x + w - 20, m + row / 2, 15, purple);
                hit(at(x, m, w, row), [this, id = h.id, i] { showDetails(id, i); });
            }
        }
    top += row * float(P::Count) + 15;
    activityChart(h, at(x, top, w, min(210.f, H - top - 83)));
    action(x, H - 65, w, L"Open full report", None, [this, id = h.id] { showReport(id); }, 3, 42);
    icon(Right, x + 314, H - 44, 15, purple);
}

inline void App::securityReport(const Host &h) {
    using namespace security;
    const auto &p = h.protection;
    float x = railW + margin, w = W - margin - x, y = H < 800 ? 106.f : 122.f;
    float banner = H < 800 ? 84.f : 104.f;
    card(*this, at(x, y, w, banner));
    float cy = y + banner / 2;
    auto back = at(x + 10, cy - 23, 38, 46);
    icon(Left, x + 28, cy, 22, hot(back) ? white : purple, 2);
    hit(back, [this] { showReport(0); });
    avatar(h.art, x + 85, cy, 58);
    float col = std::clamp(w * .15f, 126.f, 178.f), nameWidth = w - 3 * col - 154;
    text(h.name, x + 130, cy - 35, nameWidth, 38, 24, white, 600);
    text(h.status() + L"   ·   " + (h.online() ? h.os : L"Last success  " + age(h.lastGood)),
         x + 131, cy + 4, nameWidth, 26, 14, h.online() ? body : gold);
    hit(at(x + 50, y + 3, nameWidth + 80, banner - 6), [this, id = h.id] { showHost(id, 3); });
    int review = p.attention(), unknown = p.unknown();
    int stats[] = {P::Count - review - unknown, review, unknown};
    for (int i = 0; i < 3; ++i) {
        float sx = x + w - (3 - i) * col;
        auto c = !h.online() ? muted : i == 0 ? mint : i == 1 ? gold : muted;
        line(sx, cy - 28, sx, cy + 28, border);
        icon(i == 0 ? CheckCircle : i == 1 ? Warning : Find, sx + 24, cy, 20, c);
        text(h.online() ? to_wstring(stats[i]) : L"—", sx + 44, cy - 34, col - 48, 36, 24, white, 600);
        text(i == 0 ? L"Passed" : i == 1 ? L"Review" : L"Unverified",
             sx + 44, cy + 3, col - 46, 25, 13, c, 600);
    }
    y += banner + 16;
    float height = std::clamp((H - 720) * .35f + 158, 158.f, 250.f), main = floorf(w * .59f);
    card(*this, at(x, y, main, height));
    text(h.online() ? L"Needs review" : L"Last known results", x + 20, y + 9, main - 42, 32, 18, white, 600);
    constexpr const wchar_t *advice[] = {
        L"Review failed units in systemd, including unwatched services.",
        L"Compare pending package configuration with local settings.",
        L"Review kernel settings against the seven documented defaults.",
        L"Check the AppArmor kernel setting and service.",
        L"Check auditd and its last service result.",
        L"Verify the time synchronization service.",
        L"Review log retention and available disk space.",
        L"Inspect the nftables service result on the host."};
    int shown = 0;
    for (int i = 0; i < P::Count && shown < 2; ++i) {
        if (!p.review(i))
            continue;
        float span = (height - 44) / 2, top = y + 44 + shown++ * span;
        if (shown == 2)
            line(x + 20, top, x + main - 20, top, border);
        circle(x + 35, top + span / 2, 17, gold, 0, .1f);
        icon(i == P::Pacnew ? Box : Warning, x + 35, top + span / 2, 18, gold);
        text(wstring(titles[i]) + L"   ·   " + result(p, i), x + 66, top + span / 2 - 26,
             main - 82, 25, 15, white, 600);
        text(advice[i], x + 66, top + span / 2, main - 104, 24, 13, body);
        if (i <= P::Baseline) {
            icon(Right, x + main - 20, top + span / 2, 16, purple);
            hit(at(x, top, main, span), [this, id = h.id, i] { showDetails(id, i); });
        }
    }
    if (!shown) {
        text(!h.online() ? L"Refresh when the server is available." : unknown == P::Count ?
             L"Waiting for a successful security check." : L"No alerts from completed checks.",
             x + 22, y + 48, main - 46, 32, 15, body);
        if (h.online() && unknown)
            text(to_wstring(unknown) + L" unverified   ·   See individual checks below.",
                 x + 22, y + 84, main - 46, 30, 14, muted);
    }
    if (review > 2)
        text(L"+" + to_wstring(review - 2) + L" below", x + main - 118, y + 10, 98, 30, 13, gold, 600, End);
    activityChart(h, at(x + main + 16, y, w - main - 16, height));
    y += height + 16;
    float bottom = H - 24;
    card(*this, at(x, y, w, bottom - y));
    text(L"Protection checks", x + 21, y + 7, 250, 33, 18, white, 600);
    text(L"Routine  " + age(h.lastGood) + L"     ·     Extended  " + age(h.securityAttempt),
         x + 218, y + 8, w - 388, 32, 13, muted, 400, End);
    text(L"Back to fleet", x + w - 156, y + 8, 131, 32, 14, purple, 600, End);
    hit(at(x + w - 162, y + 4, 145, 38), [this] { showReport(0); });
    float observation = x + w * .265f, state = x + w - 150;
    y += 45;
    float rh = (bottom - y - 6) / float(P::Count);
    for (int i = 0; i < P::Count; ++i) {
        line(x + 1, y, x + w - 1, y, border);
        text(titles[i], x + 21, y, w * .265f - 32, rh, 14, white, 500);
        text(result(p, i, true), observation, y, state - observation - 12, rh, 13.5f, body);
        Color c = h.online() ? tint(p, i) : muted;
        circle(state, y + rh / 2, 8, c, 0, .12f);
        circle(state, y + rh / 2, 4, c);
        text(!h.online() ? L"Stale" : p[i] < 0 ? L"Unverified" : p.review(i) ? L"Review" : L"Passed",
             state + 17, y, 126, rh, 14, c, 600);
        if (i <= P::Baseline) {
            auto r = at(x, y, w, rh);
            icon(Right, x + w - 24, y + rh / 2, 16, hot(r) ? white : purple);
            hit(r, [this, id = h.id, i] { showDetails(id, i); });
        }
        y += rh;
    }
}

inline void App::securityFleet() {
    using namespace security;
    float x = railW + margin, w = W - x - margin, top = H < 800 ? 106.f : 122.f;
    int review = 0, failed = 0, events = 0, unknown = 0, peak = 1;
    bool failedKnown = false, sshKnown = false, limited = false;
    vector<const Host *> rows;
    for (auto &h : fleet().hosts) {
        auto &p = h.protection;
        bool attention = h.online() && p.attention();
        if (h.online()) {
            review += attention;
            if (p[P::Failed] >= 0) {
                failedKnown = true;
                failed += p[P::Failed];
            }
            unknown += p.unknown();
            if (h.journalAvailable) {
                sshKnown = true;
                events += int(h.sshEvents.size());
                peak = max(peak, int(h.sshEvents.size()));
                limited |= h.journalLimited;
            }
        }
        if ((filter == 1 && !attention) ||
            (filter == 2 && h.online() && !p.unknown() && h.journalAvailable))
            continue;
        rows.push_back(&h);
    }
    auto rank = [](const Host &h) {
        return !h.online() ? 3 : h.protection.attention() ? 0 :
               h.protection.unknown() || !h.journalAvailable ? 1 : 2;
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
            if (a->protection.attention() != b->protection.attention())
                return a->protection.attention() > b->protection.attention();
        } else {
            if (reverse)
                std::swap(a, b);
            if (sort && key(*a) != key(*b))
                return key(*a) < key(*b);
        }
        return lower(a->name) < lower(b->name);
    });
    const wchar_t *metric[] = {L"Servers to review", L"Failed units", L"SSH events   ·   24h", L"Unverified checks"};
    const wstring total[] = {to_wstring(review) + L" / " + to_wstring(fleet().hosts.size()),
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
    const wchar_t *choices[] = {L"All servers", L"Needs review", L"Incomplete"};
    for (int i = 0; i < 3; ++i) {
        float left = x + w - 398 + 127 * i;
        action(left, top + 14, 120, choices[i], None, [this, i] { filter = i; scroll = 0; },
               filter == i ? 3 : 0, 33);
    }
    top += 61;
    fill(at(x + 1, top, w - 2, 40), 0x1a1d2c);
    const wchar_t *names[] = {L"SERVER", L"STATUS", L"SSH EVENTS", L"FAILED UNITS", L".PACNEW", L"BASELINE", L"NFTABLES"};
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
    for (int i = scroll; i < min(int(rows.size()), scroll + capacity); ++i) {
        auto &h = *rows[i];
        float y = top + rh * (i - scroll), mid = y + rh / 2;
        auto row = at(x + 1, y, w - 2, rh);
        if (hot(row))
            fill(row, 0x201e33);
        line(x + 1, y, x + w - 1, y, border);
        avatar(h.art, col(0) + 16, mid, 34);
        text(h.name, col(0) + 43, y, col(1) - col(0) - 52, rh, 14, white, 600);
        tag(*this, col(1), mid - 13, 94, status(h), rank(h) == 0 ? gold : rank(h) == 2 ? mint : muted);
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
    if (rows.empty())
        text(fleet().hosts.empty() ? L"Add a server to start monitoring." : L"No servers match this filter.",
             x, top + 24, w, 32, 16, body, 500, Center);
    text(L"Totals use available online checks. Select a server to open its report.",
         x + 21, H - 66, w - 42, 36, 13, muted);
}
