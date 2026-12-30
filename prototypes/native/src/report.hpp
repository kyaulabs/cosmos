#pragma once
#include "report_panels.hpp"

namespace security {
inline vector<IconLabel> reportMetadata(const Host &h) {
    wstring ssh = h.address;
    if (!h.port.empty()) {
        if (ssh.find(L':') != wstring::npos)
            ssh = L"[" + ssh + L"]";
        ssh += L":" + h.port;
    }
    if (!h.user.empty())
        ssh = h.user + L"@" + ssh;
    vector<IconLabel> fields{{Terminal, h.addressTint(false), ssh}};
    if (!h.wireguard.empty())
        fields.push_back({SpiralGate, h.addressTint(true), h.wireguard});
    fields.push_back({Chip, body, h.kernel.empty() ? L"—" : h.kernel});
    return fields;
}

inline std::array<wstring, 9> reportTabNames(const Host &h, const Assessment &data, bool compact = false) {
    auto counted = [](wstring name, size_t n, bool limited = false) {
        if (n)
            name += L" · " + to_wstring(n) + (limited ? L"+" : L"");
        return name;
    };
    return {L"Overview", L"Post-Quantum", L"Host Checks", counted(L"Containers", data.boxes),
            counted(compact ? L"VMs" : L"Virtual Machines", data.guests),
            counted(compact ? L"SSH" : L"SSH Activity", h.sshEvents.size(), h.journalLimited),
            counted(L"Services", h.units.size()), counted(L"Updates", h.packages.size()), L"Hardware"};
}
} // namespace security

