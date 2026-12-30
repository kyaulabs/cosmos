#pragma once
// All state changes occur on the UI thread. TLS workers exchange immutable
// requests and responses and have no access to App, the SSH worker or the store.
inline bool App::changeLink(sharing::Config next) {
    using namespace sharing;
    if (!valid(next) || storage.blocked || storage.file.empty() || capture) {
        problem = L"Could not protect the connection settings on this computer.";
        return false;
    }
    if (next.role == Role::Client && !client()) {
        abandon();
        flushCache(true);
    }
    profile::Options options{prefs, true, compact, plain, tray.enabled, tray.includeUpdates, profiles, next};
    if (!storage.save(options,demo,real)) {
        problem = L"Could not save the encrypted connection settings.";
        return false;
    }
    bool leaving = client() && next.role != Role::Client;
    link = std::move(next);
    if (!server())
        listener.stop();
    if (leaving) {
        haveCache = storage.loadCache(real,profiles);
        mirror = {};
    }
    if (client())
        haveCache = cacheDirty = false;
    live = true;
    storage.unsaved = false;
    syncActive = true;
    return true;
}

inline void App::requestRefresh(int id, const wstring &key, int group) {
    if (pairingNow)
        return;
    if (!linked || !client()) {
        nextSync = 0;
        toast(L"Waiting for the COSMOS server",true);
        return;
    }
    if (sending || !requested.key.empty()) {
        toast(L"A refresh request is already pending");
        return;
    }
    requested = {mirror.label.id,id,key,group};
    nextSync = 0;
    toast(L"Requesting a refresh…");
}

inline sharing::Reply App::handleRequest(const sharing::Request &req) {
    using namespace sharing;
    if (!server() || !live || capture || storage.blocked || !hexString(req.digest,64))
        return {Status::Denied};
    if (!link.devices.contains(req.digest)) {
        if (!expires || now() >= expires || invitation.empty() || invitation != req.invitation ||
            link.devices.size() >= 1024 || !labelValid(req.name))
            return {Status::Denied};
        auto next = link;
        next.devices.emplace(req.digest,req.name);
        if (!changeLink(std::move(next)))
            return {Status::Unavailable};
        invitation.clear();
        expires = 0;
        toast(req.name + L" paired");
    }
    const auto &r = req.refresh;
    if (!r.key.empty()) {
        if (profiles.current.id != r.profile || (r.host && !real.get(r.host)) ||
            (r.group && r.group != wireguardGroup && !real.group(r.group)))
            return {Status::Unavailable};
        if (lastRequest && now() - lastRequest < 1000)
            return {Status::Busy};
        if (r.key == L"@all" || r.key == L"@security") {
            bool queued = false;
            for (auto &h : real.hosts) {
                if (h.paused || h.busy || (r.host && h.id != r.host) || (r.group && !h.inGroup(r.group)))
                    continue;
                h.checked = 0;
                if (r.key == L"@all")
                    h.packageAttempt = 0;
                queued = true;
            }
            if (!queued)
                return {Status::Busy};
        } else {
            auto *h = real.get(r.host);
            if (!h || !h->online() || h->paused ||
                (r.key != L"packages" && monitor::singleQuery(*h,r.key).empty()))
                return {Status::Unavailable};
            if (h->busy || inFlight() || !queuedCheck.empty() || verifying || scanRequested)
                return {Status::Busy};
            queuedHost = r.host;
            queuedCheck = r.key;
        }
        lastRequest = now();
    }
    auto data = snapshot(real,profiles.current,prefs,wallNow());
    if (data.empty())
        return {Status::Unavailable};
    if (req.invitation.empty() && r.key.empty() && !r.previous.empty() && r.previous == revision(data))
        return {Status::Unchanged};
    return {Status::Ok,std::move(data)};
}

inline void App::acceptSnapshot(sharing::Snapshot data) {
    bool same = lastSync && data.label.id == mirror.label.id;
    if (same && tray.enabled)
        for (auto &h : data.fleet.hosts)
            if (auto *old = mirror.fleet.get(h.id); old && old->address == h.address) {
                auto message = changes(*old,h,false,tray.includeUpdates);
                if (message.empty())
                    message = changes(*old,h,true,tray.includeUpdates);
                if (!message.empty())
                    tray.balloon(L"COSMOS · " + data.label.name + L" · " + h.name, message);
            }
    mirror = std::move(data);
    lastSync = wallNow();
    linked = true;
    syncStatus = L"Connected";
    if (page != Preferences && (!same || (reportId && !fleet().get(reportId)) ||
        (groupId > 0 && !fleet().group(groupId)) || (securityGroup > 0 && !fleet().group(securityGroup)) ||
        (originGroup > 0 && !fleet().group(originGroup)))) {
        go(Dashboard);
    }
    tray.sync(traySummary());
    repaint();
}

