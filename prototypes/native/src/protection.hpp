#pragma once
// Included in monitor. Fixed arguments only. Send counts and flags, never paths
// or configuration contents. Limit work even when /etc or systemd is slow.
constexpr auto protectionQuery =
    L"env LC_ALL=C timeout 6 sh -c 'set -f; "
    L"failed=$(systemctl show -p NFailedUnits --value) || failed=-1; "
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
    L"case $(timedatectl show -p NTPSynchronized --value) in yes) sync=1;; no) sync=0;; *) sync=-1;; esac; "
    L"set -- $(df --output=pcent /var/log); used=${2%\\%}; "
    L"echo COSMOS_PROTECTION ${failed:--1} $new $matched $armor $(active auditd) $sync ${used:--1}' 2>/dev/null";

inline Protection parseProtection(const vector<wstring> &lines, const Unit &firewall) {
    Protection result;
    if (firewall.good())
        result.values[Protection::Loader] = 1;
    else if (firewall.issue())
        result.values[Protection::Loader] = 0;
    for (const auto &line : lines) {
        if (!line.starts_with(L"COSMOS_PROTECTION "))
            continue;
        auto fields = split(line, L' ');
        if (fields.size() != Protection::Count)
            continue;
        for (int i = 0; i < Protection::Loader; ++i) {
            auto &s = fields[i + 1];
            if (s.size() > 7 || s.find_first_not_of(L"0123456789") != wstring::npos)
                continue;
            auto n = std::stoi(s);
            if (n <= Protection::maxValue[i])
                result.values[i] = n;
        }
        break;
    }
    return result;
}
