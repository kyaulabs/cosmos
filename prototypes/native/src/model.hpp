#pragma once
#include <chrono>
#include <cstdint>
#include <cwchar>
#include <cwctype>
#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#include <sys/stat.h>
#include "wayland/strings.hpp"
#endif
#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <set>
#include <string>
#include <vector>

using std::max;
using std::min;
using std::to_wstring;
using std::vector;
using std::wstring;
using Color = unsigned;
using Tick = uint64_t;
inline Tick now() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}
// Monitoring times survive process restarts and reboots. UI and SSH timeouts use now().
inline Tick wallNow() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count();
}
inline wstring trim(const wstring &s) {
    auto a = s.find_first_not_of(L" \t\n\r");
    return a == wstring::npos ? L"" : s.substr(a, s.find_last_not_of(L" \t\n\r") - a + 1);
}
inline wstring lower(wstring s) {
#ifdef _WIN32
    if (!s.empty())
        CharLowerBuffW(s.data(), DWORD(s.size()));
#else
    for (auto &ch : s)
        ch = std::towlower(ch);
#endif
    return s;
}
inline vector<wstring> split(const wstring &s, wchar_t ch) {
    vector<wstring> parts;
    size_t i = 0;
    for (;;) {
        auto j = s.find(ch, i);
        auto part = trim(s.substr(i, j - i));
        if (!part.empty())
            parts.push_back(part);
        if (j == wstring::npos)
            break;
        i = j + 1;
    }
    return parts;
}
inline wstring join(const vector<wstring> &items, const wstring &sep = L", ") {
    wstring out;
    for (auto &s : items) {
        if (!out.empty())
            out += sep;
        out += s;
    }
    return out;
}
constexpr Color bg = 0x0c0e17, rail = 0x10121e, panel = 0x141723, border = 0x282c3d, field = 0x10131f,
                hover = 0x1d2132, white = 0xf2f4fc, body = 0xc7ccdc, muted = 0x979eb6, faint = 0x828aa5,
                purple = 0xaf9aff, cyan = 0x59cafa, mint = 0x51d7b0, pink = 0xff7f92, gold = 0xf7bd70;
