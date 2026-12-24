#pragma once
// Included in monitor. Fixed arguments only. Send counts and flags, never paths
// or configuration contents. Limit work even when /etc or systemd is slow.
constexpr auto routineQuery =
    L"env LC_ALL=C timeout 3 sh -c 'set -f; "
    L"failed=$(systemctl show -p NFailedUnits --value) || failed=-1; "
    L"case $(timedatectl show -p NTPSynchronized --value) in yes) sync=1;; no) sync=0;; *) sync=-1;; esac; "
    L"set -- $(df --output=pcent /var/log); used=${2%\\%}; "
    L"echo COSMOS_PROTECTION ${failed:--1} $sync ${used:--1}' 2>/dev/null";

constexpr auto extendedQuery =
    L"env LC_ALL=C timeout 6 sh -c 'set -f; "
    L"files=$(timeout 2 find /etc -xdev -type f -name \\*.pacnew -readable -printf x); rc=$?; "
    L"new=-1; if [ $rc = 0 ] || { [ $rc = 1 ] && [ ${#files} -gt 0 ]; }; then new=${#files}; fi; "
    L"matched=0; for rule in kernel.dmesg_restrict=1 kernel.kptr_restrict=2 "
    L"fs.protected_regular=2 fs.protected_fifos=2 fs.suid_dumpable=0 "
    L"kernel.unprivileged_bpf_disabled=1 net.ipv4.tcp_syncookies=1; do "
    L"value=$(sysctl -n ${rule%=*}) || { matched=-1; break; }; "
    L"if [ x$value = x${rule#*=} ]; then matched=$((matched+1)); fi; done; "
    L"active() { case $(systemctl is-active $1.service) in active) echo 1;; "
    L"failed|inactive) echo 0;; *) echo -1;; esac; }; "
    L"armor=-1; case $(cat /sys/module/apparmor/parameters/enabled) in "
    L"Y) armor=$(active apparmor);; N) armor=0;; esac; "
    L"echo COSMOS_EXTENDED $new $matched $armor $(active auditd)' 2>/dev/null";

// Clear only the requested fields. A missing or malformed reply must not
// turn a previous success into a new passing result.
inline bool readChecks(Protection &p, const vector<wstring> &lines, const wstring &marker,
                       std::initializer_list<Protection::Key> keys) {
    for (auto key : keys)
        p.values[key] = -1;
    for (const auto &line : lines) {
        if (!line.starts_with(marker))
            continue;
        auto fields = split(line, L' ');
        if (fields.size() != keys.size() + 1)
            continue;
        size_t pos = 1;
        for (auto key : keys) {
            auto &s = fields[pos++];
            if (s.empty() || s.size() > 7 || s.find_first_not_of(L"0123456789") != wstring::npos)
                continue;
            auto n = std::stoi(s);
            if (n <= Protection::maxValue[key])
                p.values[key] = n;
        }
        return true;
    }
    return false;
}

inline bool parseExtended(Host &h, const vector<wstring> &lines, Tick current) {
    using P = Protection;
    h.securityAttempt = current;
    return readChecks(h.protection, lines, L"COSMOS_EXTENDED ", {P::Pacnew, P::Baseline, P::Armor, P::Audit});
}

inline void parseRoutine(Protection &p, const vector<wstring> &lines, const Unit &firewall) {
    using P = Protection;
    p.values[P::Loader] = firewall.good() ? 1 : firewall.issue() ? 0 : -1;
    readChecks(p, lines, L"COSMOS_PROTECTION ", {P::Failed, P::Synced, P::Logs});
}
