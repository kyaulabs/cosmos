#pragma once
#include "sync_snapshot.hpp"

inline void checkSharing() {
    using namespace sharing;
    checkSyncSnapshot();
    App client;
    client.live = true;
    client.real = examples();
    client.link.role = Role::Client;
    client.link.address = L"127.0.0.1";
    client.link.pin = wstring(64, L'a');
    client.link.secret = wstring(64, L'b');
    client.link.name = L"Viewer";
    client.real.hosts.front().checked = 0;
    assert(client.fleet().hosts.empty());
    client.update();
    assert(!client.inFlight() && !client.cacheDirty);
    client.hostForm();
    assert(client.overlay == Closed);
    client.refresh();
    assert(client.real.hosts.front().checked == 0);
    profile::Options o;
    o.live = true;
    o.link = client.link;
    profile::Writer w;
    w.encode(o, {}, {});
    profile::Reader r{w.bytes};
    profile::Options saved;
    Fleet a,b;
    assert(r.decode(saved, a, b) && saved.link == o.link);
    w.bytes.pop_back();
    assert(!profile::Reader{w.bytes}.decode(saved, a, b));
    assert(!parseRequest({}));
    auto bad = requestFrame(client.link, L"", {1,1,L"invalid"});
    bad.push_back(0);
    assert(!parseRequest(bad));
    // Only synthetic loopback traffic. No SSH or local profiles.
    sharing::Server server;
    Config config;
    config.role = Role::Server;
    config.address = L"127.0.0.1";
    config.port = 0;
    assert(server.start(config));
    assert(config.port && !config.identity.empty());
    auto pin = server.fingerprint();
    assert(pin.size() == 64);
    client.link.port = config.port;
    auto invitation = randomHex(12);
    auto exchange = [&](const wstring &code, bool accepted) {
        auto response = std::async(std::launch::async, fetch, client.link, code, RefreshRequest{});
        int requests = 0;
        Tick start = now();
        while (response.wait_for(std::chrono::milliseconds(5)) != std::future_status::ready) {
            assert(now() - start < 15000);
            server.poll([&](const Request &req) {
                ++requests;
                assert(req.name == client.link.name);
                if (!accepted)
                    return Reply{Status::Denied, {}};
                assert(req.invitation == invitation);
                return Reply{Status::Ok, snapshot(Fleet{}, {}, Prefs{}, wallNow())};
            });
        }
        auto result = response.get();
        assert((result.status == Status::Ok) == accepted);
        if (accepted)
            assert(requests == 1 && result.pin == pin);
        return requests;
    };
    client.link.pin = wstring(64, pin.front() == L'b' ? L'a' : L'b');
    assert(exchange(L"",false) == 0);
    client.link.pin = pin.substr(0,32);
    exchange(invitation,true);
    client.link.pin = pin;
    exchange(L"",false);
    server.stop();
    config.port = 0;
    assert(server.start(config) && server.fingerprint() == pin);
    server.stop();
}

