#pragma once
#include <glib.h>
#include <sys/stat.h>
#include <unistd.h>

namespace desktop {
inline constexpr char appId[] = "org.cosmos.Monitor";

// The distribution packages already own their launcher and icon. Avoid
// installing a user-local desktop file that shadows future package updates.
inline bool packagedLauncher() {
    static const bool installed = [] {
        auto path = g_file_read_link("/proc/self/exe", nullptr);
        bool packaged = path && std::string_view(path) == "/usr/bin/cosmos" &&
            g_file_test("/usr/share/applications/org.cosmos.Monitor.desktop", G_FILE_TEST_IS_REGULAR);
        g_free(path);
        return packaged;
    }();
    return installed;
}

// A version-independent ELF note lets Dolphin identify this binary even after a rename.
// Require both ELF magic and this marker. Never associate names or all ELF files with COSMOS.
struct Note {
    uint32_t namesz, descsz, type;
    char owner[8], descriptor[28];
};
[[gnu::used, gnu::retain, gnu::section(".note.cosmos"), gnu::aligned(4)]]
static const Note identity{7, sizeof("org.cosmos.Monitor.elf.v1"), 1, "COSMOS",
                           "org.cosmos.Monitor.elf.v1"};

inline constexpr char mimeXml[] = R"(<?xml version="1.0" encoding="UTF-8"?>
<mime-info xmlns="http://www.freedesktop.org/standards/shared-mime-info">
  <mime-type type="application/x-cosmos-monitor">
    <comment>COSMOS monitor</comment>
    <sub-class-of type="application/x-executable"/>
    <icon name="org.cosmos.Monitor"/>
    <magic priority="95">
      <match type="string" value="\x7fELF" offset="0">
        <match type="string" value="org.cosmos.Monitor.elf.v1" offset="64:3968"/>
      </match>
    </magic>
  </mime-type>
</mime-info>
)";

// Escape the two layers of desktop-entry quoting. Exec is a single literal path.
inline std::string launcher(const std::string &path) {
    if (path.empty() || path.front() != '/' || path.find_first_of("\r\n") != path.npos ||
        !g_utf8_validate(path.c_str(), -1, nullptr))
        return {};
    std::string result = "[Desktop Entry]\nType=Application\nName=COSMOS\nIcon=org.cosmos.Monitor\n"
                         "Terminal=false\nCategories=Network;Monitor;\nX-GNOME-UsesNotifications=true\n"
                         "X-COSMOS-Managed=true\nExec=\"";
    for (char ch : path) {
        if (ch == '"' || ch == '$' || ch == '`' || ch == '\\')
            result += "\\\\";
        if (ch == '\\' || ch == '%')
            result += ch;
        result += ch;
    }
    return result + "\"\n";
}

inline bool refreshMime(const std::string &directory) {
    char program[] = "update-mime-database";
    char *argv[] = {program, const_cast<char *>(directory.c_str()), nullptr};
    int status = 0;
    return g_spawn_sync(nullptr, argv, nullptr, G_SPAWN_SEARCH_PATH, nullptr, nullptr, nullptr, nullptr,
                        &status, nullptr) &&
           g_spawn_check_wait_status(status, nullptr);
}

// Install only on explicit request. XDG data files belong to the desktop, separate from the profile.
inline const char *configure(bool remove) {
    std::string data = g_get_user_data_dir();
    if (data.empty() || data.front() != '/' || data == "/")
        return "No usable XDG data directory.";
    auto desktop = data + "/applications/org.cosmos.Monitor.desktop";
    auto icon = data + "/icons/hicolor/256x256/apps/org.cosmos.Monitor.png";
    auto mime = data + "/mime/packages/org.cosmos.Monitor.xml";
    auto program = g_find_program_in_path("update-mime-database");
    if (!program)
        return "Install shared-mime-info to register the icon.";
    g_free(program);
    auto current = g_file_read_link("/proc/self/exe", nullptr);
    auto entry = launcher(current ? current : "");
    g_free(current);
    if (entry.empty())
        return "Cannot determine the executable path.";
    auto png = iconPng(256);
    if (png.empty())
        return "Cannot create the COSMOS icon.";

    struct File {
        std::string path;
        std::string_view content, marker;
    };
    const File files[] = {{icon, png, png},
                          {mime, mimeXml, "application/x-cosmos-monitor"},
                          {desktop, entry, "\nX-COSMOS-Managed=true\n"}};
    for (const auto &file : files) {
        struct stat st{};
        if (lstat(file.path.c_str(), &st) != 0 && errno == ENOENT)
            continue;
        char *bytes = nullptr;
        gsize length = 0;
        if (!S_ISREG(st.st_mode) || st.st_uid != geteuid() || st.st_size > 1024 * 1024 ||
            !g_file_get_contents(file.path.c_str(), &bytes, &length, nullptr))
            return "Cannot update an existing desktop file.";
        bool ours = std::string_view(bytes, length).find(file.marker) != std::string_view::npos;
        g_free(bytes);
        if (!ours)
            return "An existing desktop file belongs to another application.";
    }
    for (const auto &file : files) {
        if (remove) {
            if (unlink(file.path.c_str()) && errno != ENOENT)
                return "Cannot remove desktop integration.";
        } else if (g_mkdir_with_parents(file.path.substr(0, file.path.rfind('/')).c_str(), 0755) ||
                   !g_file_set_contents_full(file.path.c_str(), file.content.data(), file.content.size(),
                                             G_FILE_SET_CONTENTS_CONSISTENT, 0644, nullptr))
            return "Cannot write the desktop launcher or icon.";
    }
    if (g_file_test((data + "/mime").c_str(), G_FILE_TEST_IS_DIR) && !refreshMime(data + "/mime"))
        return "Could not refresh the file icon cache. Try again.";
    return nullptr;
}
} // namespace desktop
