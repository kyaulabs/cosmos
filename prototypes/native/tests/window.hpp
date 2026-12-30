#pragma once

// Use an empty local folder. No server profile is needed for desktop state.
static void checkWindowState(const wstring &dir) {
    {
        App first;
        assert(first.openProfile(dir));
        assert(!first.windowState.hidden && !first.windowState.width);
        assert(!first.tray.monochrome && !first.tray.blackIcon);
        first.rememberSize(1440, 1118);
        assert(first.saveWindowAt);
        first.rememberHidden(true);
        assert(!first.saveWindowAt && !first.storage.unsaved);
    }
    {
        App hidden;
        assert(hidden.openProfile(dir));
        auto &s = hidden.windowState;
        assert(s.hidden && s.width == 1440 && s.height == 1118 && s.dpi == 96);
        assert(!hidden.tray.monochrome && !hidden.tray.blackIcon);
        hidden.tray.monochrome = hidden.tray.blackIcon = true;
        hidden.saveTrayStyle();
        auto saved = hidden.storage.loadWindow();
        assert(saved.hidden && saved.monochrome && saved.blackIcon && !hidden.saveWindowAt);
#ifdef _WIN32
        assert(!fileExists(hidden.storage.file));
#else
        assert(access(utf8(hidden.storage.file).c_str(), F_OK) < 0 && errno == ENOENT);
#endif
        hidden.rememberHidden(false);
        assert(!hidden.storage.loadWindow().hidden);
        hidden.rememberSize(1511, 1033, 120);
        hidden.rememberSize(0, 0);
        // Exit before the resize timer runs.
    }
    {
        App visible;
        assert(visible.openProfile(dir));
        auto &s = visible.windowState;
        assert(!s.hidden && s.width == 1511 && s.height == 1033 && s.dpi == 120);
        assert(visible.tray.monochrome && visible.tray.blackIcon);
        visible.capture = true;
        visible.rememberSize(1440, 920);
        visible.rememberHidden(true);
        assert(s.height == 1033 && !s.hidden);
    }
    for (bool mono : {false, true})
        for (bool black : {false, true}) {
            auto raw = profile::WindowState{1440, 1118, 96, true, mono, black}.encode();
            assert(raw.front() == (mono || black ? 2 : 1));
            auto saved = profile::WindowState::decode(raw);
            assert(saved.hidden && saved.monochrome == mono && saved.blackIcon == black);
            if (mono || black) {
                for (int index : {5, 6}) {
                    auto invalid = raw;
                    invalid[index * sizeof(uint32_t)] = 2;
                    assert(!profile::WindowState::decode(invalid).hidden);
                }
                raw.pop_back();
                assert(!profile::WindowState::decode(raw).hidden);
            }
        }
    auto bytes = profile::WindowState{1440, 1118, 96, true}.encode();
    bytes.pop_back();
    assert(!profile::WindowState::decode(bytes).hidden);
    assert(!profile::WindowState::decode(profile::WindowState{0, 800, 96, true}.encode()).hidden);
    assert(!profile::WindowState::decode(profile::WindowState{1440, 1118, 0, true}.encode()).hidden);
    puts("Window size, tray state and style, immediate exit and invalid placement checks passed.");
}
