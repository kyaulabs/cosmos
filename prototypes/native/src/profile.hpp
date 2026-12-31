#pragma once
#include "monitor.hpp"
#include "sync_config.hpp"
#ifdef _WIN32
#include <shlobj_core.h>
#include <knownfolders.h>
#include <wincrypt.h>
#include <dpapi.h>
#else
#include <sys/stat.h>
#include <sys/file.h>
#include <fcntl.h>
#include <systemd/sd-varlink.h>
#include <systemd/sd-id128.h>
#endif
#include <cstring>
#include <span>

namespace profile {
constexpr size_t maxBytes = 16 * 1024 * 1024;
constexpr int maxHosts = 1024;
constexpr int maxId = 10000000;
constexpr char marker[] = "COSMOS-PROFILE/1\n";

#ifdef _WIN32
inline wstring directory() {
    PWSTR path = nullptr;
    HRESULT hr = SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &path);
    wstring root = SUCCEEDED(hr) && path ? path : L"";
    CoTaskMemFree(path);
    return localRoot(root) ? root + L"\\COSMOS" : L"";
}

#endif
// IDs survive renaming and switching, and are never reused after deletion.
// The selected fleet lives in App::real. Only inactive fleets are stored here.
struct Profiles {
    struct Label {
        int id = 1;
        wstring name = L"Default";
        bool background = false;
    };
    struct Saved {
        Label label;
        Fleet servers;
    };
    static constexpr int limit = 32;
    int next = 2;
    Label current;
    vector<Saved> others;

    Label *label(int id) {
        if (id == current.id)
            return &current;
        for (auto &p : others)
            if (p.label.id == id)
                return &p.label;
        return nullptr;
    }
    Fleet *find(int id, Fleet &real) {
        if (id == current.id)
            return &real;
        for (auto &p : others)
            if (p.label.id == id)
                return &p.servers;
        return nullptr;
    }
    bool available(const wstring &name, int except = 0) const {
        auto key = lower(name);
        auto duplicate = [&](const Label &l) { return l.id != except && lower(l.name) == key; };
        return !name.empty() && name == trim(name) && name.size() <= 32 && key != L"demo" &&
               !duplicate(current) && std::none_of(others.begin(), others.end(),
                   [&](const Saved &p) { return duplicate(p.label); });
    }
    bool select(int id, Fleet &real) {
        for (auto &p : others)
            if (p.label.id == id) {
                std::swap(current, p.label);
                std::swap(real, p.servers);
                return true;
            }
        return false;
    }
};

// Pairings have their own stable IDs. A server's advertised profile ID is scoped
// to its connection, and its reports stay out of both local files.
struct Remote {
    wstring name;
    bool background = false;
    sharing::Config link;
    bool operator==(const Remote &) const = default;
};
struct Remotes {
    static constexpr int limit = 32;
    int next = 1, selected = 0; // Zero selects the current local profile.
    std::map<int, Remote> items;
    bool operator==(const Remotes &) const = default;
    bool available(const Profiles &locals, const wstring &name, int except = 0) const {
        if (!sharing::labelValid(name) || !locals.available(name))
            return false;
        auto key = lower(name);
        return std::none_of(items.begin(), items.end(), [&](const auto &entry) {
            return entry.first != except && lower(entry.second.name) == key;
        });
    }
};

struct Options {
    Prefs prefs;
    bool live = false, compact = false, plain = false, alerts = true, updates = true;
    Profiles profiles{};
    sharing::Config link{};
    Remotes remotes{};

    bool validRemotes() const {
        if (remotes.items.empty())
            return remotes.selected == 0;
        if (remotes.next < 2 || remotes.next > maxId || remotes.items.size() > Remotes::limit ||
            !sharing::valid(link) || link.role == sharing::Role::Client ||
            (link.role == sharing::Role::Server && !live) ||
            (remotes.selected && (!live || link.role == sharing::Role::Server ||
                                  !remotes.items.contains(remotes.selected))))
            return false;
        for (const auto &[id, remote] : remotes.items)
            if (id < 1 || id >= remotes.next || !remotes.available(profiles, remote.name, id) ||
                remote.link.role != sharing::Role::Client || !sharing::valid(remote.link))
                return false;
        return true;
    }

