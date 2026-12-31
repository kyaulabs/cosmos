#pragma once
#include "profile.hpp"

namespace sharing {
// The authenticated transport carries only the selected profile. Never send
// Options, the SSH tool path, other inventories or machine-local preferences.
struct Snapshot {
    profile::Profiles::Label label;
    Fleet fleet;
    int seconds = 0, updateHours = 0, securityHours = 0;
};

constexpr uint32_t snapshotFormat = 0x43534e01;
constexpr uint32_t dotSnapshotFormat = snapshotFormat + 1;

inline bool validSnapshot(const profile::Profiles::Label &label, int seconds, int updates, int security) {
    auto has = [](const auto &allowed, int value) {
        return std::find(allowed.begin(), allowed.end(), value) != allowed.end();
    };
    return label.id > 0 && label.id < profile::maxId && profile::Profiles{}.available(label.name, 1) &&
           has(serviceIntervals, seconds) && has(updateIntervals, updates) && has(updateIntervals, security);
}

inline vector<uint8_t> snapshot(const Fleet &fleet, const profile::Profiles::Label &label,
                                const Prefs &prefs, Tick current) {
    if (!current || current >= 1000000000000000ULL || fleet.hosts.size() > profile::maxHosts ||
        !validSnapshot(label, prefs.seconds, prefs.updateHours, prefs.securityHours))
        return {};
    profile::Writer out;
    out.portable = true;
    bool dot = profile::hasDot(fleet);
    out.number(dot ? dotSnapshotFormat : snapshotFormat);
    out.number(uint32_t(current / 1000000000));
    out.number(uint32_t(current % 1000000000));
    out.number(label.id);
    out.string(label.name);
    out.number(label.background);
    out.number(prefs.seconds);
    out.number(prefs.updateHours);
    out.number(prefs.securityHours);
    out.fleet(fleet, true, true, true, true, dot);
    // Length-prefix the existing cache payload so clients can reuse its
    // validators and then restore transient UI state the disk cache omits.
    size_t offset = out.bytes.size();
    out.number(0);
    if (out.bytes.size() > profile::maxBytes || !profile::observations(out, fleet, current))
        return {};
    uint32_t size = uint32_t(out.bytes.size() - offset - sizeof(uint32_t));
    memcpy(out.bytes.data() + offset, &size, sizeof(size));
    for (const auto &h : fleet.hosts) {
        out.number(h.busy);
        out.string(h.reason);
        out.string(h.packageNote);
        out.string(h.aurWarning);
        if (out.bytes.size() > profile::maxBytes)
            return {};
    }
    return std::move(out.bytes);
}

inline bool readSnapshot(std::span<const uint8_t> bytes, Snapshot &out, Tick current) {
    if (!current || bytes.empty() || bytes.size() > profile::maxBytes)
        return false;
    profile::Reader in{bytes, true};
    try {
        bool dot = in.number(dotSnapshotFormat, snapshotFormat) == dotSnapshotFormat;
        Tick server = Tick(in.number(999999)) * 1000000000;
        server += in.number(999999999);
        Snapshot next;
        next.label = {in.number(profile::maxId, 1), in.string(32), in.flag()};
        next.seconds = in.number(serviceIntervals.back());
        next.updateHours = in.number(updateIntervals.back());
        next.securityHours = in.number(updateIntervals.back());
        if (!server || !validSnapshot(next.label, next.seconds, next.updateHours, next.securityHours))
            return false;
        next.fleet = in.fleet(6, dot);
        size_t size = in.number(profile::maxBytes, 1);
        if (size > in.bytes.size() ||
            !profile::restoreObservations(in.bytes.first(size), next.fleet, server, true))
            return false;
        in.bytes = in.bytes.subspan(size);
        // A server clock ahead of the viewer must not invalidate all samples.
        // Preserve elapsed ages and the original UTC labels in the SSH list.
        auto rebase = [&](Tick &stamp) {
            if (stamp) {
                Tick age = server - stamp;
                stamp = age < current ? current - age : 1;
            }
        };
        for (auto &h : next.fleet.hosts) {
            h.busy = in.flag();
            h.reason = in.string(512);
            h.packageNote = in.string(512);
            h.aurWarning = in.string(512);
            rebase(h.checked);
            rebase(h.lastGood);
            rebase(h.lastPackages);
            rebase(h.packageAttempt);
            rebase(h.securityAttempt);
            for (auto &item : h.checkTimes)
                rebase(item.second);
            for (auto &event : h.sshEvents)
                rebase(event.occurred);
        }
        if (!in.bytes.empty())
            return false;
        out = std::move(next);
        return true;
    } catch (profile::Invalid) {
        return false;
    }
}
} // namespace sharing
