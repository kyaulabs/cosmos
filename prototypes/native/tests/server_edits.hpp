#pragma once

// The SSH tools are deliberately unavailable. No host is contacted.
static void checkServerEdits() {
    App app;
    app.live = true;
    app.prefs.root.clear();
    app.real = examples();
    Fleet sample;
    sample.hosts.push_back(app.real.hosts.front());
    const auto &loaded = sample.hosts.front();
    assert(loaded.units[1].status() == L"Loaded" && loaded.healthy() == int(loaded.watch.size()));
    assert(TraySummary(sample, false).badge == Badge::Clear);
    auto failed = loaded;
    mockCheck(failed, 0, L"nftables");
    assert(failed.issues() == 1);
    assert(changes(loaded, failed, false, false) == L"Needs attention · nftables");
    assert(changes(failed, loaded, false, false) == L"Recovered · nftables");
    assert(changes(loaded, loaded, false, false).empty());
    auto &host = app.real.hosts.front();
    host.paused = true;
    host.watch = {L"sshd", L"nginx"};
    mockCheck(host, 2, L"nginx");
    auto before = host;
    app.hostForm(host.id);
    app.setInput(1, L"Edited");
    app.setInput(2, L"  " + host.address + L" ");
    app.setInput(3, L"operator");
    app.setInput(7, L" 198.51.100.57 ");
    app.setInput(4, L"70000");
    app.setInput(5, L"nginx.service, docker");
    app.draft.groups = {2};
    app.saveHost();
    assert(!app.problem.empty() && host.name == before.name);
    app.setInput(4, L"2222");
    app.saveHost();
    assert(app.overlay == Inspector && !app.verifying && !app.pending.valid());
    assert(host.paused && host.name == L"Edited" && host.address == before.address);
    assert(host.user == L"operator" && host.port == L"2222" && host.groups == std::set<int>{2});
    assert(host.wireguard == L"198.51.100.57" && host.inGroup(wireguardGroup));
    assert(host.checked == before.checked && host.history == before.history && host.packages.size() == 2);
    assert(host.units.size() == 2 && host.units[0].issue() && host.units[1].name == L"docker");
    assert(host.units[1].status() == L"Unknown");
    app.hostForm(host.id);
    assert(app.inputs[7].value == host.wireguard);
    app.setInput(7, L"invalid");
    app.saveHost();
    assert(!app.problem.empty() && host.wireguard == L"198.51.100.57");
    app.setInput(7, L"");
    app.saveHost();
    assert(host.wireguard.empty() && !host.inGroup(wireguardGroup) && !app.verifying);
    app.hostForm(host.id);
    app.setInput(2, L"new.example.test");
    app.saveHost();
    assert(app.overlay == ServerForm && !app.problem.empty() && host.address == before.address);
    app.setInput(2, before.address);
    app.saveHost();
    assert(app.overlay == Inspector && !app.verifying);

    // A queued poll can finish after a rename. Keep the result and the new name.
    host.paused = false;
    host.busy = true;
    app.jobHost = host.id;
    std::promise<Host> poll;
    app.pending = poll.get_future();
    auto result = host;
    result.busy = false;
    result.kernel = L"new kernel";
    result.checked = result.packageAttempt = now();
    app.hostForm(host.id);
    app.setInput(1, L"Renamed");
    app.saveHost();
    assert(host.busy && !app.discard);
    poll.set_value(result);
    app.update();
    assert(host.name == L"Renamed" && host.kernel == result.kernel && !host.busy);
    assert(!app.pending.valid());

    // An outdated poll cannot restore the previous SSH login or service list.
    std::promise<Host> stale;
    app.pending = stale.get_future();
    host.busy = true;
    app.hostForm(host.id);
    app.setInput(3, L"monitor");
    app.setInput(5, L"docker");
    app.saveHost();
    assert(app.discard && !host.busy && !app.verifying);
    stale.set_value(result);
    app.update();
    assert(host.user == L"monitor" && host.units.size() == 1 && host.units[0].name == L"docker");
    assert(!app.pending.valid());

    app.changeMode();
    app.go(Inventory, wireguardGroup);
    app.hostForm();
    assert(app.draft.groups.empty());
    app.setInput(1, L"Tunnel fixture");
    app.setInput(2, L"home.invalid");
    app.setInput(7, L"198.51.100.42");
    app.saveHost();
    assert(app.verifying);
    app.mockAt = 1;
    app.update();
    auto added = app.demo.get(app.selected);
    assert(added && added->viaWireguard && added->online() && added->inGroup(wireguardGroup));
    assert(app.demo.hosts.size() == 9 && TraySummary(app.demo, true).total == 9);
}