    bool migrateClient() {
        if (link.role != sharing::Role::Client || !remotes.items.empty())
            return false;
        wstring name = L"Sync";
        for (int i = 2; !remotes.available(profiles, name); ++i)
            name = L"Sync " + to_wstring(i);
        remotes.selected = remotes.next++;
        remotes.items.emplace(remotes.selected, Remote{name, false, std::move(link)});
        link = {};
        // A v7 client never ran SSH. Keep previously dormant local checks off.
        profiles.current.background = false;
        for (auto &p : profiles.others)
            p.label.background = false;
        return true;
    }
};

// Version 2 adds a WireGuard IP after each address. Version 3 adds the interval and AUR overrides.
// Version 4 adds a separate extended security interval. Version 5 stores named server sets and exceptions.
// Version 6 adds local report settings. Exports continue to use the inventory-only format.
// Version 7 stores one server or client. Version 8 separates saved clients from the server.
// Version 9 prefixes a version 6-8 layout with an extra hostname in each policy.
// Use the oldest compatible format so the default cadence works with earlier profiles.
inline bool hasDot(const Fleet &fleet) {
    return std::any_of(fleet.hosts.begin(), fleet.hosts.end(), [](auto &h) { return !h.policy.dot.empty(); });
}
// Only explicitly listed configuration fields cross the persistence boundary.
// Portable inventories use UTF-8. Local profiles retain the native wchar_t representation.
inline std::string encodeText(const wstring &text) {
#ifdef _WIN32
    if (text.empty())
        return {};
    int n = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text.data(), int(text.size()), nullptr, 0, nullptr, nullptr);
    std::string bytes(n, 0);
    if (!n || !WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text.data(), int(text.size()),
                                   bytes.data(), n, nullptr, nullptr))
        return {};
    return bytes;
#else
    return utf8(text);
#endif
}

