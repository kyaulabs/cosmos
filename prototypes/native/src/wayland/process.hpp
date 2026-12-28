#pragma once
// Included inside namespace monitor. Only the selected login shell and OpenSSH run.
struct Pipe {
    int fds[2]{-1, -1};
    std::string data;
    ~Pipe() {
        for (int fd : fds)
            if (fd >= 0)
                close(fd);
    }
    bool create() { return pipe2(fds, O_CLOEXEC) == 0 && fcntl(fds[0], F_SETFL, O_NONBLOCK) == 0; }
    void closeWrite() {
        close(fds[1]);
        fds[1] = -1;
    }
    bool drain() {
        char buffer[8192];
        while (fds[0] >= 0) {
            auto n = read(fds[0], buffer, sizeof(buffer));
            if (n == 0) {
                close(fds[0]);
                fds[0] = -1;
                break;
            }
            if (n < 0)
                return errno == EAGAIN || errno == EINTR;
            if (data.size() + size_t(n) > 1024 * 1024)
                return false;
            data.append(buffer, n);
        }
        return true;
    }
};
inline Result execute(vector<std::string> command, Tick timeout, const Cancel &cancel) {
    auto start = now();
    auto fail = [&](wstring why) { return Result{254, L"", why, int(now() - start)}; };
    vector<char *> argv;
    for (auto &word : command)
        argv.push_back(word.data());
    argv.push_back(nullptr);
    Pipe out, err;
    if (!out.create() || !err.create())
        return fail(L"Could not open SSH output pipes.");
    posix_spawn_file_actions_t actions;
    posix_spawnattr_t attr;
    if (posix_spawn_file_actions_init(&actions))
        return fail(L"Could not prepare SSH.");
    if (posix_spawnattr_init(&attr)) {
        posix_spawn_file_actions_destroy(&actions);
        return fail(L"Could not prepare SSH.");
    }
    pid_t pid = 0;
    bool failed = posix_spawnattr_setflags(&attr, POSIX_SPAWN_SETPGROUP) ||
                  posix_spawnattr_setpgroup(&attr, 0) ||
                  posix_spawn_file_actions_addopen(&actions, 0, "/dev/null", O_RDONLY, 0) ||
                  posix_spawn_file_actions_adddup2(&actions, out.fds[1], 1) ||
                  posix_spawn_file_actions_adddup2(&actions, err.fds[1], 2) ||
                  posix_spawn(&pid, argv.front(), &actions, &attr, argv.data(), environ);
    posix_spawnattr_destroy(&attr);
    posix_spawn_file_actions_destroy(&actions);
    if (failed)
        return fail(L"Could not start the login shell.");
    out.closeWrite();
    err.closeWrite();
    int status = 0;
    for (;;) {
        bool canceled = cancel && *cancel;
        bool expired = now() - start >= timeout;
        if (canceled || expired || !out.drain() || !err.drain()) {
            kill(-pid, SIGKILL);
            while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {
            }
            return fail(canceled  ? L"Check canceled."
                        : expired ? L"Check timed out. Check the network and YubiKey."
                                  : L"SSH output exceeded the 1 MiB limit or could not be read.");
        }
        auto result = waitpid(pid, &status, WNOHANG);
        if (result == pid)
            break;
        if (result < 0 && errno != EINTR)
            return fail(L"Could not wait for SSH.");
        pollfd fds[] = {{out.fds[0], POLLIN, 0}, {err.fds[0], POLLIN, 0}};
        poll(fds, 2, 25);
    }
    if (!out.drain() || !err.drain() || !WIFEXITED(status))
        return fail(L"SSH ended unexpectedly.");
    return {static_cast<unsigned long>(WEXITSTATUS(status)), wide(out.data), wide(err.data),
            int(now() - start)};
}
// Plasma may start COSMOS without the agent exported by an interactive terminal.
// Check *after* login initialization. Never replace a selected socket, start an agent,
// set IdentityAgent or copy keys. An absent gpgconf leaves the usual OpenSSH defaults.
inline vector<std::string> loginCommand(const Prefs &p, const std::string &gpgconf) {
    static constexpr auto fish = R"(if not set -q SSH_AUTH_SOCK; and test -x "$argv[1]"
    set -l agent ("$argv[1]" --list-dirs agent-ssh-socket 2>/dev/null)
    if test -S "$agent"
        set -gx SSH_AUTH_SOCK "$agent"
    end
end
exec $argv[2..])";
    static constexpr auto bash = R"(if [[ ! -v SSH_AUTH_SOCK && -x "$1" ]]; then
    if agent=$("$1" --list-dirs agent-ssh-socket 2>/dev/null) && [[ -S "$agent" ]]; then
        export SSH_AUTH_SOCK="$agent"
    fi
fi
shift
exec "$@")";
    return {utf8(shellPath(p)), "-lc", p.fish ? fish : bash, "--", gpgconf, utf8(p.root)};
}
inline Result run(const Prefs &p, Host h, Task task, const Cancel &cancel, const wstring &key = {}) {
    const Fleet empty;
    if (!validate(h, empty).empty() || !toolsReady(p))
        return {254, L"", L"Check the selected login shell, OpenSSH and connection fields."};
    // Forward the client filename as data, including any spaces and shell metacharacters.
    auto args = loginCommand(p, "/usr/bin/gpgconf");
    for (auto &word : sshArguments(h, task, key))
        args.push_back(utf8(word));
    return execute(std::move(args), timeoutFor(task), cancel);
}
