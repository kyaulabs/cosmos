#pragma once
#include "../src/sync_snapshot.hpp"

static void checkSyncSnapshot() {
    constexpr Tick server = 1800000000000ULL, client = server - 90000;
    Prefs prefs;
    prefs.seconds = 900;
    prefs.updateHours = 3;
    prefs.securityHours = 12;
    prefs.root = L"private-tool-location";
    profile::Profiles::Label label{7, L"Étoile Δ", true};
    Fleet source;
    Host host;
    host.id = source.nextHost++;
    host.name = L"Lune";
    host.address = L"lune.example";
    host.wireguard = L"192.0.2.50";
    host.groups = {2, 3};
    host.watch = {L"sshd"};
    host.policy.endpoint = L"https://lune.example";
    host.policy.boot = true;
    host.accepted[1] = 1;
    host.state = State::Online;
    host.busy = true;
    host.checked = host.lastGood = server - 50;
    host.securityAttempt = server - 5000;
    host.lastPackages = server - 6000;
    host.packageAttempt = server - 1000;
    host.checkTimes[L"hardware"] = server;
    host.hardware.cpu = L"Synthetic CPU";
    host.evidence.facts[L"aideCounts"] = L"1,0,0";
    host.evidence.aideFiles = {{0, L"/etc/example/Δ.conf"}};
    host.units.push_back({L"sshd", L"loaded", L"active", L"running"});
    host.packages.push_back({L"test", L"1", L"2", true});
    host.aurWarning = L"AUR unavailable";
    host.journalAvailable = true;
    host.sshEvents.push_back({L"", L"Failed login", L"192.0.2.3", server - 2000});
    host.sshEvents.push_back({L"", L"Invalid user", L"192.0.2.4", server - 86400000});
    source.hosts.push_back(host);
    Host offline;
    offline.id = source.nextHost++;
    offline.name = L"Sol";
    offline.address = L"sol.example";
    offline.state = State::Offline;
    offline.reason = L"Unreachable";
    offline.packageNote = L"Package check unavailable.";
    source.hosts.push_back(offline);

    const auto bytes = sharing::snapshot(source, label, prefs, server);
    assert(!bytes.empty());
    std::string wire(bytes.begin(), bytes.end());
    assert(wire.find("private-tool-location") == std::string::npos);
    assert(wire.find(profile::encodeText(label.name)) != std::string::npos);
    sharing::Snapshot result;
    assert(sharing::readSnapshot(bytes, result, client));
    assert(result.label.name == label.name && result.label.id == label.id && result.label.background);
    assert(result.seconds == 900 && result.updateHours == 3 && result.securityHours == 12);
    assert(result.fleet.hosts.size() == 2);
    const auto &h = result.fleet.hosts.front();
    assert(h.online() && h.busy && h.policy == host.policy && h.accepted == host.accepted);
    assert(h.lastGood == client - 50 && h.checked == client - 50 && h.checkTimes.at(L"hardware") == client);
    assert(h.lastPackages == client - 6000 && h.packageAttempt == client - 1000 && h.securityAttempt == client - 5000);
    assert(h.sshEvents.size() == 1 && h.sshEvents.front().occurred == client - 2000);
    assert(h.hardware.cpu == host.hardware.cpu && h.evidence.facts == host.evidence.facts);
    assert(h.evidence.aideFiles == host.evidence.aideFiles);
    assert(h.units.size() == 1 && h.units.front().good() && h.packages.size() == 1 && h.packages.front().aur);
    assert(h.aurWarning == host.aurWarning && result.fleet.hosts.back().reason == offline.reason);
    assert(result.fleet.hosts.back().packageNote == offline.packageNote && !result.fleet.hosts.back().checked);

    // A bad frame must leave the last good snapshot intact.
    auto reject = [&](const vector<uint8_t> &bad) {
        assert(!sharing::readSnapshot(bad, result, client));
        assert(result.fleet.hosts.size() == 2 && result.label.id == label.id);
    };
    auto changed = bytes;
    changed[0] ^= 1;
    reject(changed);
    changed = bytes;
    changed.pop_back();
    reject(changed);
    changed = bytes;
    changed.push_back(0);
    reject(changed);
    // Changing only the observation's identity must not silently drop one host.
    changed = bytes;
    auto last = wire.rfind("lune.example");
    assert(last != std::string::npos && last != wire.find("lune.example"));
    changed[last] = 'x';
    reject(changed);
    auto &resolver = source.hosts.front();
    resolver.watch.push_back(L"unbound");
    resolver.policy.dot = L"ns1.example";
    resolver.evidence.facts[L"dotOrigin"] = resolver.policy.dot;
    resolver.evidence.facts[L"dot"] = L"X25519MLKEM768";
    auto dnsFrame = sharing::snapshot(source, label, prefs, server);
    assert(sharing::readSnapshot(dnsFrame, result, client));
    assert(result.fleet.hosts.front().policy == resolver.policy &&
           result.fleet.hosts.front().evidence.facts == resolver.evidence.facts);
    assert(sharing::readSnapshot(sharing::snapshot({}, label, prefs, server), result, server + 5000));
    assert(result.fleet.hosts.empty());
    prefs.updateHours = 2;
    assert(sharing::snapshot(source, label, prefs, server).empty());
    puts("Portable live snapshots, check ages, profile isolation and frame validation passed.");
}
