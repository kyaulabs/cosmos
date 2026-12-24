#pragma once
#include "panels.hpp"
#ifdef _WIN32
static void previewTrayCard(const TraySummary &summary);
#endif

// Always start with a fresh, disconnected demo. Never load a local profile.
inline void previews(App &app) {
    Fleet fixture;
    Host sample;
    sample.state = State::Online;
    sample.units.push_back({L"nginx", L"loaded", L"failed", L"failed"});
    sample.lastPackages = 1;
    sample.packages.resize(144);
    fixture.hosts.push_back(sample);
    sample.paused = true;
    fixture.hosts.push_back(sample);
    previewTrayCard(TraySummary(fixture, true));
    app.preview(L"preview/overview.png");
    app.preview(L"preview/compact.png", 1140, 730);
    app.plain = app.compact = true;
    app.preview(L"preview/minimal.png", 1280, 800);
    app.plain = app.compact = false;
    app.showHost(3);
    app.preview(L"preview/server.png");
    app.showHost(3, 2);
    app.preview(L"preview/ssh-activity.png");
    app.showHost(3, 3);
    app.preview(L"preview/security-panel.png");
    app.go(Security);
    app.preview(L"preview/security.png");
    app.showReport(3);
    app.preview(L"preview/security-report.png");
    app.preview(L"preview/security-compact.png", 1130, 720);
    app.openTab(1);
    app.preview(L"preview/exchange.png");
    app.openTab(2);
    app.preview(L"preview/host-checks.png");
    app.customize();
    app.preview(L"preview/customize.png");
    app.openTab(3);
    app.preview(L"preview/containers.png");
    app.openFinding(L"docker/metrics");
    app.preview(L"preview/container-detail.png");
    app.openTab(4);
    app.preview(L"preview/guests.png");
    app.openTab(5);
    app.preview(L"preview/hourly.png");
    app.openTab(0);
    app.showDetails(3, Protection::Pacnew);
    app.preview(L"preview/pending-files.png");
    app.close();
    app.showDetails(3, Protection::Baseline);
    app.preview(L"preview/baseline.png");
    app.go(Preferences);
    app.preview(L"preview/settings.png");
    app.transferForm();
    app.preview(L"preview/transfer.png");
    app.setOverlay(TrayOptions);
    app.preview(L"preview/tray.png");
    app.go(Services);
    app.sort = 2;
    app.preview(L"preview/services.png");
    app.go(Updates);
    app.sort = 0;
    app.preview(L"preview/updates.png");
    app.go(Inventory);
    app.hostForm();
    app.preview(L"preview/add-server.png");
    app.close();
    auto &example = *app.demo.get(2);
    example.wireguard = L"198.51.100.42";
    example.viaWireguard = true;
    app.hostForm(example.id);
    app.preview(L"preview/wireguard-edit.png");
    // Show the preferred route and a successful fallback side by side in one inventory.
    app.demo.get(1)->wireguard = L"198.51.100.41";
    app.go(Inventory, wireguardGroup);
    app.preview(L"preview/wireguard.png");
    app.changeMode();
    app.preview(L"preview/live.png");
    app.profiles.next = 4;
    app.profiles.others = {{{2, L"Personal", true}, examples()}, {{3, L"Work", false}, {}}};
    app.setOverlay(Workspace);
    app.preview(L"preview/profiles.png");
}