struct Writer {
    vector<uint8_t> bytes;
    bool portable = false;
    void number(uint32_t n) {
        auto p = reinterpret_cast<const uint8_t *>(&n);
        bytes.insert(bytes.end(), p, p + sizeof(n));
    }
    void string(const wstring &s) {
        if (portable) {
            auto encoded = encodeText(s);
            number(uint32_t(encoded.size()));
            bytes.insert(bytes.end(), encoded.begin(), encoded.end());
            return;
        }
        number(uint32_t(s.size()));
        auto p = reinterpret_cast<const uint8_t *>(s.data());
        bytes.insert(bytes.end(), p, p + s.size() * sizeof(wchar_t));
    }
    void fleet(const Fleet &f, bool routes, bool custom, bool local = false, bool policies = false, bool dot = false) {
        number(f.nextGroup);
        number(f.nextHost);
        number(uint32_t(f.groups.size()));
        for (auto &g : f.groups) {
            number(g.id);
            string(g.name);
            number(g.icon);
        }
        number(uint32_t(f.hosts.size()));
        for (auto &h : f.hosts) {
            number(h.id);
            number(h.art);
            string(h.name);
            string(h.address);
            if (routes)
                string(h.wireguard);
            if (custom)
                string(h.aurHelper);
            string(h.user);
            string(h.port);
            number(h.paused);
            number(uint32_t(h.groups.size()));
            for (int id : h.groups)
                number(id);
            number(uint32_t(h.watch.size()));
            for (auto &unit : h.watch)
                string(unit);
            if (local)
                for (int value : h.accepted)
                    number(value + 1);
            if (policies) {
                auto &p = h.policy;
                string(p.endpoint);
                if (dot)
                    string(p.dot);
                string(p.service);
                for (bool v : {p.boot, p.disk, p.noexec, p.complain, p.protect, p.strictDns})
                    number(v);
                number(uint32_t(p.exceptions.size()));
                for (auto &[k, v] : p.exceptions) {
                    string(k);
                    string(v);
                }
                number(uint32_t(p.required.size()));
                for (auto &[k, v] : p.required) {
                    string(k);
                    number(v);
                }
            }
        }
    }
    void connection(const sharing::Config &c) {
        number(uint32_t(c.role));
        string(c.address);
        number(c.port);
        string(c.name);
        string(c.pin);
        string(c.secret);
        number(uint32_t(c.identity.size()));
        bytes.insert(bytes.end(), c.identity.begin(), c.identity.end());
        number(uint32_t(c.devices.size()));
        for (const auto &[hash, label] : c.devices) {
            string(hash);
            string(label);
        }
    }
    void encode(const Options &o, const Fleet &demo, const Fleet &real) {
        if (!o.validRemotes()) {
            bytes.clear();
            return;
        }
        auto hasRoute = [](const Fleet &f) {
            return std::any_of(f.hosts.begin(), f.hosts.end(), [](auto &h) { return !h.wireguard.empty(); });
        };
        auto hasHelper = [](const Fleet &f) {
            return std::any_of(f.hosts.begin(), f.hosts.end(), [](auto &h) { return !h.aurHelper.empty(); });
        };
        auto exceptions = [](const Fleet &f) {
            return std::any_of(f.hosts.begin(), f.hosts.end(), [](auto &h) { return h.accepted != Protection::missing; });
        };
        const auto &sets = o.profiles;
        auto policies = [](const Fleet &f) {
            return std::any_of(f.hosts.begin(), f.hosts.end(), [](auto &h) { return h.policy != SecurityPolicy{}; });
        };
        bool remote = !o.remotes.items.empty();
        bool linked = remote || o.link.role != sharing::Role::Standalone;
        bool report = linked || policies(real) || policies(demo);
        bool dot = hasDot(real) || hasDot(demo);
        for (auto &other : sets.others) {
            report |= policies(other.servers);
            dot |= hasDot(other.servers);
        }
        bool multi = report || sets.next != 2 || sets.current.name != L"Default" || sets.current.background ||
                     exceptions(demo) || exceptions(real);
        bool extended = multi || o.prefs.securityHours != Prefs{}.securityHours;
        bool custom = extended || o.prefs.updateHours != Prefs{}.updateHours || hasHelper(demo) || hasHelper(real);
        bool routes = custom || hasRoute(demo) || hasRoute(real);
        if (dot)
            number(9);
        number(remote ? 8 : linked ? 7 : report ? 6 : multi ? 5 : extended ? 4 : custom ? 3 : routes ? 2 : 1);
        string(o.prefs.root);
        number(o.prefs.fish);
        number(o.prefs.seconds);
        if (custom)
            number(o.prefs.updateHours);
        if (extended)
            number(o.prefs.securityHours);
        number(o.live);
        number(o.compact);
        number(o.plain);
        number(o.alerts);
        number(o.updates);
        fleet(demo, routes, custom, multi, report, dot);
        fleet(real, routes, custom, multi, report, dot);
        if (multi) {
            auto label = [&](const Profiles::Label &l) {
                number(l.id);
                string(l.name);
                number(l.background);
            };
            number(sets.next);
            label(sets.current);
            number(uint32_t(sets.others.size()));
            for (auto &other : sets.others) {
                label(other.label);
                fleet(other.servers, true, true, true, report, dot);
            }
        }
        if (linked)
            connection(o.link);
        if (remote) {
            number(o.remotes.next);
            number(o.remotes.selected);
            number(uint32_t(o.remotes.items.size()));
            for (const auto &[id, item] : o.remotes.items) {
                number(id);
                string(item.name);
                number(item.background);
                connection(item.link);
            }
        }
    }
};

