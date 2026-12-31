#pragma once
namespace security {
enum Verdict { All, Review, Unknown, Accepted, Passed };
constexpr const wchar_t *labels[] = {L"All", L"Review", L"Unverified", L"Accepted", L"Passed"};
constexpr Color colors[] = {body, gold, muted, purple, mint};
struct Finding {
    wstring key, title, observation, expected, source, note;
    Verdict status;
    Tick stamp;
    Icon symbol;
    int original = -1, item = -1;
    bool policy = false, failed = false;
    bool hostCheck() const { return item < 0 && key != L"ssh" && key != L"tls" && key != L"dot"; }
    Color tint() const { return failed ? pink : colors[status]; }
};
struct Assessment {
    vector<Finding> rows;
    std::array<int, 5> totals{};
    int boxes = 0, guests = 0;
    const Finding *find(const wstring &key) const {
        for (auto &r : rows)
            if (r.key == key)
                return &r;
        return nullptr;
    }
};
inline wstring memory(const Workload &item) {
    if (!monitor::digits(item.memory))
        return L"Unknown";
    auto n = std::stoull(item.memory);
    auto kib = item.vm ? n : n / 1024;
    if (!n)
        return item.vm ? L"Unknown" : L"Unset";
    if (kib && !(kib % 1048576))
        return to_wstring(kib / 1048576) + L" GiB";
    return to_wstring(kib / 1024) + L" MiB";
}
inline Verdict verdict(bool known, bool good) {
    return !known ? Unknown : good ? Passed : Review;
}
struct AideScan {
    wstring result = L"Unverified", reason = L"No completed check available", summary;
    Tick finished = 0, baseline = 0;
    int changes = -1;
    bool failed = false;
    std::array<wstring, 3> counts{};
    explicit AideScan(const Evidence &e) {
        auto db = e.get(L"aideDb");
        if (monitor::digits(db) && db.size() <= 11)
            baseline = std::stoull(db) * 1000;
        auto raw = e.get(L"aideRun");
        auto run = split(raw, L',');
        if (raw == L"running")
            reason = L"Check in progress";
        if (run.size() == 2 && run[0] == L"failure") {
            result = L"Check failed";
            reason = run[1];
            failed = true;
        }
        if (run.size() != 4 || join(run, L",") != raw || !monitor::digits(run[1]) ||
            !monitor::digits(run[2]) || run[2].size() > 3 || !monitor::digits(run[3]) || run[3].size() > 11)
            return;
        finished = std::stoull(run[3]) * 1000;
        if (!finished || run[1] == L"0")
            return;
        int code = std::stoi(run[2]);
        if (run[1] != L"1" || code > 7 || (run[0] != L"success" && run[0] != L"exit-code")) {
            failed = true;
            result = L"Check failed";
            reason = run[0] == L"exit-code" ? L"Exit " + run[2] : run[0];
            return;
        }
        if (!code && run[0] != L"success")
            return;
        if (!code && baseline > finished) {
            reason = L"Baseline changed since last scan";
            return;
        }
        changes = code;
        result = code ? L"Changes detected" : L"Verified";
        reason = L"Exit " + run[2];
        if (!code) {
            summary = L"No changes";
            return;
        }
        // The exit bits establish which categories changed, even after journal rotation.
        auto csv = e.get(L"aideCounts");
        auto values = split(csv, L',');
        bool valid = values.size() == 3 && join(values, L",") == csv;
        for (int i = 0; valid && i < 3; ++i)
            valid = monitor::digits(values[i]) && values[i].size() <= 10 &&
                    (std::stoull(values[i]) > 0) == bool(code & (1 << i));
        static constexpr const wchar_t *names[] = {L"added", L"removed", L"changed"};
        vector<wstring> items;
        for (int i = 0; i < 3; ++i) {
            bool present = code & (1 << i);
            counts[i] = valid ? values[i] : present ? L"Detected" : L"None";
            if (present)
                items.push_back((valid ? values[i] + L" " : L"") + names[i]);
        }
        summary = join(items, L" · ");
    }
};

inline Finding aideFinding(const Host &h) {
    auto &e = h.evidence;
    AideScan scan(e);
    auto timer = e.get(L"aide");
    bool stopped = timer == L"inactive" || timer == L"failed";
    auto status = scan.failed || scan.changes > 0 || stopped ? Review :
                  timer == L"active" && scan.changes == 0 ? Passed : Unknown;
    auto detail = scan.summary.empty() ? scan.reason : scan.summary;
    auto obs = scan.result + L" · " + detail;
    if (timer != L"active")
        obs = L"Timer " + timer + L" · " + scan.result;
    auto note = scan.failed ? L"Inspect the service journal. The integrity check could not complete." :
                scan.changes > 0 ? L"Compare the AIDE report with expected changes before updating the baseline." :
                stopped ? L"Check the timer schedule. Future scans may not run." :
                scan.changes < 0 ? L"A completed AIDE check is required to verify file integrity." :
                L"The last completed scan found no differences from the trusted baseline.";
    return {L"aide", L"AIDE integrity", obs, L"Active timer and a clean scan", e.get(L"timer"), note,
            status, h.securityAttempt, Shield, -1, -1, false, scan.failed};
}

struct Exchange {
    const wchar_t *key, *label, *title, *offer, *origin;
    wstring SecurityPolicy::*target;
    Icon icon;
    bool enabled(const Host &h) const {
        return !target || (!(h.policy.*target).empty() && (target != &SecurityPolicy::dot || h.canCheckDot()));
    }
};
inline constexpr Exchange exchanges[] = {
    {L"ssh", L"SSH", L"SSH key exchange", L"offer", nullptr, nullptr, Terminal},
    {L"tls", L"HTTPS", L"HTTPS key exchange", L"tlsOffer", L"origin", &SecurityPolicy::endpoint, Globe},
    {L"dot", L"DNS", L"DNS over TLS key exchange", L"dotOffer", L"dotOrigin", &SecurityPolicy::dot, Network}};

inline Assessment assess(const Host &h, const Prefs &prefs, Tick current) {
    Assessment a;
    auto &p = h.policy;
    auto &e = h.evidence;
    auto get = [&](const wstring &key) { return e.get(key); };
    auto add = [&](Finding r) {
        r.stamp = h.checkStamp(r.key, r.stamp);
        if (r.policy && r.status == Review) {
            auto it = p.exceptions.find(r.key);
            if (it != p.exceptions.end() && it->second == r.observation)
                r.status = Accepted;
        }
        ++a.totals[r.status];
        ++a.totals[All];
        a.rows.push_back(std::move(r));
    };
    for (auto &exchange : exchanges) {
        if (!exchange.enabled(h))
            continue;
        auto key = exchange.key;
        bool tls = exchange.target != nullptr;
        auto alg = get(key);
        bool known = !alg.empty() && (!tls || get(exchange.origin) == p.*exchange.target);
        bool pass = monitor::hybrid(alg, tls);
        bool classical = tls ? alg == L"X25519" || alg == L"X448" || alg.starts_with(L"secp") ||
                               alg.starts_with(L"P-") || alg.starts_with(L"ffdhe") || alg == L"DH"
                             : alg.starts_with(L"curve25519-") || alg.starts_with(L"ecdh-sha2-") ||
                               alg.starts_with(L"diffie-hellman-");
        auto v = verdict(known && (pass || classical), pass);
        add({key, exchange.title,
             known ? (pass ? L"Hybrid · " : classical ? L"Classical · " : L"Unknown · ") + alg : L"Awaiting a handshake",
             L"Prefer hybrid exchange. Allow classical fallback.",
             tls ? p.*exchange.target : L"OpenSSH · monitoring session",
             exchange.target == &SecurityPolicy::dot ?
                 L"OpenSSL checks the Unbound hostname and certificate from this server. This measures key exchange only. No DNS query is sent." :
             tls ? L"TLS is checked from this host. A proxy or load balancer may terminate the connection."
                 : L"Negotiation describes the session key exchange. Authentication is shown separately.",
             v, tls ? h.securityAttempt : h.lastGood, exchange.icon});
    }
    static constexpr Icon icons[] = {Pulse, FolderIcon, Chip, Shield, Server, Clock, Database, Shield};
    static constexpr const wchar_t *expected[] = {L"No failed units", L"No pending files", L"Saved kernel expectations",
        L"Kernel support and active service", L"Active audit daemon", L"Synchronized time", L"Less than 90% used",
        L"Successful nftables loader result"};
    static constexpr const wchar_t *sources[] = {L"systemd", L"Readable paths in /etc", L"sysctl", L"Kernel and systemd",
        L"auditd.service", L"timedatectl", L"Filesystem containing /var/log", L"nftables.service"};
    for (int i = 0; i < P::Count; ++i) {
        auto &q = h.protection;
        add({P::key(i), titles[i], result(q, i, true, h.debian()), expected[i], sources[i],
             i == P::Pacnew && h.debian() ? L".dpkg-dist is the package copy. .dpkg-old is the previous local file." :
             i == P::Loader ? L"The loader result cannot verify live rules." :
             i == P::Audit ? L"Service state does not verify audit rule coverage or loss counters." :
             L"Only observations available to the monitoring account are included.",
             verdict(q[i] >= 0, !q.review(i)), i == P::Failed || i >= P::Synced ? h.lastGood : h.securityAttempt,
             icons[i], i});
    }
    // Service startup and sandbox settings are independent. An accepted
    // isolation exception must never suppress a restart warning.
    auto startup = [&](const wstring &name, const wstring &status) {
        bool watched = std::any_of(h.watch.begin(), h.watch.end(), [&](const auto &unit) {
            return h.sameUnit(name, unit);
        });
        add({L"startup/" + name, L"Service startup", name + L" · " + status,
             L"Stable service startup", L"systemd · " + name + L".service",
             L"Review the service journal after 3 minutes starting or 3 automatic restarts in 10 minutes.",
             Review, watched ? h.servicesChecked() : h.lastGood, Server});
    };
    auto service = p.service.empty() ? L"sshd" : p.service;
    bool targetIssue = get(L"startupUnit") == service && !get(L"startupStatus").empty();
    if (targetIssue)
        startup(service, get(L"startupStatus"));
    bool sshReported = targetIssue && h.sameUnit(service, L"sshd");
    for (auto &u : h.units) {
        if (u.startup == Unit::Startup::Normal || (targetIssue && u.name == service))
            continue;
        if (h.sameUnit(u.name, L"sshd")) {
            if (sshReported)
                continue;
            sshReported = true;
        }
        startup(u.name, u.status());
    }
    if (!get(L"aide").empty())
        add(aideFinding(h));
    bool aurIssue = !h.debian() && !h.aurWarning.empty();
    bool fresh = !prefs.updatesDue(h.lastPackages, current) && h.packageNote.empty() && !aurIssue;
    add({L"packages", L"Package freshness", !h.lastPackages ? L"No successful check" :
         !h.packageNote.empty() ? L"Last check failed" : aurIssue ? L"AUR unavailable" :
         fresh ? L"Update check current" : L"Update check overdue", L"Successful check within " +
         to_wstring(prefs.updateHours) + L"h", L"Saved package results",
         h.debian() ? L"Last successful check against local APT indexes. Index age is not verified." :
                      L"Pending updates appear on the Updates page.",
         verdict(h.lastPackages != 0, fresh), h.lastPackages, Box});
    auto installed = get(L"kernel");
    auto runningKernel = get(L"runningKernel");
    if (runningKernel.empty() || h.lastGood > h.checkStamp(L"reboot", h.securityAttempt))
        runningKernel = h.kernel;
    bool requested = h.debian() && get(L"rebootRequired") == L"1";
    add({L"reboot", L"Pending reboot", requested ? L"An installed package requested a reboot" :
         installed.empty() ? L"Installed kernel unmatched" :
         installed == runningKernel ? L"Running kernel matches the installed release" : L"Installed · " + installed,
         L"Running · " + runningKernel, h.debian() ? L"uname, dpkg and /run/reboot-required" :
                                                    L"uname and matched Arch kernel package",
         h.debian() ? L"Compares the newest installed kernel of the same flavor. A package can also request a reboot." :
                      L"A difference can also mean that a different kernel was selected at boot.",
         requested ? Review : verdict(!installed.empty() && !runningKernel.empty(), installed == runningKernel),
         h.securityAttempt, Chip});
    auto policy = [&](wstring k, wstring title, wstring obs, wstring want, wstring src, Verdict v, Icon icon,
                      wstring note = L"Accept only the exact observation on this server. No host settings change.") {
        add({k, title, obs.empty() ? L"Evidence unavailable" : obs, want, src, note, v,
             h.securityAttempt, icon, -1, -1, true});
    };
    auto flags = split(get(L"tmp"), L',');
    auto has = [&](const wchar_t *v) { return std::find(flags.begin(), flags.end(), v) != flags.end(); };
    policy(L"tmp", L"Temporary storage", join(flags), p.noexec ? L"nodev, nosuid, noexec" : L"nodev, nosuid",
           L"findmnt · /tmp", verdict(!flags.empty(), has(L"nodev") && has(L"nosuid") &&
           (!p.noexec || has(L"noexec"))), FolderIcon);
    bool match = get(L"service") == service;
    auto mode = match ? get(L"aa") : L"";
    auto want = p.complain ? L"complain" : L"enforce";
    policy(L"aa", L"AppArmor coverage", mode.empty() ? L"" : service + L" · " + mode, want,
           L"Main process · AppArmor label", verdict(!mode.empty(), mode == want), Shield);
    auto unit = split(get(L"unit"), L',');
    bool valid = match && unit.size() == 2;
    policy(L"unit", L"Service isolation", valid ? service + L" · PrivateTmp " + unit[0] +
           L" · ProtectSystem " + unit[1] : L"", p.protect ? L"PrivateTmp + ProtectSystem" : L"PrivateTmp",
           L"systemd · " + service + L".service", verdict(valid, valid &&
           (unit[0] == L"yes" || unit[0] == L"disconnected") &&
           (!p.protect || unit[1] == L"yes" || unit[1] == L"full" || unit[1] == L"strict")), Server);
    auto dns = p.strictDns ? get(L"links") : get(L"dns");
    policy(L"dns", L"DNS policy", dns.empty() ? L"" : p.strictDns ? L"Per-link DNS over TLS · " + dns :
           L"System resolver configured", p.strictDns ? L"DNS over TLS on all links" : L"System default",
           p.strictDns ? L"resolvectl · per-link policy" : L"/etc/resolv.conf",
           verdict(!dns.empty(), !p.strictDns || dns == L"strict"), Globe,
           L"Resolver configuration alone cannot prove which upstream served a request.");
    auto pools = split(get(L"pools"), L',');
    if (!pools.empty()) {
        bool ok = pools.size() == 2 && monitor::digits(pools[0]) && monitor::digits(pools[1]);
        policy(L"pools", L"PHP-FPM pool users", ok ? pools[0] + L" visible pools · " + pools[1] + L" users" : L"",
               L"Distinct owners for visible pools", L"PHP-FPM worker metadata",
               verdict(ok, ok && pools[0] == pools[1]), Server, L"Only counts are retained. Hidden workers are excluded.");
    }
    for (bool disk : {false, true}) {
        if (!(disk ? p.disk : p.boot))
            continue;
        auto k = disk ? L"disk" : L"boot";
        auto v = get(k);
        policy(k, disk ? L"Root volume encryption" : L"Secure Boot", v == L"1" ? L"Enabled" : v == L"0" ?
               L"Not detected" : L"", L"Enabled", disk ? L"Root device chain" : L"UEFI SecureBoot variable",
               verdict(v == L"0" || v == L"1", v == L"1"), Padlock, disk ?
               L"Only local block devices are visible. Provider storage is outside this check." :
               L"Firmware state alone cannot verify the entire boot chain.");
    }
    for (bool vm : {false, true}) {
        auto k = vm ? L"vm" : L"docker";
        if (get(k).empty())
            add({k, vm ? L"Libvirt inventory" : L"Docker inventory", L"Inventory incomplete or unavailable",
                 L"Readable local inventory", vm ? L"virsh · read-only" : L"Docker · local socket",
                 L"The query may have timed out or the SSH account may lack access.", Unknown, h.lastGood, vm ? Server : Box});
    }
    int index = 0;
    for (auto &w : e.items) {
        ++(w.vm ? a.guests : a.boxes);
        bool required = w.required(p), running = w.state == L"running";
        bool socket = !w.vm && w.socket == L"yes", failed = !w.vm && w.health == L"unhealthy";
        bool issue = (required && !running) || socket || failed;
        bool known = w.vm ? !w.cpus.empty() && !w.memory.empty() : !w.socket.empty();
        wstring obs = socket ? L"Docker socket mounted" : failed ? L"Health check failed" :
                      required && !running ? L"Stopped · expected to run" : !known ? L"Metadata incomplete" :
                      running ? L"Running" : L"Stopped as expected";
        add({w.key(), (w.vm ? L"VM · " : L"Container · ") + w.name, obs, required ? L"Required" : L"On demand",
             w.vm ? L"libvirt · qemu:///system" : L"Docker · selected metadata",
             w.vm ? L"CPU and RAM show configured resources, including stopped guests." :
                    L"Review management socket mounts, health failures and unexpected stops.",
             issue ? Review : known ? Passed : Unknown, h.checkStamp(w.vm ? L"vm" : L"docker", h.lastGood),
             w.vm ? Server : Box, -1, index++});
    }
    std::stable_sort(a.rows.begin(), a.rows.end(), [](auto &l, auto &r) { return l.status < r.status; });
    return a;
}
} // namespace security
