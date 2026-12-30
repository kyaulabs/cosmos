#pragma once
#include "monitor.hpp"
#include "profile.hpp"
#include "transfer.hpp"
#include "sync_transport.hpp"
#include "tray.hpp"
#include "art.hpp"
#include <functional>
#ifdef _WIN32
#include <shobjidl.h>
#include <windowsx.h>
#include <dwmapi.h>
#endif

using Action = std::function<void()>;
struct Hit {
    RegionF r;
    Action action;
#ifdef _WIN32
    HWND edit = nullptr;
#else
    int edit = -1;
#endif
};
enum Page { Dashboard, Inventory, Services, Updates, Preferences, Security };
enum Overlay {
    Closed,
    ServerForm,
    GroupForm,
    RemoveServer,
    RemoveGroup,
    Workspace, ProfileForm, RemoveProfile, SecurityDetails,
    ReportFinding, ReportPolicy, ReportPicker, ReportScope,
    TrayOptions,
    InventoryTransfer, SharingOptions
};
struct App : Canvas {
    Tray tray;
#ifdef _WIN32
    HWND window = nullptr;
    void reveal() {
        if (IsIconic(window))
            ShowWindow(window, SW_RESTORE);
        else
            ShowWindow(window, SW_SHOW);
        rememberHidden(false);
        SetForegroundWindow(window);
        repaint();
    }
    void hideToTray() {
        tray.sync(traySummary(), true);
        if (!tray.installed) {
            ShowWindow(window, SW_MINIMIZE);
            return;
        }
        ShowWindow(window, SW_HIDE);
        rememberHidden(true);
        if (!tray.hinted && tray.enabled) {
            tray.balloon(L"COSMOS",
                         live ? L"Monitoring continues in the tray. Right-click the COSMOS icon to exit."
                              : L"COSMOS is in the tray with demo data. Right-click its icon to exit.");
            tray.hinted = true;
        }
    }
    ComPtr<ID2D1HwndRenderTarget> screen;
#else
    bool dirty = true, maximized = false;
    int editing = -1;
    size_t caret = 0, anchor = 0;
    std::function<void(int)> windowAction;
#endif
    float W = 1440, H = 920, zoom = 1, railW = 224, margin = 32, px = -10, py = -10;
    bool capture = false, live = false, menu = false, compact = false, plain = false;
    Fleet demo = examples(), real;
    profile::Profiles profiles;
    sharing::Config link, pairing;
    std::function<bool(const wstring &)> copyInvitation;
    sharing::Server listener;
    // The local SSH inventory never backs a remote view. Each connection owns
    // its own revision, requests and reports, even when remote IDs coincide.
    struct Session {
        sharing::Snapshot mirror;
        sharing::RefreshRequest requested;
        std::future<sharing::Reply> fetching;
        Tick nextSync = 0, lastSync = 0;
        bool linked = false, sending = false;
        wstring status = L"Connecting…", lastRevision;
    };
    profile::Remotes remotes;
    std::map<int, Session> sessions;
    vector<std::future<sharing::Reply>> retired;
    std::future<sharing::Reply> pairingReply;
    sharing::Role selectedRole = sharing::Role::Standalone;
    Tick expires = 0, lastRequest = 0;
    bool pairingNow = false, syncActive = false;
    wstring syncStatus, invitation, pairingName;
    int deviceIndex = 0, pairingId = 0;
    bool client() const { return remotes.selected != 0; }
    bool server() const { return link.role == sharing::Role::Server; }
    const profile::Remote &remote() const { return remotes.items.at(remotes.selected); }
    Session &session() { return sessions[remotes.selected]; }
    bool remoteMonitored(int id) const {
        auto it = remotes.items.find(id);
        return live && it != remotes.items.end() && (remotes.selected == id || it->second.background);
    }
    bool localMonitored(int id) {
        auto *label = profiles.label(id);
        return live && label && ((!client() && profiles.current.id == id) || label->background);
    }
    profile::Options optionsForSave() const {
        return {prefs, live, compact, plain, tray.enabled, tray.includeUpdates, profiles, link, remotes};
    }
    void reconcileProfiles();
    void retireSession(int id);
    void beginSharing(bool addRemote = false);
    void sharingPanel();
    void saveSharing();
    void updateSharing();
    void requestRefresh(int id, const wstring &key, int group = 0);
    void acceptSnapshot(int id, sharing::Snapshot data);
    sharing::Reply handleRequest(const sharing::Request &request);
    bool changeLink(sharing::Config next);
    Prefs reportPrefs() const {
        auto p = prefs;
        if (client() && sessions.contains(remotes.selected) && sessions.at(remotes.selected).lastSync) {
            const auto &mirror = sessions.at(remotes.selected).mirror;
            p.seconds = mirror.seconds;
            p.securityHours = mirror.securityHours;
            p.updateHours = mirror.updateHours;
        }
        return p;
    }
    int profileId = 0, detailKey = 0;
    bool hardwareView = false;
    int kernelHelp = -1;
    Page reportOrigin = Security;
    int originGroup = 0;
    wstring originSearch;
    bool eventList = false;
    bool scanRequested = false, scanned = false;
    Protection scan;
    bool detailScrolling() const {
        return overlay == Workspace || overlay == SecurityDetails || overlay == ReportPicker ||
               overlay == ReportScope || (overlay == ReportFinding && finding == L"aide");
    }
    TraySummary traySummary() {
        TraySummary summary(fleet(), tray.includeUpdates);
        if (live) {
            if (client() && profiles.current.background)
                summary.add(real, tray.includeUpdates);
            for (auto &p : profiles.others)
                if (p.label.background)
                    summary.add(p.servers, tray.includeUpdates);
            for (auto &[id, state] : sessions)
                if (id != remotes.selected && remoteMonitored(id))
                    summary.add(state.mirror.fleet, tray.includeUpdates);
        }
        return summary;
    }
    Fleet &fleet() { return client() ? session().mirror.fleet : live ? real : demo; }
    Prefs prefs, proposed;
    profile::Store storage;
    profile::WindowState windowState;
    Tick saveWindowAt = 0;
    void rememberSize(int width, int height, int dpi = 96) {
        if (!capture && windowState.resize(width, height, dpi))
            saveWindowAt = now() + 400;
    }
    void flushWindow() {
        if (!saveWindowAt || capture || storage.blocked || storage.file.empty())
            return;
        saveWindowAt = 0;
        if (!storage.saveWindow(windowState))
            storage.unsaved = true;
    }
    void saveTrayStyle() {
        windowState.monochrome = tray.monochrome;
        windowState.blackIcon = tray.blackIcon;
        saveWindowAt = 1;
        flushWindow();
    }
    void rememberHidden(bool hidden) {
        if (capture)
            return;
        if (windowState.hidden != hidden) {
            windowState.hidden = hidden;
            saveWindowAt = 1;
        }
        flushWindow();
    }
    std::future<bool> savingCache;
    bool cacheDirty = false, cacheFailed = false, haveCache = false;
    Tick nextSave = 0;
    void flushCache(bool exiting = false) {
        if (savingCache.valid()) {
            if (!exiting && savingCache.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
                return;
            cacheFailed = !savingCache.get();
        }
        if (!cacheDirty || (!exiting && now() < nextSave) || capture || storage.blocked || storage.file.empty())
            return;
        cacheDirty = false;
        nextSave = now() + 5000;
        if (exiting)
            cacheFailed = !storage.saveCache(real, profiles);
        else
            savingCache = std::async(std::launch::async, [this, snapshot = real, sets = profiles] {
                return storage.saveCache(snapshot, sets);
            });
    }
    bool openProfile(const wstring &dir) {
        profile::Options o;
        if (!storage.open(dir, o, demo, real))
            return false;
        windowState = storage.loadWindow();
        o.migrateClient();
        remotes = std::move(o.remotes);
        profiles = std::move(o.profiles);
        link = std::move(o.link);
        haveCache = storage.loadCache(real, profiles);
        if (haveCache)
            cacheDirty = true; // Rewrite only the matching hosts and unexpired events.
        proposed = prefs = o.prefs;
        live = o.live;
        compact = o.compact;
        plain = o.plain;
        tray.enabled = o.alerts;
        tray.includeUpdates = o.updates;
        tray.monochrome = windowState.monochrome;
        tray.blackIcon = windowState.blackIcon;
        syncActive = true;
        if (server() && !listener.start(link))
            syncStatus = L"Server unavailable. Check the bind address and port.";
        reconcileProfiles();
        return true;
    }
    void persist() {
        if (capture || storage.blocked || storage.file.empty())
            return;
        auto options = optionsForSave();
#ifdef _WIN32
        do {
            storage.unsaved = !storage.save(options, demo, real);
        } while (storage.unsaved && window &&
                 MessageBoxW(window,
                             L"COSMOS could not save your changes in %LOCALAPPDATA%\\COSMOS.\n"
                             L"Cancel keeps them for this session only. Next time, the last saved "
                             L"workspace and monitoring settings will apply.",
                             L"COSMOS", MB_RETRYCANCEL | MB_ICONWARNING) == IDRETRY);
#else
        storage.unsaved = !storage.save(options, demo, real);
#endif
        if (haveCache && !storage.unsaved)
            cacheDirty = true;
        repaint();
    }
    void toggleAlerts() {
        tray.enabled = !tray.enabled;
        persist();
        tray.sync(traySummary());
        repaint();
    }
    Page page = Dashboard;
    int securityGroup = 0, reportId = 0, reportTab = 0, reportFilter = 0, fleetScroll = 0, scopeFilter = 0;
    wstring finding;
    SecurityPolicy editingPolicy;
    void reportOverlay();
    void applyPolicy();
    void customize() {
        if (client())
            return;
        auto *h = fleet().get(reportId);
        if (!h)
            return;
        editingPolicy = h->policy;
        setInput(9, editingPolicy.endpoint);
        setInput(2, editingPolicy.dot);
        setOverlay(ReportPolicy);
    }
    void openFinding(wstring key) {
        finding = std::move(key);
        detailScroll = detailLimit = 0;
        setOverlay(ReportFinding);
    }
    void openTab(int tab, int kind = 0) {
        reportTab = tab;
        eventList = false;
        reportFilter = kind;
        scroll = 0;
        setInput(0, L"");
        close();
    }
    void showReport(int id, int tab = 0) {
        if (!id) {
            if (!reportId)
                return;
            reportId = 0;
            page = reportOrigin;
            groupId = originGroup;
            setInput(0, originSearch);
            scroll = fleetScroll; // Windows sends EN_CHANGE while restoring the search field.
            close();
            return;
        }
        if (!reportId) {
            reportOrigin = page;
            originGroup = groupId;
            originSearch = inputs[0].value;
            fleetScroll = scroll;
        }
        groupId = 0;
        page = Security;
        reportId = selected = id;
        openTab(tab);
    }
    void chooseGroup(int group) {
        if (page != Security) {
            go(Inventory, group);
            return;
        }
        if (reportId) {
            if (reportOrigin != Security) {
                go(Inventory, group);
                return;
            }
            showReport(0);
        }
        securityGroup = securityGroup == group ? 0 : group;
        scroll = 0;
    }
    void checkSecurity() {
        if (client()) {
            requestRefresh(reportId, L"@security", reportId ? 0 : securityGroup);
            return;
        }
        if (!live) {
            refresh(reportId);
            return;
        }
        bool queued = false;
        for (auto &h : real.hosts)
            if ((reportId ? h.id == reportId : !securityGroup || h.inGroup(securityGroup)) && !h.busy && !h.paused) {
                h.checked = 0;
                queued = true;
            }
        toast(queued ? L"Security checks queued" : L"No available servers to check");
    }
    Overlay overlay = Closed;
    int selected = 0, groupId = 0, filter = 0, scroll = 0, limit = 0, detailScroll = 0, detailLimit = 0;
    int sort = -1;
    bool reverse = false;
    Host draft;
    Group groupDraft{};
    wstring notice, problem, pathInfo;
    Tick notifyUntil = 0, refreshAt = 0, mockAt = 0;
    bool okPath = false;
    struct Input {
#ifdef _WIN32
        HWND h = nullptr;
#endif
        wstring value;
        bool visible = false;
    };
    std::array<Input, 12> inputs;
    bool exporting = true;
#ifdef _WIN32
    HBRUSH editBrush = CreateSolidBrush(RGB(16, 19, 31));
    HFONT font = nullptr;
#endif
    vector<Hit> hits;
    int focus = -1, pressed = -1;
    bool blocking = false, keyboard = false;
    std::future<Host> pending;
    std::future<monitor::Result> checkReply;
    wstring queuedCheck, activeCheck;
    int queuedHost = 0;
    bool inFlight() const { return pending.valid() || checkReply.valid(); }
    void checkButton(const Host &h, const wstring &key, float x, float y);
    monitor::Cancel cancel;
    int jobHost = 0, jobProfile = 1;
    monitor::Task task = monitor::Task::Poll;
    bool verifying = false, discard = false;
    Tick tick = 0;
    ~App() {
        flushWindow();
        flushCache(true);
        if (cancel)
            *cancel = true;
#ifdef _WIN32
        if (font)
            DeleteObject(font);
        DeleteObject(editBrush);
#endif
    }
    void repaint() {
#ifdef _WIN32
        if (window)
            InvalidateRect(window, nullptr, FALSE);
#else
        dirty = true;
#endif
    }
    bool noticeWarning = false;
    void toast(wstring s, bool warn = false) {
        noticeWarning = warn;
        notice = s;
        notifyUntil = now() + 3500;
        repaint();
    }
    void setInput(int i, wstring s) {
        auto &in = inputs[i];
        in.value = s;
#ifdef _WIN32
        if (in.h)
            SetWindowTextW(in.h, s.c_str());
#else
        if (editing == i)
            caret = anchor = s.size();
#endif
    }
    void clearPasswords() {
        for (int i : {10, 11}) {
            auto &value = inputs[i].value;
            if (!value.empty())
                transfer::clear(value.data(), value.size() * sizeof(wchar_t));
            setInput(i, L"");
#ifdef _WIN32
            if (inputs[i].h)
                SendMessageW(inputs[i].h, EM_EMPTYUNDOBUFFER, 0, 0);
#endif
        }
    }
    void setOverlay(Overlay o) {
        if (pairingNow)
            return;
        if (client() && (o == ServerForm || o == GroupForm || o == RemoveGroup ||
                         o == RemoveServer || o == InventoryTransfer || o == ReportPolicy || o == ReportScope))
            return;
        queuedCheck.clear();
        if (overlay == SecurityDetails) {
            scanRequested = scanned = false;
            scan = {};
            if (pending.valid() && task == monitor::Task::Files)
                abandon();
        }
        if (overlay == InventoryTransfer || overlay == SharingOptions)
            clearPasswords();
        if (overlay == SharingOptions) {
            invitation.clear();
            expires = 0;
        }
        overlay = o;
        problem.clear();
        focus = -1;
        menu = false;
        keyboard = false;
#ifdef _WIN32
        if (window)
            SetFocus(window);
#else
        editing = -1;
#endif
#ifdef _WIN32
        for (auto &in : inputs)
            if (in.h)
                ShowWindow(in.h, SW_HIDE);
#endif
        repaint();
    }
    void close() {
        if (verifying) {
            abandon();
            mockAt = 0;
            verifying = false;
        }
        setOverlay(Closed);
    }
    void go(Page p, int g = 0, bool preserveDialog = false) {
        hardwareView = hardwareView && p == Inventory && page == Inventory;
        originGroup = 0;
        originSearch.clear();
        page = p;
        securityGroup = 0;
        reportId = 0;
        groupId = g;
        scroll = 0;
        sort = -1;
        filter = 0;
        reverse = false;
        if (!preserveDialog)
            close();
        setInput(0, L"");
        if (p == Preferences) {
            proposed = prefs;
            setInput(6, prefs.root);
            pathInfo.clear();
        }
    }
    // Replacing a remote inventory can invalidate a report or group. Keep
    // independent profile and settings dialogs intact while the view resets.
    void resetRemoteView() {
        if (page == Preferences || !(reportId || groupId || securityGroup || originGroup))
            return;
        bool keep = overlay == Workspace || overlay == ProfileForm || overlay == RemoveProfile ||
                    overlay == SharingOptions || overlay == TrayOptions;
        go(Dashboard, 0, keep);
    }
    void savedServer(int id) {
        if (reportId == id) {
            close();
            return;
        }
        go(Inventory);
        showReport(id, 6);
    }
    void hostForm(int id = 0) {
        if (client())
            return;
        selected = id;
        if (id)
            draft = *fleet().get(id);
        else {
            draft = Host{};
            draft.art = (fleet().nextHost - 1) % 8;
            draft.watch = split(defaultWatch, L',');
            if (groupId > 0)
                draft.groups.insert(groupId);
        }
        setOverlay(ServerForm);
        setInput(1, draft.name);
        setInput(2, draft.address);
        setInput(3, draft.user);
        setInput(4, draft.port);
        setInput(5, join(draft.watch));
        setInput(7, draft.wireguard);
        setInput(8, draft.aurHelper.empty() ? draft.detectedHelper : draft.aurHelper);
        if (!id && !capture)
            edit(1);
    }
    void groupForm(bool edit) {
        if (client())
            return;
        if (!edit && (fleet().groups.size() >= 8 || fleet().nextGroup >= profile::maxId)) {
            toast(L"The prototype supports up to eight groups.");
            return;
        }
        groupDraft = edit ? *fleet().group(groupId) : Group{0, L"", int(fleet().groups.size()) % 8};
        setOverlay(GroupForm);
        setInput(1, groupDraft.name);
    }
    void saveGroup() {
        groupDraft.name = trim(inputs[1].value);
        if (groupDraft.name.empty() || groupDraft.name.size() > 22) {
            problem = L"Choose a group name of 1–22 characters.";
            return;
        }
        for (auto &g : fleet().groups)
            if (g.id != groupDraft.id && lower(g.name) == lower(groupDraft.name)) {
                problem = L"This group already exists.";
                return;
            }
        if (groupDraft.id)
            *fleet().group(groupDraft.id) = groupDraft;
        else {
            groupDraft.id = fleet().nextGroup++;
            fleet().groups.push_back(groupDraft);
        }
        persist();
        go(Inventory, groupDraft.id);
        toast(L"Group saved");
    }
    void abandon() {
        if (cancel)
            *cancel = true;
        if (inFlight()) {
            discard = true;
            if (auto *set = profiles.find(jobProfile, real))
                if (auto *h = set->get(jobHost))
                    h->busy = false;
        }
    }
    void runJob(Host h, monitor::Task which, int owner = 0) {
        if (client() && (!owner || !localMonitored(owner)))
            return;
        jobProfile = owner ? owner : profiles.current.id;
        jobHost = h.id;
        task = which;
        discard = false;
        cancel = std::make_shared<std::atomic_bool>(false);
        pending = std::async(std::launch::async, monitor::collect, h, prefs, which, cancel);
    }
    bool needsVerification() {
        auto *current = fleet().get(draft.id);
        return !current || trim(inputs[2].value) != current->address;
    }
    void saveDetails(Host &h) {
        // Discard only work that used superseded SSH options or services.
        bool loginChanged = h.user != draft.user || h.port != draft.port || h.wireguard != draft.wireguard;
        bool helperChanged = h.aurHelper != draft.aurHelper;
        bool disableDot = !h.policy.dot.empty() && !draft.canCheckDot();
        if (live && h.busy && jobHost == h.id && (loginChanged || h.watch != draft.watch || helperChanged || disableDot))
            abandon();
        if (disableDot) {
            h.policy.dot.clear();
            for (auto key : {L"dotOrigin", L"dot", L"dotOffer"})
                h.evidence.facts.erase(key);
        }
        if (live && loginChanged && (h.state == State::Access ||
                                     (h.viaWireguard && h.wireguard != draft.wireguard))) {
            // Allow the next scheduled poll to try the corrected login.
            h.state = State::Pending;
            h.reason.clear();
        }
        if (live && loginChanged) {
            h.securityAttempt = 0;
            h.protection = {};
            h.checkTimes.clear();
            h.evidence = {};
            h.hardware = {};
            h.policy.exceptions.clear();
            if (h.wireguard != draft.wireguard)
                h.accepted = Protection::missing;
        }
        h.name = draft.name;
        if (h.wireguard != draft.wireguard)
            h.viaWireguard = false;
        h.wireguard = draft.wireguard;
        if (helperChanged) {
            h.aurHelper = draft.aurHelper;
            h.aurWarning.clear();
            if (live) {
                h.packageAttempt = h.lastPackages = 0;
                h.packages.clear();
                h.packageNote.clear();
            }
        }
        if (!live && h.address.ends_with(L".invalid")) {
            h.viaWireguard = !h.wireguard.empty();
            h.state = h.viaWireguard ? State::Online : State::Offline;
        }
        h.groups = draft.groups;
        h.user = draft.user;
        h.port = draft.port;
        if (h.watch != draft.watch) {
            vector<Unit> units;
            for (auto &name : draft.watch) {
                auto old = std::find_if(h.units.begin(), h.units.end(),
                                        [&](auto &unit) { return unit.name == name; });
                if (old != h.units.end())
                    units.push_back(*old);
                else if (live)
                    units.push_back({name, {}, {}, {}});
                else
                    units.push_back({name, L"loaded", L"active", L"running"});
            }
            h.watch = draft.watch;
            h.units = std::move(units);
        }
        persist();
        savedServer(h.id);
        toast(L"Server saved.");
    }
    void commit(Host h) {
        h.busy = false;
        if (h.id) {
            h.paused = fleet().get(h.id)->paused;
            *fleet().get(h.id) = h;
        } else {
            h.id = fleet().nextHost++;
            fleet().hosts.insert(fleet().hosts.begin(), h);
        }
        verifying = false;
        persist();
        savedServer(h.id);
        toast(!live      ? L"Demo check passed. Server saved."
              : h.paused ? L"SSH verified. Monitoring remains paused."
                         : L"SSH verified. Monitoring started.");
    }
    void saveHost() {
        if (verifying)
            return;
        if (!draft.id &&
            (fleet().hosts.size() >= profile::maxHosts || fleet().nextHost >= profile::maxId)) {
            problem = L"This workspace has reached its server limit.";
            return;
        }
        draft.name = trim(inputs[1].value);
        draft.address = trim(inputs[2].value);
        draft.user = trim(inputs[3].value);
        draft.port = trim(inputs[4].value);
        draft.watch = split(inputs[5].value, L',');
        draft.wireguard = trim(inputs[7].value);
        auto choice = lower(trim(inputs[8].value));
        auto *current = fleet().get(draft.id);
        if (choice == L"auto" || (current && current->aurHelper.empty() && choice == draft.detectedHelper))
            choice.clear();
        draft.aurHelper = choice;
        problem = validate(draft, fleet());
        if (!problem.empty())
            return;
        if (!needsVerification()) {
            saveDetails(*fleet().get(draft.id));
            return;
        }
        if (live && !toolsReady(prefs)) {
            problem = L"Check the login shell and SSH client in Settings.";
            return;
        }
        if (live && inFlight()) {
            abandon();
        }
        Host clean;
        clean.name = draft.name;
        clean.id = draft.id;
        clean.art = draft.art;
        clean.address = draft.address;
        clean.wireguard = draft.wireguard;
        clean.aurHelper = draft.aurHelper;
        clean.watch = draft.watch;
        clean.user = draft.user;
        clean.port = draft.port;
        clean.groups = draft.groups;
        draft = clean;
        verifying = true;
        if (!live)
            mockAt = now() + 650;
#ifdef _WIN32
        if (window)
            SetFocus(window);
#else
        editing = -1;
#endif
        repaint();
    }
    void refresh(int id = 0) {
        if (client()) {
            requestRefresh(id, L"@all");
            return;
        }
        if (!live)
            refreshAt = now() + 550;
        for (auto &h : fleet().hosts)
            if ((!id || h.id == id) && !h.paused) {
                if (live) {
                    h.checked = 0;
                    h.packageAttempt = 0;
                } else
                    h.busy = true;
            }
        if (live)
            toast(L"Checks queued");
        repaint();
    }
    void togglePause(int id) {
        if (client())
            return;
        auto h = fleet().get(id);
        if (h->busy && live)
            abandon();
        h->paused = !h->paused;
        persist();
        h->busy = false;
        if (!h->paused)
            refresh(id);
        repaint();
    }
    void changeMode() {
        if (server() || client()) {
            toast(L"Select a local profile and stop sharing before opening Demo.");
            return;
        }
        abandon();
        live = !live;
        reconcileProfiles();
        notifyUntil = 0;
        persist();
        tray.sync(traySummary());
        if (page == Preferences)
            close();
        else
            go(Dashboard);
    }
    void update() {
        Tick t = now();
        if (saveWindowAt && t >= saveWindowAt)
            flushWindow();
        if (t / 1000 != tick / 1000) {
            Tick current = wallNow();
            auto expire = [&](Fleet &set) {
                for (auto &h : set.hosts)
                    if (h.expireEvents(current))
                        cacheDirty = true;
            };
            for (auto &[id, state] : sessions)
                for (auto &h : state.mirror.fleet.hosts)
                    h.expireEvents(current);
            expire(real);
            for (auto &p : profiles.others)
                expire(p.servers);
            tray.sync(traySummary());
#ifdef _WIN32
            if (window && IsWindowVisible(window))
#endif
                repaint();
        }
        tick = t;
        if (syncActive && !capture)
            updateSharing();
        flushCache();
        if (refreshAt && t >= refreshAt) {
            refreshAt = 0;
            for (auto &h : demo.hosts)
                if (h.busy) {
                    h.checked = h.lastGood = h.securityAttempt = wallNow();
                    h.sample();
                    h.busy = false;
                }
            repaint();
        }
        if (mockAt && t >= mockAt) {
            mockAt = 0;
            verifying = false;
            if (draft.address.ends_with(L".invalid") && draft.wireguard.empty())
                problem = L"Demo failed. The host could not be resolved.";
            else {
                mockCheck(draft);
                commit(draft);
            }
            repaint();
        }
        if (checkReply.valid()) {
            if (checkReply.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
                return;
            auto response = checkReply.get();
            cancel.reset();
            auto *set = profiles.find(jobProfile, real);
            auto *h = set ? set->get(jobHost) : nullptr;
            if (!discard && live && h) {
                h->busy = false;
                bool ok = monitor::applyCheck(*h, activeCheck, response);
                if (ok || activeCheck == L"packages") {
                    haveCache = cacheDirty = true;
                    flushCache();
                    tray.sync(traySummary());
                }
                if (!client() && jobProfile == profiles.current.id) {
                    if (ok && overlay == ReportFinding && reportId == jobHost && finding == L"aide" &&
                        activeCheck == finding)
                        detailScroll = 0;
                    if (ok && overlay == SecurityDetails && selected == jobHost &&
                        activeCheck == Protection::key(detailKey)) {
                        scanned = false;
                        detailScroll = 0;
                    }
                    toast(ok ? L"Check refreshed" : L"Refresh failed. Last result kept.", !ok);
                }
            }
            activeCheck.clear();
            discard = false;
            repaint();
        }
        if (pending.valid()) {
            if (pending.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
                return;
            Host h = pending.get();
            cancel.reset();
            if (!discard && live) {
                if (task == monitor::Task::Files) {
                    scan = std::move(h.protection);
                    scanned = true;
                    scanRequested = false;
                    detailScroll = 0;
                } else if (task == monitor::Task::Verify) {
                    verifying = false;
                    if (h.online()) {
                        h.checked = 0;
                        commit(h);
                    } else
                        problem = h.reason;
                } else if (auto *set = profiles.find(jobProfile, real); set && set->get(h.id)) {
                    auto *target = set->get(h.id);
                    auto message =
                        changes(*target, h, task == monitor::Task::Packages, tray.includeUpdates);
                    // Renames and group edits can happen while a sample is in flight.
                    h.name = target->name;
                    h.groups = target->groups;
                    h.accepted = target->accepted;
                    h.policy = target->policy;
                    if (h.protection.observed != Protection::missing)
                        h.compareKernel();
                    *target = h;
                    haveCache = cacheDirty = true;
                    flushCache();
                    tray.sync(traySummary());
                    if (tray.enabled && !message.empty())
                        tray.balloon(L"COSMOS · " + profiles.label(jobProfile)->name + L" · " + h.name, message);
                }
            }
            discard = false;
            repaint();
        }
        if (!live || pairingNow)
            return;
        if (!client() && verifying) {
            runJob(draft, monitor::Task::Verify);
            return;
        }
        Tick current = wallNow();
        // Serialize manual checks with the existing worker. A queued request belongs to
        // the open detail panel. Once dispatched, the profile and host IDs own the reply.
        if (!client() && !queuedCheck.empty()) {
            if (auto *h = real.get(queuedHost); h && h->online() && !h->busy) {
                jobProfile = profiles.current.id;
                jobHost = h->id;
                activeCheck.swap(queuedCheck);
                h->busy = true;
                discard = false;
                cancel = std::make_shared<std::atomic_bool>(false);
                checkReply = std::async(std::launch::async, monitor::runCheck, *h, prefs, activeCheck, cancel);
                repaint();
                return;
            }
            queuedCheck.clear();
            toast(L"Server unavailable", true);
        }
        if (!client() && scanRequested) {
            if (auto *h = real.get(selected); h && !h->paused && h->online()) {
                runJob(*h, monitor::Task::Files);
                return;
            }
            scanRequested = false;
        }
        // Give service polls priority over extended-only and package checks.
        using monitor::Task;
        for (auto phase : {Task::Poll, Task::Extended, Task::Packages}) {
            auto start = [&](Fleet &servers, int owner) {
                for (auto &h : servers.hosts) {
                    auto which = monitor::scheduledTask(h, prefs, current);
                    if ((which == Task::Routine ? Task::Poll : which) != phase)
                        continue;
                    h.busy = true;
                    runJob(h, which, owner);
                    repaint();
                    return true;
                }
                return false;
            };
            if (localMonitored(profiles.current.id) && start(real, profiles.current.id))
                return;
            for (auto &p : profiles.others)
                if (p.label.background && start(p.servers, p.label.id))
                    return;
        }
    }
#ifdef _WIN32
    void browse() {
        ComPtr<IFileOpenDialog> d;
        if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&d))))
            return;
        d->SetOptions(FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST | FOS_DONTADDTORECENT);
        d->SetTitle(L"Choose the MSYS2 installation folder");
        ComPtr<IShellItem> item;
        PWSTR result = nullptr;
        if (SUCCEEDED(d->Show(window)) && SUCCEEDED(d->GetResult(&item)) &&
            SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &result))) {
            setInput(6, result);
            CoTaskMemFree(result);
            pathInfo.clear();
        }
    }