inline void App::updateSharing() {
    using namespace sharing;
    if (server()) {
        if (expires && now() >= expires) {
            expires = 0;
            invitation.clear();
            repaint();
        }
        listener.poll([this](const Request &req) { return handleRequest(req); });
    }
    if (fetching.valid()) {
        if (fetching.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
            return;
        auto response = fetching.get();
        bool pairingAttempt = pairingNow, requestedCheck = sending;
        pairingNow = sending = false;
        nextSync = !requested.key.empty() ? 0 : now() + (requestedCheck ? 1200 : 6000);
        Snapshot data;
        if (response.status == Status::Ok && !readSnapshot(response.data,data,wallNow()))
            response.status = Status::Protocol;
        if (response.status == Status::Unchanged && !pairingAttempt && lastSync && !lastRevision.empty()) {
            lastSync = wallNow();
            linked = true;
            syncStatus = L"Connected";
            repaint();
        } else if (response.status == Status::Ok) {
            if (pairingAttempt) {
                pairing.pin = response.pin;
                if (!changeLink(std::move(pairing))) {
                    pairing = {};
                    return;
                }
                invitation.clear();
                expires = lastSync = 0;
                requested = {};
                problem.clear();
                go(Dashboard);
                toast(L"Paired with the COSMOS server");
            } else if (requestedCheck)
                toast(L"Server queued the refresh");
            lastRevision = revision(response.data);
            acceptSnapshot(std::move(data));
        } else {
            auto why = response.status == Status::Denied ? L"Pairing expired or access revoked. Pair again."
                     : response.status == Status::PinMismatch ? L"Server identity mismatch. Verify the pairing code."
                     : response.status == Status::Protocol ? L"Invalid response. Check both COSMOS versions."
                     : response.status == Status::Tls ? L"TLS connection failed."
                     : response.status == Status::Busy ? L"Server busy. Retry the refresh shortly."
                     : response.status == Status::Unavailable ? L"Server could not complete this request."
                     : L"Server unreachable. Check the address and port.";
            if (pairingAttempt) {
                pairing = {};
                if (overlay == SharingOptions)
                    problem = why;
                else
                    toast(why,true);
            } else if (requestedCheck &&
                       (response.status == Status::Busy || response.status == Status::Unavailable)) {
                toast(why,true);
            } else {
                linked = false;
                syncStatus = why;
                requested = {};
                if (response.status == Status::Denied || response.status == Status::PinMismatch) {
                    lastSync = 0;
                    mirror = {};
                    tray.sync(traySummary());
                    if (page != Preferences)
                        go(Dashboard);
                    nextSync = now() + 60000;
                }
            }
            repaint();
        }
    }
    if (client() && now() >= nextSync) {
        sending = !requested.key.empty();
        if (lastSync && !sending)
            requested.previous = lastRevision;
        fetching = std::async(std::launch::async, fetch, link, wstring{}, std::move(requested));
        requested = {};
    }
}

inline void App::beginSharing() {
    selectedRole = link.role;
    setOverlay(SharingOptions);
    setInput(1, link.name);
    setInput(2, link.address);
    setInput(4, to_wstring(link.port));
    clearPasswords();
    deviceIndex = 0;
}
inline void App::saveSharing() {
    using namespace sharing;
    if (capture || pairingNow)
        return;
    if (fetching.valid()) {
        problem = L"Finishing a sync. Try again in a moment.";
        return;
    }
    Config next;
    next.role = selectedRole;
    if (selectedRole != Role::Standalone) {
        auto port = trim(inputs[4].value);
        if (port.empty() || port.size() > 5 || port.find_first_not_of(L"0123456789") != port.npos ||
            std::stoi(port) < 1 || std::stoi(port) > 65535) {
            problem = L"Enter a port between 1 and 65535.";
            return;
        }
        next.port = std::stoi(port);
        next.address = trim(inputs[2].value);
    }
    if (selectedRole == Role::Client) {
        next.name = trim(inputs[1].value);
        auto code = lower(trim(inputs[10].value));
        std::erase_if(code, [](wchar_t c) { return c == L'-' || c == L' '; });
        if (next.address.size() > 253 || !token(next.address,L"._-") || !labelValid(next.name)) {
            problem = L"Enter a hostname or IPv4 address and a device name up to 32 characters.";
            return;
        }
        if (client() && code.empty()) {
            if (next.name != link.name) {
                problem = L"Use a new pairing code to change the device name.";
                return;
            }
            next.secret = link.secret;
            next.pin = link.pin;
            next.name = link.name;
        } else {
            if (!hexString(code,56) || (next.secret = randomHex(32)).empty()) {
                problem = L"Enter the full one-time code shown on the server.";
                return;
            }
            next.pin = code.substr(0,32);
        }
        abandon();
        clearPasswords();
        pairingNow = true;
        pairing = std::move(next);
        problem.clear();
        fetching = std::async(std::launch::async, fetch, pairing, code.empty() ? wstring{} : code.substr(32),
                              RefreshRequest{});
        return;
    }
    if (selectedRole == Role::Server) {
        if (ipKey(next.address).empty() || next.address.find(L':') != wstring::npos) {
            problem = L"Enter a local IPv4 address or 0.0.0.0 for all interfaces.";
            return;
        }
        if (server()) {
            next.identity = link.identity;
            next.devices = link.devices;
        }
        if (!listener.start(next)) {
            if (server())
                listener.start(link);
            problem = L"Could not start TLS. Check this computer’s address and port.";
            return;
        }
    }
    bool starting = !server() && next.role == Role::Server;
    if (!changeLink(std::move(next))) {
        listener.stop();
        if (server())
            listener.start(link);
        return;
    }
    expires = lastSync = nextSync = 0;
    invitation.clear();
    syncStatus.clear();
    linked = false;
    requested = {};
    go(Preferences);
    if (starting)
        beginSharing();
    else
        toast(server() ? L"Server settings saved" : L"Standalone monitoring enabled");
}
