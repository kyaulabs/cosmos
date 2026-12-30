#pragma once
#include "../src/profile.hpp"

inline void checkRemoteProfiles() {
    using namespace sharing;
    profile::Options old;
    old.live = true;
    old.profiles.current = {1, L"Sync", true};
    old.profiles.others.push_back({{2, L"SYNC 2", true}, {}});
    old.profiles.next = 3;
    old.link.role = Role::Client;
    old.link.address = L"first.example";
    old.link.name = L"Viewer";
    old.link.pin = wstring(64, L'a');
    old.link.secret = wstring(64, L'b');
    auto encode = [](const profile::Options &o) {
        profile::Writer out;
        out.encode(o, {}, {});
        return std::move(out.bytes);
    };
    Fleet demo, local;
    profile::Options migrated;
    auto legacy = encode(old);
    assert(legacy.front() == 7 && profile::Reader{legacy}.decode(migrated, demo, local));
    assert(migrated.link == old.link && migrated.remotes.items.empty());
    assert(migrated.migrateClient() && !migrated.migrateClient());
    auto &remotes = migrated.remotes;
    assert(migrated.live && migrated.link == Config{} && remotes.next == 2 && remotes.selected == 1);
    assert(remotes.items.at(1).name == L"Sync 3" && remotes.items.at(1).link == old.link);
    assert(!migrated.profiles.current.background && !migrated.profiles.others.front().label.background);
    assert(!remotes.available(migrated.profiles, L"sync", 1));
    assert(!remotes.available(migrated.profiles, L"Sync 3"));
    assert(remotes.available(migrated.profiles, L"SYNC 3", 1));
    assert(!remotes.available(migrated.profiles, L"Demo"));

    auto other = old.link;
    other.address = L"second.example";
    other.port++;
    other.pin = wstring(64, L'c');
    other.secret = wstring(64, L'd');
    remotes.items.emplace(4, profile::Remote{L"Second", true, other});
    remotes.next = 5;
    auto bytes = encode(migrated);
    profile::Options result;
    assert(bytes.front() == 8 && profile::Reader{bytes}.decode(result, demo, local));
    assert(result.remotes == remotes && !result.migrateClient());
    bytes.pop_back();
    assert(!profile::Reader{bytes}.decode(result, demo, local) && result.remotes == remotes);

    auto invalid = migrated;
    invalid.remotes.selected = 2;
    assert(encode(invalid).empty());
    invalid = migrated;
    invalid.remotes.items.at(4).name = L"SYNC 3";
    assert(encode(invalid).empty());
    invalid = migrated;
    invalid.remotes.items.at(4).link.secret.clear();
    assert(encode(invalid).empty());
    invalid = migrated;
    invalid.link = old.link;
    assert(encode(invalid).empty());

    migrated.live = false;
    assert(encode(migrated).empty());
    remotes.selected = 0;
    bytes = encode(migrated);
    assert(profile::Reader{bytes}.decode(result, demo, local) && !result.live && result.remotes == remotes);
    migrated.live = true;
    migrated.link.role = Role::Server;
    migrated.link.address = L"127.0.0.1";
    migrated.link.identity = {1, 2, 3};
    migrated.link.devices.emplace(wstring(64, L'e'), L"Paired device");
    bytes = encode(migrated);
    assert(profile::Reader{bytes}.decode(result, demo, local));
    assert(result.link == migrated.link && result.remotes == remotes);
    remotes.selected = 4;
    assert(encode(migrated).empty());
    remotes = {};
    assert(encode(migrated).front() == 7);
    puts("Local and remote profile storage, client migration and selection guards passed.");
}
