#pragma once

// Drive the TLS loop only. All three inventories deliberately reuse the same
// profile and host IDs, and no test step dispatches a real SSH job.
inline void checkMultipleServers() {
#ifndef _WIN32
    struct ScratchProfile {
        wstring dir;
        ScratchProfile() {
            char tmp[] = "/tmp/cosmos-multi-XXXXXX";
            assert(mkdtemp(tmp));
            dir = wide(tmp);
        }
        ~ScratchProfile() {
            for (auto file : {L"/profile.cosmos", L"/observations.cosmos", L"/profile.cosmos.window"})
                unlink(utf8(dir + file).c_str());
            assert(!rmdir(utf8(dir).c_str()));
        }
    };
#endif
    ScratchProfile firstDir, secondDir, viewerDir;
    App first, second;
    auto setup = [](App &app, const wstring &dir, const wstring &address, bool serve) {
        assert(app.openProfile(dir));
        app.live = true;
        app.tray.enabled = false;
        Host h;
        h.id = app.real.nextHost++;
        h.name = L"Example";
        h.address = address;
        h.state = State::Online;
        h.watch = {L"sshd"};
        h.lastGood = h.checked = wallNow();
        app.real.hosts.push_back(h);
        assert(h.id == 1 && app.profiles.current.id == 1);
        if (serve) {
            sharing::Config server;
            server.role = sharing::Role::Server;
            server.address = L"127.0.0.1";
            server.port = 0;
            assert(app.listener.start(server) && app.changeLink(server));
        }
    };
    setup(first, firstDir.dir, L"first.example", true);
    setup(second, secondDir.dir, L"second.example", true);
    auto tick = [&](App &viewer) {
        Tick started = now();
        do {
            first.updateSharing();
            second.updateSharing();
            viewer.updateSharing();
            assert(now() - started < 15000 && !viewer.inFlight());
            std::this_thread::sleep_for(std::chrono::milliseconds(4));
        } while (viewer.pairingNow || std::any_of(viewer.sessions.begin(), viewer.sessions.end(),
                     [](const auto &entry) { return entry.second.fetching.valid(); }));
    };
    auto pair = [&](App &viewer, App &hub, const wstring &name) {
        viewer.beginSharing(true);
        viewer.selectedRole = sharing::Role::Client;
        viewer.setInput(1, L"Viewer");
        viewer.setInput(2, hub.link.address);
        viewer.setInput(3, name);
        viewer.setInput(4, to_wstring(hub.link.port));
        hub.invitation = sharing::randomHex(12);
        hub.expires = now() + 30000;
        viewer.setInput(10, hub.listener.fingerprint().substr(0, 32) + hub.invitation);
        viewer.saveSharing();
        assert(viewer.pairingNow);
        tick(viewer);
        assert(viewer.client() && viewer.session().linked && viewer.remote().name == name);
        assert(viewer.remote().link.pin == hub.listener.fingerprint());
        assert(viewer.fleet().get(1) && viewer.fleet().get(1)->address == hub.real.get(1)->address);
        return viewer.remotes.selected;
    };

    int one, two;
    {
        App viewer;
        setup(viewer, viewerDir.dir, L"local.example", false);
        one = pair(viewer, first, L"North");
        viewer.toggleBackground(-one);
        two = pair(viewer, second, L"South");
        assert(one > 0 && two > 0 && one != two && viewer.remotes.items.size() == 2);
        assert(viewer.remoteMonitored(one) && viewer.remoteMonitored(two) && !viewer.localMonitored(1));
        assert(viewer.traySummary().total == 2);
        viewer.toggleBackground(1);
        assert(viewer.localMonitored(1) && viewer.traySummary().total == 3);
        viewer.toggleBackground(1);
        viewer.requestRefresh(1, L"services");
        tick(viewer);
        assert(second.queuedHost == 1 && second.queuedCheck == L"services");
        assert(first.queuedCheck.empty() && viewer.queuedCheck.empty());
        second.queuedCheck.clear();
        viewer.chooseProfile(-one);
        tick(viewer);
        assert(viewer.fleet().get(1) && viewer.fleet().get(1)->address == L"first.example");
        assert(!viewer.remoteMonitored(two));
        viewer.requestRefresh(1, L"services");
        tick(viewer);
        assert(first.queuedHost == 1 && first.queuedCheck == L"services" && second.queuedCheck.empty());
        first.queuedCheck.clear();

        // The server can switch its shared profile while the viewer is reading
        // an unrelated local report. Only the background mirror may change.
        first.profiles.current = {2, L"New fleet", false};
        first.profiles.next = 3;
        first.real.get(1)->address = L"updated.example";
        viewer.session().nextSync = 0;
        viewer.updateSharing();
        assert(viewer.session().fetching.valid());
        viewer.chooseProfile(1);
        viewer.showReport(1);
        tick(viewer);
        assert(!viewer.client() && viewer.localMonitored(1) && viewer.remoteMonitored(one));
        assert(viewer.page == Security && viewer.reportId == 1);
        assert(viewer.fleet().get(1) && viewer.fleet().get(1)->address == L"local.example");
        const auto &background = viewer.sessions.at(one).mirror;
        assert(background.label.id == 2 && background.fleet.hosts.size() == 1);
        assert(background.fleet.hosts.front().address == L"updated.example");
        viewer.chooseProfile(-two);
        assert(viewer.remotes.selected == two && !viewer.storage.unsaved);
    }
    {
        App viewer;
        assert(viewer.openProfile(viewerDir.dir) && viewer.remotes.selected == two);
        assert(viewer.fleet().hosts.empty() && viewer.remotes.items.size() == 2);
        assert(viewer.remoteMonitored(one) && !viewer.localMonitored(1));
        tick(viewer);
        assert(viewer.session().linked && viewer.fleet().get(1));
        assert(viewer.fleet().get(1)->address == L"second.example");
        assert(viewer.sessions.at(one).linked && viewer.sessions.at(one).mirror.label.id == 2);
        assert(viewer.real.get(1) && viewer.real.get(1)->address == L"local.example");
        viewer.toggleBackground(-one);
        assert(!viewer.remoteMonitored(one) && viewer.traySummary().total == 1);
        viewer.removeProfile(-one);
        assert(!viewer.remotes.items.contains(one) && viewer.remotes.selected == two);
    }
    App reopened;
    assert(reopened.openProfile(viewerDir.dir) && reopened.remotes.items.size() == 1);
    assert(reopened.remotes.selected == two && reopened.remote().name == L"South");
    assert(reopened.remotes.next > two && reopened.real.get(1));
    assert(reopened.real.get(1)->address == L"local.example");
    puts("Two paired servers, background sync, refresh routing and local profile isolation passed.");
}
