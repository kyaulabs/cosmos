#pragma once
// Included inside profile. Observations are optional, encrypted separately from the
// inventory and never read by the portable transfer or offline preview paths.
constexpr uint32_t initialFormat = 0x434f5301, protectionFormat = initialFormat + 1,
                   intervalFormat = protectionFormat + 1, observationFormat = intervalFormat + 1,
                   evidenceFormat = observationFormat + 1, hardwareFormat = evidenceFormat + 1,
                   monitoringFormat = hardwareFormat + 1, checkTimesFormat = monitoringFormat + 1,
                   aideFilesFormat = checkTimesFormat + 1, catalogFormat = 0x434f5401;
constexpr int maxCheckTimes = 64, maxCheckKey = 88;

inline void writeHardware(Writer &out, const Hardware &hw) {
    auto capacity = [&](uint64_t n) {
        out.number(uint32_t(n / 1000000000));
        out.number(uint32_t(n % 1000000000));
    };
    out.string(hw.cpu);
    out.number(hw.sockets);
    out.number(hw.cores);
    out.number(hw.threads);
    capacity(hw.ram);
    capacity(hw.available);
    out.number(hw.memoryKnown);
    out.number(hw.complete);
    out.number(uint32_t(hw.disks.size()));
    for (auto size : hw.disks)
        capacity(size);
    out.number(uint32_t(hw.mounts.size()));
    for (const auto &m : hw.mounts) {
        out.string(m.path);
        out.string(m.type);
        capacity(m.space.total);
        capacity(m.space.used);
        capacity(m.space.available);
    }
}

inline bool observations(Writer &out, const Fleet &real, Tick current) {
    out.portable = true; // Compact UTF-8 strings, including on systems with 32-bit wchar_t.
    bool paths = std::any_of(real.hosts.begin(), real.hosts.end(), [](const Host &h) {
        return !h.evidence.aideFiles.empty();
    });
    out.number(paths ? aideFilesFormat : checkTimesFormat);
    out.number(uint32_t(real.hosts.size()));
    auto stamp = [&](Tick value) {
        out.number(uint32_t(value / 1000000000));
        out.number(uint32_t(value % 1000000000));
    };
    for (const auto &h : real.hosts) {
        out.number(h.id);
        out.string(h.address);
        out.string(h.user);
        out.string(h.port);
        out.string(h.wireguard);
        out.string(h.aurHelper);
        out.string(join(h.watch, L","));
        stamp(h.checked);
        stamp(h.lastGood);
        stamp(h.lastPackages);
        stamp(h.packageAttempt);
        stamp(h.securityAttempt);
        out.number(uint32_t(h.state));
        out.number(h.elapsed);
        out.number(h.viaWireguard);
        for (int value : h.protection.values)
            out.number(value + 1);
        out.string(h.os);
        out.string(h.kernel);
        out.string(h.detectedHelper);
        out.number(!h.packageNote.empty());
        out.number(!h.aurWarning.empty());
        out.number(uint32_t(h.history.size()));
        for (int sample : h.history)
            out.number(sample);
        out.number(uint32_t(h.units.size()));
        for (auto &unit : h.units) {
            out.string(unit.name);
            out.string(unit.load);
            out.string(unit.active);
            out.string(unit.sub);
            out.number(uint32_t(unit.completion));
        }
        out.number(uint32_t(h.packages.size()));
        for (auto &p : h.packages) {
            out.string(p.name);
            out.string(p.from);
            out.string(p.to);
            out.number(p.aur);
            if (out.bytes.size() > maxBytes)
                return false;
        }
        auto keep = [&](auto &e) { return e.occurred && !e.expired(current); };
        auto count = std::count_if(h.sshEvents.begin(), h.sshEvents.end(), keep);
        out.number(h.journalAvailable);
        out.number(h.journalLimited && count == 200);
        out.number(uint32_t(count));
        for (auto &e : h.sshEvents) {
            if (!keep(e))
                continue;
            stamp(e.occurred);
            out.number(e.kind == L"Failed login" ? 1 : e.kind == L"Invalid user" ? 2 : 3);
            out.string(e.address);
        }
        for (int value : h.protection.observed)
            out.number(value + 1);
        out.number(h.protection.filesPartial);
        for (auto list : {&h.protection.failedUnits, &h.protection.pendingFiles}) {
            out.number(uint32_t(list->size()));
            for (auto &item : *list)
                out.string(item);
        }
        out.number(uint32_t(h.evidence.facts.size()));
        for (auto &[key, value] : h.evidence.facts) {
            out.string(key);
            out.string(value);
        }
        out.number(uint32_t(h.evidence.items.size()));
        for (auto &w : h.evidence.items) {
            out.number(w.vm);
            for (auto v : {&w.name, &w.state, &w.health, &w.restart, &w.image, &w.user, &w.privileged,
                           &w.caps, &w.memory, &w.socket, &w.cpus, &w.autostart})
                out.string(*v);
        }
        writeHardware(out, h.hardware);
        out.number(h.protection.filesRestricted);
        for (auto &unit : h.units) {
            out.number(uint32_t(unit.startup));
            out.number(unit.restarts + 1);
        }
        if (h.checkTimes.size() > maxCheckTimes)
            return false;
        out.number(uint32_t(h.checkTimes.size()));
        for (auto &[key, when] : h.checkTimes) {
            if (key.empty() || key.size() > maxCheckKey || !when)
                return false;
            out.string(key);
            stamp(when);
        }
        if (paths) {
            if (h.evidence.aideFiles.size() > Protection::maxDetails)
                return false;
            out.number(uint32_t(h.evidence.aideFiles.size()));
            for (const auto &file : h.evidence.aideFiles) {
                if (!file.valid() || out.bytes.size() > maxBytes)
                    return false;
                out.number(file.kind);
                out.string(file.path);
            }
        }
        if (out.bytes.size() > maxBytes)
            return false;
    }
    return true;
}

