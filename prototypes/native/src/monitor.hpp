#pragma once
#include "model.hpp"
#include <atomic>
#include <future>
#include <memory>
#include <thread>

#ifndef _WIN32
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <spawn.h>
#include <sys/wait.h>
#endif
namespace monitor {
enum class Task { Verify, Poll, Packages, Routine, Extended, Files, Check, Idle };

// Poll combines both sets of checks in one login when their deadlines coincide.
// Zeroing checked queues a full refresh without changing the package deadline.
inline Task scheduledTask(const Host &h, const Prefs &prefs, Tick current) {
    if (h.paused || h.busy || (h.state == State::Access && h.checked))
        return Task::Idle;
    bool extended = prefs.securityDue(h.securityAttempt, current);
    if (prefs.servicesDue(h.checked, current))
        return !h.checked || extended ? Task::Poll : Task::Routine;
    if (!h.online())
        return Task::Idle;
    // A login edit clears the previous account's results. Wait for the next
    // service poll to establish a baseline without initiating a login on edit.
    if (extended && h.securityAttempt)
        return Task::Extended;
    return prefs.updatesDue(h.packageAttempt, current) ? Task::Packages : Task::Idle;
}
struct Result {
    unsigned long code = 0;
    wstring output, error;
    int ms = 0;
};
using Cancel = std::shared_ptr<std::atomic_bool>;

// Filter on the remote machine. Never send usernames, keys or complete log messages.
// A probe distinguishes an empty match set from an unreadable system journal.
constexpr auto journalQuery =
    L"env LC_ALL=C sh -c 'if journalctl --system -qn 1 --no-pager 2>/dev/null | grep -q .; then "
    L"echo COSMOS_JOURNAL; timeout 5 journalctl --system -q --since=-24h --utc --no-hostname "
    L"--no-pager -n 201 -o short-iso -u sshd.service -u ssh.service -u sshd@\\*.service -u ssh@\\*.service -g $1 2>&1; "
    L"echo COSMOS_JOURNAL_END=$?; fi' sh "
    L"'^(Failed.(password|publickey|keyboard-interactive|none|hostbased)|Invalid.user.|"
    L"error:.maximum.authentication.attempts.exceeded)' | "
    L"awk '/^COSMOS_JOURNAL/ {print $1;next} "
    L"{k=0; if ($3~/^Failed$/) k=1; if ($3~/^Invalid$/) k=2; if ($3~/^error:$/) k=3; "
    L"for (i=NF-2;i>=4;i--) if ($i~/^from$/ && $(i+1)~/^[a-fA-F0-9:.]+$/) break; "
    L"if (k && i>=4 && $1~/^[0-9T:+-]+$/) print $1,k,$(i+1); else print 0}'";

#include "protection.hpp"
#include "evidence.hpp"
#include "hardware.hpp"

inline wstring unitQuery(vector<wstring> names, bool debian = false) {
    // Debian's sshd.service alias can be absent when ssh.service is disabled.
    if (debian && std::erase(names, L"sshd") && std::find(names.begin(), names.end(), L"ssh") == names.end())
        names.push_back(L"ssh");
    wstring cmd = L"env LC_ALL=C systemctl show --timestamp=unix --no-pager -p Id -p LoadState -p ActiveState -p SubState"
                  L" -p NRestarts -p InactiveExitTimestamp"
                  L" -p Type -p RemainAfterExit -p Result -p ExecMainCode -p ExecMainStatus"
                  L" -p ExecMainStartTimestampMonotonic -p ExecMainExitTimestampMonotonic";
    for (auto &name : names)
        cmd += L" " + name + L".service";
    // systemd can print service-specific fields before Id. Keep each record together
    // and emit its identity first, before whitespace is removed by the line parser.
    cmd += LR"SH( | awk 'BEGIN {RS=""; FS="\n"} {for(i=1;i<=NF;i++) if($i~/^Id=/) {
        print $i; for(j=1;j<=NF;j++) if(i!=j) print $j; break
    }}')SH";
    // PID 1's restart events cover a loop even on the first poll. Return unit names only.
    cmd += L"; date +COSMOS_TIME=%s; env LC_ALL=C timeout 3 journalctl -q -b --system --no-pager"
           L" --since=-10min -n 4096 -o cat --output-fields=UNIT _PID=1"
           L" MESSAGE_ID=5eb03494b6584870a536b337290809b3";
    for (auto &name : names)
        cmd += L" UNIT=" + name + L".service";
    return cmd + L" 2>/dev/null | awk '/^[a-zA-Z0-9_@.-]+[.]service$/ && ++seen[$0]==3 {print \"COSMOS_LOOP=\" $0}'";
}