#endif
    void transferForm() {
        if (client())
            return;
        exporting = !real.hosts.empty();
        setOverlay(InventoryTransfer);
        setInput(9, L"~/servers.cosmosx");
    }
    void transferServers() {
        if (client() || capture)
            return;
        auto path = transfer::expand(trim(inputs[9].value));
        auto &password = inputs[10].value;
        if (path.empty())
            problem = L"Enter a full path or ~/filename ending in .cosmosx.";
        else if (password.empty() || (exporting && password.size() < 12))
            problem = L"Use a passphrase of at least 12 characters.";
        else if (exporting && password != inputs[11].value)
            problem = L"The passphrases do not match.";
        else if (exporting) {
            if (real.hosts.empty())
                problem = L"Add a server to this profile before exporting.";
            else if (!transfer::writeFile(path, transfer::seal(real, password)))
                problem = L"Choose a new file in a writable folder. Existing files are kept.";
            else {
                close();
                toast(L"Encrypted server list exported.");
            }
        } else {
            auto file = transfer::readFile(path);
            auto incoming = transfer::open(file, password);
            if (file.empty())
                problem = L"Cannot read this file. Check the path and permissions.";
            else if (incoming.hosts.empty())
                problem = L"Wrong passphrase or invalid server file.";
            else {
                Fleet candidate = real;
                int count = transfer::merge(candidate, incoming);
                auto options = optionsForSave();
                if (count < 0)
                    problem = L"Not enough room for these servers or groups. Nothing imported.";
                else if (count && (storage.blocked || !storage.save(options, demo, candidate)))
                    problem = L"Could not save the local profile. Nothing imported.";
                else {
                    real = std::move(candidate);
                    if (count)
                        storage.unsaved = false;
                    close();
                    toast(to_wstring(count) + L" imported paused   ·   " +
                          to_wstring(incoming.hosts.size() - count) + L" duplicates skipped");
                }
            }
        }
        repaint();
    }
    void checkPath(bool save) {
        if (client())
            return;
        proposed.root = trim(inputs[6].value);
        okPath = toolsReady(proposed);
#ifdef _WIN32
        pathInfo = okPath ? L"Found ssh.exe and the selected shell."
                          : L"Choose a local MSYS2 folder containing SSH and the selected shell.";
#else
        if (!localRoot(proposed.root))
            pathInfo = L"Enter the absolute path to the SSH executable.";
        else if (!executableFile(proposed.root))
            pathInfo = L"Choose an existing executable file for SSH.";
        else if (!okPath)
            pathInfo = L"The selected login shell is unavailable.";
        else
            pathInfo = L"SSH executable and login shell found. Test access when adding a server.";
#endif
        if (save && okPath) {
            if (live)
                abandon();
            prefs = proposed;
            persist();
            toast(L"Settings saved.");
        }
        repaint();
    }
    bool hot(RegionF r) const { return !blocking && inside(r, px, py); }
    void hit(RegionF r, Action a) {
        if (!blocking && !capture)
            hits.push_back({r, std::move(a)});
    }
    void avatar(int id, float x, float y, float size) {
        if (plain)
            icon(Server, x, y, size * .60f, body);
        else
            planet(id, x, y, size);
    }
    void invoke(int n) {
        if (n >= 0 && n < int(hits.size())) {
            auto action = hits[n].action;
            action();
            repaint();
        }
    }
    int locate(float x, float y) const {
        for (int i = int(hits.size()) - 1; i >= 0; i--)
            if (inside(hits[i].r, x, y))
                return i;
        return -1;
    }
    void action(float x, float y, float w, const wstring &label, Icon symbol, Action fn, int style = 0,
                float h = 38);
    void input(int i, float x, float y, float w, wstring hint, bool search = false);
    void packageLabel(const Package &p, float x, float y, float width);
    void sidebar();
    void header();
    void summary(float top);
    void list(float top);
    void settings();
    void hardwarePanel(const Host &h, float top, float bottom);
    void serverPanel(const Host &h, float top, float bottom);
    void securityFleet();
    void reportIdentity(const Host &h, RegionF area);
    void securityReport(const Host &h);
    void showDetails(int id, int key);
    void securityDetails();
    void profilePanel();
    void chooseProfile(int id);
    void saveProfile();
    void toggleBackground(int id);
    void removeProfile(int id);
    void activityChart(const Host &h, RegionF area);
    void trayOptions();
    void transferPanel();
    void dialog();
    void render();
