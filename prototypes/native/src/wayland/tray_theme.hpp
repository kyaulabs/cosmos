#pragma once
#include <charconv>
#include <optional>
#include <systemd/sd-bus.h>

// Plasma colors named icons with its WindowText brush. For an SNI pixmap
// COSMOS has to tint the glyph itself, before painting the colored badge.
struct TrayTheme {
    static constexpr auto portal = "org.freedesktop.portal.Desktop";
    static constexpr auto path = "/org/freedesktop/portal/desktop";
    static constexpr auto settings = "org.freedesktop.portal.Settings";
    static constexpr auto appearance = "org.freedesktop.appearance";
    unsigned scheme = 0;
    std::optional<Color> plasmaColor;
    Color foreground() const {
        // The appearance portal exposes preference, not the panel's exact RGB.
        return plasmaColor.value_or(scheme == 2 ? 0x202020u : 0xffffffu);
    }
    bool darkInk() const {
        auto c = foreground();
        return 299 * (c >> 16) + 587 * (c >> 8 & 255) + 114 * (c & 255) < 128000;
    }
    static int readScheme(sd_bus_message *m, void *p, sd_bus_error *) {
        if (sd_bus_message_is_signal(m, settings, "SettingChanged")) {
            const char *group, *key;
            if (sd_bus_message_read(m, "ss", &group, &key) <= 0 ||
                strcmp(group, appearance) || strcmp(key, "color-scheme"))
                return 0;
        }
        unsigned value;
        if (sd_bus_message_read(m, "v", "u", &value) > 0)
            static_cast<TrayTheme *>(p)->scheme = value;
        return 0;
    }
    void start(sd_bus *bus, bool plasma) {
        if (plasma) {
            config = g_get_user_config_dir();
            dataDirs.emplace_back(g_get_user_data_dir());
            for (auto dirs = g_get_system_data_dirs(); *dirs; ++dirs)
                dataDirs.emplace_back(*dirs);
        }
        sd_bus_match_signal(bus, nullptr, portal, path, settings, "SettingChanged", readScheme, this);
        sd_bus_call_method_async(bus, nullptr, portal, path, settings, "ReadOne", readScheme, this,
                                 "ss", appearance, "color-scheme");
    }

    std::string config;
    vector<std::string> dataDirs;
    // Watch file identities too. KConfig replaces files atomically and
    // switching between two dark themes need not change the portal preference.
    struct Stamp {
        ino_t inode{};
        time_t sec{};
        long nsec{};
        off_t size{};
        bool operator==(const Stamp &) const = default;
    };
    std::map<std::string, Stamp> files;
    Tick nextCheck = 0;
    static Stamp stamp(const std::string &file) {
        struct stat st{};
        if (stat(file.c_str(), &st) || !S_ISREG(st.st_mode))
            return {};
        return {st.st_ino, st.st_mtim.tv_sec, st.st_mtim.tv_nsec, st.st_size};
    }
    std::string read(const std::string &file, const char *group, const char *key) {
        auto s = files[file] = stamp(file);
        if (!s.size || s.size > 1024 * 1024)
            return {};
        // KConfig permits nested section names and flags that are invalid
        // in a GKeyFile. Read only the simple scalar fields used here.
        char *contents = nullptr;
        if (!g_file_get_contents(file.c_str(), &contents, nullptr, nullptr))
            return {};
        std::string value, header = std::string("[") + group + "]";
        bool match = false;
        for (char *line = contents, *next; line; line = next) {
            next = strchr(line, '\n');
            if (next)
                *next++ = 0;
            g_strstrip(line);
            if (*line == '[')
                match = header == line;
            else if (match) {
                if (char *equals = strchr(line, '=')) {
                    *equals++ = 0;
                    if (!strcmp(g_strchomp(line), key))
                        value = g_strstrip(equals);
                }
            }
        }
        g_free(contents);
        return value;
    }
    std::optional<Color> color(const std::string &file) {
        auto text = read(file, "Colors:Window", "ForegroundNormal");
        const char *pos = text.data(), *end = pos + text.size();
        Color rgb = 0;
        if (text.size() == 7 && text.front() == '#') {
            auto parsed = std::from_chars(pos + 1, end, rgb, 16);
            if (parsed.ec == std::errc{} && parsed.ptr == end)
                return rgb;
            return {};
        }
        for (int i = 0; i < 3; ++i) {
            while (pos < end && g_ascii_isspace(*pos))
                ++pos;
            unsigned component;
            auto parsed = std::from_chars(pos, end, component);
            if (parsed.ec != std::errc{} || component > 255)
                return {};
            rgb = rgb << 8 | component;
            pos = parsed.ptr;
            while (pos < end && g_ascii_isspace(*pos))
                ++pos;
            if (i < 2 && (pos == end || *pos++ != ','))
                return {};
        }
        return pos == end ? std::optional<Color>(rgb) : std::nullopt;
    }
    std::optional<Color> fromData(const std::string &name, const char *prefix, const char *suffix) {
        if (name.empty() || name == "." || name == ".." || name.find('/') != name.npos)
            return {};
        for (auto &root : dataDirs)
            if (auto c = color(root + prefix + name + suffix))
                return c;
        return {};
    }
    void refresh(Tick tick) {
        if (config.empty() || tick < nextCheck)
            return;
        nextCheck = tick + 2000;
        if (!files.empty() && std::all_of(files.begin(), files.end(), [](const auto &entry) {
                return stamp(entry.first) == entry.second;
            }))
            return;
        files.clear();
        auto style = read(config + "/plasmarc", "Theme", "name");
        plasmaColor = fromData(style.empty() ? "default" : style, "/plasma/desktoptheme/", "/colors");
        auto globals = config + "/kdeglobals";
        if (!plasmaColor)
            plasmaColor = color(globals);
        if (!plasmaColor)
            plasmaColor = fromData(read(globals, "General", "ColorScheme"), "/color-schemes/", ".colors");
    }
};
