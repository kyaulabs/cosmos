#pragma once
// Linux inventory is private to the current account. Credentials stay in the agent.
inline wstring directory() {
    auto config = getenv("XDG_CONFIG_HOME");
    auto home = getenv("HOME");
    if (config && *config == '/')
        return wide(config) + L"/cosmos";
    if (home && *home == '/')
        return wide(home) + L"/.config/cosmos";
    return {};
}
struct Store {
    int fd = -1;
    bool blocked = false, unsaved = false, inUse = false;
    wstring file;
    ~Store() {
        if (fd >= 0)
            close(fd);
    }
    bool open(const wstring &dir, Options &options, Fleet &demo, Fleet &real) {
        blocked = true;
        if (dir.empty() || dir[0] != L'/' || dir == L"/")
            return false;
        auto folder = utf8(dir);
        if (g_mkdir_with_parents(folder.c_str(), 0700) != 0)
            return false;
        fd = ::open(folder.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC | O_NOFOLLOW);
        struct stat info{};
        if (fd < 0 || fstat(fd, &info) || info.st_uid != geteuid() || (info.st_mode & 077))
            return false;
        if (flock(fd, LOCK_EX | LOCK_NB) < 0) {
            inUse = errno == EWOULDBLOCK;
            return false;
        }
        file = dir + L"/profile.cosmos";
        int in = openat(fd, "profile.cosmos", O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK);
        if (in < 0) {
            blocked = errno != ENOENT;
            return !blocked;
        }
        constexpr size_t prefix = sizeof(marker) - 1;
        if (fstat(in, &info) || !S_ISREG(info.st_mode) || info.st_uid != geteuid() ||
            (info.st_mode & 077) || info.st_size <= off_t(prefix) || info.st_size > off_t(maxBytes)) {
            close(in);
            return false;
        }
        vector<uint8_t> data(info.st_size);
        auto count = read(in, data.data(), data.size());
        close(in);
        if (count != info.st_size || memcmp(data.data(), marker, prefix))
            return false;
        Reader reader{{data.data() + prefix, data.size() - prefix}};
        blocked = !reader.decode(options, demo, real);
        return !blocked;
    }
    bool save(const Options &options, const Fleet &demo, const Fleet &real) const {
        if (blocked || fd < 0 || file.empty())
            return false;
        Writer writer;
        writer.bytes.assign(marker, marker + sizeof(marker) - 1);
        writer.encode(options, demo, real);
        auto &data = writer.bytes;
        struct stat info{};
        if (data.size() > maxBytes || fstat(fd, &info) || (info.st_mode & 077) || info.st_uid != geteuid())
            return false;
        constexpr auto temp = "profile.cosmos.tmp";
        if (unlinkat(fd, temp, 0) < 0 && errno != ENOENT)
            return false;
        int out = openat(fd, temp, O_CREAT | O_EXCL | O_WRONLY | O_CLOEXEC | O_NOFOLLOW, 0600);
        if (out < 0)
            return false;
        bool ok = write(out, data.data(), data.size()) == ssize_t(data.size()) && fsync(out) == 0;
        if (close(out) == 0 && ok && renameat(fd, temp, fd, "profile.cosmos") == 0)
            return fsync(fd) == 0;
        unlinkat(fd, temp, 0);
        return false;
    }
};