#ifdef _WIN32
    // The first keystroke can arrive before the new dialog has painted.
    HWND editHandle(int index) {
        auto &in = inputs[index];
        if (!in.h && window) {
            in.h = CreateWindowExW(0, L"EDIT", in.value.c_str(), WS_CHILD | ES_AUTOHSCROLL | WS_TABSTOP |
                                   (index >= 10 ? ES_PASSWORD : 0), 0,
                                   0, 1, 1, window, (HMENU)(INT_PTR)(500 + index),
                                   GetModuleHandleW(nullptr), nullptr);
            if (in.h)
                SendMessageW(in.h, EM_SETLIMITTEXT, index == 5 ? 2000 : 512, 0);
        }
        return in.h;
    }
    void edit(int index) {
        if (auto hwnd = editHandle(index)) {
            ShowWindow(hwnd, SW_SHOWNOACTIVATE);
            SetFocus(hwnd);
            SendMessageW(hwnd, EM_SETSEL, 0, -1);
        }
    }
    void paint();
    void preview(const wchar_t *filename, int width = 1440, int height = 920);
    void key(WPARAM code);
#else
    void edit(int index) {
        editing = index;
        caret = inputs[index].value.size();
        anchor = 0;
        repaint();
    }
    void key(uint32_t symbol, bool control, bool shift, const wstring &characters);
    void preview(const wchar_t *filename, int width = 1440, int height = 920);
#endif
};
#include "sharing.hpp"
