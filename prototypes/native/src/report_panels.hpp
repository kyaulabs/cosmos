#pragma once
inline void App::applyPolicy() {
    auto *h = fleet().get(reportId);
    if (!h || overlay != ReportPolicy)
        return;
    auto &p = editingPolicy;
    p.endpoint = trim(inputs[9].value);
    p.dot = h->canCheckDot() ? lower(trim(inputs[2].value)) : L"";
    wstring name, port;
    if (!p.endpoint.empty() && !httpsOrigin(p.endpoint, name, port)) {
        problem = L"Use https://hostname with an optional port. Omit paths and credentials.";
        return;
    }
    if (!p.dot.empty() && !tlsHost(p.dot, name, port)) {
        problem = L"Enter an Unbound hostname with an optional port, such as ns1.example:853.";
        return;
    }
    auto &old = h->policy;
    bool renew = old.endpoint != p.endpoint || old.dot != p.dot || old.service != p.service ||
                 old.boot != p.boot || old.disk != p.disk;
    if (old.endpoint != p.endpoint)
        for (auto key : {L"origin", L"tls", L"tlsOffer"})
            h->evidence.facts.erase(key);
    if (old.dot != p.dot)
        for (auto key : {L"dotOrigin", L"dot", L"dotOffer"})
            h->evidence.facts.erase(key);
    if (old.boot != p.boot)
        h->evidence.facts.erase(L"boot");
    if (old.disk != p.disk)
        h->evidence.facts.erase(L"disk");
    if (p.service != old.service || p.protect != old.protect)
        p.exceptions.erase(L"unit");
    if (p.service != old.service || p.complain != old.complain)
        p.exceptions.erase(L"aa");
    if (p.noexec != old.noexec)
        p.exceptions.erase(L"tmp");
    if (p.strictDns != old.strictDns)
        p.exceptions.erase(L"dns");
    if (renew && live) {
        if (h->busy && jobProfile == profiles.current.id && jobHost == h->id)
            abandon();
        h->checked = 0;
    }
    old = p;
    close();
    persist();
    toast(L"Server policy saved");
}
inline void App::reportOverlay() {
    using namespace security;
    auto *host = fleet().get(reportId);
    if (!host)
        return;
    auto &h = *host;
    if (overlay == ReportPicker) {
        float x = railW + margin + 123, top = H < 800 ? 151.f : 177.f;
        auto &hosts = fleet().hosts;
        int count = int(hosts.size()), visible = min(count, int((H - top - 32) / 43));
        detailLimit = count - visible;
        detailScroll = std::clamp(detailScroll, 0, detailLimit);
        hit(at(0, 0, W, H), [this] { close(); });
        auto menuArea = at(x, top, 306, visible * 43.f + 12);
        fill(menuArea, 0x1a1d2c, 9);
        outline(menuArea, 0x393e55, 9);
        for (int i = 0; i < visible; ++i) {
            auto &s = hosts[i + detailScroll];
            float y = top + 6 + i * 43;
            auto r = at(x + 6, y, 294, 43);
            if (hot(r) || s.id == reportId)
                fill(r, 0x2c2845, 6);
            avatar(s.art, x + 29, y + 21, 27);
            text(s.name, x + 52, y, 210, 43, 14, white, 600);
            if (s.id == reportId)
                icon(Check, x + 280, y + 21, 17, purple);
            hit(r, [this, id = s.id] { showReport(id, reportTab); });
        }
        if (detailLimit)
            fill(at(x + 299, top + 6 + 43.f * visible * detailScroll / count, 3, 43.f * visible * visible / count),
                 0x535972, 2);
        return;
    }
    float x = W - 542, a = x + 26, end = W - 26, w = end - a;
    fill(at(x, 0, W - x, H), 0x121522);
    line(x, 0, x, H, 0x35394d);
    text(h.name + L"    /    SECURITY", a, 39, w - (overlay == ReportFinding ? 180 : 52), 26, 13, muted, 600);
    action(end - 34, 36, 34, L"", Close, [this] { close(); }, 0, 32);
    auto heading = [&](const wstring &title) { text(title, a, 69, w, 40, 23, white, 600); };
    if (overlay == ReportScope) {
        heading(L"Report scope");
        struct Rule { const wchar_t *title, *explanation; int type; bool unboundOnly = false; };
        static constexpr Rule rules[] = {
            {L"SSH session", L"Observe the negotiated exchange", 1},
            {L"Client compatibility", L"COSMOS session only", 2},
            {L"HTTPS", L"Explicit origin only", 3},
            {L"DNS over TLS", L"Unbound hostname only", 3, true},
            {L"Credential rotation", L"No secrets", 4},
            {L"Provisioning privileges", L"No grant inspection", 4},
            {L"Administrator privileges", L"No elevation", 4},
            {L"Private web files", L"No certificate keys", 4},
            {L"Lost audit records", L"Service state only", 4},
            {L"AIDE integrity", L"Latest check and timer", 2},
            {L"Packages and reboot", L"Cache and matching kernel", 1},
            {L"Temporary storage", L"Required mount flags", 1},
            {L"PHP-FPM users", L"Enabled services only", 2},
            {L"Workload isolation", L"Selected systemd service", 1},
            {L"Containers", L"Local Docker socket", 2},
            {L"DNS policy", L"Readable resolver policy", 1},
            {L"Boot integrity", L"Secure Boot state", 3},
            {L"Storage", L"Root device chain", 3},
            {L"Policy drift", L"Local expectations only", 2},
            {L"Post-quantum", L"Exchange and signatures separate", 1},
            {L"Backup verification", L"Requires independent testing", 4},
            {L"Virtual machines", L"Read-only libvirt connection", 2}};
        const wchar_t *types[] = {L"All", L"Included", L"Conditional", L"Opt-in", L"Skipped"};
        for (int i = 0; i < 5; ++i)
            action(a + i * 98, 121, 93, types[i], None, [this, i] { scopeFilter = i; detailScroll = 0; },
                   scopeFilter == i ? 3 : 0, 33);
        auto visible = [&](const Rule &rule) {
            return (!scopeFilter || rule.type == scopeFilter) && (!rule.unboundOnly || h.canCheckDot());
        };
        int number = 0;
        for (auto &rule : rules)
            number += visible(rule);
        int capacity = int((H - 246) / 44);
        detailLimit = max(0, number - capacity);
        detailScroll = std::clamp(detailScroll, 0, detailLimit);
        int row = -detailScroll;
        for (auto &rule : rules) {
            if (!visible(rule))
                continue;
            if (row >= 0 && row < capacity) {
                float y = 166.f + row * 44;
                line(a, y, end, y, border);
                text(rule.title, a, y, 200, 44, 14, white, 500);
                text(rule.explanation, a + 205, y, w - 205, 44, 13, rule.type == 4 ? muted : body, 400, End);
            }
            ++row;
        }
        action(a, H - 62, 196, L"Back to settings", Left, [this] { setOverlay(ReportPolicy); }, 3);
        return;
    }
    if (overlay == ReportPolicy) {
        auto &p = editingPolicy;
        heading(L"Customize checks");
        text(L"HTTPS endpoint", a, 117, w, 25, 14, white, 600);
        input(9, a, 149, w, L"https://service.example");
        bool unbound = h.canCheckDot();
        if (unbound) {
            text(L"Unbound hostname", a, 198, w, 25, 14, white, 600);
            text(L"DNS over TLS  ·  Port 853 by default", a + 170, 198, w - 170, 25, 13, muted, 400, End);
            input(2, a, 230, w, L"ns1.example.com");
        }
        text(unbound ? L"Leave either field blank to skip that TLS check." :
                       L"Optional. Verify the TLS handshake from this server.", a, unbound ? 275.f : 195.f, w, 25, 13, muted);
        float y = unbound ? 305.f : 235.f;
        float spacing = unbound && H < 780 ? 39.f : 47.f;
        auto fieldRow = [&](wstring label, wstring value, Action save) {
            text(label, a, y, 222, 36, 14, body, 500);
            auto r = at(a + 226, y, w - 226, 36);
            fill(r, hot(r) ? hover : field, 6);
            outline(r, border, 6);
            text(value, a + 239, y, w - 276, 36, 14, white, 500);
            icon(Refresh, end - 20, y + 18, 15, purple);
            hit(r, save);
            y += spacing;
        };
        auto toggle = [&](const wchar_t *title, bool SecurityPolicy::*flag, const wchar_t *yes, const wchar_t *no) {
            fieldRow(title, p.*flag ? yes : no, [this, flag] { editingPolicy.*flag = !(editingPolicy.*flag); });
        };
        auto option = [&](wstring label, bool SecurityPolicy::*flag) {
            text(label, a, y, 350, 36, 14, body, 500);
            fill(at(end - 47, y + 6, 44, 24), p.*flag ? purple : 0x393e53, 12);
            circle(end - (p.*flag ? 15 : 35), y + 18, 8, p.*flag ? 0x241b45 : white);
            hit(at(a, y, w, 36), [this, flag] { editingPolicy.*flag = !(editingPolicy.*flag); });
            y += spacing;
        };
        option(L"Secure Boot", &SecurityPolicy::boot);
        option(L"Root volume encryption", &SecurityPolicy::disk);
        toggle(L"Required /tmp flags", &SecurityPolicy::noexec, L"nodev, nosuid, noexec", L"nodev, nosuid");
        fieldRow(L"Service to inspect", p.service.empty() ? L"sshd" : p.service, [this, id = h.id] {
            auto *s = fleet().get(id);
            if (!s) return;
            vector<wstring> options{L"sshd"};
            for (auto &u : s->watch)
                if (u != L"sshd")
                    options.push_back(u);
            auto &value = editingPolicy.service;
            if (value.empty()) value = L"sshd";
            auto it = std::find(options.begin(), options.end(), value);
            value = it == options.end() || ++it == options.end() ? L"" : *it;
        });
        toggle(L"Expected AppArmor mode", &SecurityPolicy::complain, L"Complain", L"Enforce");
        toggle(L"Service isolation", &SecurityPolicy::protect, L"PrivateTmp + ProtectSystem", L"PrivateTmp");
        toggle(L"DNS policy", &SecurityPolicy::strictDns, L"Strict · DNS over TLS", L"System default");
        vector<wstring> detected;
        for (auto k : {L"aide", L"pools", L"docker", L"vm"}) {
            auto value = h.evidence.get(k);
            if (value == L"absent" || value.empty())
                continue;
            detected.push_back(wstring(k) == L"vm" ? L"libvirt" : wstring(k) == L"pools" ? L"PHP-FPM" :
                               wstring(k) == L"aide" ? L"AIDE" : L"Docker");
        }
        text(L"Detected    " + (detected.empty() ? L"—" : join(detected, L"   ·   ")), a, y + 4, w, 29, 14, muted);
        text(problem, a, H - 104, w, 32, 13, pink);
        action(a, H - 65, 157, L"Review scope", Overview, [this] {
            detailScroll = scopeFilter = 0;
            setOverlay(ReportScope);
        });
        action(end - 275, H - 65, 275, L"Apply to " + h.name, Check, [this] { applyPolicy(); }, 1);
        return;
    }
    auto data = assess(h, reportPrefs(), wallNow());
    auto r = data.find(finding);
    if (!r) {
        if (finding.starts_with(L"startup/"))
            heading(L"No current startup warning");
        else if (finding == L"pools")
            heading(L"No enabled PHP-FPM service");
        else if (finding == L"vm" || finding == L"docker")
            heading(L"Inventory check complete");
        else
            heading(L"Observation no longer available");
        return;
    }
    if (r->hostCheck())
        checkButton(h, r->key, end - 166, 36);
    heading(r->title);
    tag(*this, a, 118, 111, h.online() ? labels[r->status] : L"Stale", h.online() ? r->tint() : muted);
    float y = 162, step = std::clamp((H - 321) / 12, 30.f, 42.f);
    auto pair = [&](wstring label, wstring value) {
        line(a, y, end, y, border);
        text(label, a, y, 126, step, 13, muted);
        text(value.empty() ? L"—" : value, a + 132, y, w - 132, step, 13.5f, white, 500, End);
        y += step;
    };
    if (r->key == L"aide") {
        auto &e = h.evidence;
        AideScan integrity(e);
        auto ago = [](Tick time) {
            Tick current = wallNow();
            auto days = current > time ? (current - time) / 86400000 : 0;
            return days ? to_wstring(days) + (days == 1 ? L" day ago" : L" days ago") : age(time);
        };
        text(integrity.result, a + 125, 116, w - 125, 34, 17, h.online() ? r->tint() : muted, 600);
        static constexpr const wchar_t *categories[] = {L"Added", L"Removed", L"Changed"};
        static constexpr Color tints[] = {mint, pink, gold};
        static constexpr Icon symbols[] = {Plus, Minus, Edit};
        if (integrity.changes > 0) {
            float width = (w - 20) / 3;
            for (int i = 0; i < 3; ++i) {
                float left = a + i * (width + 10);
                fill(at(left, y, width, 76), hover, 9);
                text(categories[i], left + 12, y + 8, width - 24, 24, 13, muted, 500);
                text(integrity.counts[i], left + 12, y + 29, width - 24, 37, 19,
                     h.online() && (integrity.changes & (1 << i)) ? tints[i] : body, 600);
            }
            y += 96;
        }
        pair(L"Timer", r->source);
        pair(L"Timer state", e.get(L"aide"));
        pair(L"Last scan", integrity.finished ? ago(integrity.finished) : L"—");
        pair(L"Result", integrity.changes == 0 ? L"Exit 0 · No changes" : integrity.reason);
        if (integrity.baseline && integrity.baseline <= wallNow())
            pair(L"Baseline updated", ago(integrity.baseline));
        pair(L"Checked", age(r->stamp));
        detailLimit = 0;
        if (integrity.changes > 0) {
            // Wrap in monospace cells. Continuations scroll with the first line of each path.
            struct PathLine { const AideFile *file; size_t offset, length; };
            vector<PathLine> lines;
            std::array<size_t, 3> shown{};
            for (const auto &file : e.aideFiles) {
                if (!(integrity.changes & (1 << file.kind)))
                    continue;
                ++shown[file.kind];
                auto &path = file.path;
                for (size_t offset = 0; offset < path.size();) {
                    size_t next = offset;
                    for (int cells = 43; cells > 0 && next < path.size();) {
                        auto c = path[next++];
                        cells -= c < 128 ? 1 : 2;
#ifdef _WIN32
                        if (IS_HIGH_SURROGATE(c) && next < path.size())
                            ++next;
#endif
                    }
                    lines.push_back({&file, offset, next - offset});
                    offset = next;
                }
            }
            bool complete = true;
            for (int i = 0; i < 3; ++i)
                complete = complete && to_wstring(shown[i]) == integrity.counts[i];
            y += 13;
            text(L"Files in last scan", a, y, 225, 32, 16, white, 600);
            if (!lines.empty()) {
                auto total = shown[0] + shown[1] + shown[2];
                text(to_wstring(total) + (complete ? L" listed" : L" listed   ·   Partial"),
                     end - 238, y, 238, 32, 13, complete ? muted : gold, 500, End);
            }
            y += 38;
            line(a, y, end, y, border);
            if (lines.empty()) {
                text(L"File paths are unavailable in the journal for this scan.", a, y + 8, w, 27, 14, muted);
                y += 37;
            } else {
                constexpr float row = 33;
                int count = int(lines.size()), visible = max(1, int((H - y - 55) / row));
                detailLimit = max(0, count - visible);
                detailScroll = std::clamp(detailScroll, 0, detailLimit);
                for (int j = 0; j < min(count, visible); ++j) {
                    auto [file, offset, length] = lines[j + detailScroll];
                    auto tint = h.online() ? tints[file->kind] : muted;
                    float top = y + j * row;
                    if (!offset || !j) {
                        if (j)
                            line(a, top, end - 9, top, border);
                        icon(symbols[file->kind], a + 9, top + row / 2, 15, tint);
                        text(categories[file->kind], a + 24, top, 71, row, 13, tint, 600);
                    }
                    text(file->path.substr(offset, length), a + 103, top, w - 115, row, 13, body, 400, Start, true);
                }
                if (detailLimit) {
                    float track = visible * row, thumb = max(12.f, track * visible / count);
                    fill(at(end - 4, y + (track - thumb) * detailScroll / detailLimit, 4, thumb), 0x535972, 2);
                }
                y += min(count, visible) * row;
            }
            text(L"Review the changes before updating the AIDE baseline.", a, y + 10, w, 24, 13, muted);
            return;
        }
    } else {
        pair(L"Observed", r->observation);
        pair(L"Expected", r->expected);
        pair(L"Evidence", r->source);
        pair(L"Checked", age(r->stamp));
    }
    if (r->item >= 0) {
        auto &m = h.evidence.items[r->item];
        pair(L"State", m.state);
        if (m.vm) {
            pair(L"Autostart", m.autostart);
            pair(L"Configured CPUs", m.cpus);
            pair(L"Configured RAM", memory(m));
        } else {
            pair(L"Health", m.health);
            pair(L"Restart policy", m.restart);
            pair(L"Image", m.image);
            pair(L"Identity", m.user.empty() ? L"Image default" : m.user);
            pair(L"Privileged", m.privileged);
            pair(L"Added capabilities", m.caps);
            pair(L"Memory limit", memory(m));
            pair(L"Docker socket", m.socket);
        }
        bool required = m.required(h.policy);
        if (!client())
            action(a, H - 66, 248, required ? L"Mark as on demand" : L"Require running", Check,
               [this, id = h.id, key = m.key(), required] {
                   auto *s = fleet().get(id);
                   if (!s) return;
                   if (s->policy.required.size() >= 4096 && !s->policy.required.contains(key)) {
                       toast(L"Expectation limit reached");
                       return;
                   }
                   s->policy.required[key] = !required;
                   persist();
               }, 3);
    } else if (r->policy && !client()) {
        action(a, H - 66, 183, L"Edit baseline", Filter, [this] { customize(); }, 3);
        bool undo = h.policy.exceptions.contains(r->key);
        if (undo || (h.online() && r->status == Review))
            action(end - 267, H - 66, 267, undo ? L"Undo acceptance" : L"Accept this difference", Shield,
                   [this, id = h.id, key = r->key, obs = r->observation, undo] {
                       auto *s = fleet().get(id);
                       if (!s) return;
                       if (undo)
                           s->policy.exceptions.erase(key);
                       else {
                           auto report = assess(*s, prefs, wallNow());
                           auto current = report.find(key);
                           if (!s->online() || !current || current->status != Review || current->observation != obs)
                               return;
                           s->policy.exceptions[key] = obs;
                       }
                       persist();
                   }, 1);
    } else if (r->key == L"ssh" || r->key == L"tls" || r->key == L"dot") {
        action(a, H - 66, 230, L"Exchange evidence", Padlock, [this] { openTab(1); }, 3);
        if (!client())
            action(end - 162, H - 66, 162, L"Customize", Filter, [this] { customize(); });
    }
    y += 12;
    auto words = split(r->note, L' ');
    wstring message;
    for (auto &word : words) {
        if (measure(message + L" " + word, 14) > w) {
            text(message, a, y, w, 23, 14, body);
            message.clear();
            y += 23;
        }
        if (!message.empty()) message += L" ";
        message += word;
    }
    text(message, a, y, w, 23, 14, body);
}
