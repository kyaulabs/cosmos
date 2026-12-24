#pragma once

static void checkTransfer() {
    Fleet source = examples(), destination;
    source.hosts.resize(2);
    source.hosts[0].name = L"Étoile Δ";
    source.hosts[0].wireguard = L"2001:db8::90";
    source.hosts[0].aurHelper = L"yay";
    source.hosts[0].policy.endpoint = L"https://service.example";
    source.hosts[0].accepted[1] = 1;
    source.hosts[0].groups = {5};
    source.groups.push_back({5, L"Edge", 3});
    source.groups.push_back({6, L"Unused", 4});
    source.nextGroup = 7;
    auto password = L"Synthetic sample Δ";
    auto bytes = transfer::seal(source, password);
    assert(!bytes.empty());
    assert(transfer::open(bytes, L"incorrect key").hosts.empty());
    auto changed = bytes;
    changed.back() ^= 1;
    assert(transfer::open(changed, password).hosts.empty());
    auto decoded = transfer::open(bytes, password);
    assert(decoded.hosts.size() == 2);
    const auto &h = decoded.hosts.front();
    assert(h.name == source.hosts.front().name && h.aurHelper == L"yay" && h.wireguard == L"2001:db8::90");
    assert(h.packages.empty() && h.sshEvents.empty() && !h.checked && h.history.empty());
    assert(h.policy == SecurityPolicy{} && h.evidence.facts.empty() && h.evidence.items.empty());
    assert(h.accepted == Protection::missing && h.protection.pendingFiles.empty());
    assert(!decoded.group(6));
    destination.hosts.push_back(source.hosts.back());
    destination.nextHost = 3;
    assert(transfer::merge(destination, decoded) == 1);
    assert(!destination.hosts[0].paused && destination.hosts[1].paused && destination.hosts.size() == 2);
    assert(destination.group(*destination.hosts[1].groups.begin())->name == L"Edge");
    assert(transfer::merge(destination, decoded) == 0 && destination.hosts.size() == 2);
    Fleet full;
    while (full.groups.size() < 8)
        full.groups.push_back({full.nextGroup++, L"Group " + to_wstring(full.groups.size()), 1});
    assert(transfer::merge(full, decoded) == -1 && full.hosts.empty());
    App transferApp;
    transferApp.transferForm();
    assert(transferApp.overlay == InventoryTransfer && !transferApp.exporting);
    transferApp.setInput(10, password);
    transferApp.close();
    assert(transferApp.inputs[10].value.empty());
    puts("Encrypted inventory, failed authentication, duplicates and paused imports passed.");
}