inline bool restoreObservations(std::span<const uint8_t> bytes, Fleet &real, Tick current, bool strict = false) {
    Reader in{bytes, true};
    auto stamp = [&]() {
        Tick hi = in.number(999999);
        return hi * 1000000000 + in.number(999999999);
    };
    try {
        int version = in.number(aideFilesFormat, initialFormat);
        Fleet restored = real;
        std::set<int> seen;
        for (int i = in.number(maxHosts); i; --i) {
            int id = in.number(maxId, 1);
            if (!seen.insert(id).second)
                return false;
            auto *target = restored.get(id);
            auto address = in.string(253), user = in.string(64), port = in.string(5);
            auto tunnel = in.string(45), helper = in.string(4), watch = in.string(2048);
            // Never attach stale data to an edited destination or an imported replacement.
            bool matches = target && target->address == address && target->user == user &&
                           target->port == port && target->wireguard == tunnel &&
                           target->aurHelper == helper && join(target->watch, L",") == watch;
            Host h = matches ? *target : Host{};
            h.history.clear();
            h.units.clear();
            h.packages.clear();
            h.sshEvents.clear();
            h.reason.clear();
            h.packageNote.clear();
            h.aurWarning.clear();
            h.checked = stamp();
            h.lastGood = stamp();
            h.lastPackages = stamp();
            h.packageAttempt = stamp();
            // In v0.0.9 every successful poll collected the extended checks.
            h.securityAttempt = version >= int(intervalFormat) ? stamp() :
                                version == protectionFormat ? h.lastGood : 0;
            h.state = State(in.number(int(State::Error)));
            h.elapsed = in.number(86400000);
            h.viaWireguard = in.flag();
            h.protection = {};
            if (version >= int(protectionFormat))
                for (int k = 0; k < Protection::Count; ++k)
                    h.protection.values[k] = in.number(Protection::maxValue[k] + 1) - 1;
            h.os = in.string(1024);
            h.kernel = in.string(256);
            h.detectedHelper = in.string(4);
            if (in.flag())
                h.packageNote = L"Last package check failed.";
            if (in.flag())
                h.aurWarning = L"AUR unavailable";
            for (int j = in.number(36); j; --j)
                h.history.push_back(in.number(2));
            for (int j = in.number(24); j; --j)
                h.units.push_back({in.string(80), in.string(64), in.string(64), in.string(64),
                                   Unit::Completion(in.number(int(Unit::Completion::Unknown)))});
            for (int j = in.number(100000); j; --j)
                h.packages.push_back({in.string(1024), in.string(1024), in.string(1024), in.flag()});
            h.journalAvailable = in.flag();
            h.journalLimited = in.flag();
            for (int j = in.number(200); j; --j) {
                Tick when = stamp();
                int kind = in.number(3, 1);
                auto ip = in.string(45);
                if (!when || ipKey(ip).empty())
                    return false;
                auto two = [](Tick n) { return to_wstring(100 + n).substr(1); };
                auto time = two(when / 3600000 % 24) + L":" + two(when / 60000 % 60) + L":" + two(when / 1000 % 60);
                h.sshEvents.push_back({time, kind == 1 ? L"Failed login" : kind == 2 ? L"Invalid user" : L"Attempt limit",
                                       ip, when});
            }
            if (version >= int(observationFormat)) {
                for (auto &value : h.protection.observed)
                    value = in.number(1000000) - 1;
                if (h.protection.observed != Protection::missing)
                    h.compareKernel();
                h.protection.filesPartial = in.flag();
                for (int j = in.number(Protection::maxDetails); j; --j)
                    h.protection.failedUnits.push_back(in.string(255));
                for (int j = in.number(Protection::maxDetails); j; --j)
                    h.protection.pendingFiles.push_back(in.string(4096));
            }
            h.evidence = {};
            if (version >= int(evidenceFormat)) {
                for (int j = in.number(64); j; --j) {
                    auto k = in.string(32);
                    h.evidence.facts[k] = in.string(268);
                }
                for (int j = in.number(384); j; --j) {
                    Workload w;
                    w.vm = in.flag();
                    for (auto v : {&w.name, &w.state, &w.health, &w.restart, &w.image, &w.user, &w.privileged,
                                   &w.caps, &w.memory, &w.socket, &w.cpus, &w.autostart})
                        *v = in.string(256);
                    h.evidence.items.push_back(std::move(w));
                }
            }
            h.hardware = {};
            if (version >= int(hardwareFormat)) {
                auto &hw = h.hardware;
                hw.cpu = in.string(160);
                hw.sockets = in.number(9999999);
                hw.cores = in.number(9999999);
                hw.threads = in.number(9999999);
                hw.ram = stamp();
                hw.available = stamp();
                hw.memoryKnown = in.flag();
                hw.complete = in.flag();
                if (hw.memoryKnown && hw.available > hw.ram)
                    return false;
                for (int j = in.number(Hardware::maxMounts); j; --j)
                    hw.disks.push_back(stamp());
                for (int j = in.number(Hardware::maxMounts); j; --j) {
                    Mount m{in.string(512), in.string(40), {stamp(), stamp(), stamp()}};
                    if (!m.space.total || m.space.used + m.space.available > m.space.total)
                        return false;
                    hw.mounts.push_back(std::move(m));
                }
            }
            h.protection.filesRestricted = version >= int(monitoringFormat) && in.flag();
            if (version >= int(monitoringFormat))
                for (auto &unit : h.units) {
                    unit.startup = Unit::Startup(in.number(int(Unit::Startup::Loop)));
                    unit.restarts = in.number(1000000000) - 1;
                }
            h.checkTimes.clear();
            if (version >= int(checkTimesFormat))
                for (int j = in.number(maxCheckTimes); j; --j) {
                    auto key = in.string(maxCheckKey);
                    auto when = stamp();
                    if (key.empty() || !when || !h.checkTimes.emplace(key, when).second)
                        return false;
                    if (when > current)
                        matches = false;
                }
            if (version >= int(aideFilesFormat))
                for (int j = in.number(Protection::maxDetails); j; --j) {
                    AideFile file{in.number(2), in.string(4096)};
                    if (!file.valid())
                        return false;
                    h.evidence.aideFiles.push_back(std::move(file));
                }
            if (!matches || h.checked > current || h.lastGood > current ||
                h.securityAttempt > current || h.packageAttempt > current || h.lastPackages > current) {
                if (strict)
                    return false;
                continue;
            }
            h.expireEvents(current);
            h.busy = false;
            *target = std::move(h);
        }
        if (!in.bytes.empty() || (strict && seen.size() != real.hosts.size()))
            return false;
        real = std::move(restored);
        return true;
    } catch (Invalid) {
        return false;
    }
}

