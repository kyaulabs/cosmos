#pragma once
#include "credentials.hpp"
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
    bool blocked = false, unsaved = false, inUse = false, protectionFailed = false;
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
            (info.st_mode & 077) || info.st_size <= off_t(prefix) ||
            info.st_size > off_t(credentials::maxFile)) {
            close(in);
            return false;
        }
        vector<uint8_t> data(info.st_size);
        credentials::Wipe wipe{data};
        auto count = read(in, data.data(), data.size());
        close(in);
        if (count != info.st_size)
            return false;
        if (memcmp(data.data(), marker, prefix)) {
            vector<uint8_t> plain;
            credentials::Wipe clear{plain};
            protectionFailed = !credentials::unseal(data, plain);
            if (protectionFailed || !Reader{plain}.decode(options, demo, real))
                return false;
        } else {
            // Migrate a validated v1 file before applying its live settings.
            Options old;
            Fleet samples, servers;
            if (data.size() > maxBytes ||
                !Reader{{data.data() + prefix, data.size() - prefix}}.decode(old, samples, servers) ||
                !replace(old, samples, servers))
                return false;
            options = std::move(old);
            demo = std::move(samples);
            real = std::move(servers);
        }
        blocked = false;
        return true;
    }
    bool save(const Options &options, const Fleet &demo, const Fleet &real) {
        return !blocked && fd >= 0 && !file.empty() && replace(options, demo, real);
    }

  private:
    bool replace(const Options &options, const Fleet &demo, const Fleet &real) {
        Writer writer;
        credentials::Wipe wipe{writer.bytes};
        writer.encode(options, demo, real);
        struct stat info{};
        if (writer.bytes.size() > maxBytes || fstat(fd, &info) || (info.st_mode & 077) ||
            info.st_uid != geteuid())
            return false;
        vector<uint8_t> data;
        // Verify the round trip before replacing the only copy, especially
        // during migration or after a system credential service change.
        vector<uint8_t> verified;
        credentials::Wipe clear{verified};
        protectionFailed = !credentials::seal(writer.bytes, data) ||
                           !credentials::unseal(data, verified) || verified != writer.bytes;
        if (protectionFailed)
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
