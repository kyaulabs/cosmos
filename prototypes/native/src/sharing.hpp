#pragma once
// All state changes occur on the UI thread. TLS workers exchange immutable
// requests and responses and have no access to App, the SSH worker or the store.
// Local SSH work and paired connections have separate lifetimes. A retired
// request can finish, but it no longer has a destination for its result.
inline void App::retireSession(int id) {
    auto it = sessions.find(id);
    if (it == sessions.end())
        return;
    if (it->second.fetching.valid())
        retired.push_back(std::move(it->second.fetching));
    sessions.erase(it);
}
inline void App::reconcileProfiles() {
    if (inFlight() && !localMonitored(jobProfile))
        abandon();
    for (auto it = sessions.begin(); it != sessions.end();) {
        int id = (it++)->first;
        if (!remoteMonitored(id))
            retireSession(id);
    }
    for (const auto &[id, entry] : remotes.items)
        if (remoteMonitored(id))
            sessions.try_emplace(id);
}
inline bool App::changeLink(sharing::Config next) {
    using namespace sharing;
    if (next.role == Role::Client || !valid(next) || storage.blocked || storage.file.empty() || capture) {
        problem = L"Could not protect the connection settings on this computer.";
        return false;
    }
    auto options = optionsForSave();
    options.live = true;
    options.link = next;
    options.remotes.selected = 0;
    if (!storage.save(options, demo, real)) {
        problem = L"Could not save the encrypted connection settings.";
        return false;
    }
    link = std::move(next);
    remotes.selected = 0;
    if (!server())
        listener.stop();
    live = syncActive = true;
    storage.unsaved = false;
    reconcileProfiles();
    tray.sync(traySummary());
    return true;
}