struct Invalid {};
struct Reader {
    std::span<const uint8_t> bytes;
    bool portable = false;
    int number(int high, int low = 0) {
        uint32_t n;
        if (bytes.size() < sizeof(n))
            throw Invalid{};
        memcpy(&n, bytes.data(), sizeof(n));
        bytes = bytes.subspan(sizeof(n));
        if (n < uint32_t(low) || n > uint32_t(high))
            throw Invalid{};
        return int(n);
    }
    bool flag() { return number(1) != 0; }
    wstring string(int high) {
        if (portable) {
            int n = number(high * 4);
            if (size_t(n) > bytes.size())
                throw Invalid{};
            std::string encoded(reinterpret_cast<const char *>(bytes.data()), n);
            bytes = bytes.subspan(n);
#ifdef _WIN32
            wstring value(MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, encoded.data(), n, nullptr, 0), 0);
            if (n && !MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, encoded.data(), n, value.data(), int(value.size())))
                throw Invalid{};
#else
            auto value = wide(encoded);
#endif
            if (value.size() > size_t(high) || encodeText(value) != encoded ||
                std::any_of(value.begin(), value.end(), [](wchar_t c) { return c < 32 || c == 127; }))
                throw Invalid{};
            return value;
        }
        int length = number(high);
        size_t size = length * sizeof(wchar_t);
        if (size > bytes.size())
            throw Invalid{};
        wstring s(length, 0);
        memcpy(s.data(), bytes.data(), size);
        bytes = bytes.subspan(size);
        if (s.find(L'\0') != wstring::npos)
            throw Invalid{};
        return s;
    }
    Fleet fleet(int version, bool dot = false) {
        Fleet f;
        f.groups.clear();
        f.nextGroup = number(maxId, 1);
        f.nextHost = number(maxId, 1);
        std::set<wstring> names;
        for (int i = number(8); i; --i) {
            Group g{number(f.nextGroup - 1, 1), string(22), number(7)};
            if (f.group(g.id) || trim(g.name).empty() || !names.insert(lower(g.name)).second)
                throw Invalid{};
            f.groups.push_back(std::move(g));
        }
        for (int i = number(maxHosts); i; --i) {
            Host h;
            h.id = number(f.nextHost - 1, 1);
            h.art = number(7);
            h.name = string(40);
            h.address = string(253);
            if (version >= 2)
                h.wireguard = string(45);
            if (version >= 3)
                h.aurHelper = string(4);
            h.user = string(64);
            h.port = string(5);
            h.paused = flag();
            for (int j = number(8); j; --j) {
                int id = number(maxId, 1);
                if (!f.group(id) || !h.groups.insert(id).second)
                    throw Invalid{};
            }
            for (int j = number(24); j; --j)
                h.watch.push_back(string(80));
            if (version >= 5)
                for (auto &value : h.accepted)
                    value = number(1000000) - 1;
            if (version >= 6) {
                auto &p = h.policy;
                p.endpoint = string(268);
                if (dot)
                    p.dot = string(259);
                p.service = string(80);
                wstring name, port;
                if ((!p.endpoint.empty() && !httpsOrigin(p.endpoint, name, port)) ||
                    (!p.dot.empty() && (!h.canCheckDot() || !tlsHost(p.dot, name, port))) ||
                    (!p.service.empty() && !token(p.service, L"._-@")))
                    throw Invalid{};
                for (auto v : {&p.boot, &p.disk, &p.noexec, &p.complain, &p.protect, &p.strictDns})
                    *v = flag();
                for (int j = number(16); j; --j) {
                    auto k = string(40);
                    p.exceptions[k] = string(512);
                }
                for (int j = number(4096); j; --j) {
                    auto k = string(270);
                    p.required[k] = flag();
                }
            }
            if (f.get(h.id) || trim(h.name).empty() || !validate(h, f).empty())
                throw Invalid{};
            f.hosts.push_back(std::move(h));
        }
        return f;
    }
    sharing::Config connection() {
        sharing::Config c;
        c.role = sharing::Role(number(2));
        c.address = string(253);
        c.port = number(65535, 1);
        c.name = string(32);
        c.pin = string(64);
        c.secret = string(64);
        size_t length = number(32768);
        if (bytes.size() < length)
            throw Invalid{};
        c.identity.assign(bytes.begin(), bytes.begin() + length);
        bytes = bytes.subspan(length);
        for (int n = number(1024); n; --n) {
            auto key = string(64);
            if (!c.devices.emplace(key, string(32)).second)
                throw Invalid{};
        }
        return c;
    }
    bool decode(Options &options, Fleet &demo, Fleet &real) {
        try {
            int version = number(9, 1);
            bool dot = version == 9;
            if (dot)
                version = number(8, 6);
            Options o;
            o.prefs.root = string(32767);
#ifndef _WIN32
            // Linux 0.0.3 stored a fixed prefix here instead of a client filename.
            if (o.prefs.root == L"/usr")
                o.prefs.root = Prefs{}.root;
#endif
            o.prefs.fish = flag();
            int seconds = number(serviceIntervals.back());
            if (seconds == 30 || seconds == 60)
                seconds = serviceIntervals.front();
            if (!localRoot(o.prefs.root) ||
                std::find(serviceIntervals.begin(), serviceIntervals.end(), seconds) == serviceIntervals.end())
                throw Invalid{};
            o.prefs.seconds = seconds;
            auto readHours = [&] {
                int hours = number(updateIntervals.back());
                if (std::find(updateIntervals.begin(), updateIntervals.end(), hours) == updateIntervals.end())
                    throw Invalid{};
                return hours;
            };
            if (version >= 3)
                o.prefs.updateHours = readHours();
            if (version >= 4)
                o.prefs.securityHours = readHours();
            o.live = flag();
            o.compact = flag();
            o.plain = flag();
            o.alerts = flag();
            o.updates = flag();
            Fleet samples = fleet(version, dot), servers = fleet(version, dot);
            if (version >= 5) {
                auto &sets = o.profiles;
                sets.next = number(maxId, 2);
                sets.current = {number(sets.next - 1, 1), string(32), flag()};
                if (!sets.available(sets.current.name, sets.current.id))
                    throw Invalid{};
                for (int n = number(Profiles::limit - 1); n; --n) {
                    Profiles::Label label{number(sets.next - 1, 1), string(32), flag()};
                    if (sets.label(label.id) || !sets.available(label.name))
                        throw Invalid{};
                    sets.others.push_back({std::move(label), fleet(version, dot)});
                }
            }
            if (version == 7) {
                o.link = connection();
                if (!o.live || o.link.role == sharing::Role::Standalone || !sharing::valid(o.link))
                    throw Invalid{};
            } else if (version == 8) {
                o.link = connection();
                auto &remotes = o.remotes;
                remotes.next = number(maxId, 2);
                remotes.selected = number(remotes.next - 1);
                for (int n = number(Remotes::limit, 1); n; --n) {
                    int id = number(remotes.next - 1, 1);
                    Remote item{string(32), flag(), connection()};
                    if (!remotes.items.emplace(id, std::move(item)).second)
                        throw Invalid{};
                }
                if (!o.validRemotes())
                    throw Invalid{};
            }
            if (!bytes.empty())
                throw Invalid{};
            // Recreate illustrative observations only in the demo workspace.
            Fleet defaults = examples();
            for (auto &h : samples.hosts) {
                auto *sample = defaults.get(h.id);
                if (sample && sample->address == h.address) {
                    h.kernel = sample->kernel;
                    mockCheck(h, int(sample->packages.size()), L"");
                    for (auto &u : h.units)
                        for (auto &unit : sample->units)
                            if (u.name == unit.name)
                                u = unit;
                    h.protection = sample->protection;
                    h.compareKernel();
                    h.state = sample->state;
                    h.reason = sample->reason;
                    h.history = sample->history;
                } else
                    mockCheck(h);
            }
            options = std::move(o);
            demo = std::move(samples);
            real = std::move(servers);
            return true;
        } catch (Invalid) {
            return false;
        }
    }
};