// Each profile owns a separate namespace, even for identical host IDs and aliases.
inline bool saveProfiles(Writer &out, const Fleet &real, const Profiles &sets, Tick current) {
    out.number(catalogFormat);
    out.number(uint32_t(sets.others.size() + 1));
    auto save = [&](int id, const Fleet &servers) {
        out.number(id);
        size_t offset = out.bytes.size();
        out.number(0);
        if (!observations(out, servers, current))
            return false;
        uint32_t size = uint32_t(out.bytes.size() - offset - sizeof(uint32_t));
        memcpy(out.bytes.data() + offset, &size, sizeof(size));
        return true;
    };
    if (!save(sets.current.id, real))
        return false;
    for (auto &p : sets.others)
        if (!save(p.label.id, p.servers))
            return false;
    return out.bytes.size() <= maxBytes;
}

inline bool restoreProfiles(std::span<const uint8_t> bytes, Fleet &real, Profiles &sets, Tick current) {
    Reader in{bytes};
    try {
        if (in.number(catalogFormat) != catalogFormat) {
            // A pre-profile cache always belongs to the original live fleet.
            auto *original = sets.find(1, real);
            return original && restoreObservations(bytes, *original, current);
        }
        Fleet active = real;
        Profiles copy = sets;
        std::set<int> seen;
        for (int n = in.number(Profiles::limit, 1); n; --n) {
            int id = in.number(maxId, 1);
            size_t length = in.number(maxBytes, 1);
            if (!seen.insert(id).second || length > in.bytes.size())
                return false;
            auto *fleet = copy.find(id, active);
            if (fleet && !restoreObservations(in.bytes.first(length), *fleet, current))
                return false;
            in.bytes = in.bytes.subspan(length);
        }
        if (!in.bytes.empty())
            return false;
        real = std::move(active);
        sets = std::move(copy);
        return true;
    } catch (Invalid) {
        return false;
    }
}
