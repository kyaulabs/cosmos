#define COSMOS_TEST
#include "../src/wayland/main.cpp"
#include <cassert>

static void checkBus() {
    // dbus-run-session supplies a private bus. Never contact a desktop notification service.
    sd_bus *watch = nullptr;
    assert(sd_bus_open_user(&watch) >= 0);
    assert(sd_bus_request_name(watch, Tray::watcher, 0) >= 0);
    static const sd_bus_vtable mock[] = {SD_BUS_VTABLE_START(0),
                                         SD_BUS_METHOD(
                                             "RegisterStatusNotifierItem", "s", "",
                                             [](sd_bus_message *m, void *, sd_bus_error *) {
                                                 const char *path = nullptr;
                                                 assert(sd_bus_message_read(m, "s", &path) > 0 &&
                                                        !strcmp(path, Tray::path));
                                                 return sd_bus_reply_method_return(m, "");
                                             },
                                             SD_BUS_VTABLE_UNPRIVILEGED),
                                         SD_BUS_VTABLE_END};
    assert(sd_bus_add_object_vtable(watch, nullptr, "/StatusNotifierWatcher", Tray::watcher, mock,
                                    nullptr) >= 0);
    Tray tray;
    int triggered = 0;
    tray.action = [&](int id) { triggered = id; };
    tray.sync(examples(), false, true);
    assert(tray.shown == Badge::Offline && tray.connect() && tray.bus);
    auto drain = [&] {
        while (sd_bus_process(watch, nullptr) > 0) {
        }
        tray.process();
        usleep(1000);
    };
    for (int i = 0; i < 2500 && !tray.installed; i++)
        drain();
    assert(tray.installed);
    auto request = [&](vector<std::string> args) {
        args.insert(args.begin(), {"/usr/bin/busctl", "--user", "--timeout=3s"});
        auto pending = std::async(std::launch::async, monitor::execute, args, 4000, nullptr);
        while (pending.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
            drain();
        auto r = pending.get();
        if (r.code)
            fprintf(stderr, "D-Bus test failed: %s\n", utf8(r.error).c_str());
        assert(!r.code);
        return r.output;
    };
    std::string dest = "org.cosmos.Monitor";
    assert(request({"get-property", dest, Tray::path, Tray::item, "IconPixmap"}).starts_with(L"a(iiay) 5"));
    assert(request({"get-property", dest, Tray::path, Tray::item, "ToolTip"}).find(L"COSMOS") !=
           wstring::npos);
    assert(request({"call", dest, "/Menu", Tray::menu, "GetLayout", "iias", "0", "1", "0"})
               .find(L"Exit COSMOS") != wstring::npos);
    request({"call", dest, Tray::path, Tray::item, "Activate", "ii", "0", "0"});
    assert(triggered == 1);
    request({"call", dest, "/Menu", Tray::menu, "Event", "isvu", "3", "clicked", "s", "test", "0"});
    assert(triggered == 3);
    sd_bus_flush_close_unref(watch);
    for (int i = 0; i < 500 && tray.installed; i++) {
        tray.process();
        usleep(1000);
    }
    assert(!tray.installed);
}
int main() {
    char temp[] = "/tmp/cosmos-test-XXXXXX";
    assert(mkdtemp(temp));
    wstring dir = wide(temp);
    {
        App app;
        app.init();
        assert(app.openProfile(dir) && !app.live);
        auto image = surface(cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 1440, 920));
        auto render = [&] { paintFrame(app, image.get(), 1440, 920, 1); };
        render();
        for (int weight : {400, 600, 0}) {
            app.layoutText(L"Overview 123", 14, weight ? weight : 400, !weight);
            auto iter = pango_layout_get_iter(app.layout);
            auto run = pango_layout_iter_get_run(iter);
            assert(run);
            auto desc = pango_font_describe(run->item->analysis.font);
            assert(!strcmp(pango_font_description_get_family(desc), weight ? "Selawik" : "DM Mono"));
            assert(pango_font_description_get_weight(desc) == (weight ? weight : 400));
            pango_font_description_free(desc);
            pango_layout_iter_free(iter);
        }
        auto click = [&](float x, float y) {
            int id = app.locate(x, y);
            assert(id >= 0);
            app.invoke(id);
            render();
        };
        render();
        click(85, 166);
        assert(app.page == Inventory);
        click(1380, 75);
        assert(app.overlay == ServerForm);
        app.edit(1);
        app.key(0, false, false, L"fixture Ω");
        app.edit(2);
        app.key(0, false, false, L"node.example.test");
        app.key(XKB_KEY_Return, false, false, L"");
        app.mockAt = 1;
        app.update();
        render();
        assert(app.overlay == Inspector && app.demo.hosts.size() == 9);
        app.togglePause(app.selected);
        app.close();
        app.groupForm(false);
        app.edit(1);
        app.key(0, false, false, L"Test group");
        app.key(XKB_KEY_Return, false, false, L"");
        assert(app.groupId == 5);
        app.go(Preferences);
        render();
        click(443, 382);
        click(1340, 78);
        assert(!app.prefs.fish && app.okPath);
        app.changeMode();
        assert(!app.storage.unsaved && app.real.hosts.empty());
        App second;
        assert(!second.openProfile(dir) && second.storage.inUse);
        struct stat st{};
        assert(!stat(utf8(app.storage.file).c_str(), &st) && (st.st_mode & 0777) == 0600);
        bool refused = false;
        try {
            app.preview(nullptr);
        } catch (profile::Invalid) {
            refused = true;
        }
        assert(refused);
    }
    {
        App app;
        assert(app.openProfile(dir) && app.live && !app.prefs.fish && app.real.hosts.empty());
        assert(app.demo.hosts.front().name == L"fixture Ω" && app.demo.hosts.front().paused);
        assert(app.demo.group(5) && app.demo.group(5)->name == L"Test group");
        assert(!truncate(utf8(app.storage.file).c_str(), 8));
    }
    {
        App app;
        assert(!app.openProfile(dir) && app.storage.blocked && !app.live);
        assert(unlink(utf8(app.storage.file).c_str()) == 0);
    }
    assert(!rmdir(temp));
    auto result = monitor::execute({"/usr/bin/printf", "%s", "offline fixture"}, 1000, nullptr);
    assert(!result.code && result.output == L"offline fixture");
    assert(monitor::execute({"/usr/bin/sleep", "10"}, 60, nullptr).code == 254);
    for (auto state : {Badge::Attention, Badge::Offline}) {
        auto image = trayIcon(int(state), 32);
        auto pixels = reinterpret_cast<unsigned *>(cairo_image_surface_get_data(image.get()));
        assert(pixels[24 * 32 + 24] == (state == Badge::Offline ? 0xffff334a : 0xffffce24));
    }
    checkBus();
    puts("Wayland UI, private profile, child deadline, tray pixels, watcher and menu tests passed.");
}