inline void App::reportIdentity(const Host &h, RegionF area) {
    float left = area.left, start = area.right, y = area.top, banner = area.bottom - y;
    float cy = y + banner / 2, available = start - left - 8;
    float right = W - margin, w = right - railW - margin;
    bool shortView = H < 800, narrow = w < 1000;
    bool badge = monitor::quantumBadge(h, reportPrefs(), wallNow());
    const float titleY = cy - (shortView ? 24 : 28);
    const float rowY = cy + 2, metaY = cy + (shortView ? 24 : 28);
    const int metaSize = narrow ? 12 : 13;
    wstring success = h.lastGood ? age(h.lastGood) : L"Never";
    float nameSize = float(measure(h.name, 24, 600));
    bool shortStamp = available < 380 || nameSize + 245 > available;
    if (!shortStamp)
        success = L"Last success   " + success;
    float stampWidth = measure(success, metaSize) + 4.f;
    float stampX = start - 18 - stampWidth;
    icon(Clock, stampX - 13, titleY + 1, 15, muted);
    text(success, stampX, titleY - 10, stampWidth, 22, float(metaSize), muted);
    float nameWidth = min(stampX - left - (badge ? 80 : 56), nameSize + 5);
    text(h.name, left, titleY - 17, nameWidth, 34, 24, white, 600);
    icon(Down, left + nameWidth + 12, titleY + 1, 17, purple);
    if (badge)
        icon(Quantum, left + nameWidth + 35, titleY, 20, 0x58eba9, 1.65f);
    auto picker = at(left, y + 2, nameWidth + 26, rowY - y - 13);
    hit(picker, [this] {
        detailScroll = 0;
        setOverlay(ReportPicker);
    });

    wstring hint;
    if (hot(picker) && nameSize > nameWidth)
        hint = h.name;
    if (shortStamp && hot(at(stampX - 22, titleY - 11, stampWidth + 22, 22)))
        hint = L"Last success   ·   " + (h.lastGood ? age(h.lastGood) : L"Never");
    vector<IconLabel> labelsLine{{h.onWireguard() ? SpiralGate : None, h.tint(), h.status()}, osLabel(h.os)};
    auto extra = inspectorGroups(fleet(), h);
    if (extra.empty())
        extra.push_back({Layers, muted, L"Ungrouped"});
    labelsLine.insert(labelsLine.end(), extra.begin(), extra.end());
    float pos = left;
    for (size_t i = 0; i < labelsLine.size(); ++i) {
        auto &item = labelsLine[i];
        float span = measure(item.name, metaSize) + 34.f;
        if (i && pos + span > start - (i + 1 < labelsLine.size() ? 32 : 0)) {
            text(L"+" + to_wstring(labelsLine.size() - i), pos, rowY - 10, 32, 20, 12, purple, 600);
            if (hot(at(pos, rowY - 11, 33, 22)))
                for (size_t j = i; j < labelsLine.size(); ++j)
                    hint += (j == i ? L"" : L"   ·   ") + labelsLine[j].name;
            break;
        }
        if (!i && !h.onWireguard())
            circle(pos + 6, rowY, 4, h.tint());
        else
            icon(item.glyph == None ? Server : item.glyph, pos + 7, rowY, 15,
                 !i ? wireguardColor : item.tint ? item.tint : cyan);
        text(item.name, pos + 19, rowY - 11, span - 24, 22, float(metaSize), i ? body : h.tint());
        pos += span;
    }
    auto fields = security::reportMetadata(h);
    pos = left;
    // Share space between the address, optional tunnel and kernel. A short value
    // leaves room for the others. Hovering a value reveals its full text.
    float room = available - 33 * float(fields.size());
    float share = room / float(fields.size());
    for (size_t i = 0; i < fields.size(); ++i) {
        const auto &item = fields[i];
        float wanted = measure(item.name, metaSize) + 4.f;
        float reserve = 0;
        for (size_t j = i + 1; j < fields.size(); ++j)
            reserve += min(share, measure(fields[j].name, metaSize) + 4.f);
        float width = min(wanted, room - reserve);
        room -= width;
        icon(item.glyph, pos + 7, metaY, 15, item.glyph == Chip ? muted : purple);
        text(item.name, pos + 19, metaY - 11, width, 22, float(metaSize), item.tint);
        if (hot(at(pos, metaY - 10, width + 19, 20))) {
            auto label = item.glyph == Terminal ? L"SSH destination" : item.glyph == Chip ? L"Kernel" :
                         h.onWireguard() ? L"Active tunnel" : L"Fallback";
            hint = wstring(label) + L"   ·   " + item.name;
        }
        pos += 33 + width;
    }
    hit(at(left, rowY - 11, available, y + banner - rowY + 8), [this] { openTab(6); });
    textHint(*this, std::move(hint), w);
}