// Local desktop state lives outside the profile and portable inventories.
// Windows keeps pixel dimensions and the original DPI to avoid rounding on
// same-monitor restarts. Wayland reports logical surface units.
struct WindowState {
    int width = 0, height = 0, dpi = 96;
    bool hidden = false, monochrome = false, blackIcon = false;

    static bool validSize(int w, int h) {
        return w > 0 && h > 0 && w <= 16384 && h <= 16384 && int64_t(w) * h <= 64000000;
    }
    bool resize(int w, int h, int scale) {
        if (!validSize(w, h) || scale < 48 || scale > 960 ||
            (w == width && h == height && dpi == scale))
            return false;
        width = w;
        height = h;
        dpi = scale;
        return true;
    }
    vector<uint8_t> encode() const {
        Writer out;
        bool style = monochrome || blackIcon;
        out.number(style ? 2 : 1);
        out.number(width);
        out.number(height);
        out.number(dpi);
        out.number(hidden);
        if (style) {
            out.number(monochrome);
            out.number(blackIcon);
        }
        return std::move(out.bytes);
    }
    static WindowState decode(std::span<const uint8_t> bytes) {
        try {
            Reader in{bytes};
            int version = in.number(2, 1);
            WindowState s{in.number(16384), in.number(16384), in.number(960, 48), in.flag()};
            if (version == 2) {
                s.monochrome = in.flag();
                s.blackIcon = in.flag();
            }
            if (in.bytes.empty() && ((!s.width && !s.height) || validSize(s.width, s.height)))
                return s;
        } catch (Invalid) {
        }
        return {};
    }
};

#include "observations.hpp"

#ifdef _WIN32
struct Blob : DATA_BLOB {
    Blob() : DATA_BLOB{} {}
    Blob(const Blob &) = delete;
    ~Blob() {
        if (pbData) {
            SecureZeroMemory(pbData, cbData);
            LocalFree(pbData);
        }
    }
};

inline bool validDirectory(const wstring &path) {
    DWORD attr = GetFileAttributesW(path.c_str());
    return attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY) &&
           !(attr & FILE_ATTRIBUTE_REPARSE_POINT);
}

