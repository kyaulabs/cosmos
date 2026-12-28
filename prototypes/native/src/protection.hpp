#pragma once
// Fixed read-only commands. Collect unit names and filenames without descriptions or file contents.
inline wstring routineQuery(int only = Protection::Count) {
    using P = Protection;
    wstring script = L"env LC_ALL=C timeout 3 sh -c 'set -f; failed=-1; sync=-1; used=-1; ";
    if (only == P::Count || only == P::Failed)
        script += L"failed=$(systemctl show -p NFailedUnits --value) || failed=-1; "
                  L"if [ x$failed != x0 ]; then systemctl list-units --failed --plain --full --no-legend --no-pager | "
                  L"while read -r unit rest; do printf COSMOS_UNIT=%s $unit; echo; done; fi; ";
    if (only == P::Count || only == P::Synced)
        script += L"case $(timedatectl show -p NTPSynchronized --value) in yes) sync=1;; no) sync=0;; *) sync=-1;; esac; ";
    if (only == P::Count || only == P::Logs)
        script += L"set -- $(df --output=pcent /var/log); used=${2%\\%}; ";
    return script + L"echo COSMOS_PROTECTION ${failed:--1} $sync ${used:--1}' 2>/dev/null";
}

// Match ID exactly, without sourcing host-supplied shell code.
constexpr auto debianCheck = LR"SH(tr -d "\"\047" </etc/os-release | grep -qx ID=debian)SH";

// Keep filenames NUL-delimited on fd 3. Only classify find's C-locale errors
// on stderr. Never return diagnostics or the names of inaccessible paths.
inline wstring pendingQuery(bool disks) {
    wstring root = disks ? L"/" : L"/etc";
    wstring search = disks ?
        L"timeout 20 find / "
        L"\\( -path /proc -o -path /sys -o -path /dev -o -path /run -o -fstype autofs "
        L"-o -fstype nfs -o -fstype nfs4 -o -fstype cifs -o -fstype fuse.sshfs \\) -prune -o " :
        L"timeout 3 find /etc ";
    return L"if " + wstring(debianCheck) +
           L"; then set -- -name \\*.dpkg-dist -o -name \\*.dpkg-old; else set -- -name \\*.pacnew; fi; "
           L"printf COSMOS_PATHS=; { { if test -r " + root + L" && test -x " + root + L"; then " +
           search + LR"SH(-type f \( "$@" \) -print0 2>&1 >&3; echo "rc=$?"; else echo inaccessible; fi; } |
awk "/^find: .*: Permission denied$/ {denied=1; next}
     /^rc=0$/ {ok=1; next}
     /^rc=1$/ {failed=1; next}
     {other=1}
     END {print (other ? 1 : denied && failed && !ok ? 13 : ok && !failed && !denied ? 0 : 1)}"
} 3>&1 | od -An -v -tx1 | tr -d [:space:]; echo; )SH";
}

inline const auto filesQuery =
    L"env LC_ALL=C sh -c 'set -f; " + pendingQuery(true) + L"' 2>/dev/null";

inline wstring extendedQuery(int only = Protection::Count) {
    using P = Protection;
    wstring script = L"env LC_ALL=C timeout 6 sh -c 'set -f; armor=-1; audit=-1; ";
    if (only == P::Count || only == P::Pacnew)
        script += pendingQuery(false);
    if (only == P::Count || only == P::Baseline)
        script += L"PATH=$PATH:/usr/sbin; for key in kernel.dmesg_restrict kernel.kptr_restrict fs.protected_regular fs.protected_fifos "
                  L"fs.suid_dumpable kernel.unprivileged_bpf_disabled net.ipv4.tcp_syncookies; do "
                  L"value=$(sysctl -n $key) || value=-1; echo COSMOS_SYSCTL=$key=$value; done; ";
    if (only == P::Count || only == P::Armor || only == P::Audit)
        script += L"active() { case $(systemctl is-active $1.service) in active) echo 1;; "
                  L"failed|inactive) echo 0;; *) echo -1;; esac; }; ";
    if (only == P::Count || only == P::Armor)
        script += L"case $(cat /sys/module/apparmor/parameters/enabled) in "
                  L"Y) armor=$(active apparmor);; N) armor=0;; esac; ";
    if (only == P::Count || only == P::Audit)
        script += L"audit=$(active auditd); ";
    return script + L"echo COSMOS_EXTENDED -1 -1 $armor $audit' 2>/dev/null";
}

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