inline int baseIndex(const wstring &key) {
    for (int i = 0; i < Protection::Count; ++i)
        if (key == Protection::key(i))
            return i;
    return Protection::Count;
}
inline wstring startupName(const Host &h, const wstring &key) {
    if (!key.starts_with(L"startup/"))
        return {};
    auto name = key.substr(8);
    if (name.size() > 80 || !token(name, L"._-@"))
        return {};
    if (name == (h.policy.service.empty() ? L"sshd" : h.policy.service) ||
        std::find(h.watch.begin(), h.watch.end(), name) != h.watch.end())
        return name;
    return {};
}

// Never interpolate a finding key into shell code or fall back to a full poll.
inline wstring singleQuery(const Host &h, const wstring &key) {
    using P = Protection;
    if (key.empty())
        return {};
    int i = baseIndex(key);
    if (i == P::Loader)
        return unitQuery({L"nftables"});
    if (i < P::Count)
        return i == P::Failed || i >= P::Synced ? routineQuery(i) : extendedQuery(i);
    if (auto name = startupName(h, key); !name.empty())
        return unitQuery({name}, h.debian());
    if (key == L"hardware")
        return L"true" + query(hardwareScript, 4);
    if (key == L"journal")
        return journalQuery;
    if (key == L"services")
        return h.watch.empty() ? wstring{} : unitQuery(h.watch, h.debian());
    if (key == L"docker" || key == L"vm")
        return L"true" + query(key == L"docker" ? dockerScript : vmScript, 10);
    auto q = policyQuery(h.policy, key);
    return q.empty() ? q : L"true" + q;
}