struct Store {
    wstring folder, file;
    bool blocked = false, unsaved = false;
    bool open(const wstring &dir, Options &options, Fleet &demo, Fleet &real) {
        blocked = true;
        if (!localRoot(dir) ||
            (!CreateDirectoryW(dir.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS) ||
            !validDirectory(dir))
            return false;
        folder = dir;
        file = dir + L"\\profile.cosmos";
        Blob plain;
        blocked = !readProtected(file, plain) ||
                  (plain.cbData && !Reader{{plain.pbData, plain.cbData}}.decode(options, demo, real));
        return !blocked;
    }
    WindowState loadWindow() const {
        Blob plain;
        if (!blocked && !file.empty() && readProtected(file + L".window", plain) && plain.cbData)
            return WindowState::decode({plain.pbData, plain.cbData});
        return {};
    }
    bool saveWindow(const WindowState &state) const {
        auto bytes = state.encode();
        return writeProtected(file + L".window", bytes);
    }
    bool loadCache(Fleet &real, Profiles &profiles) const {
        Blob plain;
        return !blocked && readProtected(folder + L"\\observations.cosmos", plain) && plain.cbData &&
               restoreProfiles({plain.pbData, plain.cbData}, real, profiles, wallNow());
    }
    bool saveCache(const Fleet &real, const Profiles &profiles = {}) const {
        Writer writer;
        bool ok = saveProfiles(writer, real, profiles, wallNow()) &&
                  writeProtected(folder + L"\\observations.cosmos", writer.bytes);
        SecureZeroMemory(writer.bytes.data(), writer.bytes.size());
        return ok;
    }
    bool save(const Options &options, const Fleet &demo, const Fleet &real) const {
        Writer writer;
        writer.encode(options, demo, real);
        if (writer.bytes.empty())
            return false;
        bool ok = writeProtected(file, writer.bytes);
        SecureZeroMemory(writer.bytes.data(), writer.bytes.size());
        return ok;
    }

  private:
    static bool readProtected(const wstring &path, Blob &plain) {
        monitor::Handle in(CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                                       FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
        if (in.h == INVALID_HANDLE_VALUE)
            return GetLastError() == ERROR_FILE_NOT_FOUND;
        constexpr DWORD prefix = sizeof(marker) - 1;
        BY_HANDLE_FILE_INFORMATION info{};
        if (!GetFileInformationByHandle(in.h, &info) ||
            (info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) || info.nFileSizeHigh ||
            info.nFileSizeLow <= prefix || info.nFileSizeLow > maxBytes)
            return false;
        vector<BYTE> data(info.nFileSizeLow);
        DWORD read = 0;
        if (!ReadFile(in.h, data.data(), info.nFileSizeLow, &read, nullptr) || read != data.size() ||
            memcmp(data.data(), marker, prefix))
            return false;
        DATA_BLOB encrypted{read - prefix, data.data() + prefix};
        return CryptUnprotectData(&encrypted, nullptr, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN,
                                  &plain) && plain.cbData && plain.cbData <= maxBytes;
    }

    bool writeProtected(const wstring &path, vector<BYTE> &bytes) const {
        if (blocked || file.empty() || !validDirectory(folder) || bytes.size() > maxBytes)
            return false;
        DATA_BLOB input{DWORD(bytes.size()), bytes.data()};
        Blob sealed;
        constexpr DWORD prefix = sizeof(marker) - 1;
        if (!CryptProtectData(&input, nullptr, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN,
                              &sealed) ||
            sealed.cbData > maxBytes - prefix)
            return false;

        // The old file remains intact until the new ciphertext is flushed and closed.
        wstring temporary = path + L".tmp";
        bool ok;
        {
            // Remove a stale interrupted write. CREATE_NEW refuses an existing file or link.
            if (!DeleteFileW(temporary.c_str()) && GetLastError() != ERROR_FILE_NOT_FOUND)
                return false;
            monitor::Handle out(CreateFileW(temporary.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
                                            FILE_ATTRIBUTE_NOT_CONTENT_INDEXED, nullptr));
            if (out.h == INVALID_HANDLE_VALUE)
                return false;
            DWORD n = 0;
            ok = WriteFile(out.h, marker, prefix, &n, nullptr) && n == prefix &&
                 WriteFile(out.h, sealed.pbData, sealed.cbData, &n, nullptr) && n == sealed.cbData &&
                 FlushFileBuffers(out.h);
        }
        if (ok && MoveFileExW(temporary.c_str(), path.c_str(),
                              MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
            return true;
        DeleteFileW(temporary.c_str());
        return false;
    }
};
#else
#include "wayland/store.hpp"
#endif
} // namespace profile