inline void App::securityReport(const Host &h) {
    using namespace security;
    auto data = assess(h, reportPrefs(), wallNow());
    auto &e = h.evidence;
    float x = railW + margin, right = W - margin, w = right - x;
    bool shortView = H < 800, narrow = w < 1000;
    float y = shortView ? 106.f : 122.f, bottom = H - 48;
    float identityHeight = shortView ? 84.f : 104.f;
    float cy = y + identityHeight / 2;
    wstring statusNote = h.paused ? L"Monitoring paused. Showing last results." : h.reason;
    float banner = identityHeight + (statusNote.empty() ? 0.f : 30.f);
    card(*this, at(x, y, w, banner));
    if (!statusNote.empty()) {
        icon(Warning, x + 137, y + banner - 20, 15, gold);
        text(statusNote, x + 155, y + banner - 31, w - 173, 22, 13, gold);
    }
    auto back = at(x + 10, cy - 23, 38, 46);
    icon(Left, x + 28, cy, 22, hot(back) ? white : purple, 2);
    hit(back, [this] { showReport(0); });
    avatar(h.art, x + 85, cy, 56);
    hit(at(x + 50, y + 4, 76, identityHeight - 8), [this] { openTab(6); });
    int nstats = data.totals[Accepted] ? 4 : 3;
    float col = std::clamp(w * .39f / nstats, 94.f, 151.f), start = right - nstats * col;
    int stats[] = {Passed, Review, Unknown, Accepted};
    for (int i = 0; i < nstats; ++i) {
        int k = stats[i];
        float atX = start + col * i, inset = col < 118 ? 6.f : 15.f;
        float contentX = atX + inset, labelY = cy - 28;
        Color c = h.online() ? colors[k] : muted;
        auto cell = at(atX, cy - 34, col, 68);
        if (hot(cell))
            fill(cell, hover, 7);
        line(atX, cy - 28, atX, cy + 28, border);
        icon(i == 0 ? CheckCircle : i == 1 ? Warning : i == 2 ? Find : Shield, contentX + 9, labelY + 12, 18, c);
        text(labels[k], contentX + 22, labelY, col - inset - 22, 24, 13, c, 600);
        text(h.online() ? to_wstring(data.totals[k]) : L"—", contentX, labelY + 24, col - inset, 36, 23, white, 600);
        hit(cell, [this, k] { openTab(0, k); });
    }
    reportIdentity(h, {x + 130, y, start, y + identityHeight});
    y += banner + 6;
    if ((reportTab == 3 && !data.boxes && e.get(L"docker") == L"absent") ||
        (reportTab == 4 && !data.guests && e.get(L"vm") == L"absent"))
        openTab(0);
    auto tabNames = reportTabNames(h, data);
    Icon symbols[] = {Overview, Padlock, Shield, Box, Server, Terminal, Pulse, Box, Chip};
    float tabHeight = shortView ? 45.f : 54.f;
    line(x, y + tabHeight, right, y + tabHeight, border);
    vector<int> tabs;
    // Overview first, then alphabetical by full title. Navigation uses the original IDs.
    for (int i : {0, 3, 8, 2, 1, 6, 5, 7, 4})
        if (!((i == 3 && e.get(L"docker") == L"absent") || (i == 4 && e.get(L"vm") == L"absent")))
            tabs.push_back(i);
    int size = narrow ? 13 : 14;
    auto spacing = [&] {
        float free = w;
        for (int i : tabs)
            free -= measure(tabNames[i], size, 600);
        return free / tabs.size();
    };
    if (spacing() < 32)
        tabNames = reportTabNames(h, data, true);
    if (spacing() < 30)
        size = 12;
    if (spacing() < 27) {
        tabNames[1] = L"PQ";
        tabNames[2] = L"Host";
    }
    float gap = min(49.f, spacing());
    float pos = x;
    for (int i : tabs) {
        float span = measure(tabNames[i], size, 600) + gap;
        auto tab = at(pos, y, span, tabHeight);
        Color c = reportTab == i ? purple : hot(tab) ? white : muted;
        icon(symbols[i], pos + 9, y + tabHeight / 2, 17, c);
        text(tabNames[i], pos + 22, y, span - 22, tabHeight, float(size), c, 600);
        if (reportTab == i)
            fill(at(pos, y + tabHeight - 2, span - 8, 3), purple, 2);
        hit(tab, [this, i] { openTab(i); });
        pos += span;
    }
    y += tabHeight + (shortView ? 10 : 16);
    text(L"Extended   " + age(h.securityAttempt) + L"      ·      Packages   " + age(h.lastPackages),
         x + 2, bottom + 5, w - 210, 36, 13, muted);
    const wchar_t *backLabels[] = {L"Back to overview", L"Back to servers", L"Back to services",
                                  L"Back to updates", L"Back to settings", L"Back to fleet"};
    text(backLabels[reportOrigin], right - 194, bottom + 5, 190, 36, 13, purple, 600, End);
    hit(at(right - 194, bottom + 5, 194, 36), [this] { showReport(0); });
    if (reportTab == 8)
        return hardwarePanel(h, y, bottom);
    if (reportTab == 6 || reportTab == 7)
        return serverPanel(h, y, bottom);
    auto facts = [&](const Exchange &exchange) {
        bool tls = exchange.target != nullptr;
        auto r = data.find(exchange.key);
        wstring alg = e.get(exchange.key), offer = e.get(exchange.offer);
        bool known = r && r->status != Unknown;
        bool offered = !offer.empty();
        wstring config = tls ? offered ? L"Preferred" : L"" : e.get(L"sshPolicy");
        wstring fallback = tls ? offered ? L"Yes" : L"" : e.get(L"fallback");
        return std::array<wstring, 4>{offered ? offer : L"Unverified",
            config.empty() ? L"Unverified" : config,
            fallback.empty() ? L"Unverified" : fallback == L"Yes" ? L"No" : L"Yes",
            !known ? L"Unverified" : alg};
    };
    auto open = [this, id = h.id](const Finding &r) {
        if (r.original >= 0 && r.original <= P::Baseline)
            showDetails(id, r.original);
        else
            openFinding(r.key);
    };
    auto slots = [&](int total, float head, float height) {
        int capacity = max(1, int((bottom - head) / height));
        limit = max(0, total - capacity);
        scroll = std::clamp(scroll, 0, limit);
        if (limit) {
            float len = max(12.f, (bottom - head - 8) * capacity / total);
            fill(at(right - 7, head + scroll * (bottom - head - len - 8) / limit, 4, len), 0x535972, 2);
        }
        return min(total, capacity + scroll);
    };
    if (reportTab == 0) {
        float height = std::clamp((H - 720) * .23f + 166, 166.f, 222.f), main = floorf(w * .61f);
        card(*this, at(x, y, main, height));
        icon(Padlock, x + 27, y + 23, 18, purple);
        text(L"Post-quantum readiness", x + 45, y + 3, main - 149, 39, 17, white, 600);
        text(L"Details", x + main - 108, y + 3, 68, 39, 13, purple, 600, End);
        icon(Right, x + main - 24, y + 23, 15, purple);
        hit(at(x, y, main, 40), [this] { openTab(1); });
        float dx = narrow ? 90.f : 116.f, step = (main - dx - 16) / 4;
        const wchar_t *head[] = {L"Client support", L"Configured", L"Required", L"Negotiated"};
        for (int i = 0; i < 4; ++i)
            text(head[i], x + dx + i * step, y + 41, step, 20, 12, muted);
        int rows = h.canCheckDot() ? 3 : 2;
        float rh = (height - 96) / rows;
        for (int j = 0; j < rows; ++j) {
            float t = y + 62 + j * rh;
            auto &exchange = exchanges[j];
            auto r = data.find(exchange.key);
            auto area = at(x + 1, t, main - 2, rh);
            if (hot(area))
                fill(area, hover);
            line(x + 1, t, x + main - 1, t, border);
            icon(exchange.icon, x + 25, t + rh / 2, 16, body);
            text(exchange.label, x + 40, t, 55, rh, 13, white, 600);
            if (!r) {
                text(client() ? L"Off · No endpoint configured" :
                     j == 2 ? L"Off · Set an Unbound hostname to enable" : L"Off · Set an endpoint to enable",
                     x + dx, t, main - dx - 18, rh, 13, muted);
                if (!client())
                    hit(area, [this] { customize(); });
                continue;
            }
            auto evidence = facts(exchange);
            for (int i = 0; i < 4; ++i) {
                float tx = x + dx + step * i;
                auto value = evidence[i];
                if (i == 0 && value != L"Unverified")
                    value = L"Hybrid";
                if (i == 3 && r->status != Unknown)
                    value = r->status == Review ? L"Classical" : L"Hybrid";
                auto c = !h.online() || value == L"Unverified" || i == 2 ? muted :
                         i == 3 && r->status == Review ? gold :
                         i == 1 && value != L"Preferred" ? body : mint;
                icon(c == gold ? Warning : c == mint ? CheckCircle : i == 2 ? Down : Find, tx + 7, t + rh / 2, 15, c);
                text(value, tx + 19, t, step - 19, rh, 13, c, 500);
            }
            hit(area, [this, key = r->key] { openFinding(key); });
        }
        line(x + 1, y + height - 34, x + main - 1, y + height - 34, border);
        icon(Shield, x + 25, y + height - 17, 15, muted);
        text(L"Hybrid preferred. Observed classical exchanges trigger review.", x + 40, y + height - 34,
             main - 50, 34, 12.5f, muted);
        activityChart(h, at(x + main + 16, y, w - main - 16, height));
        y += height + (shortView ? 10 : 16);
    }
    if (reportTab == 0 || reportTab == 2) {
        vector<const Finding *> rows;
        std::array<int, 5> total{};
        auto term = lower(inputs[0].value);
        for (auto &r : data.rows) {
            if (reportTab == 2 && !r.hostCheck())
                continue;
            ++total[All];
            ++total[r.status];
            if ((!reportFilter || reportFilter == r.status) && (term.empty() ||
                lower(r.title + L" " + r.observation + L" " + r.expected + L" " + r.source).find(term) != wstring::npos))
                rows.push_back(&r);
        }
        card(*this, at(x, y, w, bottom - y));
        text(L"Protection checks", x + 18, y, 175, 54, 17, white, 600);
        float search = narrow ? 178.f : 213.f;
        input(0, right - search - 14, y + 9, search, L"Search checks…", true);
        float tx = right - search - 22;
        for (int i = Passed; i >= 0; --i) {
            if ((i == Accepted && !total[Accepted] && reportFilter != Accepted) || (i == Passed && reportFilter != Passed))
                continue;
            wstring caption = wstring(labels[i]) + L" · " + to_wstring(total[i]);
            float span = measure(caption, 13, 500) + 18.f;
            tx -= span + 4;
            auto area = at(tx, y + 11, span, 32);
            if (reportFilter == i || hot(area))
                fill(area, reportFilter == i ? 0x302949 : hover, 6);
            text(caption, tx, y + 11, span, 32, 13, reportFilter == i ? purple : muted, 500, Center);
            hit(area, [this, i] { reportFilter = i; scroll = 0; });
        }
        y += 54;
        float obs = x + w * .293f, stamp = right - w * .29f, status = right - 142;
        fill(at(x + 1, y, w - 2, 34), 0x1a1d2c);
        text(L"CHECK", x + 20, y, 126, 34, 11.5f, muted, 600);
        text(L"OBSERVATION", obs, y, 140, 34, 11.5f, muted, 600);
        text(L"CHECKED", stamp, y, 100, 34, 11.5f, muted, 600);
        text(L"STATUS", status, y, 108, 34, 11.5f, muted, 600);
        y += 34;
        float rh = shortView ? 38.f : 44.f;
        int end = slots(int(rows.size()), y, rh);
        for (int n = scroll; n < end; ++n) {
            auto &r = *rows[n];
            auto area = at(x + 1, y, w - 2, rh);
            if (hot(area))
                fill(area, hover, 4);
            line(x + 1, y, right - 1, y, border);
            icon(r.symbol, x + 27, y + rh / 2, 17, muted);
            text(r.title, x + 46, y, obs - x - 56, rh, 14, white, 500);
            text(r.observation, obs, y, stamp - obs - 12, rh, 13.5f, body);
            text(age(r.stamp), stamp, y, status - stamp - 6, rh, 13, muted);
            auto c = h.online() ? r.tint() : muted;
            circle(status + 4, y + rh / 2, 7, c, 0, .14f);
            circle(status + 4, y + rh / 2, 3.5f, c);
            text(h.online() ? labels[r.status] : L"Stale", status + 17, y, 102, rh, 13.5f, c, 600);
            icon(Right, right - 22, y + rh / 2, 15, purple);
            hit(area, [open, r] { open(r); });
            y += rh;
        }
        if (rows.empty()) {
            text(L"No matching checks", x + 20, y + 12, 232, 35, 14, body);
            action(x + 211, y + 12, 132, L"Clear filters", None, [this] { openTab(reportTab); }, 3, 34);
        }
        return;
    }
    if (reportTab == 1) {
        limit = scroll = 0;
        int protocols = 1 + (data.find(L"tls") != nullptr) + (data.find(L"dot") != nullptr);
        bool compactCards = protocols == 3 && H < 880;
        float header = compactCards ? 30.f : 39.f, cardGap = compactCards ? 6.f : 10.f;
        float step = min(39.f, (bottom - y - (protocols + 1) * (header + cardGap) - 32) / (protocols * 4 + 2));
        float widths[] = {0, .22f, .54f, .83f, 1};
        auto fact = [&](wstring a, wstring b, wstring c, wstring d, Color color) {
            wstring parts[] = {a, b, c, d};
            line(x + 1, y, right - 1, y, border);
            for (int i = 0; i < 4; ++i)
                text(parts[i], x + w * widths[i] + 18, y, w * (widths[i + 1] - widths[i]) - 22, step,
                     13, i == 3 ? color : i == 0 ? white : body, i == 0 || i == 3 ? 600 : 400);
            y += step;
        };
        for (auto &exchange : exchanges) {
            auto r = data.find(exchange.key);
            if (!r)
                continue;
            bool tls = exchange.target != nullptr;
            auto items = facts(exchange);
            card(*this, at(x, y, w, header + 4 * step));
            icon(exchange.icon, x + 25, y + header / 2, 18, purple);
            auto label = exchange.target == &SecurityPolicy::dot ? L"DNS over TLS" : exchange.label;
            text(wstring(label) + L" · " + (tls ? h.policy.*exchange.target : h.name),
                 x + 44, y, w - 235, header, 16, white, 600);
            text(L"Session details", right - 183, y, 139, header, 13, purple, 600, End);
            icon(Right, right - 23, y + header / 2, 15, purple);
            hit(at(x, y, w, header + 4 * step), [this, key = r->key] { openFinding(key); });
            y += header;
            const wchar_t *names[] = {L"Client support", L"Configured", L"Required", L"Negotiated"};
            const wchar_t *sources[] = {tls ? L"Remote OpenSSL" : L"OpenSSH client offer", L"Effective client offer",
                                         L"Client fallback policy", tls ? L"Verified TLS handshake" : L"SSH handshake"};
            for (int j = 0; j < 4; ++j) {
                bool known = items[j] != L"Unverified";
                bool pass = j == 0 || (j == 1 && items[j] == L"Preferred");
                fact(names[j], items[j], sources[j], !h.online() ? L"Stale" : !known ? L"Unverified" :
                     j == 3 ? labels[r->status] : pass ? L"Passed" : j == 2 && items[j] == L"No" ?
                     L"Allowed" : L"Observed", !known || !h.online() ? muted : j == 3 ? colors[r->status] : pass ? mint : purple);
            }
            y += cardGap;
        }
        card(*this, at(x, y, w, header + 2 * step));
        icon(Padlock, x + 25, y + header / 2, 18, purple);
        text(L"SSH authentication", x + 44, y, w - 350, header, 16, white, 600);
        text(L"Separate from key exchange", right - 315, y, 292, header, 13, muted, 400, End);
        y += header;
        for (bool user : {false, true}) {
            auto k = e.get(user ? L"userKey" : L"hostKey");
            fact(user ? L"User signature" : L"Host signature", k.empty() ? L"Unavailable" : k,
                 user ? L"Accepted SSH signature" : L"Server authentication",
                 k.empty() ? L"Unverified" : k.starts_with(L"sk-") ? L"Security key" : L"Observed", muted);
        }
        text(L"Key types cannot identify the hardware vendor. COSMOS stores no key material.", x + 6, y + 5, w - 12, 31, 13, muted);
        return;
    }
    if (reportTab == 5) {
        float height = shortView ? 148.f : 209.f;
        activityChart(h, at(x, y, w, height));
        y += height + 12;
        card(*this, at(x, y, w, bottom - y));
        text(eventList ? L"Authentication events  ·  UTC" : L"Hourly activity", x + 18, y, 320, 46, 17, white, 600);
        text(eventList ? L"Hourly activity" : L"View events", right - 181, y, 154, 46, 14, purple, 600, End);
        hit(at(right - 181, y, 162, 46), [this] { eventList = !eventList; scroll = 0; });
        y += 46;
        if (eventList) {
            if (h.journalLimited || !h.online() || !h.journalAvailable || h.sshEvents.empty()) {
                text(!h.online() ? L"Last known SSH activity" : !h.journalAvailable ?
                     L"Journal unavailable. Check systemd-journal access." :
                     h.journalLimited ? L"Latest 200 events" : L"No matching events",
                     x + 18, y, w - 36, 30, 14, muted);
                y += 30;
            }
            int end = slots(int(h.sshEvents.size()), y, 38);
            for (int j = scroll; j < end; ++j) {
                auto &event = h.sshEvents[j];
                line(x + 1, y, right - 1, y, border);
                text(event.time, x + 20, y, 154, 38, 14, muted, 400, Start, true);
                text(event.kind, x + w * .24f, y, w * .26f, 38, 14, gold, 500);
                text(event.address, x + w * .5f, y, w * .5f - 28, 38, 14, body, 400, End, true);
                y += 38;
            }
            return;
        }
        std::map<int, int> bins;
        auto current = wallNow();
        for (auto &event : h.sshEvents)
            if (!event.expired(current))
                ++bins[live ? int((current - event.occurred) / 3600000) : 23 - std::stoi(event.time.substr(0, 2))];
        int end = slots(int(bins.size()), y, 38);
        int index = 0;
        for (auto &[hour, count] : bins) {
            if (index++ < scroll || index > end)
                continue;
            line(x + 1, y, right - 1, y, border);
            text(hour ? to_wstring(hour) + L"h ago" : L"Last hour", x + 20, y, 173, 38, 14, body);
            text(L"Failed authentication", x + w * .33f, y, w * .42f, 38, 14, white);
            text(to_wstring(count), right - 124, y, 96, 38, 14, gold, 600, End);
            y += 38;
        }
        if (bins.empty())
            text(h.journalAvailable ? L"No events recorded" : L"Journal unavailable", x + 18, y, w - 36, 36, 14, muted);
        return;
    }
    bool vm = reportTab == 4;
    auto source = e.get(vm ? L"vm" : L"docker");
    icon(vm ? Server : Box, x + 14, y + 14, 18, purple);
    text(vm ? L"Configured resources include stopped guests. Live usage and exclusive reservations are separate." :
         L"Read-only inventory from the local Docker socket. No logs, environment variables or commands are collected.",
         x + 34, y, w - 43, 28, 13, body);
    y += 39;
    vector<const Workload *> items;
    int running = 0;
    for (auto &item : e.items)
        if (item.vm == vm) {
            items.push_back(&item);
            running += item.state == L"running";
        }
    float tableHeight = 149.f + max(1.f, float(items.size())) * 50;
    if (bottom - y >= tableHeight + 131) {
        float dx = (w - 16) / 2, t = y + tableHeight + 16;
        for (int i = 0; i < 2; ++i) {
            float tx = x + (dx + 16) * i;
            card(*this, at(tx, t, dx, 114));
            icon(i ? Padlock : Warning, tx + 25, t + 25, 17, i ? purple : gold);
            text(i ? L"Read-only access" : L"What triggers review", tx + 44, t + 7, dx - 63, 36, 16, white, 600);
            text(i ? vm ? L"COSMOS uses a read-only libvirt connection." : L"COSMOS inspects selected metadata only."
                   : vm ? L"A required guest is not running." : L"Unexpected stops, failed health checks or a mounted",
                 tx + 18, t + 47, dx - 36, 25, 14, body);
            text(i ? vm ? L"Guest disks stay untouched." : L"No container commands or configuration changes."
                   : vm ? L"On-demand guests can stay off." : L"Docker management socket trigger review.",
                 tx + 18, t + 72, dx - 36, 25, 14, body);
        }
        bottom = y + tableHeight;
    }
    card(*this, at(x, y, w, bottom - y));
    text(vm ? L"Virtual machines" : L"Containers", x + 18, y, 217, 52, 18, white, 600);
    text((source != L"ok" ? L"Incomplete   ·   " : wstring()) + to_wstring(running) + L" running   ·   " +
         to_wstring(items.size() - running) + L" stopped", right - 494, y, 338, 52, 13, muted, 500, End);
    checkButton(h, vm ? L"vm" : L"docker", right - 140, y + 10);
    y += 52;
    auto cells = [&](vector<wstring> values, const Finding *r, float rh) {
        constexpr float guests[] = {0, .18f, .30f, .38f, .48f, .59f, .72f, 1};
        constexpr float boxes[] = {0, .19f, .31f, .43f, .58f, .71f, 1};
        auto atCol = vm ? guests : boxes;
        auto area = at(x + 1, y, w - 2, rh);
        if (!r || hot(area))
            fill(area, r ? hover : 0x1a1d2c);
        line(x + 1, y, right - 1, y, border);
        if (r) {
            icon(vm ? Server : Box, x + 21, y + rh / 2, 16, purple);
            icon(Right, right - 22, y + rh / 2, 15, purple);
            hit(area, [this, key = r->key] { openFinding(key); });
        }
        for (size_t i = 0; i < values.size(); ++i) {
            float pad = !i && r ? 36.f : 13.f;
            bool last = i + 1 == values.size();
            Color c = !r ? muted : !i ? white : i == 1 && values[i] == L"running" ? mint :
                      last && r->status != Passed ? colors[r->status] : body;
            text(values[i].empty() ? L"—" : values[i], x + pad + atCol[i] * w, y,
                 w * (atCol[i + 1] - atCol[i]) - pad - (last ? 34 : 2), rh, r ? 13.5f : 11.5f, c, !r || !i ? 600 : 400);
        }
        y += rh;
    };
    if (vm)
        cells({L"GUEST", L"STATE", L"vCPUs", L"RAM", L"AUTOSTART", L"EXPECTED", L"ASSESSMENT"}, nullptr, 36);
    else
        cells({L"CONTAINER", L"STATE", L"HEALTH", L"RESTART", L"EXPECTED", L"ASSESSMENT"}, nullptr, 36);
    bottom -= 57;
    int end = slots(int(items.size()), y, 50);
    for (int i = scroll; i < end; ++i) {
        auto &item = *items[i];
        auto r = data.find(item.key());
        auto expectation = item.required(h.policy) ? L"Required" : L"On demand";
        if (vm)
            cells({item.name, item.state, item.cpus, memory(item), item.autostart, expectation, r->observation}, r, 50);
        else
            cells({item.name, item.state, item.health, item.restart, expectation, r->observation}, r, 50);
    }
    if (items.empty())
        text(source == L"ok" ? L"No workloads found" : L"Inventory unavailable to this account", x + 16, y + 10, w - 32, 40, 15, muted);
    icon(Eye, x + 27, bottom + 28, 18, purple);
    text(vm ? L"Choose a guest to inspect the observation and change its expected state." :
         L"Select a container to inspect its health, management socket mounts and expected state.", x + 46,
         bottom, w - 67, 55, 14, body);
}