// Construct the same argument vector on both systems. No user field is shell source.
inline vector<wstring> sshArguments(const Host &h, Task task, const wstring &key = {}) {
    vector<wstring> args{L"-nT"};
    if (task == Task::Poll || task == Task::Routine || task == Task::Extended)
        args.push_back(L"-vvv");
    for (auto option :
         {L"BatchMode=yes", L"StrictHostKeyChecking=yes", L"ConnectTimeout=5", L"ConnectionAttempts=1",
          L"ClearAllForwardings=yes", L"ForwardAgent=no", L"ForwardX11=no", L"PermitLocalCommand=no",
          L"UpdateHostKeys=no", L"ControlMaster=no", L"ControlPath=none", L"RemoteCommand=none"}) {
        args.push_back(L"-o");
        args.push_back(option);
    }
    if (!h.user.empty())
        args.insert(args.end(), {L"-l", h.user});
    if (!h.port.empty())
        args.insert(args.end(), {L"-p", h.port});
    // Retain the original Host match for user, port and identity settings.
    if (h.viaWireguard && !h.wireguard.empty())
        args.insert(args.end(), {L"-o", L"HostName=" + h.wireguard});
    args.insert(args.end(), {L"--", h.address});
    // Keep the marker on its own line even after a login message without a newline.
    wstring cmd = L"printf '\\nCOSMOS_START\\n'; ";
    if (task == Task::Check) {
        auto script = singleQuery(h, key);
        cmd += script.empty() ? L"false" : script;
    } else if (task == Task::Files) {
        cmd += filesQuery;
    } else if (task == Task::Extended) {
        cmd += extendedQuery();
    } else if (task == Task::Packages) {
        // Select on the server even when the first poll has not supplied a display name.
        // APT simulates upgrades with the existing indexes. New dependencies have no
        // bracketed installed version and are not updates to an installed package.
        cmd += L"env LC_ALL=C sh -c 'if " + wstring(debianCheck) + LR"SH(; then
    echo COSMOS_APT
    indexes=$(apt-get indextargets --format "\$(FILENAME)" "Created-By: Packages") || exit 1
    [ -n "$indexes" ] || exit 1
    set -f
    for index in $indexes; do
        [ -r "$index" ] && [ -s "$index" ] || exit 1
    done
    updates=$(apt-get --simulate --no-download --with-new-pkgs upgrade) || exit 1
    printf "%s\n" "$updates" | awk '\''$1=="Inst" && $3 !~ /^\(/ {
        if ($3 !~ /^\[.+\]$/ || $4 !~ /^\(.+/) exit 1
        sub(/\)$/, "", $4)
        print $2,substr($3,2,length($3)-2),"->",substr($4,2)
    }'\''
    exit $?
fi
)SH";
        // checkupdates refreshes a separate pacman database. Exit 2 means no repository upgrades.
        // The separator lets a failing helper leave the official results intact.
        auto helper = h.helper();
        if (helper.empty())
            cmd += L"checkupdates --nocolor'";
        else {
            cmd += L"checkupdates --nocolor || { rc=$?; [ $rc = 2 ] || exit $rc; }; echo COSMOS_AUR; ";
            cmd += L"printf \"\\nCOSMOS_AUR_BEGIN\\n\" >&2; ";
            cmd += helper == L"paru" ? L"paru -Qua --color never'" : L"yay -Qua --color never'";
        }
    } else {
        cmd += L"uname -s; uname -r; grep -E '^(ID|PRETTY_NAME)=' /etc/os-release";
        cmd += L"; sh -c 'if command -v paru >/dev/null; then echo COSMOS_HELPER=paru; "
               L"elif command -v yay >/dev/null; then echo COSMOS_HELPER=yay; "
               L"else echo COSMOS_HELPER=none; fi'";
        if (task == Task::Poll || task == Task::Routine) {
            auto names = h.watch;
            std::erase(names, L"nftables");
            names.insert(names.begin(), L"nftables");
            auto target = h.policy.service.empty() ? L"sshd" : h.policy.service;
            if (target.size() <= 80 && token(target, L"._-@") &&
                std::find(names.begin(), names.end(), target) == names.end())
                names.push_back(target);
            cmd += L"; " + unitQuery(names, h.debian()) + L"; ";
            cmd += routineQuery();
            cmd += query(hardwareScript, 4);
            if (task == Task::Poll) {
                cmd += L"; ";
                cmd += extendedQuery();
            }
            cmd += L"; ";
            cmd += journalQuery;
        }
    }
    if (task == Task::Poll || task == Task::Routine)
        cmd += query(inventoryScript, 10);
    if (task == Task::Poll || task == Task::Extended)
        cmd += policyQuery(h.policy);
    args.push_back(cmd);
    return args;
}
inline Tick timeoutFor(Task task) {
    if (task == Task::Files || task == Task::Check)
        return 35000;
    if (task == Task::Poll || task == Task::Packages)
        return 60000;
    return task == Task::Routine || task == Task::Extended ? 35000 : 15000;
}

