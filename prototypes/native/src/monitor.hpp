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
enum class Task { Verify, Poll, Packages };
struct Result {
    unsigned long code = 0;
    wstring output, error;
    int ms = 0;
};
using Cancel = std::shared_ptr<std::atomic_bool>;

// Construct the same argument vector on both systems. No user field is shell source.
inline vector<wstring> sshArguments(const Host &h, Task task) {
    vector<wstring> args{L"-nT"};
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
    wstring cmd = L"echo COSMOS_START; ";
    if (task == Task::Packages)
        cmd += L"env LC_ALL=C checkupdates --nocolor";
    else {
        cmd += L"uname -s; uname -r; grep ^PRETTY_NAME= /etc/os-release";
        if (task == Task::Poll && !h.watch.empty()) {
            cmd +=
                L"; env LC_ALL=C systemctl show --no-pager -p Id -p LoadState -p ActiveState -p SubState";
            if (std::find(h.watch.begin(), h.watch.end(), L"nftables") != h.watch.end())
                cmd += L" -p Type -p RemainAfterExit -p Result -p ExecMainCode -p ExecMainStatus"
                       L" -p ExecMainStartTimestampMonotonic -p ExecMainExitTimestampMonotonic";
            for (auto &s : h.watch)
                cmd += L" " + s + L".service";
        }
    }
    args.push_back(cmd);
    return args;
}
inline Tick timeoutFor(Task task) {
    return task == Task::Packages ? 60000 : task == Task::Poll ? 20000 : 15000;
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
inline wstring command(const Prefs &p, const Host &h, Task task) {
    wstring cmd = L"\"" + shellPath(p) + L"\" -lc ";
    cmd += p.fish ? L"\"exec /usr/bin/ssh $argv\" -- " : L"\"exec /usr/bin/ssh \\\"$@\\\"\" -- ";
    auto args = sshArguments(h, task);
    auto remote = args.back();
    args.pop_back();
    return cmd + join(args, L" ") + L" \"" + remote + L"\"";
}
inline Result run(const Prefs &p, const Host &h, Task task, const Cancel &cancel) {
    Tick start = now();
    auto fail = [&](wstring why) { return Result{254, L"", why, int(now() - start)}; };
    Host validated = h;
    if (!validate(validated, Fleet{}).empty() || !toolsReady(p))
        return fail(L"Check MSYS2 settings and connection fields.");
    wstring args = command(p, validated, task);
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
    auto s = lower(r.error);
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
inline bool parse(Host &h, Task task, const Result &r) {
    auto lines = split(r.output, L'\n');
    auto mark = std::find(lines.begin(), lines.end(), L"COSMOS_START");
    bool ready = mark != lines.end();
    if (ready)
        lines.erase(lines.begin(), mark + 1);
    if (task == Task::Packages) {
        h.packageAttempt = now();
        vector<Package> found;
        if (!ready || (r.code != 0 && r.code != 2)) {
            h.packageNote = r.code == 127 ? L"Install pacman-contrib for checkupdates."
                                          : L"Package check unavailable. Retry later.";
            return false;
        }
        for (auto &line : lines) {
            auto a = split(line, L' ');
            if (a.size() < 4 || a[2] != L"->" || r.code != 0) {
                h.packageNote = L"Unexpected package output.";
                return false;
            }
            found.push_back({a[0], a[1], a[3]});
        }
        if (found.empty() && r.code != 2) {
            h.packageNote = L"No package result.";
            return false;
        }
        h.packages = std::move(found);
        h.packageNote.clear();
        h.lastPackages = now();
        return true;
    }
    h.checked = now();
    h.elapsed = r.ms;
    if (!ready || r.code == 255 || lines.size() < 2 || lines[0] != L"Linux") {
        h.reason = diagnose(r, h.state);
        if (ready && r.code == 0)
            h.reason = L"The SSH test did not return a Linux kernel.";
        h.sample();
        return false;
    }
    h.state = State::Online;
    h.lastGood = h.checked;
    h.reason.clear();
    h.sample();
    h.os = L"Linux";
    h.kernel = lines[1];
    std::map<wstring, Unit> byName;
    std::map<wstring, wstring> nftables;
    Unit *u = nullptr;
    for (auto &l : lines) {
        auto pos = l.find(L'=');
        if (pos == wstring::npos)
            continue;
        auto key = l.substr(0, pos), v = l.substr(pos + 1);
        if (key == L"PRETTY_NAME") {
            if (v.size() > 1 && v.front() == L'"' && v.back() == L'"')
                v = v.substr(1, v.size() - 2);
            h.os = v;
        }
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
        if (u->name == L"nftables")
            nftables[key] = v;
    }
    if (task == Task::Poll) {
        h.units.clear();
        for (auto &n : h.watch) {
            auto &v = byName[n];
            v.name = n;
            if (n == L"nftables" && v.load == L"loaded" && v.active == L"inactive")
                v.completion = nftablesCompletion(nftables);
            h.units.push_back(v);
        }
        if (!h.watch.empty() && byName[h.watch.front()].load.empty())
            h.reason = L"Some service states are unavailable.";
    }
    return true;
}
inline bool unreachable(const Result &r) {
    // Only retry transport failures before a remote command starts. In
    // particular, never retry a failed host key, signing request or login.
    if (r.code != 255 || r.output.find(L"COSMOS_START") != wstring::npos)
        return false;
    auto lines = split(lower(r.error), L'\n');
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
inline Host collectRoutes(Host h, Task task, const Cancel &stop, Attempt attempt) {
    bool lastRoute = h.viaWireguard;
    h.viaWireguard = false;
    auto r = attempt(h);
    if (!h.wireguard.empty() && unreachable(r) && !(stop && *stop)) {
        h.viaWireguard = true;
        r = attempt(h);
    }
    // A fallback is still just one sample, one history entry and one alert.
    bool success = parse(h, task, r);
    if (!success && h.viaWireguard) {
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
