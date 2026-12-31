#pragma once

static void checkTrayInk(const unsigned *pixels, int size, TrayInk style, Badge badge) {
    int visible = 0;
    assert(!pixels[0]);
    for (int y = 0; y < size / 2; ++y)
        for (int x = 0; x < size; ++x) {
            auto pixel = pixels[y * size + x];
            unsigned alpha = pixel >> 24;
            if (alpha > 128) {
                ++visible;
                assert((style == TrayInk::White ? (pixel & 255) >= alpha : (pixel & 255) == 0));
                assert((pixel & 255) == ((pixel >> 8) & 255) && (pixel & 255) == ((pixel >> 16) & 255));
            }
        }
    assert(visible > size * size / 16 && visible < size * size / 3);
    int c = size * 3 / 4;
    if (badge != Badge::Clear)
        assert(pixels[c * size + c] == (badge == Badge::Offline ? 0xffff334a : 0xffffce24));
}

// Exercise both native font engines with the same values as the tray.
static void checkTrayCounts(Drawing &drawing) {
    TraySummary s(Fleet{}, true);
    auto check = [&](int online, int total, int issues, int updates) {
        s.online = online;
        s.total = total;
        s.issues = issues;
        s.updates = updates;
        TrayCard::Counts counts(drawing, s);
        assert(counts.cells[0].value == to_wstring(online) + L"/" + to_wstring(total));
        assert(counts.cells[1].value == to_wstring(issues));
        assert(counts.cells[2].value == to_wstring(updates));
        assert(counts.gap >= 22 && counts.size >= 12);
        float width = 3 * counts.gap;
        for (const auto &cell : counts.cells) {
            assert(drawing.measure(cell.value, counts.size, 600) < cell.width);
            assert(drawing.measure(cell.label, 12) < cell.labelWidth);
            assert(cell.labelWidth + (counts.compact ? counts.smallIconSpace : 0) <= cell.width);
            width += cell.width + (counts.compact ? 0 : counts.iconSpace);
        }
        assert(fabsf(width - TrayCard::width) < .01f);
        return counts.compact;
    };
    assert(!check(10, 10, 0, 1088));
    assert(!check(1, 2, 1, 1));
    check(0, 0, 0, 0);
    check(100, 100, 22, 12345);
    assert(check(888, 1024, 88888, 8888888));
    assert(check(8888, 9999, 999999, 99999999));
}

static void checkHardwareColumns(Drawing &d) {
    const wstring cpu = L"AMD Ryzen 9 7950X 16-Core Processor";
    Hardware hw;
    constexpr uint64_t gib = 1024 * 1024;
    hw.disks = {120 * gib, 560 * gib, 560 * gib, 930 * gib, 4800 * gib, 4800 * gib};
    for (float u : {610.f, 800.f, 1110.f}) {
        auto col = hardware::columns(u);
        assert(col.front() == 0 && col.back() == u);
        for (int i = 0; i < 8; ++i)
            assert(col[i] < col[i + 1]);
        int font = u < 850 ? 13 : 14, rows = u < 770 ? 3 : 2;
        float width = col[2] - col[1] - 10;
        auto lines = hardware::wrap(d, split(cpu, L' '), width, font, rows);
        assert(join(lines, L" ") == cpu);
        for (const auto &line : lines)
            assert(d.measure(line, font, 500) < width);
        float space = u - (u < 770 ? col[5] + 18 : col[6]) - 16;
        auto notes = hardware::diskLines(d, hw, space, rows);
        assert(join(notes, L" · ") == L"120 GiB · 2× 560 GiB · 930 GiB · 2× 4.7 TiB");
        for (const auto &line : notes)
            assert(d.measure(line, 12) < space);
    }
    hw.disks.clear();
    for (int i = 1; i <= 20; ++i)
        hw.disks.push_back(i * gib);
    auto notes = hardware::diskLines(d, hw, 160, 2);
    assert(notes.size() == 2 && notes.back().ends_with(L" more sizes"));
}