#ifdef _WIN32
struct Handle {
    HANDLE h = nullptr;
    Handle() = default;
    explicit Handle(HANDLE val) : h(val) {}
    Handle(const Handle &) = delete;
    ~Handle() {
        if (h && h != INVALID_HANDLE_VALUE)
            CloseHandle(h);
    }
};
struct Pipe {
    Handle reader, writer;
    std::string data;
    bool create() {
        SECURITY_ATTRIBUTES security = {sizeof(security), nullptr, TRUE};
        return CreatePipe(&reader.h, &writer.h, &security, 0) &&
               SetHandleInformation(reader.h, HANDLE_FLAG_INHERIT, 0);
    }
    void closeWrite() {
        CloseHandle(writer.h);
        writer.h = nullptr;
    }
    bool drain() {
        DWORD remaining = 0, n = 0;
        char buf[8192];
        while (PeekNamedPipe(reader.h, nullptr, 0, nullptr, &remaining, nullptr) && remaining) {
            if (!ReadFile(reader.h, buf, min<DWORD>(remaining, sizeof(buf)), &n, nullptr) || !n)
                break;
            if (data.size() + n > 1024 * 1024)
                return false;
            data.append(buf, n);
        }
        return true;
    }
    wstring text() const {
        int size = MultiByteToWideChar(CP_UTF8, 0, data.data(), int(data.size()), nullptr, 0);
        wstring s(size, 0);
        if (size)
            MultiByteToWideChar(CP_UTF8, 0, data.data(), int(data.size()), s.data(), size);
        return s;
    }
};
inline wstring command(const Prefs &p, const Host &h, Task task, const wstring &key = {}) {
    wstring cmd = L"\"" + shellPath(p) + L"\" -lc ";
    cmd += p.fish ? L"\"exec /usr/bin/ssh $argv\" -- " : L"\"exec /usr/bin/ssh \\\"$@\\\"\" -- ";
    auto args = sshArguments(h, task, key);
    auto remote = args.back();
    args.pop_back();
    // MSYS2 can truncate a quoted Windows argument at 8,186 characters.
    // Split at existing spaces with room for the next token. OpenSSH rejoins
    // the command arguments with one space before sending the script.
    wstring quoted;
    size_t slashes = 0, start = 0;
    for (auto ch : remote) {
        if (ch == L' ' && !slashes && quoted.size() - start >= 4096) {
            quoted += L"\" \"";
            start = quoted.size();
            continue;
        }
        if (ch == L'"')
            quoted.append(slashes + 1, L'\\');
        quoted += ch;
        slashes = ch == L'\\' ? slashes + 1 : 0;
    }
    return cmd + join(args, L" ") + L" \"" + quoted + L"\"";
}
inline Result run(const Prefs &p, const Host &h, Task task, const Cancel &cancel, const wstring &key = {}) {
    Tick start = now();
    auto fail = [&](wstring why) { return Result{254, L"", why, int(now() - start)}; };
    Host validated = h;
    if (!validate(validated, Fleet{}).empty() || !toolsReady(p))
        return fail(L"Check MSYS2 settings and connection fields.");
    wstring args = command(p, validated, task, key);
    Pipe out, err;
    if (!out.create() || !err.create())
        return fail(L"Could not open SSH output pipes.");
    Handle job(CreateJobObjectW(nullptr, nullptr));
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits = {};
    limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    if (!job.h ||
        !SetInformationJobObject(job.h, JobObjectExtendedLimitInformation, &limits, sizeof(limits)))
        return fail(L"Unable to supervise the SSH process.");
    SECURITY_ATTRIBUTES security = {sizeof(security), nullptr, TRUE};
    Handle input(CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &security,
                             OPEN_EXISTING, 0, nullptr));
    STARTUPINFOW si = {sizeof(si)};
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdInput = input.h;
    si.hStdOutput = out.writer.h;
    si.hStdError = err.writer.h;
    PROCESS_INFORMATION pi = {};
    if (!CreateProcessW(shellPath(p).c_str(), args.data(), nullptr, nullptr, TRUE,
                        CREATE_NO_WINDOW | CREATE_SUSPENDED, nullptr, p.root.c_str(), &si, &pi))
        return fail(L"Failed to start the MSYS2 shell.");
    Handle process(pi.hProcess), thread(pi.hThread);
    out.closeWrite();
    err.closeWrite();
    if (!AssignProcessToJobObject(job.h, process.h) || ResumeThread(thread.h) == DWORD(-1)) {
        TerminateProcess(process.h, 1);
        return fail(L"Could not start supervised SSH.");
    }
    const Tick timeout = timeoutFor(task);
    for (;;) {
        if (cancel && *cancel)
            return fail(L"Check canceled.");
        if (now() - start >= timeout)
            return fail(L"Check timed out. Check the network and YubiKey.");
        if (!out.drain() || !err.drain())
            return fail(L"Output exceeded the 1 MiB limit.");
        if (WaitForSingleObject(process.h, 25) == WAIT_OBJECT_0)
            break;
    }
    if (!out.drain() || !err.drain())
        return fail(L"Output exceeded the 1 MiB limit.");
    DWORD code = 0;
    GetExitCodeProcess(process.h, &code);
    return {code, out.text(), err.text(), int(now() - start)};
}
#else
#include "wayland/process.hpp"
#endif
inline wstring diagnose(const Result &r, State &state) {
    wstring s;
    for (auto &line : split(lower(r.error), L'\n'))
        if (!line.starts_with(L"debug"))
            s += line + L"\n";
    state = State::Access;
    if (s.find(L"host key") != wstring::npos || s.find(L"identification has changed") != wstring::npos)
        return L"Verify the host key in your SSH client before retrying.";
    if (s.find(L"permission denied") != wstring::npos || s.find(L"signing failed") != wstring::npos)
        return L"SSH denied access. Check the user, agent and YubiKey.";
    if (s.find(L"could not resolve") != wstring::npos) {
        state = State::Error;
        return L"Could not resolve this SSH host or alias.";
    }
    if (s.find(L"connection refused") != wstring::npos)
        return L"The host refused the SSH connection.";
    if (r.code == 255 &&
        (s.find(L"timed out") != wstring::npos || s.find(L"unreachable") != wstring::npos ||
         s.find(L"no route") != wstring::npos)) {
        state = State::Offline;
        return L"SSH endpoint unreachable from this PC.";
    }
    state = State::Error;
    return r.code == 254 ? r.error : L"SSH check failed. Verify the login shell and SSH configuration.";
}
// nftables can load rules and exit normally without remaining active. A default
// Result=success alone is also possible before the first start of this boot.
inline Unit::Completion nftablesCompletion(std::map<wstring, wstring> &fields) {
    using C = Unit::Completion;
    auto &type = fields[L"Type"], &remain = fields[L"RemainAfterExit"], &result = fields[L"Result"];
    if (type.empty())
        return C::Unknown;
    if (type != L"oneshot" || remain == L"yes")
        return C::Standard;
    if (remain != L"no" || result.empty())
        return C::Unknown;
    if (result != L"success")
        return C::Failed;
    auto number = [](const wstring &s) -> int64_t {
        if (s.empty() || s.size() > 18 || s.find_first_not_of(L"0123456789") != wstring::npos)
            return -1;
        return std::wcstoll(s.c_str(), nullptr, 10);
    };
    auto start = number(fields[L"ExecMainStartTimestampMonotonic"]);
    auto end = number(fields[L"ExecMainExitTimestampMonotonic"]);
    if (start == 0 && end == 0)
        return C::Standard;
    auto code = number(fields[L"ExecMainCode"]), status = number(fields[L"ExecMainStatus"]);
    if (start <= 0 || end < start || code <= 0 || status < 0)
        return C::Unknown;
    // CLD_EXITED is 1 on Linux. Signal termination is never a successful load.
    return code == 1 && status == 0 ? C::Loaded : C::Failed;
}
// journalctl --utc -o short-iso can print the UTC offset with or without a colon.
inline Tick journalTimestamp(const wstring &s) {
    if (!(s.size() == 24 && s.ends_with(L"+0000")) && !(s.size() == 25 && s.ends_with(L"+00:00")))
        return 0;
    constexpr auto pattern = L"0000-00-00T00:00:00";
    for (size_t i = 0; pattern[i]; ++i)
        if (pattern[i] == L'0' ? (s[i] < L'0' || s[i] > L'9') : s[i] != pattern[i])
            return 0;
    using namespace std::chrono;
    auto part = [&](size_t i) { return int(s[i] - L'0') * 10 + int(s[i + 1] - L'0'); };
    year_month_day date{year{100 * part(0) + part(2)}, month{unsigned(part(5))}, day{unsigned(part(8))}};
    if (!date.ok() || date.year() < year{1970} || part(11) > 23 || part(14) > 59 || part(17) > 59)
        return 0;
    auto utc = sys_days{date} + hours{part(11)} + minutes{part(14)} + seconds{part(17)};
    return duration_cast<milliseconds>(utc.time_since_epoch()).count();
}
inline void parseJournal(Host &h, const vector<wstring> &lines) {
    h.journalAvailable = h.journalLimited = false;
    h.sshEvents.clear();
    auto start = std::find(lines.begin(), lines.end(), L"COSMOS_JOURNAL");
    if (start == lines.end())
        return;
    vector<SshEvent> events;
    for (auto it = start + 1; it != lines.end(); ++it) {
        if (*it == L"COSMOS_JOURNAL_END=0" || (*it == L"COSMOS_JOURNAL_END=1" && events.empty())) {
            h.journalAvailable = true;
            h.sshEvents = std::move(events);
            return;
        }
        auto fields = split(*it, L' ');
        Tick stamp = fields.size() == 3 ? journalTimestamp(fields[0]) : 0;
        if (!stamp || ipKey(fields[2]).empty() ||
            (fields[1] != L"1" && fields[1] != L"2" && fields[1] != L"3"))
            return;
        if (events.size() == 200) {
            h.journalLimited = true;
            continue;
        }
        auto kind = fields[1] == L"1" ? L"Failed login" : fields[1] == L"2" ? L"Invalid user" : L"Attempt limit";
        events.push_back({fields[0].substr(11, 8), kind, fields[2], stamp});
    }
}
inline std::map<wstring, Unit> readUnits(const Host &h, const vector<wstring> &lines, Tick previous, Tick current) {
    std::map<wstring, Unit> byName;
    std::map<wstring, Tick> starting;
    std::set<wstring> loops;
    Tick remoteTime = 0;
    std::map<wstring, wstring> nftables;
    Unit *u = nullptr;
    for (auto &l : lines) {
        auto pos = l.find(L'=');
        if (pos == wstring::npos)
            continue;
        auto key = l.substr(0, pos), v = l.substr(pos + 1);
        if (key == L"COSMOS_TIME" && digits(v))
            remoteTime = std::stoull(v);
        if (key == L"COSMOS_LOOP" && v.ends_with(L".service"))
            loops.insert(v.substr(0, v.size() - 8));
        if (key == L"Id" && v.ends_with(L".service")) {
            v.resize(v.size() - 8);
            u = &byName[v];
            u->name = v;
        }
        if (!u)
            continue;
        if (key == L"LoadState")
            u->load = v;
        if (key == L"ActiveState")
            u->active = v;
        if (key == L"SubState")
            u->sub = v;
        if (key == L"NRestarts" && v.size() <= 9 && digits(v))
            u->restarts = std::stoi(v);
        if (key == L"InactiveExitTimestamp" && v.starts_with(L"@") && digits(v.substr(1)))
            starting[u->name] = std::stoull(v.substr(1));
        if (u->name == L"nftables")
            nftables[key] = v;
    }
    // Keep the saved watch name while using systemd's canonical state and restart events.
    if (h.debian() && byName.contains(L"ssh")) {
        byName[L"sshd"] = byName.at(L"ssh");
        byName[L"sshd"].name = L"sshd";
        starting[L"sshd"] = starting[L"ssh"];
        if (loops.contains(L"ssh"))
            loops.insert(L"sshd");
    }
    for (auto &[name, unit] : byName) {
        if (unit.load != L"loaded" || (unit.active != L"active" && unit.active != L"activating"))
            continue;
        // A lifetime count alone cannot distinguish a loop from an old incident.
        bool repeated = loops.contains(name);
        if (previous && current >= previous && current - previous <= 600000 && unit.restarts >= 3)
            for (auto &old : h.units)
                if (h.sameUnit(old.name, name) && old.restarts >= 0 && unit.restarts - old.restarts >= 3)
                    repeated = true;
        auto since = starting[name];
        if (repeated)
            unit.startup = Unit::Startup::Loop;
        else if (unit.active == L"activating" && since && remoteTime >= since && remoteTime - since >= 180)
            unit.startup = Unit::Startup::Stalled;
    }
    auto &firewall = byName[L"nftables"];
    if (firewall.load == L"loaded" && firewall.active == L"inactive")
        firewall.completion = nftablesCompletion(nftables);
    return byName;
}

