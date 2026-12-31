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
    app.go(Inventory);
    app.showReport(3, 6);
    app.preview(L"preview/server.png");
    app.preview(L"preview/server-compact.png", 1130, 720);
    app.openTab(7);
    app.preview(L"preview/server-updates.png");
    {
        auto &host = *app.demo.get(3);
        auto original = host;
        host.os = L"Debian GNU/Linux 13 (trixie)";
        host.kernel = L"6.12.10+deb13-amd64";
        host.aurWarning.clear();
        host.packages = {{L"example:amd64", L"1.2-1", L"1.2-1+deb13u1"}};
        app.preview(L"preview/debian.png");
        host = std::move(original);
    }
    app.openTab(5);
    app.eventList = true;
    app.preview(L"preview/ssh-activity.png");
    app.openTab(0, security::Review);
    app.preview(L"preview/security-panel.png");
    app.showReport(0);
    app.hardwareView = true;
    app.preview(L"preview/hardware.png");
    app.preview(L"preview/hardware-compact.png", 1130, 720);
    app.showReport(3, 8);
    app.preview(L"preview/hardware-detail.png");
    app.preview(L"preview/hardware-detail-compact.png", 1130, 720);
    app.go(Security);
    app.preview(L"preview/security.png");
    app.showReport(3);
    app.preview(L"preview/security-report.png");
    app.preview(L"preview/security-compact.png", 1130, 720);
    {
        auto &host = *app.demo.get(3);
        auto original = host;
        host.watch.push_back(L"unbound");
        host.policy.dot = L"ns1.example.com";
        host.evidence.facts[L"dotOrigin"] = host.policy.dot;
        host.evidence.facts[L"dot"] = host.evidence.facts[L"dotOffer"] = L"X25519MLKEM768";
        app.preview(L"preview/unbound.png");
        app.openTab(1);
        app.preview(L"preview/unbound-exchange.png");
        app.preview(L"preview/unbound-compact.png", 1130, 720);
        app.customize();
        app.preview(L"preview/unbound-settings.png", 1130, 720);
        app.close();
        host = std::move(original);
    }
    app.openTab(1);
    app.preview(L"preview/exchange.png");
    app.openTab(2);
    app.preview(L"preview/host-checks.png");
    app.openFinding(L"aide");
    app.preview(L"preview/aide.png");
    app.close();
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
    app.px = app.W / 2 - 92;
    app.py = app.H / 2 - 109 + 5 * 46;
    app.preview(L"preview/baseline-help.png");
    app.px = app.py = -10;
    app.go(Preferences);
    app.preview(L"preview/settings.png");
    // Stage the forms and a client snapshot entirely in memory. Do not pair,
    // start a listener or use a local inventory in offline previews.
    app.beginSharing();
    app.selectedRole = sharing::Role::Server;
    app.setInput(2, L"192.0.2.24");
    app.preview(L"preview/sync-server.png");
    app.selectedRole = sharing::Role::Client;
    app.setInput(1, L"Laptop");
    app.setInput(3, L"Office");
    app.setInput(2, L"monitor.example");
    app.preview(L"preview/sync-client.png");
    app.go(Dashboard);
    app.live = true;
    app.remotes.selected = 1;
    app.remotes.next = 3;
    auto &office = app.remotes.items[1];
    office.name = L"Office";
    office.link.role = sharing::Role::Client;
    office.link.address = L"monitor.example";
    app.remotes.items[2] = {L"Home",true,office.link};
    app.remotes.items[2].link.address = L"home.example";
    app.session().linked = true;
    app.session().lastSync = wallNow();
    app.session().mirror = {{1, L"Personal", false}, app.demo, app.prefs.seconds,
                  app.prefs.updateHours, app.prefs.securityHours};
    app.sessions[2].linked = true;
    app.preview(L"preview/sync-connected.png");
    app.setOverlay(Workspace);
    app.preview(L"preview/sync-profiles.png");
    app.close();
    app.sessions.clear();
    app.remotes = {};
    app.live = false;
    app.selectedRole = sharing::Role::Standalone;
    for (int index : {1, 2, 4})
        app.setInput(index, L"");
    app.go(Preferences);
    app.transferForm();
    app.preview(L"preview/transfer.png");
    app.setOverlay(TrayOptions);
#ifndef _WIN32
    app.tray.installed = true;
#endif
    app.preview(L"preview/tray.png");
    app.tray.monochrome = true;
#ifndef _WIN32
    app.tray.theme.plasmaColor = 0x9090ab;
#endif
    app.trayImages = {};
    app.preview(L"preview/tray-white.png");
    app.tray.blackIcon = true;
#ifndef _WIN32
    app.tray.theme.plasmaColor = 0x24273a;
#endif
    app.trayImages = {};
    app.preview(L"preview/tray-black.png");
    app.tray.monochrome = app.tray.blackIcon = false;
    app.trayImages = {};
#ifndef _WIN32
    app.tray.theme.plasmaColor.reset();
    app.tray.installed = false;
    app.preview(L"preview/gnome.png");
#endif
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
