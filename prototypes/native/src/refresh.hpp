#pragma once
// Included in monitor. Parse on the current host after checking the profile and host IDs.
// No synthetic poll, history sample, route change or schedule reset for a single observation.
inline bool applyCheck(Host &h, const wstring &key, const Result &result) {
    using P = Protection;
    if (key == L"packages")
        return parse(h, Task::Packages, result);
    if (result.code || key.empty())
        return false;
    auto lines = split(result.output, L'\n');
    auto start = std::find(lines.begin(), lines.end(), L"COSMOS_START");
    if (start == lines.end())
        return false;
    lines.erase(lines.begin(), start + 1);
    Tick current = wallNow();
    int i = baseIndex(key);
    auto name = startupName(h, key);
    auto &p = h.protection;
    auto &e = h.evidence;
    Host sample;
    auto updateStartup = [&](const Unit &unit) {
        auto target = h.policy.service.empty() ? L"sshd" : h.policy.service;
        if (h.sameUnit(unit.name, target)) {
            auto selected = unit;
            selected.name = target;
            startupEvidence(h, selected);
        }
    };
    if (key == L"services") {
        if (h.watch.empty())
            return false;
        auto units = readUnits(h, lines, h.servicesChecked(), current);
        // Reject a partial reply before changing any displayed status or evidence.
        vector<Unit> watched;
        for (const auto &wanted : h.watch) {
            auto &unit = units[wanted];
            if (unit.load.empty() || unit.active.empty())
                return false;
            watched.push_back(std::move(unit));
        }
        h.units = std::move(watched);
        for (const auto &unit : h.units) {
            updateStartup(unit);
            if (unit.name == L"nftables") {
                p.values[P::Loader] = unit.good() ? 1 : unit.issue() ? 0 : -1;
                h.checkTimes[P::key(P::Loader)] = current;
            }
        }
    } else if (i == P::Loader || !name.empty()) {
        if (i == P::Loader)
            name = L"nftables";
        auto units = readUnits(h, lines, h.checkStamp(key, h.lastGood), current);
        auto &unit = units[name];
        if (unit.load.empty() || unit.active.empty())
            return false;
        if (i == P::Loader) {
            p.values[i] = unit.good() ? 1 : unit.issue() ? 0 : -1;
        } else {
            updateStartup(unit);
            for (auto &old : h.units)
                if (h.sameUnit(old.name, name)) {
                    auto label = old.name;
                    old = unit;
                    old.name = label;
                }
        }
    } else if (i < P::Count) {
        auto &fresh = sample.protection;
        if (i == P::Failed || i >= P::Synced)
            parseRoutine(fresh, lines, {});
        else {
            sample.accepted = h.accepted;
            if (!parseExtended(sample, lines, current))
                return false;
        }
        if (fresh[i] < 0 && !(i == P::Pacnew && fresh.filesPartial) &&
            !(i == P::Baseline && fresh.observed != P::missing))
            return false;
        p.values[i] = fresh[i];
        if (i == P::Failed)
            p.failedUnits = std::move(fresh.failedUnits);
        if (i == P::Pacnew) {
            p.pendingFiles = std::move(fresh.pendingFiles);
            p.filesPartial = fresh.filesPartial;
            p.filesRestricted = fresh.filesRestricted;
        }
        if (i == P::Baseline)
            p.observed = fresh.observed;
    } else if (key == L"journal") {
        parseJournal(sample, lines);
        if (!sample.journalAvailable)
            return false;
        h.sshEvents = std::move(sample.sshEvents);
        h.journalAvailable = true;
        h.journalLimited = sample.journalLimited;
    } else if (key == L"hardware") {
        bool complete = false;
        auto hw = parseHardware(lines, &complete);
        if (!complete)
            return false;
        h.hardware = std::move(hw);
        // Guest topology lives in evidence alongside the two independent inventories.
        readEvidence(sample, lines, true, false);
        for (auto k : {L"guest", L"sockets", L"coresPerSocket", L"threadsPerCore"}) {
            e.facts.erase(k);
            if (sample.evidence.facts.contains(k))
                e.facts[k] = sample.evidence.get(k);
        }
    } else if (key == L"docker" || key == L"vm") {
        bool vm = key == L"vm";
        readEvidence(sample, lines, true, false);
        auto state = sample.evidence.get(key);
        if (state.empty())
            return false;
        std::erase_if(e.items, [vm](auto &item) { return item.vm == vm; });
        for (auto &item : sample.evidence.items)
            if (item.vm == vm && state == L"ok")
                e.items.push_back(std::move(item));
        e.facts[key] = state;
    } else {
        // Copy only the selected check's fields, including removal of obsolete evidence.
        readEvidence(sample, lines, false, true);
        auto &fresh = sample.evidence;
        vector<wstring> keys;
        if (key == L"aide") {
            if (fresh.get(key).empty() &&
                std::find(lines.begin(), lines.end(), L"COSMOS_FACT=aide=absent") == lines.end())
                return false;
            keys = {key, L"timer", L"aideRun", L"aideCounts", L"aideDb", L"aideResult"};
            e.aideFiles = std::move(fresh.aideFiles);
        } else if (key == L"pools" &&
                   std::find(lines.begin(), lines.end(), L"COSMOS_FACT=pools=absent") != lines.end()) {
            keys = {key};
        } else if (key == L"reboot") {
            if (fresh.get(L"runningKernel").empty())
                return false;
            keys = {L"kernel", L"runningKernel", L"rebootRequired"};
        } else if (key == L"unit" || key == L"aa") {
            auto service = h.policy.service.empty() ? L"sshd" : h.policy.service;
            if (fresh.get(L"service") != service)
                return false;
            if (e.get(L"service") != service)
                e.facts.erase(key == L"unit" ? L"aa" : L"unit");
            keys = {key, L"service"};
        } else if (key == L"dns" || key == L"tmp" || key == L"pools" ||
                   (key == L"boot" && h.policy.boot) || (key == L"disk" && h.policy.disk)) {
            if (fresh.get(key).empty())
                return false;
            keys = {key};
            if (key == L"dns")
                keys.push_back(L"links");
        } else
            return false;
        for (auto &k : keys) {
            e.facts.erase(k);
            if (fresh.facts.contains(k))
                e.facts[k] = fresh.get(k);
        }
    }
    h.checkTimes[key] = current;
    return true;
}