enum Icon {
    None,
    Overview,
    Server,
    Pulse,
    Shield,
    Box,
    Home,
    Globe,
    Cube,
    Chip,
    Database,
    Cloud,
    Layers,
    FolderIcon,
    Settings,
    Plus,
    Refresh,
    Find,
    Filter,
    Down,
    Right,
    Left,
    Close,
    Check,
    CheckCircle,
    Warning,
    Edit,
    Trash,
    Terminal,
    Clock,
    Network,
    SpiralGate,
    Arch,
    Minus,
    Maximize,
    Restore,
    Wifi,
    Flask,
    Arrow,
    Pause,
    Play,
    Eye,
    Quantum,
    Padlock,
    Debian
};
constexpr Icon groupIcons[] = {Home, Globe, Cube, Chip, Database, Cloud, Layers, FolderIcon};
constexpr Color groupColors[] = {cyan, purple, 0x69debe, 0xf4b67a, 0xff92bb, 0x81a2ff, 0xe597ff, 0xc8c988};
struct Group {
    int id;
    wstring name;
    int icon;
};
struct Unit {
    wstring name, load, active, sub;
    enum class Completion { Standard, Loaded, Failed, Unknown };
    Completion completion = Completion::Standard;
    enum class Startup { Normal, Stalled, Loop };
    Startup startup = Startup::Normal;
    int restarts = -1;
    wstring detail() const {
        if (startup == Startup::Loop)
            return L"3+ restarts in 10m";
        if (startup == Startup::Stalled)
            return L"Starting for 3m+";
        return completion == Completion::Loaded ? L"exit 0" : sub;
    }
    bool good() const {
        return load == L"loaded" && startup == Startup::Normal &&
               (active == L"active" || completion == Completion::Loaded);
    }
    bool issue() const {
        return load == L"loaded" && (startup != Startup::Normal || active == L"failed" ||
                                     completion == Completion::Failed ||
                                     (active == L"inactive" && completion == Completion::Standard));
    }
    wstring status() const {
        if (load == L"not-found")
            return L"Not installed";
        if (load.empty())
            return L"Unknown";
        if (load != L"loaded")
            return load;
        if (startup == Startup::Loop)
            return L"Restart loop";
        if (startup == Startup::Stalled)
            return L"Stuck starting";
        if (completion == Completion::Loaded)
            return L"Loaded";
        if (completion == Completion::Failed)
            return L"Failed";
        if (completion == Completion::Unknown || active.empty())
            return L"Unknown";
        if (active == L"active")
            return sub == L"running" ? L"Running" : L"Active";
        if (active == L"inactive")
            return L"Inactive";
        if (active == L"failed")
            return L"Failed";
        return active;
    }
};
struct Package {
    wstring name, from, to;
    bool aur = false;
};
enum class State { Pending, Online, Offline, Access, Error };
// A derived group never consumes one of the eight user group slots.
constexpr int wireguardGroup = -1, localGroup = 1;
constexpr Color wireguardColor = 0xbaa2ff, unreachableAddress = 0x787c89;
struct SshEvent {
    wstring time, kind, address;
    Tick occurred = 0;
    bool expired(Tick current) const {
        return occurred && (occurred > current || current - occurred >= 86400000ULL);
    }
};
// Numeric values and filenames stay in the encrypted local cache. -1 means unavailable.
struct Protection {
    static constexpr std::array<const wchar_t *, 7> keys{
        L"kernel.dmesg_restrict", L"kernel.kptr_restrict", L"fs.protected_regular",
        L"fs.protected_fifos", L"fs.suid_dumpable", L"kernel.unprivileged_bpf_disabled", L"net.ipv4.tcp_syncookies"};
    using Kernel = std::array<int, keys.size()>;
    static constexpr Kernel defaults{1, 2, 2, 2, 0, 1, 1};
    static constexpr Kernel missing{-1, -1, -1, -1, -1, -1, -1};
    Kernel observed = missing;
    vector<wstring> failedUnits, pendingFiles;
    bool filesPartial = false, filesRestricted = false;
    static constexpr size_t maxDetails = 8192;
    enum Key { Failed, Pacnew, Baseline, Armor, Audit, Synced, Logs, Loader, Count };
    static wstring key(int index) { return L"base" + to_wstring(index); }
    std::array<int, Count> values{-1, -1, -1, -1, -1, -1, -1, -1};
    static constexpr std::array<int, Count> maxValue{1000000, 1000000, 7, 1, 1, 1, 100, 1};
    int operator[](int i) const { return values[i]; }
    bool review(int i) const {
        int n = values[i];
        if (n < 0)
            return false;
        if (i == Failed || i == Pacnew)
            return n > 0;
        if (i == Baseline)
            return n < 7;
        if (i == Logs)
            return n >= 90;
        return n == 0;
    }
    int attention() const {
        int count = 0;
        for (int i = 0; i < Count; ++i)
            count += review(i);
        return count;
    }
    int unknown() const { return int(std::count(values.begin(), values.end(), -1)); }
};
struct SecurityPolicy {
    wstring endpoint, service, dot;
    bool boot = false, disk = false, noexec = false, complain = false, protect = false, strictDns = false;
    std::map<wstring, wstring> exceptions;
    std::map<wstring, bool> required;
    bool operator==(const SecurityPolicy &) const = default;
};
struct Workload {
    // Names identify expectations across repeat samples and container replacements.
    bool vm = false;
    wstring name, state, health, restart, image, user, privileged, caps, memory, socket, cpus, autostart;
    wstring key() const { return (vm ? L"vm/" : L"docker/") + name; }
    bool required(const SecurityPolicy &policy) const {
        auto it = policy.required.find(key());
        if (it != policy.required.end())
            return it->second;
        return vm ? autostart == L"yes" : restart != L"no";
    }
};
struct AideFile {
    int kind; // Added, removed, changed in AIDE exit-bit order.
    wstring path;
    bool valid() const {
        return kind >= 0 && kind < 3 && path.starts_with(L"/") && path.size() <= 4096 &&
               std::none_of(path.begin(), path.end(), [](wchar_t c) { return c < 32 || c == 127; });
    }
    bool operator==(const AideFile &) const = default;
};
struct Evidence {
    std::map<wstring, wstring> facts;
    vector<Workload> items;
    vector<AideFile> aideFiles;
    wstring get(const wstring &key) const {
        auto it = facts.find(key);
        return it == facts.end() ? L"" : it->second;
    }
};
struct DiskSpace {
    uint64_t total = 0, used = 0, available = 0; // KiB, with filesystem reserves excluded from available.
    int percent() const {
        return used ? int(std::ceil(100.0 * used / (used + available))) : 0;
    }
};
struct Mount {
    wstring path, type;
    DiskSpace space;
};
struct Hardware {
    static constexpr int maxMounts = 128;
    wstring cpu;
    int sockets = 0, cores = 0, threads = 0;
    uint64_t ram = 0, available = 0;
    bool memoryKnown = false, complete = false;
    vector<uint64_t> disks; // Whole block devices in KiB, separate from mounted capacity.
    uint64_t diskSize() const {
        uint64_t sum = 0;
        for (auto n : disks)
            sum += n;
        return sum;
    }
    vector<Mount> mounts;
    DiskSpace storage() const {
        DiskSpace sum;
        if (complete)
            for (const auto &m : mounts) {
                sum.total += m.space.total;
                sum.used += m.space.used;
                sum.available += m.space.available;
            }
        return sum;
    }
};
struct Host {
    Hardware hardware;
    SecurityPolicy policy;
    Evidence evidence;
    int id = 0, art = 0;
    wstring name, address, user, port, wireguard, aurHelper;
    std::set<int> groups;
    vector<wstring> watch;
    State state = State::Pending;
    wstring os, kernel, reason, packageNote, detectedHelper, aurWarning;
    bool debian() const { return os == L"Debian" || os.starts_with(L"Debian "); }
    bool sameUnit(const wstring &a, const wstring &b) const {
        return a == b || (debian() && ((a == L"ssh" && b == L"sshd") || (a == L"sshd" && b == L"ssh")));
    }
    wstring helper() const {
        if (debian())
            return {};
        auto &tool = aurHelper.empty() ? detectedHelper : aurHelper;
        return tool == L"paru" || tool == L"yay" ? tool : L"";
    }
    vector<Unit> units;
    vector<Package> packages;
    Protection protection;
    // A manual refresh must not postpone the rest of a scheduled batch.
    std::map<wstring, Tick> checkTimes;
    Tick checkStamp(const wstring &key, Tick batch) const {
        auto it = checkTimes.find(key);
        return it == checkTimes.end() ? batch : max(batch, it->second);
    }
    Protection::Kernel accepted = Protection::missing;
    void compareKernel() {
        auto &score = protection.values[Protection::Baseline];
        score = 0;
        for (size_t i = 0; i < accepted.size(); ++i) {
            int value = protection.observed[i];
            if (value < 0) {
                score = -1;
                return;
            }
            if (value == Protection::defaults[i] || value == accepted[i])
                ++score;
        }
    }
    vector<SshEvent> sshEvents;
    bool journalAvailable = false, journalLimited = false;
    Tick checked = 0, lastGood = 0, securityAttempt = 0, lastPackages = 0, packageAttempt = 0;
    Tick servicesChecked() const { return checkStamp(L"services", lastGood); }
    vector<int> history;
    int elapsed = 0;
    bool busy = false, paused = false, viaWireguard = false;
    bool expireEvents(Tick current) {
        auto removed = std::erase_if(sshEvents, [&](auto &event) { return event.expired(current); });
        if (removed)
            journalLimited = false;
        return removed != 0;
    }
    bool inGroup(int group) const {
        return group == wireguardGroup ? !wireguard.empty() : groups.contains(group);
    }
    bool online() const { return state == State::Online && !paused; }
    bool canCheckDot() const {
        return !groups.contains(localGroup) && std::find(watch.begin(), watch.end(), L"unbound") != watch.end();
    }
    bool onWireguard() const { return online() && viaWireguard && !wireguard.empty(); }
    Color addressTint(bool tunnel) const {
        if (paused || (tunnel && wireguard.empty()))
            return muted;
        if (!online())
            return state == State::Offline ? unreachableAddress : muted;
        if (tunnel == onWireguard())
            return wireguardColor;
        // A successful first attempt leaves the fallback untested.
        return tunnel ? body : unreachableAddress;
    }
    bool currentPackages() const { return online() && lastPackages && packageNote.empty(); }
    int healthy() const {
        int n = 0;
        for (auto &u : units)
            n += u.good();
        return n;
    }
    int issues() const {
        int n = 0;
        for (auto &u : units)
            n += u.issue();
        return n;
    }
    wstring status() const {
        if (paused)
            return L"Paused";
        switch (state) {
        case State::Online:
            return onWireguard() ? L"Connected" : L"Online";
        case State::Offline:
            return L"Offline";
        case State::Access:
            return L"Access";
        case State::Error:
            return L"Unknown";
        default:
            return L"Pending";
        }
    }
    Color tint() const { return online() ? mint : paused ? muted : state == State::Offline ? pink : gold; }
    void sample() {
        history.push_back(state == State::Online ? 1 : state == State::Offline ? 0 : 2);
        if (history.size() > 36)
            history.erase(history.begin());
    }
};
struct Fleet {
    vector<Group> groups = {
        {localGroup, L"Local", 0}, {2, L"Remote", 1}, {3, L"Virtual machines", 2}, {4, L"Bare metal", 3}};
    vector<Host> hosts;
    int nextHost = 1, nextGroup = 5;
    bool canRefresh() const {
        return std::any_of(hosts.begin(), hosts.end(), [](auto &h) { return !h.paused && !h.busy; });
    }
    Host *get(int id) {
        for (auto &h : hosts)
            if (h.id == id)
                return &h;
        return nullptr;
    }
    Group *group(int id) {
        for (auto &g : groups)
            if (g.id == id)
                return &g;
        return nullptr;
    }
    void removeGroup(int id) {
        for (auto &h : hosts)
            h.groups.erase(id);
        std::erase_if(groups, [&](auto &g) { return g.id == id; });
    }
};
const wstring defaultWatch = L"sshd, nftables, unbound, nginx, mariadb, postgresql, docker";
constexpr std::array serviceIntervals{300, 600, 900, 1800};
constexpr std::array updateIntervals{1, 3, 6, 12, 24, 168};
struct Prefs {
#ifdef _WIN32
    wstring root = L"C:\\msys64";
#else
    // The shared local-tool setting holds the full client path on Linux.
    wstring root = L"/bin/ssh";
#endif
    bool fish = true;
    int seconds = serviceIntervals.front();
    int updateHours = 6, securityHours = 24;
    bool securityDue(Tick lastAttempt, Tick current) const {
        return !lastAttempt || current < lastAttempt || current - lastAttempt >= 3600000ULL * securityHours;
    }
    bool servicesDue(Tick checked, Tick current) const {
        return !checked || current < checked || current - checked >= 1000ULL * seconds;
    }
    bool updatesDue(Tick lastAttempt, Tick current) const {
        return !lastAttempt || current < lastAttempt || current - lastAttempt >= 3600000ULL * updateHours;
    }
};
#ifdef _WIN32
inline wstring sshPath(const Prefs &p) {
    return p.root + L"\\usr\\bin\\ssh.exe";
}
inline wstring shellPath(const Prefs &p) {
    return p.root + (p.fish ? L"\\usr\\bin\\fish.exe" : L"\\usr\\bin\\bash.exe");
}
inline bool fileExists(const wstring &p) {
    auto a = GetFileAttributesW(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}
inline bool localRoot(const wstring &s) {
    return s.size() > 2 && ((s[0] >= L'a' && s[0] <= L'z') || (s[0] >= L'A' && s[0] <= L'Z')) &&
           s[1] == L':' && (s[2] == L'\\' || s[2] == L'/');
}
inline bool toolsReady(const Prefs &p) {
    return localRoot(p.root) && fileExists(sshPath(p)) && fileExists(shellPath(p));
}
#else
inline wstring shellPath(const Prefs &p) {
    return p.fish ? L"/usr/bin/fish" : L"/usr/bin/bash";
}
inline bool localRoot(const wstring &s) {
    return s.size() > 1 && s.front() == L'/' && s.find_first_of(L"\r\n") == wstring::npos &&
           s.find(L'\0') == wstring::npos && utf8(s).size() < 4096;
}
inline bool executableFile(const wstring &path) {
    auto filename = utf8(path);
    struct stat attributes{};
    return localRoot(path) && stat(filename.c_str(), &attributes) == 0 && S_ISREG(attributes.st_mode) &&
           access(filename.c_str(), X_OK) == 0;
}
inline bool toolsReady(const Prefs &p) {
    return executableFile(p.root) && executableFile(shellPath(p));
}
#endif
inline bool token(const wstring &s, const wstring &extra) {
    if (s.empty() || s[0] == L'-')
        return false;
    for (auto c : s)
        if (!(c >= L'a' && c <= L'z') && !(c >= L'A' && c <= L'Z') && !(c >= L'0' && c <= L'9') &&
            extra.find(c) == wstring::npos)
            return false;
    return true;
}
// Compare IP literals by value. A WireGuard destination is a single numeric
// address, never a network prefix, login, host alias or additional SSH option.
inline wstring ipKey(const wstring &s) {
    if (s.empty() || s.size() > 45)
        return {};
    if (s.find(L':') == wstring::npos) {
        if (std::count(s.begin(), s.end(), L'.') != 3 ||
            s.find_first_not_of(L"0123456789.") != wstring::npos)
            return {};
        auto fields = split(s, L'.');
        if (fields.size() != 4)
            return {};
        for (auto &v : fields)
            if (v.size() > 3 || (v.size() > 1 && v[0] == L'0') || std::stoi(v) > 255)
                return {};
        return s;
    }
    if (s.find_first_not_of(L"0123456789abcdefABCDEF:") != wstring::npos ||
        (s.front() == L':' && !s.starts_with(L"::")) || (s.back() == L':' && !s.ends_with(L"::")))
        return {};
    auto gap = s.find(L"::");
    if (gap != wstring::npos && s.find(L"::", gap + 1) != wstring::npos)
        return {};
    auto words = split(lower(s), L':');
    if (gap == wstring::npos ? words.size() != 8 : words.size() >= 8)
        return {};
    if (gap != wstring::npos)
        words.insert(words.begin() + split(s.substr(0, gap), L':').size(), 8 - words.size(), L"0");
    for (auto &v : words) {
        if (v.size() > 4)
            return {};
        v.insert(0, 4 - v.size(), L'0');
    }
    return join(words, L":");
}

// Only a DNS origin, with an optional port. No credentials, paths, options or shell syntax.
inline bool tlsHost(const wstring &rest, wstring &name, wstring &port, const wchar_t *defaultPort = L"853") {
    auto sep = rest.find(L':');
    name = rest.substr(0, sep);
    port = sep == wstring::npos ? defaultPort : rest.substr(sep + 1);
    if (name.empty() || name.size() > 253 || name.starts_with(L".") || name.ends_with(L".") ||
        name.find(L"..") != wstring::npos || !token(name, L".-") ||
        name.find_first_not_of(L"0123456789.") == wstring::npos ||
        port.empty() || port.size() > 5 || port.find_first_not_of(L"0123456789") != wstring::npos ||
        std::stoi(port) < 1 || std::stoi(port) > 65535)
        return false;
    for (auto &part : split(name, L'.'))
        if (part.size() > 63 || part.front() == L'-' || part.back() == L'-')
            return false;
    return true;
}
inline bool httpsOrigin(const wstring &url, wstring &name, wstring &port) {
    if (!url.starts_with(L"https://") || url.size() > 268)
        return false;
    auto rest = url.substr(8);
    if (rest.ends_with(L"/"))
        rest.pop_back();
    return tlsHost(rest, name, port, L"443");
}
inline wstring validate(Host &h, const Fleet &f) {
    if (h.name.empty() || h.name.size() > 40)
        return L"Use a server name of 1–40 characters.";
    if (h.address.size() > 253 || !token(h.address, L".-_:"))
        return L"Enter a hostname, SSH alias or IP address.";
    if (!h.aurHelper.empty() && h.aurHelper != L"none" && h.aurHelper != L"paru" && h.aurHelper != L"yay")
        return L"Use paru, yay or none as the AUR helper. Leave blank to auto-detect.";
    auto secondary = ipKey(h.wireguard);
    if (!h.wireguard.empty() && secondary.empty())
        return L"Enter a WireGuard IPv4 or IPv6 address without a port or prefix.";
    auto primary = ipKey(h.address);
    if (!secondary.empty() && secondary == primary)
        return L"Use a WireGuard IP different from the regular address.";
    if (!h.user.empty() && (!token(h.user, L"._-") || h.user.size() > 64))
        return L"Check the SSH username.";
    if (!h.port.empty() &&
        (h.port.size() > 5 || h.port.find_first_not_of(L"0123456789") != wstring::npos ||
         std::wcstol(h.port.c_str(), nullptr, 10) < 1 || std::wcstol(h.port.c_str(), nullptr, 10) > 65535))
        return L"Port must be between 1 and 65535.";
    if (!h.port.empty())
        h.port = to_wstring(std::wcstol(h.port.c_str(), nullptr, 10));
    for (auto &other : f.hosts)
        if (other.id != h.id) {
            if (lower(other.name) == lower(h.name))
                return L"That server name is already in use.";
            if (other.port != h.port || other.user != h.user)
                continue;
            if (lower(other.address) == lower(h.address) ||
                (!secondary.empty() && (secondary == ipKey(other.address) ||
                                        secondary == ipKey(other.wireguard))) ||
                (!primary.empty() && primary == ipKey(other.wireguard)))
                return L"That SSH destination is already monitored.";
        }
    std::set<wstring> seen;
    if (h.watch.size() > 24)
        return L"Watch up to 24 services per server.";
    for (auto &s : h.watch) {
        if (s.ends_with(L".service"))
            s.resize(s.size() - 8);
        if (!token(s, L"._-@") || s.size() > 80)
            return L"Use service names only, separated by commas.";
        if (!seen.insert(s).second)
            return L"Remove duplicate service names.";
    }
    return L"";
}
inline void mockCheck(Host &h, int count = 0, const wstring &issue = L"") {
    h.checked = h.lastGood = h.securityAttempt = h.lastPackages = h.packageAttempt = wallNow();
    h.state = State::Online;
    bool unreachable = h.address.ends_with(L".invalid");
    h.viaWireguard = unreachable && !h.wireguard.empty();
    if (unreachable && !h.viaWireguard)
        h.state = State::Offline;
    h.os = L"Arch Linux";
    if (h.kernel.empty())
        h.kernel = L"6.12.4-arch1-1";
    h.units.clear();
    for (auto &n : h.watch) {
        Unit u = {n, L"loaded", L"active", L"running"};
        if (n == issue)
            u = {n, L"loaded", L"failed", L"failed"};
        else if (n == L"nftables")
            u = {n, L"loaded", L"inactive", L"dead", Unit::Completion::Loaded};
        h.units.push_back(u);
    }
    static const Package examples[] = {{L"linux", L"6.12.4.arch1-1", L"6.12.5.arch1-1"},
                                       {L"openssl", L"3.3.1-1", L"3.3.2-1"},
                                       {L"systemd", L"256.1-1", L"256.2-1"},
                                       {L"curl", L"8.9.0-1", L"8.9.1-1"},
                                       {L"openssh", L"9.8p1-1", L"9.8p1-2"},
                                       {L"nginx", L"1.26.1-1", L"1.26.2-1"},
                                       {L"rsync", L"3.3.0-1", L"3.3.0-2"},
                                       {L"docker", L"26.1.3-1", L"26.1.4-1"},
                                       {L"vim", L"9.1.10-1", L"9.1.11-1"},
                                       {L"zstd", L"1.5.5-1", L"1.5.6-1"},
                                       {L"libxml2", L"2.12.6-1", L"2.12.7-1"},
                                       {L"tar", L"1.34-1", L"1.35-1"}};
    h.packages.assign(examples, examples + count);
    h.journalAvailable = true;
    constexpr int sizes[] = {9, 2, 24, 3, 3, 0, 0, 0};
    constexpr int hours[] = {23, 22, 22, 22, 21, 20, 19, 19, 15, 15, 15, 14, 12, 12, 12, 12, 12, 10, 8, 6, 5, 3, 3, 1};
    h.sshEvents.clear();
    for (int i = 0; i < sizes[(h.id > 0 ? h.id - 1 : 0) % 8]; ++i) {
        auto hour = to_wstring(100 + hours[i]).substr(1);
        h.sshEvents.push_back({hour + L":" + to_wstring(59 - i) + L":12",
                               i % 3 ? L"Failed login" : L"Invalid user",
                               i % 4 ? L"203.0.113.17" : L"2001:db8::4"});
    }
    h.protection.values = {issue.empty() ? 0 : 1, h.id == 3 ? 3 : h.id == 5 ? 2 : 0,
                           7, 1, 1, 1, 18, h.id == 5 ? -1 : 1};
    h.protection.failedUnits.clear();
    h.protection.pendingFiles.clear();
    if (!issue.empty())
        h.protection.failedUnits.push_back(issue + L".service");
    if (h.id == 3 || h.id == 5)
        h.protection.pendingFiles = {L"/etc/pacman.conf.pacnew", L"/etc/ssh/sshd_config.pacnew"};
    if (h.id == 3)
        h.protection.pendingFiles.push_back(L"/etc/systemd/journald.conf.pacnew");
    h.protection.observed = Protection::defaults;
    if (h.id == 3)
        h.protection.observed[1] = 1;
    h.compareKernel();
    constexpr uint64_t gib = 1024 * 1024;
    auto &hw = h.hardware;
    bool guest = h.inGroup(3);
    hw.cpu = guest ? L"QEMU Virtual CPU" : h.id == 1 ? L"AMD Ryzen 7 7700" : L"Intel Xeon Silver 4310";
    hw.sockets = guest ? (h.id == 5 ? 6 : 1) : (h.id == 7 ? 2 : 1);
    hw.cores = guest ? (h.id % 3 + 1) * 2 : (h.id == 1 ? 8 : 12 * hw.sockets);
    hw.threads = hw.cores * (guest ? 1 : 2);
    hw.ram = hw.cores * (guest ? 2 : 4) * gib;
    unsigned sample = unsigned(h.id) % 9;
    hw.available = hw.ram * (20 + sample * 7) / 100;
    hw.memoryKnown = hw.complete = true;
    hw.disks = guest ? vector<uint64_t>{96 * gib} : vector<uint64_t>{128 * gib, 512 * gib, 512 * gib};
    if (h.id == 3)
        hw.disks.push_back(512 * gib);
    auto rootUsed = (h.id == 3 ? 73 : 12 + sample * 4) * gib;
    hw.mounts = {{L"/", L"ext4", {80 * gib, rootUsed, 77 * gib - rootUsed}}};
    if (!guest || h.id == 3) {
        auto dataUsed = (110 + sample * 38) * gib;
        hw.mounts.push_back({L"/srv", L"xfs", {512 * gib, dataUsed, 512 * gib - dataUsed}});
    }
    h.evidence.facts = {{L"ssh", h.id == 3 ? L"curve25519-sha256" : L"mlkem768x25519-sha256"},
        {L"offer", L"mlkem768x25519-sha256"}, {L"sshPolicy", L"Preferred"}, {L"fallback", L"Yes"},
        {L"hostKey", L"ssh-ed25519"}, {L"userKey", L"sk-ssh-ed25519@openssh.com"},
        {L"tmp", L"nodev,nosuid"}, {L"aa", h.id == 3 ? L"complain" : L"enforce"},
        {L"unit", L"yes,no"}, {L"service", h.policy.service.empty() ? L"sshd" : h.policy.service},
        {L"dns", L"default"}, {L"kernel", h.id == 3 ? L"6.12.5-arch1-1" : h.kernel}};
    if (guest) {
        h.evidence.facts[L"guest"] = L"vm";
        h.evidence.facts[L"sockets"] = to_wstring(hw.sockets);
        h.evidence.facts[L"coresPerSocket"] = to_wstring(hw.cores / hw.sockets);
        h.evidence.facts[L"threadsPerCore"] = L"1";
    }
    if (!h.policy.endpoint.empty()) {
        h.evidence.facts[L"origin"] = h.policy.endpoint;
        h.evidence.facts[L"tls"] = L"X25519MLKEM768";
        h.evidence.facts[L"tlsOffer"] = L"X25519MLKEM768";
    }
    if (h.canCheckDot() && !h.policy.dot.empty()) {
        h.evidence.facts[L"dotOrigin"] = h.policy.dot;
        h.evidence.facts[L"dot"] = L"X25519MLKEM768";
        h.evidence.facts[L"dotOffer"] = L"X25519MLKEM768";
    }
    h.evidence.items.clear();
    h.evidence.aideFiles.clear();
    if (h.id == 3) {
        h.evidence.facts.insert({{L"aide", L"active"}, {L"timer", L"aidecheck.timer"},
            {L"aideRun", L"exit-code,1,7," + to_wstring(wallNow() / 1000 - 7200)},
            {L"aideCounts", L"2,1,3"}, {L"aideDb", to_wstring(wallNow() / 1000 - 864000)},
            {L"pools", L"2,2"}, {L"docker", L"ok"}, {L"vm", L"ok"}});
        h.evidence.aideFiles = {
            {0, L"/etc/systemd/system/backup.timer"}, {0, L"/etc/systemd/system/backup.service"},
            {1, L"/etc/cron.daily/backup"}, {2, L"/etc/nginx/nginx.conf"},
            {2, L"/etc/logrotate.d/nginx"}, {2, L"/usr/bin/curl"}};
        h.evidence.items = {
            {false, L"gateway", L"running", L"healthy", L"always", L"nginx:stable", L"nginx", L"false", L"0", L"536870912", L"no"},
            {false, L"metrics", L"running", L"healthy", L"unless-stopped", L"metrics:1.4", L"metrics", L"false", L"0", L"268435456", L"yes"},
            {false, L"worker", L"running", L"none", L"on-failure", L"worker:1.4", L"worker", L"false", L"0", L"0", L"no"},
            {false, L"archive-job", L"exited", L"none", L"no", L"archive:1.4", L"archive", L"false", L"0", L"0", L"no"},
            {true, L"atlas", L"running", {}, {}, {}, {}, {}, {}, L"8388608", {}, L"4", L"yes"},
            {true, L"cirrus", L"shut off", {}, {}, {}, {}, {}, {}, L"4194304", {}, L"2", L"yes"},
            {true, L"sandbox", L"shut off", {}, {}, {}, {}, {}, {}, L"2097152", {}, L"2", L"no"}};
    }
    if (h.id != 3) {
        h.evidence.facts[L"vm"] = L"absent";
        h.evidence.facts[L"docker"] = L"absent";
    }
    h.detectedHelper = L"paru";
    if (count > 2 && !h.helper().empty())
        h.packages[2] = {L"brave-bin", L"1.74.48-1", L"1.74.49-1", true};
    h.elapsed = 100 + h.id * 36;
    h.sample();
}
inline Fleet examples() {
    Fleet f;
    auto add = [&](wstring name, wstring ip, int a, int b, wstring services, int packages,
                   wstring issue = L"", wstring kernel = L"6.12.4-arch1-1") {
        Host h;
        h.name = name;
        h.address = ip;
        h.id = f.nextHost++;
        h.art = h.id - 1;
        h.groups = {a, b};
        h.watch = split(services, L',');
        h.kernel = kernel;
        if (h.id == 3)
            h.policy.endpoint = L"https://nebula.example";
        mockCheck(h, packages, issue);
        h.history.assign(36, 1);
        if (h.id == 2)
            h.history[11] = 0;
        if (h.id == 5) {
            h.history[19] = 0;
            h.history[20] = 0;
        }
        if (h.id == 6) {
            h.state = State::Offline;
            h.reason = L"SSH timed out. Displaying the last successful sample.";
            for (int i = 25; i < 36; i++)
                h.history[i] = 0;
        }
        f.hosts.push_back(h);
    };
    add(L"orion", L"192.0.2.10", 1, 4, L"sshd,nftables,unbound,nginx,docker", 8);
    add(L"atlas", L"192.0.2.12", 1, 3, L"sshd,nftables,nginx,mariadb", 0, L"", L"6.6.42-1-lts");
    add(L"nebula", L"203.0.113.24", 2, 3, L"sshd,nftables,nginx,postgresql,docker", 5, L"nginx");
    add(L"titan", L"192.0.2.15", 1, 4, L"sshd,nftables,unbound,docker", 3);
    add(L"vega", L"198.51.100.8", 2, 3, L"sshd,nftables,nginx", 0, L"", L"6.6.42-1-lts");
    add(L"umbra", L"192.0.2.20", 1, 3, L"sshd,nftables,docker", 0);
    add(L"solstice", L"203.0.113.42", 2, 4, L"sshd,nftables,nginx,mariadb,unbound,docker", 10, L"mariadb");
    add(L"luna", L"192.0.2.22", 1, 3, L"sshd,nftables,postgresql", 0);
    return f;
}
