#pragma once

// Exercise the actual header and row hit regions with both native renderers.
static void checkLists(App &app, auto render) {
    auto original = std::move(app.demo);
    app.demo = examples();
    auto &hosts = app.demo.hosts;
    hosts.resize(2);
    hosts[0].name = L"Alpha";
    hosts[1].name = L"Beta";
    hosts[0].units = {{L"zeta", L"loaded", L"active", L"running"}};
    hosts[1].units = {{L"alpha", L"loaded", L"failed", L"failed"}};
    hosts[0].packages = {{L"zeta", L"1.10-1", L"2.9-1"}};
    hosts[1].packages = {{L"alpha", L"1.9-1", L"2.10-1"}};
    hosts[0].lastGood = hosts[1].lastPackages = 1;
    hosts[1].lastGood = hosts[0].lastPackages = 2;
    auto click = [&](float x, float y) {
        int id = app.locate(x, y);
        assert(id >= 0);
        app.invoke(id);
        render();
    };
    const float columns[] = {.1f, .35f, .55f, .75f, .91f};
    const int first[][5] = {{2, 1, 2, 2, 2}, {2, 1, 2, 1, 1}};
    for (auto page : {Services, Updates}) {
        app.go(page);
        render();
        float left = app.railW + app.margin + 21, width = app.W - app.railW - 2 * app.margin - 42;
        float header = app.H < 800 ? 185.f : 213.f;
        for (int i = 0; i < 5; ++i) {
            for (bool reverse : {false, true}) {
                app.scroll = 3;
                click(left + columns[i] * width, header);
                assert(app.sort == i && app.reverse == reverse && app.scroll == 0);
                click(left + 25, header + 46);
                int expected = first[page == Updates][i];
                assert(app.overlay == Inspector && app.selected == (reverse ? 3 - expected : expected));
                assert(app.section == (page == Updates));
                app.close();
                render();
            }
        }
        app.setInput(0, L"Beta");
        app.filter = page == Services ? 1 : 0;
        render();
        click(left + 25, header);
        click(left + 25, header + 46);
        assert(app.selected == 2 && app.inputs[0].value == L"Beta");
        assert(app.filter == (page == Services ? 1 : 0));
    }
    app.demo = std::move(original);
    app.go(Preferences);
    render();
    assert(app.proposed.seconds == 300);
    int offset = 345;
    for (int seconds : {300, 600, 900, 1800}) {
        click(app.W - app.margin - 26 - offset, app.H < 800 ? 518.f : 534.f);
        assert(app.proposed.seconds == seconds);
        offset -= 100;
    }
    app.go(Dashboard);
    render();
}

static void checkIntervals() {
    assert(versionLess(L"1.9-2", L"1.9-12"));
    assert(versionLess(L"12.0", L"1:1.0"));
    assert(!versionLess(L"1.10", L"1.9"));
    assert(Prefs{}.seconds == 300);
    for (int seconds : {30, 60, 300, 600, 900, 1800, 0, 120, 601, 1801}) {
        profile::Options options, restored;
        options.prefs.seconds = seconds;
        profile::Writer writer;
        writer.encode(options, Fleet{}, Fleet{});
        profile::Reader reader{writer.bytes};
        Fleet demo, real;
        bool valid = reader.decode(restored, demo, real);
        if (seconds == 0 || seconds == 120 || seconds == 601 || seconds == 1801)
            assert(!valid);
        else
            assert(valid && restored.prefs.seconds == max(300, seconds));
    }
}
