#pragma once
#include "panels.hpp"

// Always start with a fresh, disconnected demo. Never load a local profile.
inline void previews(App &app) {
    app.preview(L"preview/overview.png");
    app.preview(L"preview/compact.png", 1140, 730);
    app.plain = app.compact = true;
    app.preview(L"preview/minimal.png", 1280, 800);
    app.plain = app.compact = false;
    app.showHost(3);
    app.preview(L"preview/server.png");
    app.go(Preferences);
    app.preview(L"preview/settings.png");
    app.setOverlay(TrayOptions);
    app.preview(L"preview/tray.png");
    app.go(Services);
    app.preview(L"preview/services.png");
    app.go(Updates);
    app.preview(L"preview/updates.png");
    app.go(Inventory);
    app.hostForm();
    app.preview(L"preview/add-server.png");
    app.close();
    app.changeMode();
    app.preview(L"preview/live.png");
}