inline void checkSharedSession() {
    using namespace sharing;
#ifndef _WIN32
    struct ScratchProfile {
        wstring dir;
        ScratchProfile() {
            char tmp[] = "/tmp/cosmos-pair-XXXXXX";
            assert(mkdtemp(tmp));
            dir = wide(tmp);
        }
        ~ScratchProfile() {
            unlink(utf8(dir+L"/profile.cosmos").c_str());
            unlink(utf8(dir+L"/observations.cosmos").c_str());
            assert(!rmdir(utf8(dir).c_str()));
        }
    };
#endif
    ScratchProfile hubDir, viewerDir, secondDir;
    App hub;
    assert(hub.openProfile(hubDir.dir));
    Host host;
    host.id = hub.real.nextHost++;
    host.name = L"Example";
    host.address = L"example.invalid";
    host.state = State::Online;
    host.watch = {L"sshd"};
    host.lastGood = host.checked = wallNow();
    hub.real.hosts.push_back(host);
    Config server;
    server.role = Role::Server;
    server.address = L"127.0.0.1";
    server.port = 0;
    assert(hub.listener.start(server) && hub.changeLink(server));
    auto tick = [&](App &viewer) {
        Tick started = now();
        do {
            hub.updateSharing();
            viewer.update();
            assert(!viewer.inFlight() && now()-started < 12000);
            std::this_thread::sleep_for(std::chrono::milliseconds(4));
        } while (viewer.fetching.valid());
    };
    auto pairDevice = [&](App &viewer,const wstring &dir,const wstring &name) {
        assert(viewer.openProfile(dir));
        // Same numeric ID as the shared server, but a different private inventory.
        auto local = host;
        local.id = viewer.real.nextHost++;
        local.address = L"local.invalid";
        viewer.real.hosts.push_back(local);
        viewer.beginSharing();
        viewer.selectedRole = Role::Client;
        viewer.setInput(1,name);
        viewer.setInput(2,server.address);
        viewer.setInput(4,to_wstring(server.port));
        hub.invitation = randomHex(12);
        hub.expires = now()+30000;
        viewer.setInput(10,hub.listener.fingerprint().substr(0,32)+hub.invitation);
        viewer.saveSharing();
        tick(viewer);
        assert(viewer.client() && viewer.linked && viewer.fleet().hosts.size() == 1);
        assert(viewer.fleet().hosts.front().address == host.address);
        assert(viewer.real.hosts.front().address == local.address && hub.invitation.empty());
        assert(!viewer.storage.loadCache(viewer.real,viewer.profiles));
    };
    App second;
    {
        App first;
        pairDevice(first,viewerDir.dir,L"One");
        pairDevice(second,secondDir.dir,L"Two");
        assert(hub.link.devices.size() == 2);
        first.nextSync = second.nextSync = 0;
        first.updateSharing();
        second.updateSharing();
        assert(first.fetching.valid() && second.fetching.valid());
        tick(first);
        tick(second);
        assert(first.linked && second.linked);
        Request view{first.link.name,{},deviceHash(first.link.secret),{}};
        view.refresh.previous = first.lastRevision;
        assert(!first.lastRevision.empty() && hub.handleRequest(view).status == Status::Unchanged);
        view.refresh = {hub.profiles.current.id,host.id,L"unknown"};
        assert(hub.handleRequest(view).status == Status::Unavailable && hub.queuedCheck.empty());
        hub.invitation = randomHex(12);
        hub.expires = now();
        Request expired{L"Expired",hub.invitation,randomHex(32),{}};
        assert(hub.handleRequest(expired).status == Status::Denied && hub.link.devices.size() == 2);
        hub.real.hosts.front().paused = true;
        view.refresh.key = L"services";
        assert(hub.handleRequest(view).status == Status::Unavailable && hub.queuedCheck.empty());
        hub.real.hosts.front().paused = false;
        first.requestRefresh(host.id,L"services");
        tick(first);
        assert(hub.queuedHost == host.id && hub.queuedCheck == L"services");
        assert(first.queuedCheck.empty());
        hub.queuedCheck.clear();
        first.togglePause(host.id);
        first.changeMode();
        first.transferForm();
        assert(first.client() && first.live && first.overlay == Closed && !first.fleet().get(host.id)->paused);
    }
    App restarted;
    assert(restarted.openProfile(viewerDir.dir) && restarted.client() && restarted.fleet().hosts.empty());
    tick(restarted);
    assert(restarted.linked && restarted.fleet().get(host.id));
    auto next = hub.link;
    next.devices.erase(deviceHash(restarted.link.secret));
    assert(hub.changeLink(next));
    restarted.nextSync = second.nextSync = 0;
    tick(restarted);
    tick(second);
    assert(!restarted.linked && restarted.fleet().hosts.empty() && second.linked);
    assert(restarted.changeLink({}) && !restarted.client());
    assert(restarted.fleet().hosts.size() == 1 && restarted.fleet().hosts.front().address == L"local.invalid");
    hub.profiles.current = {2,L"Second profile",false};
    hub.real = {};
    second.nextSync = 0;
    tick(second);
    assert(second.linked && second.mirror.label.id == 2 && second.fleet().hosts.empty());
    hub.listener.stop();
    second.nextSync = 0;
    tick(second);
    assert(second.client() && !second.linked && second.mirror.label.id == 2 && second.fleet().hosts.empty());
    assert(second.real.hosts.front().address == L"local.invalid" && !second.inFlight());
    puts("TLS pairing, two viewers, remote refresh, restart, revocation and offline isolation passed.");
}