// Exercise the actual header and row hit regions with both native renderers.
static void checkLists(App &app, auto render) {
    checkTrayCounts(app);
    checkHardwareColumns(app);
    {
        float x = app.px, y = app.py;
        for (float cursor : {450.f, 559.f, 671.f}) {
            app.px = cursor;
            app.py = 202.f;
            for (float height : {32.f, 68.f}) {
                auto box = pointerHintBounds(app, 221.f, height);
                assert((box.left + box.right) / 2 == app.px && box.bottom == app.py - 10);
            }
        }
        app.px = app.py = 5;
        auto box = pointerHintBounds(app, 220, 32);
        assert(box.left >= 0 && box.top >= 0);
        app.px = app.W - 5;
        assert(pointerHintBounds(app, 220, 32).right <= app.W);
        app.px = x;
        app.py = y;
    }
    auto original = std::move(app.demo);
    app.demo = examples();
    auto &hosts = app.demo.hosts;
    hosts.resize(2);
    hosts[0].name = L"Alpha";
    hosts[1].name = L"Beta";
    hosts[0].units = {{L"zeta", L"loaded", L"active", L"running"}};
    hosts[1].units = {{L"alpha", L"loaded", L"failed", L"failed"}};
    hosts[0].packages = {{L"zeta", L"1.10-1", L"2.9-1"}};
    hosts[1].packages = {{L"alpha", L"1.9-1", L"2.10-1"}};
    hosts[0].lastGood = hosts[1].lastPackages = 1;
    hosts[1].lastGood = hosts[0].lastPackages = 2;
    auto click = [&](float x, float y) {
        int id = app.locate(x, y);
        assert(id >= 0);
        app.invoke(id);
        render();
    };
    hosts[0].groups = {1, 4};
    hosts[1].groups = {2, 3};
    app.go(Inventory);
    render();
    float x = app.railW + app.margin + 46, y = app.H < 800 ? 185.f : 213.f;
    click(x, y + 46);
    assert(app.overlay == Closed && app.reportId == 2 && app.reportTab == 6);
    {
        Host server;
        server.address = L"edge.example";
        auto fields = security::reportMetadata(server);
        assert(fields.size() == 2 && fields[0].glyph == Terminal && fields[0].name == server.address);
        assert(fields[1].glyph == Chip && fields[1].name == L"—");
        server.user = L"ops";
        server.port = L"2222";
        server.wireguard = L"192.0.2.10";
        server.kernel = L"6.12.1";
        server.state = State::Online;
        fields = security::reportMetadata(server);
        assert(fields.size() == 3 && fields[0].name == L"ops@edge.example:2222");
        assert(fields[1].glyph == SpiralGate && fields[1].name == server.wireguard);
        assert(fields[0].tint == wireguardColor && fields[1].tint == body);
        assert(fields[2].glyph == Chip && fields[2].name == server.kernel);
        server.viaWireguard = true;
        server.address = L"2001:db8::1";
        fields = security::reportMetadata(server);
        assert(fields[0].name == L"ops@[2001:db8::1]:2222");
        assert(fields[0].tint == unreachableAddress && fields[1].tint == wireguardColor);
    }
    auto labels = inspectorGroups(app.demo, hosts[1]);
    assert(labels.size() == 2 && labels[0].glyph == Globe && labels[0].tint == purple);
    const auto &vm = *app.demo.group(3);
    assert(vm.name == L"Virtual machines" && groupLabel(vm).name == L"VM");
    assert(labels[1].glyph == Cube && labels[1].tint == groupColors[vm.icon] && labels[1].name == L"VM");
    assert(groupLabel(Group{3, L"Build nodes", vm.icon}).name == L"Build nodes");
    {
        Hardware hw;
        constexpr uint64_t gib = 1024 * 1024;
        assert(hardware::summary(hw, true) == L"— vCPUs • — RAM • — HD");
        hw.threads = 1;
        hw.ram = 2 * gib;
        hw.available = gib;
        hw.disks = {25 * gib, 25 * gib};
        assert(hardware::summary(hw, true) == L"1 vCPU • 2GB RAM • 50GB HD");
        hw.threads = 6;
        hw.ram = 512 * 1024;
        hw.disks = {1024 * gib, 512 * gib};
        assert(hardware::summary(hw, true) == L"6 vCPUs • 512MB RAM • 1.5TB HD");
        hw.sockets = 2;
        hw.threads = 32;
        assert(hardware::summary(hw, false) == L"32 logical CPUs • 512MB RAM • 1.5TB HD");
    }
    {
        Host guest;
        guest.groups = {3};
        auto &hw = guest.hardware;
        hw.sockets = hw.cores = hw.threads = 6;
        auto layout = [&] { return hardware::topology(app.demo, guest); };
        auto check = [&](bool vm, int sockets, int cores, int threads) {
            auto cpu = layout();
            assert(cpu.guest == vm && cpu.values[0] == sockets && cpu.values[1] == cores && cpu.values[2] == threads);
        };
        check(true, 6, 0, 0); // Legacy cache has totals only.
        monitor::readEvidence(guest, {L"COSMOS_FACT=sockets=6", L"COSMOS_FACT=coresPerSocket=1",
                                      L"COSMOS_FACT=threadsPerCore=1"}, true, false);
        check(true, 6, 1, 1);
        guest.groups.clear();
        hw.sockets = 1;
        hw.cores = hw.threads = 8;
        monitor::readEvidence(guest, {L"COSMOS_FACT=guest=vm", L"COSMOS_FACT=sockets=1",
                                      L"COSMOS_FACT=coresPerSocket=8", L"COSMOS_FACT=threadsPerCore=1"}, true, false);
        check(true, 1, 8, 1);
        monitor::readEvidence(guest, {L"COSMOS_FACT=guest=vm", L"COSMOS_FACT=coresPerSocket=-1",
                                      L"COSMOS_FACT=threadsPerCore=9999999999"}, true, false);
        check(true, 1, 0, 0);
        guest.groups = {4};
        hw.sockets = 2;
        hw.cores = 16;
        hw.threads = 32;
        check(false, 2, 16, 32);
    }
    auto os = osLabel(hosts[1].os);
    assert(os.glyph == Arch && os.tint == 0x42b6ed);
    assert(osLabel(L"Linux").glyph == None && osLabel(L"").name == L"—");
    Host extra;
    assert(inspectorGroups(app.demo, extra).empty());
    extra.wireguard = L"198.51.100.4";
    auto tunnel = inspectorGroups(app.demo, extra);
    assert(tunnel.size() == 1 && tunnel[0].glyph == SpiralGate && tunnel[0].tint == wireguardColor);
    auto originalGroups = app.demo.groups;
    auto before = hosts[1];
    for (int i = 0; i < 8; ++i) {
        Group group{i + 1, wstring(21, L'W') + to_wstring(i), i};
        if (i < 4)
            app.demo.groups[i] = group;
        else
            app.demo.groups.push_back(group);
        extra.groups.insert(group.id);
    }
    hosts[1].groups = extra.groups;
    hosts[1].wireguard = extra.wireguard;
    hosts[1].paused = true;
    render();
    assert(inspectorGroups(app.demo, hosts[1]).size() == 9);
    app.demo.groups = originalGroups;
    hosts[1] = before;
    app.showReport(0);
    for (auto query : {L"VM", L"Virtual machines"}) {
        app.setInput(0, query);
        render();
        click(x, y + 46);
        assert(app.reportId == 2);
        app.showReport(0);
    }
    app.setInput(0, L"");
    render();
    click(x, y);
    click(x, y + 46);
    assert(app.sort == 0 && app.reportId == 1);
    app.showReport(0);
    app.go(Dashboard);
    render();
    click(78, app.H < 800 ? 275.f : 309.f);
    assert(app.page == Security && !app.reportId);
    click(app.railW + app.margin + 64, app.H < 800 ? 335.f : 378.f);
    assert(app.reportId == 1 && app.overlay == Closed);
    click(app.railW + app.margin + 88, app.H < 800 ? 150.f : 174.f);
    assert(app.reportTab == 6 && app.overlay == Closed && app.selected == app.reportId);
    click(app.W - 105, app.H - 30);
    assert(app.page == Security && !app.reportId && app.overlay == Closed);
    auto pair = std::move(app.demo);
    app.demo = examples();
    app.showReport(3);
    render();
    assert(app.reportTab == 0);
    click(x + 105, app.H < 800 ? 132.f : 156.f);
    assert(app.overlay == ReportPicker);
    app.close();
    render();
    // Click the rendered tabs in order so counts and compact labels can change their widths.
    float tabY = app.H < 800 ? 218.f : 259.f;
    vector<float> centers;
    for (const auto &hit : app.hits)
        if (hit.r.left >= app.railW + app.margin && hit.r.top < tabY && hit.r.bottom > tabY) {
            assert(hit.r.right <= app.W - app.margin + 1);
            centers.push_back((hit.r.left + hit.r.right) / 2);
        }
    constexpr int order[] = {0, 3, 8, 2, 1, 6, 5, 7, 4};
    assert(centers.size() == std::size(order));
    for (size_t i = 0; i < centers.size(); ++i) {
        click(centers[i], tabY);
        assert(app.reportTab == order[i]);
    }
    auto &sample = *app.demo.get(3);
    sample.lastGood = sample.lastPackages = sample.packageAttempt = wallNow() - 60000;
    auto beforeServices = sample.lastGood, beforeSecurity = sample.securityAttempt;
    auto beforePoll = sample.checked;
    float buttonX = app.W - app.margin - 80, buttonY = tabY + 76;
    float panelTop = app.H < 800 ? 251.f : 302.f;
    auto checkTab = [&](int position, const wstring &key, float offset) {
        click(centers[position], tabY);
        bool events = app.eventList;
        auto times = sample.checkTimes;
        click(buttonX, panelTop + offset);
        assert(app.reportTab == order[position] && app.eventList == events);
        times[key] = sample.checkTimes.at(key);
        assert(times[key] > beforeServices && sample.checkTimes == times);
        assert(sample.lastGood == beforeServices && sample.checked == beforePoll);
        assert(sample.securityAttempt == beforeSecurity && sample.lastPackages == beforeServices);
        sample.busy = true;
        render();
        assert(app.locate(buttonX, panelTop + offset) < 0);
        sample.busy = false;
        render();
    };
    checkTab(1, L"docker", 65);
    checkTab(2, L"hardware", app.H < 800 ? 14.f : 12.f);
    // The refresh action belongs to the tab, outside the Memory card.
    assert(app.locate(app.W - app.margin - 18, panelTop + 7) >= 0);
    assert(app.locate(buttonX, panelTop + 65) < 0);
    checkTab(6, L"journal", 24);
    checkTab(8, L"vm", 65);
    click(centers[5], tabY);
    click(buttonX, buttonY);
    auto serviceStamp = sample.checkTimes.at(L"services");
    assert(serviceStamp > beforeServices && sample.lastPackages == beforeServices);
    click(centers[7], tabY);
    click(buttonX, buttonY);
    assert(sample.lastPackages > beforeServices && sample.checkTimes.at(L"services") == serviceStamp);
    assert(sample.lastGood == beforeServices && sample.checked == beforePoll && sample.securityAttempt == beforeSecurity);
    sample.busy = true;
    render();
    assert(app.locate(buttonX, buttonY) < 0);
    sample.busy = false;
    render();
    click(centers[3], tabY);
    assert(app.reportTab == 2);
    app.setInput(0, L"Failed units");
    render();
    click(x, app.H < 800 ? 356.f : 410.f);
    assert(app.overlay == SecurityDetails && app.detailKey == Protection::Failed);
    sample.lastGood = sample.securityAttempt = wallNow() - 60000;
    auto last = sample.lastGood, extended = sample.securityAttempt;
    auto stamp = [&](const wchar_t *key) {
        return security::assess(sample, app.prefs, wallNow()).find(key)->stamp;
    };
    click(app.W / 2 + 253, app.H / 2 - 231);
    assert(stamp(L"base0") > last && stamp(L"base5") == last && sample.lastGood == last);
    click(app.W / 2 + 310, app.H / 2 + 230);
    app.setInput(0, L"Pending configuration");
    render();
    click(x, app.H < 800 ? 356.f : 410.f);
    assert(app.overlay == SecurityDetails && app.detailKey == Protection::Pacnew);
    click(app.W / 2 + 310, app.H / 2 + 230);
    app.openFinding(L"aide");
    render();
    assert(app.detailScrolling() && sample.evidence.aideFiles.size() == 6);
    auto &files = sample.evidence.aideFiles;
    auto path = files.back().path;
    files.back().path = L"/" + wstring(3700, L'x');
    app.detailScroll = 100000;
    render();
    assert(app.detailLimit > 0 && app.detailScroll == app.detailLimit);
    files.back().path = path;
    app.detailScroll = 0;
    render();
    click(app.W - 137, 52);
    assert(stamp(L"aide") > extended && stamp(L"base4") == extended);
    assert(sample.securityAttempt == extended && !app.pending.valid() && app.overlay == ReportFinding);
    app.openTab(4);
    render();
    assert(app.reportTab == 4);
    app.openFinding(L"vm/cirrus");
    render();
    auto &host = *app.demo.get(3);
    auto assessment = [&] { return security::assess(host, app.prefs, wallNow()); };
    // An active timer without a completed run used to count as a passed check.
    Host integrity;
    auto &facts = integrity.evidence.facts;
    auto verdict = [&] {
        auto report = security::assess(integrity, app.prefs, wallNow());
        assert(report.find(L"aide"));
        return *report.find(L"aide");
    };
    assert(!security::assess(integrity, app.prefs, wallNow()).find(L"aide"));
    facts = {{L"aide", L"active"}, {L"timer", L"aidecheck.timer"}, {L"aideResult", L"success"}};
    assert(verdict().status == security::Unknown);
    facts[L"aideRun"] = L"success,1,0,0";
    assert(verdict().status == security::Unknown);
    facts[L"aideRun"] = L"success,1,0,1700000000";
    assert(verdict().status == security::Passed && verdict().observation.starts_with(L"Verified"));
    facts[L"aideDb"] = L"1700000001";
    assert(verdict().status == security::Unknown);
    facts[L"aideDb"] = L"1699999999";
    assert(verdict().status == security::Passed);
    facts.erase(L"aideDb");
    for (int n = 1; n <= 7; ++n) {
        facts[L"aideRun"] = L"exit-code,1," + to_wstring(n) + L",1700000000";
        auto row = verdict();
        assert(row.status == security::Review && row.observation.starts_with(L"Changes detected"));
    }
    assert(security::AideScan(integrity.evidence).counts[0] == L"Detected");
    facts[L"aideCounts"] = L"15,4,29";
    auto changes = verdict().observation;
    assert(changes.find(L"15 added") != wstring::npos && changes.find(L"4 removed") != wstring::npos &&
           changes.find(L"29 changed") != wstring::npos);
    facts[L"aideCounts"] = L"15,4,0";
    assert(verdict().observation.find(L"15 added") == wstring::npos);
    for (auto value : {L"failure,resources", L"exit-code,1,17,1700000000", L"signal,2,7,1700000000", L"timeout,1,1,1700000000"}) {
        facts[L"aideRun"] = value;
        assert(verdict().status == security::Review && verdict().observation.starts_with(L"Check failed"));
        assert(verdict().tint() == pink);
    }
    for (auto value : {L"running", L"success,0,0,1700000000", L"success,1,0", L"exit-code,1,0,1700000000"}) {
        facts[L"aideRun"] = value;
        assert(verdict().status == security::Unknown);
    }
    facts[L"aideRun"] = L"success,1,0,1700000000";
    facts[L"aide"] = L"inactive";
    assert(verdict().status == security::Review);
    Host startupHost;
    startupHost.units = {{L"sshd", L"loaded", L"activating", L"start"},
                         {L"worker", L"loaded", L"active", L"running"}};
    startupHost.units[0].startup = Unit::Startup::Stalled;
    startupHost.units[1].startup = Unit::Startup::Loop;
    startupHost.evidence.facts = {{L"startupUnit", L"sshd"}, {L"startupStatus", L"Stuck starting"}};
    startupHost.policy.exceptions[L"unit"] = L"sshd · Stuck starting";
    auto findings = security::assess(startupHost, app.prefs, wallNow());
    assert(findings.find(L"startup/sshd")->status == security::Review);
    assert(findings.find(L"startup/worker")->status == security::Review);
    startupHost.units.clear();
    auto implicit = security::assess(startupHost, app.prefs, wallNow());
    assert(implicit.find(L"startup/sshd") && findings.rows.size() == implicit.rows.size() + 1);
    auto names = security::reportTabNames(host, assessment());
    assert(names[1] == L"Post-Quantum" && names[2] == L"Host Checks");
    assert(names[3] == L"Containers · 4" && names[4] == L"Virtual Machines · 3");
    assert(names[5] == L"SSH Activity · 24" && names[6] == L"Services · 5" && names[7] == L"Updates · 5");
    Host empty;
    auto zero = security::reportTabNames(empty, {});
    assert(zero[3] == L"Containers" && zero[4] == L"Virtual Machines" && zero[5] == L"SSH Activity");
    assert(zero[6] == L"Services" && zero[7] == L"Updates");
    empty.sshEvents.resize(200);
    empty.journalLimited = true;
    auto compact = security::reportTabNames(empty, assessment(), true);
    assert(compact[3] == L"Containers · 4" && compact[4] == L"VMs · 3" && compact[5] == L"SSH · 200+");
    assert(assessment().find(L"vm/cirrus")->status == security::Review);
    click(app.W - 402, app.H - 48);
    assert(assessment().find(L"vm/cirrus")->status == security::Passed);
    assert(assessment().find(L"docker/metrics")->status == security::Review);
    assert(!assessment().find(L"boot") && !assessment().find(L"disk"));
    app.openFinding(L"aa");
    render();
    click(app.W - 133, app.H - 48);
    assert(assessment().find(L"aa")->status == security::Accepted);
    host.evidence.facts[L"aa"] = L"unconfined";
    assert(assessment().find(L"aa")->status == security::Review);
    app.customize();
    render();
    assert(!app.inputs[2].visible);
    app.setInput(9, L"https://bad.example;command");
    app.applyPolicy();
    assert(app.overlay == ReportPolicy && !app.problem.empty());
    app.setInput(9, L"https://changed.example");
    app.editingPolicy.boot = true;
    app.applyPolicy();
    assert(assessment().find(L"boot")->status == security::Unknown);
    assert(assessment().find(L"tls")->status == security::Unknown);
    host.watch.push_back(L"unbound");
    assert(!assessment().find(L"dot"));
    app.customize();
    render();
    assert(app.inputs[2].visible && app.inputs[2].value.empty());
    app.setInput(2, L"tls://ns.example");
    app.applyPolicy();
    assert(app.overlay == ReportPolicy && !app.problem.empty() && host.policy.dot.empty());
    app.setInput(2, L"  NS1.Example  ");
    app.applyPolicy();
    assert(host.policy.dot == L"ns1.example" && host.policy.endpoint == L"https://changed.example");
    assert(assessment().find(L"dot")->status == security::Unknown && !assessment().find(L"dot")->hostCheck());
    host.evidence.facts[L"dotOrigin"] = host.policy.dot;
    host.evidence.facts[L"dot"] = L"X25519";
    assert(assessment().find(L"dot")->status == security::Review);
    host.evidence.facts[L"dot"] = L"X25519MLKEM768";
    assert(assessment().find(L"dot")->status == security::Passed);
    host.groups.insert(localGroup);
    assert(!assessment().find(L"dot") && assessment().find(L"tls"));
    app.customize();
    render();
    assert(!app.inputs[2].visible);
    host.groups.erase(localGroup);
    app.customize();
    app.setInput(2, L"ns2.example");
    app.applyPolicy();
    assert(host.evidence.get(L"dot").empty() && assessment().find(L"dot")->status == security::Unknown);
    app.customize();
    app.setInput(2, L"");
    app.applyPolicy();
    assert(!assessment().find(L"dot"));
    host.watch.pop_back();
    app.showDetails(3, Protection::Baseline);
    render();
    click(app.W / 2 + 305, app.H / 2 - 63);
    assert(app.demo.get(3)->accepted[1] == 1 && app.demo.get(3)->protection[Protection::Baseline] == 7);
    click(app.W / 2 + 305, app.H / 2 - 63);
    assert(app.demo.get(3)->accepted[1] == -1 && app.demo.get(3)->protection[Protection::Baseline] == 6);
    app.close();
    app.demo = std::move(pair);
    app.showReport(1);
    render();
    click(app.railW + app.margin + 28, app.H < 800 ? 150.f : 174.f);
    assert(!app.reportId);
    app.chooseGroup(2);
    render();
    assert(app.securityGroup == 2 && app.page == Security);
    app.showReport(2);
    app.showReport(0);
    assert(app.securityGroup == 2 && !app.reportId);
    app.chooseGroup(2);
    assert(!app.securityGroup);
    app.go(Inventory);
    render();
    click(x + 250, y - 54);
    assert(app.hardwareView);
    // Twelve one-core sockets sort before eight bare-metal cores by the displayed value.
    auto &vmHost = app.demo.hosts[1];
    vmHost.hardware.sockets = vmHost.hardware.cores = vmHost.hardware.threads = 12;
    vmHost.evidence.facts[L"sockets"] = L"12";
    vmHost.evidence.facts[L"coresPerSocket"] = L"1";
    vmHost.evidence.facts[L"threadsPerCore"] = L"1";
    render();
    auto edges = hardware::columns(app.W - app.railW - 2 * app.margin - 42);
    click(app.railW + app.margin + 21 + (edges[3] + edges[4]) / 2, y);
    assert(app.sort == 3);
    click(x, y + 46);
    assert(app.page == Security && app.reportTab == 8 && app.reportId == 2);
    assert(app.overlay == Closed);
    app.openTab(5);
    render();
    float chartEnd = app.H < 800 ? 428.f : 526.f;
    click(app.W - 105, chartEnd + 12);
    assert(app.eventList && app.overlay == Closed);
    app.openTab(0, security::Review);
    app.showDetails(2, Protection::Baseline);
    for (int i = 0; i < 7; ++i) {
        app.px = app.W / 2 - 92;
        app.py = app.H / 2 - 109 + i * 46;
        render();
        assert(app.kernelHelp == i);
    }
    app.px = app.py = -10;
    render();
    assert(app.kernelHelp == -1);
    app.close();
    assert(app.reportFilter == security::Review && app.reportId == 2);
    app.showReport(0);
    assert(app.hardwareView && app.page == Inventory && app.sort == 3);
    const float columns[] = {.1f, .35f, .55f, .75f, .91f};
    const int first[][5] = {{2, 1, 2, 2, 2}, {2, 1, 2, 1, 1}};
    for (auto page : {Services, Updates}) {
        app.go(page);
        render();
        float left = app.railW + app.margin + 21, width = app.W - app.railW - 2 * app.margin - 42;
        float header = app.H < 800 ? 185.f : 213.f;
        for (int i = 0; i < 5; ++i) {
            for (bool reverse : {false, true}) {
                app.scroll = 3;
                click(left + columns[i] * width, header);
                assert(app.sort == i && app.reverse == reverse && app.scroll == 0);
                click(left + 25, header + 46);
                int expected = first[page == Updates][i];
                assert(app.overlay == Closed && app.reportId == (reverse ? 3 - expected : expected));
                assert(app.reportTab == (page == Updates ? 7 : 6));
                app.showReport(0);
                render();
            }
        }
        app.setInput(0, L"Beta");
        app.filter = page == Services ? 1 : 0;
        render();
        click(left + 25, header);
        click(left + 25, header + 46);
        assert(app.reportId == 2);
        app.showReport(0);
        assert(app.page == page && app.inputs[0].value == L"Beta");
        assert(app.filter == (page == Services ? 1 : 0));
    }
    app.demo = examples();
    app.go(Inventory, 1);
    app.setInput(0, L"Arch");
    app.scroll = 2;
    app.showReport(1, 8);
    app.showReport(0);
    assert(app.groupId == 1 && app.inputs[0].value == L"Arch" && app.scroll == 2);
    app.go(Inventory);
    render();
    // Remove each first row after opening it so the same test works at both viewport sizes.
    app.demo.hosts[2].name = L"nebula";
    app.demo.hosts[4].name = L"Vega";
    app.demo.hosts[5].groups.clear();
    app.demo.hosts[5].name = L"Aardvark";
    for (int expected : {7, 3, 5, 1, 4, 2, 8, 6}) {
        render();
        click(x, y + 46);
        assert(app.overlay == Closed && app.reportId == expected);
        app.showReport(0);
        std::erase_if(app.demo.hosts, [&](auto &h) { return h.id == expected; });
    }
    app.demo = std::move(original);
    app.go(Preferences);
    render();
    assert(app.proposed.seconds == 300);
    int offset = 389;
    float top = app.H < 800 ? 384.f : 458.f;
    for (int seconds : {300, 600, 900, 1800}) {
        click(app.W - app.margin - 26 - offset, top + 76);
        assert(app.proposed.seconds == seconds);
        offset -= 112;
    }
    assert(app.proposed.updateHours == 6 && app.proposed.securityHours == 24);
    offset = 411;
    for (int hours : {1, 3, 6, 12, 24, 168}) {
        click(app.W - app.margin - 26 - offset, top + 134);
        assert(app.proposed.securityHours == hours && app.proposed.updateHours == 6);
        offset -= 75;
    }
    offset = 411;
    for (int hours : {1, 3, 6, 12, 24, 168}) {
        click(app.W - app.margin - 26 - offset, top + 192);
        assert(app.proposed.updateHours == hours && app.proposed.seconds == 1800);
        assert(app.proposed.securityHours == 168 && app.prefs.securityHours == 24);
        offset -= 75;
    }
    app.go(Dashboard);
    render();
}