inline bool pendingPaths(Protection &p, const wstring &hex) {
    if (hex.empty() || hex.size() % 2)
        return false;
    std::string bytes;
    bytes.reserve(hex.size() / 2);
    auto digit = [](wchar_t c) {
        return c >= L'0' && c <= L'9' ? int(c - L'0') : c >= L'a' && c <= L'f' ? int(c - L'a') + 10 : -1;
    };
    for (size_t i = 0; i < hex.size(); i += 2) {
        int hi = digit(hex[i]), lo = digit(hex[i + 1]);
        if (hi < 0 || lo < 0)
            return false;
        bytes.push_back(char(hi * 16 + lo));
    }
    vector<wstring> files;
    size_t start = 0;
    for (;;) {
        auto end = bytes.find('\0', start);
        if (end == std::string::npos)
            break;
        auto name = bytes.substr(start, end - start);
        start = end + 1;
        if (name.size() > 4096 || !name.starts_with("/") ||
            !(name.ends_with(".pacnew") || name.ends_with(".dpkg-dist") || name.ends_with(".dpkg-old")))
            return false;
#ifdef _WIN32
        int size = MultiByteToWideChar(CP_UTF8, 0, name.data(), int(name.size()), nullptr, 0);
        wstring path(size, 0);
        MultiByteToWideChar(CP_UTF8, 0, name.data(), int(name.size()), path.data(), size);
#else
        auto path = wide(name);
#endif
        for (auto &ch : path)
            if (ch < 32 || ch == 127)
                ch = L'�';
        if (files.size() < Protection::maxDetails)
            files.push_back(std::move(path));
        else
            p.filesPartial = true;
    }
    auto status = bytes.substr(start);
    if (status != "0\n" && status != "1\n" && status != "124\n" && status != "13\n")
        return false;
    p.filesRestricted = status == "13\n";
    p.filesPartial |= !p.filesRestricted && status != "0\n";
    std::sort(files.begin(), files.end());
    p.pendingFiles = std::move(files);
    p.values[Protection::Pacnew] = p.pendingFiles.empty() && p.filesPartial ? -1 : int(p.pendingFiles.size());
    return true;
}

inline bool parseExtended(Host &h, const vector<wstring> &lines, Tick current) {
    using P = Protection;
    h.securityAttempt = current;
    auto &p = h.protection;
    p.pendingFiles.clear();
    p.filesPartial = p.filesRestricted = false;
    p.observed = P::missing;
    if (!readChecks(p, lines, L"COSMOS_EXTENDED ", {P::Pacnew, P::Baseline, P::Armor, P::Audit}))
        return false;
    for (const auto &line : lines) {
        if (line.starts_with(L"COSMOS_PATHS="))
            pendingPaths(p, line.substr(13));
        if (!line.starts_with(L"COSMOS_SYSCTL="))
            continue;
        auto fields = split(line, L'=');
        if (fields.size() != 3 || fields[2].empty() || fields[2].size() > 6 || fields[2].find_first_not_of(L"0123456789") != wstring::npos)
            continue;
        for (size_t i = 0; i < P::keys.size(); ++i)
            if (fields[1] == P::keys[i])
                p.observed[i] = std::stoi(fields[2]);
    }
    if (p.observed != P::missing)
        h.compareKernel();
    return true;
}

inline void parseRoutine(Protection &p, const vector<wstring> &lines, const Unit &firewall) {
    using P = Protection;
    p.values[P::Loader] = firewall.good() ? 1 : firewall.issue() ? 0 : -1;
    p.failedUnits.clear();
    if (!readChecks(p, lines, L"COSMOS_PROTECTION ", {P::Failed, P::Synced, P::Logs}))
        return;
    for (const auto &line : lines) {
        if (!line.starts_with(L"COSMOS_UNIT=") || p.failedUnits.size() >= P::maxDetails)
            continue;
        auto name = line.substr(12);
        if (name.size() <= 255 && name.find(L'.') != wstring::npos && name.find_first_of(L" \t\r\n/") == wstring::npos)
            p.failedUnits.push_back(name);
    }
    std::sort(p.failedUnits.begin(), p.failedUnits.end());
}