inline void startupEvidence(Host &h, const Unit &target) {
    auto &facts = h.evidence.facts;
    facts.erase(L"startupUnit");
    facts.erase(L"startupStatus");
    if (target.startup != Unit::Startup::Normal) {
        facts[L"startupUnit"] = target.name;
        facts[L"startupStatus"] = target.status();
    }
}

inline bool parse(Host &h, Task task, const Result &r) {
    auto lines = split(r.output, L'\n');
    auto mark = std::find(lines.begin(), lines.end(), L"COSMOS_START");
    bool ready = mark != lines.end();
    if (ready)
        lines.erase(lines.begin(), mark + 1);
    if (task == Task::Check)
        return false; // Scoped replies must go through applyCheck with their original finding key.
    if (task == Task::Files) {
        h.protection = {};
        if (ready && r.code == 0)
            for (const auto &line : lines)
                if (line.starts_with(L"COSMOS_PATHS=") && pendingPaths(h.protection, line.substr(13)))
                    return true;
        h.protection.filesPartial = true;
        return false;
    }
    if (task == Task::Extended) {
        if (!ready || r.code != 0)
            lines.clear();
        readEvidence(h, lines, false, true);
        return parseExtended(h, lines, wallNow());
    }
    if (task == Task::Packages) {
        h.packageAttempt = wallNow();
        // APT reports both empty and nonempty successful simulations with exit 0.
        bool apt = !lines.empty() && lines.front() == L"COSMOS_APT";
        if (apt) {
            if (!ready || r.code != 0) {
                h.packageNote = L"APT check unavailable. Check the server's package indexes.";
                return false;
            }
            lines.erase(lines.begin());
        }
        auto divider = apt ? lines.end() : std::find(lines.begin(), lines.end(), L"COSMOS_AUR");
        bool combined = divider != lines.end();
        if (!ready || r.code == 255 || r.code == 254 ||
            (!apt && !combined && (!h.helper().empty() || (r.code != 0 && r.code != 2)))) {
            h.packageNote = r.code == 127 ? L"Install pacman-contrib for checkupdates."
                                          : L"Package check unavailable. Retry later.";
            return false;
        }
        vector<Package> found;
        std::set<wstring> names;
        auto append = [&](auto first, auto end, bool aur) {
            for (; first != end; ++first) {
                auto a = split(*first, L' ');
                if (a.size() < 4 || a[2] != L"->")
                    return false;
                if (names.insert(a[0]).second)
                    found.push_back({a[0], a[1], a[3], aur});
            }
            return true;
        };
        if (!append(lines.begin(), divider, false) || (!apt && !combined && (found.empty() != (r.code == 2)))) {
            h.packageNote = L"Unexpected package output.";
            return false;
        }
        h.aurWarning.clear();
        if (combined) {
            size_t repos = found.size();
            // Some helpers return 1 for no upgrades. SSH may have printed a banner
            // on stderr, so require silence only after the helper boundary.
            bool empty = r.code == 1 && divider + 1 == lines.end() &&
                         r.error.ends_with(L"\nCOSMOS_AUR_BEGIN\n");
            if ((!empty && r.code != 0) || !append(divider + 1, lines.end(), true)) {
                found.resize(repos);
                h.aurWarning = L"AUR unavailable · " + h.helper();
            }
        }
        h.packages = std::move(found);
        h.packageNote.clear();
        h.lastPackages = h.packageAttempt;
        return true;
    }
    h.checked = wallNow();
    h.elapsed = r.ms;
    if (!ready || r.code == 255 || lines.size() < 2 || lines[0] != L"Linux") {
        h.reason = diagnose(r, h.state);
        if (ready && r.code == 0)
            h.reason = L"The SSH test did not return a Linux kernel.";
        h.sample();
        return false;
    }
    h.state = State::Online;
    Tick previous = h.servicesChecked();
    h.lastGood = h.checked;
    h.reason.clear();
    h.sample();
    h.os = L"Linux";
    h.kernel = lines[1];
    bool isDebian = false;
    for (auto &l : lines) {
        auto pos = l.find(L'=');
        if (pos == wstring::npos)
            continue;
        auto key = l.substr(0, pos), v = l.substr(pos + 1);
        if (key == L"ID")
            isDebian = v == L"debian" || v == L"\"debian\"" || v == L"'debian'";
        if (key == L"COSMOS_HELPER")
            h.detectedHelper = v == L"paru" || v == L"yay" ? v : L"";
        if (key == L"PRETTY_NAME") {
            if (v.size() > 1 && v.front() == L'"' && v.back() == L'"')
                v = v.substr(1, v.size() - 2);
            h.os = v;
        }
    }
    if (isDebian && !h.debian())
        h.os = L"Debian";
    if (h.debian())
        h.detectedHelper.clear();
    if (task == Task::Poll || task == Task::Routine) {
        session(h.evidence, r.error);
        readEvidence(h, lines, true, task == Task::Poll);
        parseJournal(h, lines);
        auto byName = readUnits(h, lines, previous, h.checked);
        startupEvidence(h, byName[h.policy.service.empty() ? L"sshd" : h.policy.service]);
        auto &firewall = byName[L"nftables"];
        std::erase_if(h.checkTimes, [](auto &entry) { return entry.first.starts_with(L"startup/"); });
        h.hardware = parseHardware(lines);
        parseRoutine(h.protection, lines, firewall);
        if (task == Task::Poll)
            parseExtended(h, lines, h.checked);
        h.units.clear();
        for (auto &n : h.watch) {
            auto &v = byName[n];
            v.name = n;
            h.units.push_back(v);
        }
        if (!h.watch.empty() && byName[h.watch.front()].load.empty())
            h.reason = L"Some service states are unavailable.";
    }
    return true;
}
#include "refresh.hpp"