static void checkIntervals() {
    assert(versionLess(L"1.9-2", L"1.9-12"));
    assert(versionLess(L"12.0", L"1:1.0"));
    assert(!versionLess(L"1.10", L"1.9"));
    assert(Prefs{}.seconds == 300 && Prefs{}.updateHours == 6 && Prefs{}.securityHours == 24);
    for (int hours : {1, 3, 6, 12, 24, 168, 0, 2, 169}) {
        profile::Options options, restored;
        options.prefs.securityHours = hours;
        options.prefs.updateHours = 12;
        profile::Writer writer;
        writer.encode(options, Fleet{}, examples());
        Fleet demo, real;
        bool valid = profile::Reader{writer.bytes}.decode(restored, demo, real);
        if (hours == 0 || hours == 2 || hours == 169) {
            assert(!valid);
            continue;
        }
        auto &p = restored.prefs;
        assert(valid && p.updateHours == 12 && p.securityHours == hours);
        Tick delay = 3600000ULL * hours;
        assert(p.securityDue(0, 1) && p.securityDue(20, 19));
        assert(!p.securityDue(17, 16 + delay) && p.securityDue(17, 17 + delay));
    }
    for (int hours : {1, 3, 6, 12, 24, 168, 0, 2, 169}) {
        profile::Options options, restored;
        options.prefs.seconds = 900;
        options.prefs.updateHours = hours;
        profile::Writer writer;
        writer.encode(options, examples(), Fleet{});
        profile::Reader reader{writer.bytes};
        Fleet demo, real;
        bool valid = reader.decode(restored, demo, real);
        if (hours == 0 || hours == 2 || hours == 169) {
            assert(!valid);
            continue;
        }
        assert(valid && restored.prefs.updateHours == hours && restored.prefs.seconds == 900);
        Tick delay = 3600000ULL * hours;
        assert(restored.prefs.updatesDue(0, 1));
        assert(!restored.prefs.updatesDue(17, 16 + delay));
        assert(restored.prefs.updatesDue(17, 17 + delay));
    }
    for (int seconds : {30, 60, 300, 600, 900, 1800, 0, 120, 601, 1801}) {
        profile::Options options, restored;
        options.prefs.seconds = seconds;
        profile::Writer writer;
        writer.encode(options, Fleet{}, Fleet{});
        profile::Reader reader{writer.bytes};
        Fleet demo, real;
        bool valid = reader.decode(restored, demo, real);
        if (seconds == 0 || seconds == 120 || seconds == 601 || seconds == 1801)
            assert(!valid);
        else
            assert(valid && restored.prefs.seconds == max(300, seconds));
    }
}