inline void App::requestRefresh(int id, const wstring &key, int group) {
    if (pairingNow || !client())
        return;
    auto &s = session();
    if (!s.linked) {
        s.nextSync = 0;
        toast(L"Waiting for the COSMOS server",true);
        return;
    }
    if (s.sending || !s.requested.key.empty()) {
        toast(L"A refresh request is already pending");
        return;
    }
    s.requested = {s.mirror.label.id,id,key,group};
    s.nextSync = 0;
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

inline void App::acceptSnapshot(int id, sharing::Snapshot data) {
    auto &s = sessions.at(id);
    bool same = s.lastSync && data.label.id == s.mirror.label.id;
    if (same && tray.enabled)
        for (auto &h : data.fleet.hosts)
            if (auto *old = s.mirror.fleet.get(h.id); old && old->address == h.address) {
                auto message = changes(*old,h,false,tray.includeUpdates);
                if (message.empty())
                    message = changes(*old,h,true,tray.includeUpdates);
                if (!message.empty())
                    tray.balloon(L"COSMOS · " + remotes.items.at(id).name + L" · " + h.name, message);
            }
    s.mirror = std::move(data);
    s.lastSync = wallNow();
    s.linked = true;
    s.status = L"Connected";
    if (id == remotes.selected && page != Preferences && (!same || (reportId && !fleet().get(reportId)) ||
        (groupId > 0 && !fleet().group(groupId)) || (securityGroup > 0 && !fleet().group(securityGroup)) ||
        (originGroup > 0 && !fleet().group(originGroup)))) {
        resetRemoteView();
    }
    tray.sync(traySummary());
    repaint();
}

inline const wchar_t *syncError(sharing::Status status) {
    using sharing::Status;
    switch (status) {
    case Status::Denied: return L"Pairing expired or access revoked. Pair again.";
    case Status::PinMismatch: return L"Server identity mismatch. Verify the pairing code.";
    case Status::Protocol: return L"Invalid response. Check both COSMOS versions.";
    case Status::Tls: return L"TLS connection failed.";
    case Status::Busy: return L"Server busy. Retry the refresh shortly.";
    case Status::Unavailable: return L"Server could not complete this request.";
    default: return L"Server unreachable. Check the address and port.";
    }
}

inline void App::updateSharing() {
    using namespace sharing;
    auto ready = [](auto &f) { return f.wait_for(std::chrono::seconds(0)) == std::future_status::ready; };
    std::erase_if(retired, ready);
    if (server()) {
        if (expires && now() >= expires) {
            expires = 0;
            invitation.clear();
            repaint();
        }
        listener.poll([this](const Request &req) { return handleRequest(req); });
    }
    if (pairingReply.valid() && ready(pairingReply)) {
        auto response = pairingReply.get();
        pairingNow = false;
        Snapshot data;
        if (response.status == Status::Ok && !readSnapshot(response.data,data,wallNow()))
            response.status = Status::Protocol;
        if (response.status != Status::Ok) {
            problem = syncError(response.status);
        } else {
            // Commit the new pairing only after TLS, snapshot validation and
            // encrypted storage all succeed. A failed edit keeps the old link.
            pairing.pin = response.pin;
            auto options = optionsForSave();
            auto &next = options.remotes;
            int id = pairingId ? pairingId : next.next++;
            auto &entry = next.items[id];
            entry.name = pairingName;
            entry.link = std::move(pairing);
            next.selected = id;
            options.live = true;
            if (!options.validRemotes() || !storage.save(options,demo,real)) {
                problem = L"Could not save the encrypted connection settings.";
            } else {
                retireSession(id);
                remotes = std::move(next);
                live = syncActive = true;
                storage.unsaved = false;
                reconcileProfiles();
                session().lastRevision = revision(response.data);
                session().nextSync = now() + 6000;
                go(Dashboard);
                acceptSnapshot(id, std::move(data));
                toast(L"Connected to " + remote().name);
            }
        }
        pairing = {};
        repaint();
    }
    for (auto &[id, s] : sessions) {
        if (!remoteMonitored(id))
            continue;
        const bool visible = id == remotes.selected;
        if (s.fetching.valid()) {
            if (!ready(s.fetching))
                continue;
            auto response = s.fetching.get();
            bool checking = s.sending;
            s.sending = false;
            s.nextSync = !s.requested.key.empty() ? 0 : now() + (checking ? 1200 : 6000);
            Snapshot data;
            if (response.status == Status::Ok && !readSnapshot(response.data,data,wallNow()))
                response.status = Status::Protocol;
            if (response.status == Status::Unchanged && s.lastSync && !s.lastRevision.empty()) {
                s.lastSync = wallNow();
                s.linked = true;
                s.status = L"Connected";
            } else if (response.status == Status::Ok) {
                if (checking && visible)
                    toast(L"Server queued the refresh");
                s.lastRevision = revision(response.data);
                acceptSnapshot(id, std::move(data));
            } else if (checking && (response.status == Status::Busy || response.status == Status::Unavailable)) {
                if (visible)
                    toast(syncError(response.status),true);
            } else {
                s.linked = false;
                s.status = syncError(response.status);
                s.requested = {};
                if (response.status == Status::Denied || response.status == Status::PinMismatch) {
                    s.lastSync = 0;
                    s.mirror = {};
                    s.lastRevision.clear();
                    tray.sync(traySummary());
                    if (visible)
                        resetRemoteView();
                    s.nextSync = now() + 60000;
                }
            }
            repaint();
        }
        if (now() >= s.nextSync) {
            s.sending = !s.requested.key.empty();
            if (s.lastSync && !s.sending)
                s.requested.previous = s.lastRevision;
            s.fetching = std::async(std::launch::async, fetch, remotes.items.at(id).link, wstring{}, std::move(s.requested));
            s.requested = {};
        }
    }
}

inline void App::beginSharing(bool addRemote) {
    if (pairingNow)
        return;
    if (server() && addRemote) {
        toast(L"Stop sharing in Settings before connecting to another server.",true);
        return;
    }
    pairingId = addRemote ? 0 : remotes.selected;
    const auto &config = pairingId ? remote().link : link;
    selectedRole = addRemote ? sharing::Role::Client : config.role;
    setOverlay(SharingOptions);
    setInput(1, config.name);
    setInput(2, config.address);
    setInput(3, pairingId ? remote().name : L"");
    setInput(4, to_wstring(config.port));
    clearPasswords();
    deviceIndex = 0;
}
inline void App::saveSharing() {
    using namespace sharing;
    if (capture || storage.blocked || storage.file.empty() || pairingNow)
        return;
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
        if (!live && (!remotes.items.empty() || profiles.current.background ||
            std::any_of(profiles.others.begin(), profiles.others.end(), [](const auto &p) { return p.label.background; }))) {
            problem = L"Turn off Demo in Settings before connecting saved profiles.";
            return;
        }
        if (server()) {
            problem = L"Stop sharing before connecting to another server.";
            return;
        }
        if (!pairingId && (remotes.items.size() >= profile::Remotes::limit || remotes.next >= profile::maxId)) {
            problem = L"Sync profile limit reached.";
            return;
        }
        pairingName = trim(inputs[3].value);
        if (pairingName.empty())
            pairingName = next.address.substr(0,32);
        if (!remotes.available(profiles,pairingName,pairingId)) {
            problem = L"Choose a unique profile name of 1–32 characters.";
            return;
        }
        next.name = trim(inputs[1].value);
        auto code = lower(trim(inputs[10].value));
        std::erase_if(code, [](wchar_t c) { return c == L'-' || c == L' '; });
        if (next.address.size() > 253 || !token(next.address,L"._-") || !labelValid(next.name)) {
            problem = L"Enter a hostname or IPv4 address and a device name up to 32 characters.";
            return;
        }
        if (pairingId && code.empty()) {
            const auto &saved = remotes.items.at(pairingId).link;
            if (next.name != saved.name) {
                problem = L"Use a new pairing code to change the device name.";
                return;
            }
            next.secret = saved.secret;
            next.pin = saved.pin;
        } else {
            if (!hexString(code,56) || (next.secret = randomHex(32)).empty()) {
                problem = L"Enter the full one-time code shown on the server.";
                return;
            }
            next.pin = code.substr(0,32);
        }
        clearPasswords();
        pairingNow = true;
        pairing = std::move(next);
        problem.clear();
        pairingReply = std::async(std::launch::async, fetch, pairing, code.empty() ? wstring{} : code.substr(32),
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
    expires = 0;
    invitation.clear();
    syncStatus.clear();
    go(Preferences);
    if (starting)
        beginSharing();
    else
        toast(server() ? L"Server settings saved" : L"Local profile selected");
}