inline bool unreachable(const Result &r) {
    // Only retry transport failures before a remote command starts. In
    // particular, never retry a failed host key, signing request or login.
    if (r.code != 255 || r.output.find(L"COSMOS_START") != wstring::npos)
        return false;
    auto lines = split(lower(r.error), L'\n');
    if (lines.empty())
        return false;
    while (!lines.empty() && lines.back().starts_with(L"debug"))
        lines.pop_back();
    if (lines.empty())
        return false;
    const auto &line = lines.back();
    if (line.starts_with(L"ssh: could not resolve hostname ") || line.starts_with(L"could not resolve hostname "))
        return true;
    for (auto reason : {L"connection timed out", L"no route to host", L"network is unreachable",
                        L"host is unreachable", L"connection refused", L"network is down"})
        if (line == reason || (line.starts_with(L"ssh: connect to host ") &&
                               line.ends_with(wstring(L": ") + reason)))
            return true;
    return false;
}

template <typename Attempt>
inline Result tryRoutes(Host &h, const Cancel &stop, Attempt attempt) {
    h.viaWireguard = false;
    auto r = attempt(h);
    if (!h.wireguard.empty() && unreachable(r) && !(stop && *stop)) {
        h.viaWireguard = true;
        r = attempt(h);
    }
    return r;
}

inline Result runCheck(Host h, Prefs prefs, const wstring &key, Cancel stop) {
    return tryRoutes(h, stop, [&](const Host &target) {
        return run(prefs, target, key == L"packages" ? Task::Packages : Task::Check, stop, key);
    });
}

template <typename Attempt>
inline Host collectRoutes(Host h, Task task, const Cancel &stop, Attempt attempt) {
    bool lastRoute = h.viaWireguard;
    auto r = tryRoutes(h, stop, attempt);
    // A fallback is still just one sample, one history entry and one alert.
    bool success = parse(h, task, r);
    if (!success && h.viaWireguard && task != Task::Extended) {
        auto &reason = task == Task::Packages ? h.packageNote : h.reason;
        reason = L"WireGuard: " + reason;
    }
    if (!success)
        h.viaWireguard = lastRoute;
    h.busy = false;
    return h;
}
inline Host collect(Host h, Prefs p, Task task, Cancel stop) {
    return collectRoutes(std::move(h), task, stop, [&](const Host &target) {
        return run(p, target, task, stop);
    });
}
} // namespace monitor
