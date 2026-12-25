#pragma once

// Every test owns a unique directory, never the signed-in user's COSMOS folder.
struct ScratchProfile {
    wstring dir;
    ScratchProfile() {
        wchar_t temp[MAX_PATH + 1]{}, id[40]{};
        DWORD n = GetTempPathW(MAX_PATH, temp);
        GUID guid{};
        assert(n && n < MAX_PATH && SUCCEEDED(CoCreateGuid(&guid)));
        assert(StringFromGUID2(guid, id, 40));
        dir = wstring(temp) + L"COSMOS-test-" + id;
        assert(CreateDirectoryW(dir.c_str(), nullptr));
    }
    ~ScratchProfile() {
        DeleteFileW((dir + L"\\profile.cosmos").c_str());
        DeleteFileW((dir + L"\\observations.cosmos").c_str());
        DeleteFileW((dir + L"\\profile.cosmos.window").c_str());
        assert(RemoveDirectoryW(dir.c_str()));
    }
};

inline vector<BYTE> contents(const wstring &file) {
    monitor::Handle in(CreateFileW(file.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                                   FILE_ATTRIBUTE_NORMAL, nullptr));
    assert(in.h != INVALID_HANDLE_VALUE);
    DWORD size = GetFileSize(in.h, nullptr), n = 0;
    assert(size && size <= profile::maxBytes);
    vector<BYTE> bytes(size);
    assert(ReadFile(in.h, bytes.data(), size, &n, nullptr) && n == size);
    return bytes;
}

inline void checkProfiles() {
    ScratchProfile scratch;
    {
        ScratchProfile session;
        Tick last;
        {
            App live;
            assert(live.openProfile(session.dir));
            live.changeMode();
            auto server = examples().hosts.front();
            server.id = 0;
            live.commit(server);
            auto sample = live.real.hosts.front();
            last = sample.lastPackages;
            std::promise<Host> poll;
            live.pending = poll.get_future();
            poll.set_value(sample);
            live.update();
        }
        App restart;
        assert(restart.openProfile(session.dir));
        auto &restored = restart.real.hosts.front();
        assert(restored.lastPackages == last && restored.online() && restored.packages.size() == 8);
        restart.update();
        assert(!restart.pending.valid());
    }
    App original;
    assert(original.openProfile(scratch.dir));
    wstring path = original.storage.file;
    assert(!fileExists(path) && !original.live && original.prefs.fish);
    original.prefs = {L"C:\\Example Tools\\MSYS2", false, 300};
    original.compact = original.plain = true;
    original.tray.includeUpdates = false;
    original.tray.enabled = false;
    original.changeMode();
    original.groupForm(false);
    original.groupDraft.icon = 7;
    original.setInput(1, L"Réplicas");
    original.saveGroup();
    int group = original.groupId;

    Host h;
    h.name = L"Profile fixture Ω";
    h.address = L"fixture.example.test";
    h.wireguard = L"2001:db8::42";
    h.port = L"2222";
    h.user = L"example";
    h.groups = {1, group};
    h.watch = {L"sshd", L"nginx"};
    h.art = 6;
    mockCheck(h, 2);
    h.reason = L"Transient collector data";
    original.commit(h); // Simulate a successful verification without starting a worker.
    int id = original.selected;
    original.togglePause(id);
    assert(!original.storage.unsaved);
    auto sealed = contents(path);
    assert(sealed.size() > sizeof(profile::marker) && sealed[sizeof(profile::marker) - 1] != 0);
    auto p = reinterpret_cast<const BYTE *>(h.address.data());
    assert(std::search(sealed.begin(), sealed.end(), p, p + h.address.size() * sizeof(wchar_t)) ==
           sealed.end());

    App restored;
    assert(restored.openProfile(scratch.dir));
    assert(restored.live && restored.plain && restored.compact && !restored.tray.includeUpdates &&
           !restored.tray.enabled && !restored.prefs.fish && restored.prefs.seconds == 300);
    assert(restored.prefs.root == original.prefs.root && restored.real.hosts.size() == 1);
    assert(restored.real.get(id) && restored.real.group(group));
    auto &host = *restored.real.get(id);
    assert(host.wireguard == h.wireguard && !host.viaWireguard);
    assert(host.name == h.name && host.address == h.address && host.user == h.user && host.port == h.port &&
           host.art == h.art && host.paused && host.groups == h.groups && host.watch == h.watch);
    assert(!host.checked && !host.busy && host.state == State::Pending && host.history.empty() &&
           host.os.empty() && host.reason.empty() && host.units.empty() && host.packages.empty());
    assert(restored.real.group(group)->name == L"Réplicas" && restored.real.group(group)->icon == 7);
    assert(restored.demo.hosts.size() == 8 && restored.demo.get(6)->state == State::Offline &&
           restored.demo.get(3)->issues() && !restored.demo.group(group));
    restored.update();
    assert(!restored.pending.valid() && contents(path) == sealed);
    bool refused = false;
    try {
        restored.preview(nullptr);
    } catch (profile::Invalid) {
        refused = true;
    }
    assert(refused);

    // A denied replace must leave the last complete profile intact.
    {
        monitor::Handle lock(CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                                         OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr));
        assert(lock.h != INVALID_HANDLE_VALUE);
        restored.togglePause(id);
        assert(restored.storage.unsaved && contents(path) == sealed && !fileExists(path + L".tmp"));
    }
    restored.persist();
    App resumed;
    assert(!restored.storage.unsaved && resumed.openProfile(scratch.dir));
    assert(!resumed.real.get(id)->paused && resumed.real.get(id)->state == State::Pending);
    resumed.real.removeGroup(group);
    resumed.changeMode();
    App demo;
    assert(demo.openProfile(scratch.dir) && !demo.live && !demo.real.group(group) &&
           !demo.real.get(id)->groups.contains(group));

    // Reject a malformed archive before applying even the first setting.
    profile::Options options;
    Fleet a, b;
    auto rejects = [&](const vector<BYTE> &bytes) {
        profile::Reader reader{bytes};
        assert(!reader.decode(options, a, b));
        assert(!options.live && a.hosts.empty() && b.hosts.empty());
    };
    profile::Writer writer;
    writer.encode({original.prefs, true}, original.demo, original.real);
    auto bytes = writer.bytes;
    bytes[0]++;
    rejects(bytes);
    bytes = writer.bytes;
    bytes.push_back(0);
    rejects(bytes);
    for (size_t length = 0; length < writer.bytes.size(); length += 157)
        rejects(vector<BYTE>(writer.bytes.begin(), writer.bytes.begin() + length));
    original.real.get(id)->groups.insert(77);
    profile::Writer bad;
    bad.encode({original.prefs, true}, original.demo, original.real);
    rejects(bad.bytes);

    {
        monitor::Handle out(CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, TRUNCATE_EXISTING,
                                        FILE_ATTRIBUTE_NORMAL, nullptr));
        DWORD n = 0;
        DWORD clipped = DWORD(sealed.size() / 2);
        assert(WriteFile(out.h, sealed.data(), clipped, &n, nullptr) && n == clipped);
    }
    auto damaged = contents(path);
    App recovery;
    assert(!recovery.openProfile(scratch.dir) && recovery.storage.blocked);
    assert(!recovery.live && recovery.real.hosts.empty());
    recovery.togglePause(1);
    assert(contents(path) == damaged);
    App isolated;
    assert(!isolated.openProfile(L"") && isolated.storage.blocked && isolated.storage.file.empty());
    puts("Profile restart, workspace isolation, encryption, failed replacement and corruption checks "
         "passed.");
}
