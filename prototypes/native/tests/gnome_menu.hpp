#pragma once
#include <cassert>

// GNOME AppIndicator fetches only structural fields first and batches the rest.
static void checkGnomeMenu(Tray &tray, sd_bus *watch, auto &request, auto &drain) {
    constexpr auto dest = "org.cosmos.Monitor";
    bool originalAlerts = tray.enabled, originalRefresh = tray.canRefresh;
    tray.enabled = false;
    tray.syncMenu(true);
    auto layout = request({"--", "call", dest, "/Menu", Tray::menu, "GetLayout", "iias",
                           "0", "-1", "2", "type", "children-display"});
    assert(layout.find(L"submenu") != wstring::npos && layout.find(L"separator") != wstring::npos);
    assert(layout.find(L"icon-data") == wstring::npos && layout.find(L"label") == wstring::npos);
    auto properties = [&] {
        return request({"call", dest, "/Menu", Tray::menu, "GetGroupProperties", "aias",
                        "4", "1", "2", "3", "6", "0"});
    };
    auto items = properties();
    assert(items.find(L"Open COSMOS") != wstring::npos && items.find(L"137 80 78 71") != wstring::npos);
    assert(items.find(L"Check now") != wstring::npos && items.find(L"true") != wstring::npos);
    assert(items.find(L"Enable notifications") != wstring::npos && items.find(L"separator") != wstring::npos);
    assert(items.find(L"Exit COSMOS") == wstring::npos);
    auto labels = request({"call", dest, "/Menu", Tray::menu, "GetGroupProperties", "aias",
                           "2", "1", "99", "1", "label"});
    assert(labels.find(L"Open COSMOS") != wstring::npos && labels.find(L"icon-data") == wstring::npos);

    sd_bus_slot *slot = nullptr;
    bool changed = false;
    auto updated = [](sd_bus_message *m, void *p, sd_bus_error *) {
        int first, second, enabled;
        const char *key, *label, *title;
        if (sd_bus_message_read(m, "a(ia{sv})a(ias)", 2, &first, 1, &key, "b", &enabled,
                                &second, 1, &label, "s", &title, 0) > 0)
            *static_cast<bool *>(p) = first == 2 && !strcmp(key, "enabled") && !enabled &&
                                      second == 3 && !strcmp(label, "label") &&
                                      !strcmp(title, "Mute notifications");
        return 0;
    };
    assert(sd_bus_match_signal(watch, &slot, nullptr, "/Menu", Tray::menu,
                               "ItemsPropertiesUpdated", updated, &changed) >= 0);
    tray.enabled = true;
    tray.syncMenu(false);
    for (int i = 0; i < 500 && !changed; ++i)
        drain();
    sd_bus_slot_unref(slot);
    assert(changed);
    items = properties();
    assert(items.find(L"false") != wstring::npos && items.find(L"Mute notifications") != wstring::npos);
    tray.enabled = originalAlerts;
    tray.syncMenu(originalRefresh);
}
