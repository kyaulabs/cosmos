#pragma once
#include <systemd/sd-bus.h>
#include <arpa/inet.h>
#include <functional>
#include <string_view>
#include "card.hpp"
#include "desktop.hpp"
#include "tray_theme.hpp"

// Plasma's StatusNotifierWatcher owns no application state. Re-register if the shell restarts.
struct Tray : TrayStyle {
    static constexpr auto watcher = "org.kde.StatusNotifierWatcher";
    static constexpr auto path = "/StatusNotifierItem";
    static constexpr auto item = "org.kde.StatusNotifierItem";
    static constexpr auto menu = "com.canonical.dbusmenu";
    sd_bus *bus = nullptr;
    bool enabled = true, includeUpdates = true, installed = false;
    // Give the watcher time to answer before falling back to a visible window.
    Tick registerUntil = 0;
    Badge shown = Badge::Clear;
    TrayTheme theme;
    std::optional<Color> shownTint;
    std::optional<Color> iconTint() const {
        return monochrome ? std::optional<Color>(theme.foreground()) : std::nullopt;
    }
    std::string tooltip, activationToken;
    std::optional<TraySummary> previous;
    static bool isPlasma() {
        auto desktop = getenv("XDG_CURRENT_DESKTOP");
        return desktop ? (":" + std::string(desktop) + ":").find(":KDE:") != std::string::npos
                       : getenv("KDE_FULL_SESSION") != nullptr;
    }
    bool graphical = isPlasma();
    bool menuEnabled = true, canRefresh = false;
    unsigned revision = 1;
    std::function<void(int)> action;
    std::function<void()> toggle;
    ~Tray() { sd_bus_flush_close_unref(bus); }
    static int pixmaps(sd_bus_message *m, Badge state, std::optional<Color> tint) {
        sd_bus_message_open_container(m, 'a', "(iiay)");
        for (int size : {16, 22, 32, 48, 64}) {
            auto icon = trayIcon(int(state), size, tint);
            auto pixels = reinterpret_cast<uint32_t *>(cairo_image_surface_get_data(icon.get()));
            vector<uint32_t> argb(size * size);
            for (int i = 0; i < size * size; ++i)
                argb[i] = htonl(pixels[i]);
            sd_bus_message_open_container(m, 'r', "iiay");
            sd_bus_message_append(m, "ii", size, size);
            sd_bus_message_append_array(m, 'y', argb.data(), argb.size() * 4);
            sd_bus_message_close_container(m);
        }
        return sd_bus_message_close_container(m);
    }
    static int property(sd_bus *, const char *, const char *, const char *key, sd_bus_message *m, void *p,
                        sd_bus_error *) {
        auto &t = *static_cast<Tray *>(p);
        std::string_view k(key);
        if (k == "IconPixmap")
            return pixmaps(m, t.shown, t.iconTint());
        if (k == "ToolTip") {
            // An empty title makes Plasma discard the entire tooltip. A zero-width
            // space leaves the card's wordmark as the only visible title.
            const char *title = t.tooltip.starts_with("<img ") ? "\u200b" : "COSMOS";
            return sd_bus_message_append(m, "(sa(iiay)ss)", "", 0, title, t.tooltip.c_str());
        }
        if (k == "Menu")
            return sd_bus_message_append(m, "o", "/Menu");
        if (k == "ItemIsMenu")
            return sd_bus_message_append(m, "b", 0);
        if (k == "Version")
            return sd_bus_message_append(m, "u", 3u);
        if (k == "WindowId")
            return sd_bus_message_append(m, "i", 0);
        return sd_bus_message_append(m, "s",
                                     k == "Category"   ? "SystemServices"
                                     : k == "Status"   ? "Active"
                                     : k == "IconName" ? ""
                                     : k == "Id"       ? "cosmos"
                                                       : "COSMOS");
    }
    static int activate(sd_bus_message *m, void *p, sd_bus_error *) {
        auto &t = *static_cast<Tray *>(p);
        int id = 1;
        std::string_view method(sd_bus_message_get_member(m));
        if (method == "Event") {
            const char *event = nullptr;
            if (sd_bus_message_read(m, "is", &id, &event) < 0)
                return -EINVAL;
            if (strcmp(event, "clicked"))
                id = 0;
        } else if (method == "SecondaryActivate")
            id = 2;
        int result = sd_bus_reply_method_return(m, "");
        if (method == "Activate") {
            if (t.toggle)
                t.toggle();
        } else if (id >= 1 && id <= 5 && (id != 2 || t.canRefresh) && t.action)
            t.action(id);
        return result;
    }
    // GNOME AppIndicator reads the structure first, then requests item properties in a batch.
    enum MenuField { Children = 1, Type = 2, Label = 4, IconData = 8, Enabled = 16 };
    static unsigned menuFields(sd_bus_message *request) {
        sd_bus_message_enter_container(request, 'a', "s");
        unsigned fields = 0;
        bool all = true;
        const char *name;
        while (sd_bus_message_read_basic(request, 's', &name) > 0) {
            all = false;
            std::string_view key(name);
            if (key == "children-display")
                fields |= Children;
            else if (key == "type")
                fields |= Type;
            else if (key == "label")
                fields |= Label;
            else if (key == "icon-data")
                fields |= IconData;
            else if (key == "enabled")
                fields |= Enabled;
        }
        sd_bus_message_exit_container(request);
        return all ? ~0u : fields;
    }
    const char *alertLabel() const { return enabled ? "Mute notifications" : "Enable notifications"; }
    void menuProperties(sd_bus_message *m, int id, unsigned fields) const {
        sd_bus_message_append(m, "i", id);
        sd_bus_message_open_container(m, 'a', "{sv}");
        if (id == 0 && (fields & Children))
            sd_bus_message_append(m, "{sv}", "children-display", "s", "submenu");
        if (id == 6 && (fields & Type))
            sd_bus_message_append(m, "{sv}", "type", "s", "separator");
        if (id >= 1 && id <= 5 && (fields & Label)) {
            const char *labels[] = {"Open COSMOS", "Check now", alertLabel(),
                                    "Test notification", "Exit COSMOS"};
            sd_bus_message_append(m, "{sv}", "label", "s", labels[id - 1]);
        }
        static const auto png = iconPng(32);
        if (id == 1 && (fields & IconData) && !png.empty()) {
            sd_bus_message_open_container(m, 'e', "sv");
            sd_bus_message_append(m, "s", "icon-data");
            sd_bus_message_open_container(m, 'v', "ay");
            sd_bus_message_append_array(m, 'y', png.data(), png.size());
            sd_bus_message_close_container(m);
            sd_bus_message_close_container(m);
        }
        if (id == 2 && (fields & Enabled))
            sd_bus_message_append(m, "{sv}", "enabled", "b", int(canRefresh));
        sd_bus_message_close_container(m);
    }
    static int groupProperties(sd_bus_message *request, void *p, sd_bus_error *) {
        auto &t = *static_cast<Tray *>(p);
        sd_bus_message_enter_container(request, 'a', "i");
        int id;
        unsigned mask = 0;
        bool all = true;
        while (sd_bus_message_read_basic(request, 'i', &id) > 0) {
            all = false;
            if (id >= 0 && id <= 6)
                mask |= 1u << id;
        }
        sd_bus_message_exit_container(request);
        auto fields = menuFields(request);
        sd_bus_message *m = nullptr;
        int r = sd_bus_message_new_method_return(request, &m);
        if (r < 0)
            return r;
        sd_bus_message_open_container(m, 'a', "(ia{sv})");
        for (id = 0; id <= 6; ++id) {
            if (!all && !(mask & (1u << id)))
                continue;
            sd_bus_message_open_container(m, 'r', "ia{sv}");
            t.menuProperties(m, id, fields);
            sd_bus_message_close_container(m);
        }
        sd_bus_message_close_container(m);
        r = sd_bus_send(nullptr, m, nullptr);
        sd_bus_message_unref(m);
        return r;
    }
    static int layout(sd_bus_message *request, void *p, sd_bus_error *) {
        auto &t = *static_cast<Tray *>(p);
        int parent, depth;
        if (sd_bus_message_read(request, "ii", &parent, &depth) <= 0 || parent < 0 || parent > 6)
            return -EINVAL;
        auto fields = menuFields(request);
        sd_bus_message *m = nullptr;
        int r = sd_bus_message_new_method_return(request, &m);
        if (r < 0)
            return r;
        sd_bus_message_append(m, "u", t.revision);
        sd_bus_message_open_container(m, 'r', "ia{sv}av");
        t.menuProperties(m, parent, fields);
        sd_bus_message_open_container(m, 'a', "v");
        if (!parent && depth != 0) {
            for (int id : {1, 6, 2, 3, 4, 5}) {
                sd_bus_message_open_container(m, 'v', "(ia{sv}av)");
                sd_bus_message_open_container(m, 'r', "ia{sv}av");
                t.menuProperties(m, id, fields);
                sd_bus_message_append(m, "av", 0);
                sd_bus_message_close_container(m);
                sd_bus_message_close_container(m);
            }
        }
        sd_bus_message_close_container(m);
        sd_bus_message_close_container(m);
        r = sd_bus_send(nullptr, m, nullptr);
        sd_bus_message_unref(m);
        return r;
    }
    static int about(sd_bus_message *m, void *, sd_bus_error *) {
        return sd_bus_reply_method_return(m, "b", 0);
    }
    static int registration(sd_bus_message *m, void *p, sd_bus_error *) {
        auto &t = *static_cast<Tray *>(p);
        t.registerUntil = 0;
        t.installed = !sd_bus_message_is_method_error(m, nullptr);
        return 1;
    }
    void subscribe() {
        installed = false;
        int r = sd_bus_call_method_async(bus, nullptr, watcher, "/StatusNotifierWatcher", watcher,
                                         "RegisterStatusNotifierItem", registration, this, "s", path);
        registerUntil = r < 0 ? 0 : now() + 2000;
    }
    static int changed(sd_bus_message *m, void *p, sd_bus_error *) {
        const char *name, *oldOwner, *owner;
        auto &t = *static_cast<Tray *>(p);
        if (sd_bus_message_read(m, "sss", &name, &oldOwner, &owner) > 0 && !strcmp(name, watcher)) {
            t.installed = false;
            if (*owner)
                t.subscribe();
        }
        return 0;
    }
    // Forward the launcher's one-use token to the instance that owns the window.
    static int launch(sd_bus_message *m, void *p, sd_bus_error *) {
        auto &t = *static_cast<Tray *>(p);
        if (sd_bus_message_enter_container(m, 'a', "{sv}") <= 0)
            return -EINVAL;
        const char *key, *token;
        std::string pending;
        while (sd_bus_message_enter_container(m, 'e', "sv") > 0) {
            if (sd_bus_message_read(m, "s", &key) <= 0)
                return -EINVAL;
            if (!strcmp(key, "activation-token")) {
                if (sd_bus_message_read(m, "v", "s", &token) <= 0 || strlen(token) > 1024)
                    return -EINVAL;
                pending = token;
            } else if (sd_bus_message_skip(m, "v") < 0)
                return -EINVAL;
            sd_bus_message_exit_container(m);
        }
        t.activationToken = std::move(pending);
        if (t.action)
            t.action(1);
        return sd_bus_reply_method_return(m, "");
    }
    bool connect(const std::string &startup = {}) {
        constexpr auto appPath = "/org/cosmos/Monitor";
        constexpr auto application = "org.freedesktop.Application";
        static const sd_bus_vtable launcher[] = {
            SD_BUS_VTABLE_START(0),
            SD_BUS_METHOD("Activate", "a{sv}", "", launch, SD_BUS_VTABLE_UNPRIVILEGED),
            SD_BUS_VTABLE_END};
        if (startup.size() <= 1024 && g_utf8_validate(startup.c_str(), -1, nullptr))
            activationToken = startup;
        static const sd_bus_vtable properties[] = {
            SD_BUS_VTABLE_START(0),
            SD_BUS_PROPERTY("Category", "s", property, 0, 0),
            SD_BUS_PROPERTY("Id", "s", property, 0, 0),
            SD_BUS_PROPERTY("Title", "s", property, 0, 0),
            SD_BUS_PROPERTY("Status", "s", property, 0, 0),
            SD_BUS_PROPERTY("WindowId", "i", property, 0, 0),
            SD_BUS_PROPERTY("IconName", "s", property, 0, 0),
            SD_BUS_PROPERTY("IconPixmap", "a(iiay)", property, 0, 0),
            SD_BUS_PROPERTY("ToolTip", "(sa(iiay)ss)", property, 0, 0),
            SD_BUS_PROPERTY("ItemIsMenu", "b", property, 0, 0),
            SD_BUS_PROPERTY("Menu", "o", property, 0, 0),
            SD_BUS_METHOD("Activate", "ii", "", activate, SD_BUS_VTABLE_UNPRIVILEGED),
            SD_BUS_METHOD("SecondaryActivate", "ii", "", activate, SD_BUS_VTABLE_UNPRIVILEGED),
            SD_BUS_METHOD("ContextMenu", "ii", "", activate, SD_BUS_VTABLE_UNPRIVILEGED),
            SD_BUS_SIGNAL("NewIcon", "", 0),
            SD_BUS_SIGNAL("NewToolTip", "", 0),
            SD_BUS_VTABLE_END};
        static const sd_bus_vtable actions[] = {
            SD_BUS_VTABLE_START(0),
            SD_BUS_PROPERTY("Version", "u", property, 0, 0),
            SD_BUS_METHOD("GetLayout", "iias", "u(ia{sv}av)", layout, SD_BUS_VTABLE_UNPRIVILEGED),
            SD_BUS_METHOD("GetGroupProperties", "aias", "a(ia{sv})", groupProperties,
                          SD_BUS_VTABLE_UNPRIVILEGED),
            SD_BUS_METHOD("Event", "isvu", "", activate, SD_BUS_VTABLE_UNPRIVILEGED),
            SD_BUS_METHOD("AboutToShow", "i", "b", about, SD_BUS_VTABLE_UNPRIVILEGED),
            SD_BUS_SIGNAL("ItemsPropertiesUpdated", "a(ia{sv})a(ias)", 0),
            SD_BUS_SIGNAL("LayoutUpdated", "ui", 0),
            SD_BUS_VTABLE_END};
        if (sd_bus_open_user(&bus) < 0)
            return true;
        constexpr auto service = desktop::appId;
        int result = sd_bus_request_name(bus, service, 0);
        if (result == -EEXIST) {
            // Launching another copy means Open COSMOS, even if the window is already visible.
            sd_bus_call_method_async(bus, nullptr, service, appPath, application, "Activate", nullptr,
                                     nullptr, "a{sv}", 1, "activation-token", "s", activationToken.c_str());
            sd_bus_flush(bus);
            return false;
        }
        if (result < 0 ||
            sd_bus_add_object_vtable(bus, nullptr, appPath, application, launcher, this) < 0 ||
            sd_bus_add_object_vtable(bus, nullptr, path, item, properties, this) < 0 ||
            sd_bus_add_object_vtable(bus, nullptr, "/Menu", menu, actions, this) < 0 ||
            sd_bus_match_signal(bus, nullptr, "org.freedesktop.DBus", "/org/freedesktop/DBus",
                                "org.freedesktop.DBus", "NameOwnerChanged", changed, this) < 0) {
            bus = sd_bus_close_unref(bus);
            return true;
        }
        theme.start(bus, isPlasma());
        subscribe();
        return true;
    }
    void sync(const Fleet &f, bool force = false) {
        sync(TraySummary(f, includeUpdates), force);
        syncMenu(f.canRefresh(), force);
    }
    bool syncIcon(Badge badge, bool force = false) {
        if (monochrome && !shownTint)
            theme.refresh(now());
        if (!force && shown == badge && shownTint == iconTint())
            return false;
        shown = badge;
        shownTint = iconTint();
        if (bus)
            sd_bus_emit_signal(bus, path, item, "NewIcon", "");
        return true;
    }
    void sync(const TraySummary &summary, bool force = false) {
        syncIcon(summary.badge, force);
        if (force || previous != summary) {
            previous = summary;
            tooltip.clear();
            if (graphical) {
                try {
                    tooltip = plasmaTip(summary);
                } catch (const std::exception &) {
                    graphical = false;
                }
            }
            if (tooltip.empty())
                tooltip = utf8(summary.tooltipBody());
            if (bus)
                sd_bus_emit_signal(bus, path, item, "NewToolTip", "");
        }
    }
    void syncMenu(bool available, bool force = false) {
        if (force || menuEnabled != enabled || available != canRefresh) {
            canRefresh = available;
            menuEnabled = enabled;
            if (bus) {
                sd_bus_emit_signal(bus, "/Menu", menu, "ItemsPropertiesUpdated", "a(ia{sv})a(ias)",
                                   2, 2, 1, "enabled", "b", int(canRefresh), 3, 1, "label", "s", alertLabel(), 0);
                sd_bus_emit_signal(bus, "/Menu", menu, "LayoutUpdated", "ui", ++revision, 0);
            }
        }
    }
    bool process() {
        if (!bus)
            return false;
        int result;
        while ((result = sd_bus_process(bus, nullptr)) > 0) {
        }
        if (result < 0) {
            bus = sd_bus_close_unref(bus);
            installed = false;
        }
        // Handle live palette updates here so the window invalidates its
        // cached preview even if a monitoring refresh falls on the same tick.
        if (monochrome)
            theme.refresh(now());
        return syncIcon(shown);
    }
    bool balloon(const wstring &title, const wstring &text) {
        if (!bus)
            return false;
        auto escaped = g_markup_escape_text(utf8(text).c_str(), -1);
        int result = sd_bus_call_method_async(
            bus, nullptr, "org.freedesktop.Notifications", "/org/freedesktop/Notifications",
            "org.freedesktop.Notifications", "Notify", nullptr, nullptr, "susssasa{sv}i", "COSMOS", 0u,
            desktop::appId, utf8(title).c_str(), escaped, 0, 1, "desktop-entry", "s", desktop::appId, -1);
        g_free(escaped);
        return result >= 0;
    }
    bool test() { return balloon(L"COSMOS · Test notification", L"This is a test notification."); }
};
