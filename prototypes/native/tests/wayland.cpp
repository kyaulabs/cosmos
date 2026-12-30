#define COSMOS_TEST
#include "../src/wayland/main.cpp"
#include <cassert>
#include <fstream>
#include <sys/socket.h>
#include <sys/un.h>
#include "server_edits.hpp"
#include "lists.hpp"
#include "gnome_menu.hpp"
#include "distro_security.hpp"
#include "window.hpp"
#include "transfer.hpp"
#include "sharing.hpp"

static void checkGnomeDesktop() {
    auto entry = desktop::launcher("/usr/bin/cosmos");
    assert(entry.find("\nX-GNOME-UsesNotifications=true\n") != std::string::npos);
    Window::Offer offer;
    offer.add("UTF8_STRING");
    assert(offer.mime == "UTF8_STRING");
    offer.add("text/plain;charset=UTF-8");
    offer.add("text/plain");
    assert(offer.mime == "text/plain;charset=UTF-8");
    App app;
    Window window(app);
    app.windowState.hidden = true;
    assert(window.needsWindow());
    app.tray.installed = true;
    assert(!window.needsWindow());
    app.tray.installed = false;
    assert(window.needsWindow());
}

static void checkResizeGrips() {
    App app;
    Window window(app);
    window.configure(940, 600, {});
    // Smallest window and fractional display scaling. Wayland motion is already in surface units.
    app.zoom = 940.f / 1130;
    window.density = 1.5f;
    auto check = [&](double x, double y, uint32_t expected, const char *cursor) {
        window.motion(wl_fixed_from_double(x), wl_fixed_from_double(y));
        auto grip = window.resizeGrip();
        assert(grip.edge == expected && !strcmp(grip.name, cursor));
    };
    check(6, 280, XDG_TOPLEVEL_RESIZE_EDGE_LEFT, "w-resize");
    check(933, 280, XDG_TOPLEVEL_RESIZE_EDGE_RIGHT, "e-resize");
    check(400, 7.5, XDG_TOPLEVEL_RESIZE_EDGE_TOP, "n-resize");
    check(400, 592, XDG_TOPLEVEL_RESIZE_EDGE_BOTTOM, "s-resize");
    check(13, 5, XDG_TOPLEVEL_RESIZE_EDGE_TOP_LEFT, "nw-resize");
    check(939.75, 12, XDG_TOPLEVEL_RESIZE_EDGE_TOP_RIGHT, "ne-resize");
    check(3, 587, XDG_TOPLEVEL_RESIZE_EDGE_BOTTOM_LEFT, "sw-resize");
    check(926, 598, XDG_TOPLEVEL_RESIZE_EDGE_BOTTOM_RIGHT, "se-resize");
    check(310, 16, XDG_TOPLEVEL_RESIZE_EDGE_NONE, "left_ptr"); // Title drag
    check(921, 14, XDG_TOPLEVEL_RESIZE_EDGE_NONE, "left_ptr"); // Close button
    check(-1, 90, XDG_TOPLEVEL_RESIZE_EDGE_NONE, "left_ptr");
    app.overlay = TrayOptions;
    check(470, 300, XDG_TOPLEVEL_RESIZE_EDGE_NONE, "left_ptr");
    assert(app.px == 470 / app.zoom && app.py == 300 / app.zoom);
    app.overlay = Closed;
    for (uint32_t state : {XDG_TOPLEVEL_STATE_MAXIMIZED, XDG_TOPLEVEL_STATE_FULLSCREEN}) {
        wl_array states{sizeof(state), sizeof(state), &state};
        window.configure(1920, 1080, states);
        check(1, 1, XDG_TOPLEVEL_RESIZE_EDGE_NONE, "left_ptr");
    }
    window.configure(1280, 800, {});
    check(1278, 798, XDG_TOPLEVEL_RESIZE_EDGE_BOTTOM_RIGHT, "se-resize");
    window.leavePointer();
    assert(window.resizeGrip().edge == XDG_TOPLEVEL_RESIZE_EDGE_NONE);
}

static void checkWordNavigation() {
    App app;
    for (int i = 0; i < int(app.inputs.size()); ++i) {
        app.setInput(i, L"one   two Ωμέγα");
        app.edit(i);
        app.key(XKB_KEY_Left, true, false, L"");
        assert(app.caret == 10 && app.anchor == 10);
        app.key(XKB_KEY_Left, true, true, L"");
        assert(app.caret == 6 && app.anchor == 10);
        app.key(XKB_KEY_Left, true, true, L"");
        assert(app.caret == 0 && app.anchor == 10);
        app.key(XKB_KEY_Right, true, true, L"");
        assert(app.caret == 6 && app.anchor == 10);
        app.key(0, false, false, L"new ");
        assert(app.inputs[i].value == L"one   new Ωμέγα");
        app.key(XKB_KEY_Right, true, false, L"");
        assert(app.caret == 15 && app.anchor == 15);
        app.setInput(i, L"/bin/ssh");
        app.key(XKB_KEY_Left, true, false, L"");
        assert(app.caret == 5);
        app.key(XKB_KEY_Left, false, true, L"");
        assert(app.caret == 4 && app.anchor == 5);
        app.setInput(i, L"");
        app.key(XKB_KEY_Right, true, true, L"");
        app.key(XKB_KEY_Left, true, false, L"");
        assert(!app.anchor && !app.caret);
    }
}

static std::string readProfile(const wstring &name) {
    std::ifstream f(utf8(name), std::ios::binary);
    assert(f);
    return {std::istreambuf_iterator<char>(f), {}};
}

static void checkEncryption(const wstring &dir) {
    using namespace profile;
    const auto path = dir + L"/profile.cosmos";
    auto write = [&](const std::string &s) {
        std::ofstream f(utf8(path), std::ios::binary | std::ios::trunc);
        assert(f.write(s.data(), s.size()));
        assert(chmod(utf8(path).c_str(), 0600) == 0);
    };
    auto refused = [&](const std::string &s) {
        App app;
        assert(!app.openProfile(dir) && app.storage.blocked && !app.live && app.real.hosts.empty());
        app.persist();
        assert(readProfile(path) == s);
    };
    Options options;
    options.live = true;
    options.prefs.seconds = 300;
    Fleet demo = examples(), real;
    real.hosts.push_back(demo.hosts.front());
    real.nextHost = demo.nextHost;
    real.groups = demo.groups;
    real.nextGroup = demo.nextGroup;
    real.hosts.front().paused = true;
    Writer legacy;
    legacy.encode(options, demo, real);
    std::string old = marker + std::string(reinterpret_cast<const char *>(legacy.bytes.data()),
                                           legacy.bytes.size());
    write(old);
    credentials::socketPath = "/dev/null";
    refused(old);
    credentials::socketPath = credentials::endpoint;
    std::string encrypted;
    {
        App app;
        assert(app.openProfile(dir) && app.live && app.prefs.seconds == 300);
        assert(app.real.hosts.size() == 1 && app.real.hosts.front().paused);
        encrypted = readProfile(path);
        assert(encrypted.starts_with(credentials::header) && encrypted != old);
        assert(access(utf8(path + L".tmp").c_str(), F_OK) < 0);
        credentials::socketPath = "/dev/null";
        app.persist();
        assert(app.storage.unsaved && app.storage.protectionFailed && readProfile(path) == encrypted);
    }
    refused(encrypted);
    credentials::socketPath = credentials::endpoint;
    {
        App app;
        assert(app.openProfile(dir) && app.live && app.real.hosts.front().paused);
        assert(app.real.hosts.front().address == real.hosts.front().address);
        assert(readProfile(path) == encrypted);
        assert(app.storage.saveCache(real));
    }
    const auto cache = dir + L"/observations.cosmos";
    auto stored = readProfile(cache);
    assert(stored.starts_with(credentials::header) && stored.find("192.0.2.") == std::string::npos);
    {
        App app;
        assert(app.openProfile(dir));
        auto &host = app.real.hosts.front();
        assert(host.paused && host.checked && host.history.size() == 36 && host.packages.size() == 8);
    }
    assert(!truncate(utf8(cache).c_str(), 7));
    {
        App app;
        assert(app.openProfile(dir) && !app.real.hosts.front().checked && !app.storage.blocked);
    }
    assert(unlink(utf8(cache).c_str()) == 0);
    encrypted.back() ^= 1;
    write(encrypted);
    refused(encrypted);
    old.pop_back();
    write(old);
    refused(old);
    assert(unlink(utf8(path).c_str()) == 0);

    vector<uint8_t> sample(credentials::block + 17, 42), sealed, plain;
    assert(credentials::seal(sample, sealed));
    assert(credentials::unseal(sealed, plain) && sample == plain);
    sealed[credentials::prefix + 4] ^= 1; // Changing the write identifier invalidates every part.
    plain.clear();
    assert(!credentials::unseal(sealed, plain));
    puts("Encrypted restart, v1 migration, unavailable service, corruption and multiple blocks passed.");
}

static void checkRemoteQueries(const std::string &dir) {
    auto stub = [&](std::string name, const char *body) {
        auto path = dir + "/" + name;
        auto f = fopen(path.c_str(), "wx");
        assert(f);
        fputs("#!/bin/sh\n", f);
        fputs(body, f);
        assert(!fclose(f) && !chmod(path.c_str(), 0700));
    };
    stub("aide", "exit 1\n");
    stub("journalctl", R"(case "$*" in
    *_SYSTEMD_INVOCATION_ID=aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa*_SYSTEMD_UNIT=aidecheck.service*_COMM=aide*)
        test "$SCAN_TEST" != rotated || exit 1
        printf '  Changed entries:\t8\n  Removed entries:\t2\n  Added entries:\t5\n'
        printf 'Added entries:\nf++++++++++++++++: /etc/new file\nRemoved entries:\nremoved: /etc/old\n'
        printf 'Changed entries:\nf < ... mc..H..  : /etc/changed\nDetailed information about changes:\n'
        printf 'File: /etc/private\nchanged: /etc/private\n'
        exit 0 ;;
    *--output-fields=UNIT*MESSAGE_ID=5eb03494b6584870a536b337290809b3*UNIT=sshd.service*)
        printf 'sshd.service\nother.service\nsshd.service\nsshd.service\n'
        exit 0 ;;
esac
echo '2026-01-01T08:31:22+00:00 sshd-session[10]: Failed password for example from 192.0.2.5 port 22 ssh2'
echo '2026-01-01T08:20:01+0000 sshd[11]: Invalid user sample from 2001:db8::1 port 2222'
)");
    stub("openssl", R"(case "$1" in
    list) echo 'X25519MLKEM768:X25519' ;;
    s_client)
        case "$*" in
            *"-connect ns1.example:853 -servername ns1.example -verify_hostname ns1.example -verify_return_error"*)
                case "$SCAN_TEST" in
                    invalid) printf 'Verification error: expired\nNegotiated TLS1.3 group: X25519MLKEM768\n' >&2 ;;
                    timeout) exit 1 ;;
                    *) printf 'Verification: OK\nPeer Temp Key: X25519, 253 bits\n' >&2 ;;
                esac ;;
            *"-connect service.example:443 -servername service.example -verify_hostname service.example -verify_return_error"*)
                printf 'Verification: OK\nNegotiated TLS1.3 group: X25519MLKEM768\n' >&2 ;;
            *) exit 1 ;;
        esac ;;
esac
)");
    stub("virsh", R"(test "$1" = --readonly || exit 1
case "$4" in
    list) echo domain ;;
    dominfo) printf 'Name:       sample guest\nState:          shut off\nAutostart:      yes\n' ;;
    vcpucount) echo 4 ;;
    dumpxml) echo "<currentMemory unit='KiB'>4194304</currentMemory>" ;;
esac
)");
    stub("docker", R"(test "$2" = unix:///var/run/docker.sock || exit 1
case "$3" in
    ps) echo sample ;;
    inspect) echo 'COSMOS_BOX|/worker|running|healthy|always|"worker"|"service"|false|0|536870912|no+yes' ;;
esac
)");
    stub("findmnt", "echo rw,nosuid,nodev\n");
    stub("pacman", "exit 1\n");
    stub("resolvectl", "echo 'Link 1 (net): yes'\n");
    stub("arch-release", "ID=arch\n");
    stub("debian-release", "ID=\"debian\"\n");
    stub("apt-get", R"SH(case "$1" in
    indextargets)
        test "$SCAN_TEST" = absent || echo /bin/sh
        ;;
    --simulate)
        test "$2" = --no-download || exit 42
        test "$SCAN_TEST" != error || exit 100
        test "$SCAN_TEST" != empty || exit 0
        test "$SCAN_TEST" != malformed || { echo 'Inst example [1]'; exit 0; }
        echo 'Inst libfoo:amd64 [1:1.1~rc1] (1:1.1+deb13u1 Debian:stable [amd64])'
        echo 'Inst dependency (2.0 Debian:stable [amd64])'
        echo 'Conf libfoo:amd64 (1:1.1+deb13u1 Debian:stable [amd64])'
        ;;
    *) exit 42 ;;
esac
)SH");
    stub("checkupdates", "exit 2\n");
    stub("find", R"(case "$SCAN_TEST" in
    "") printf '/etc/one file.pacnew\0/etc/two.pacnew\0'; exit 0 ;;
    found) printf '/etc/one file.pacnew\0' ;;
    mixed) echo "find: '/etc/example': Input/output error" >&2 ;;
    timeout) exit 124 ;;
esac
echo "find: '/etc/private': Permission denied" >&2
exit 1
)");
    stub("sysctl", "echo 1\n");
    stub("cat", "echo Y\n");
    stub("timedatectl", "echo yes\n");
    stub("lsblk", R"(printf 'sda disk 1073741824\nsda1 part 536870912\nzram0 disk 1024000\nloop0 loop 1024\nvda disk 2147483648\n'
)");
    stub("systemd-detect-virt", "test \"$1\" = --vm && test \"$2\" = --quiet\n");
    stub("lscpu", R"(case "$*" in
        *-p=*) printf '# lines\n0,0,0\n1,0,0\n2,1,0\n3,1,0\n' ;;
        *) printf 'Model name: Test CPU\nSocket(s): 2\nCore(s) per socket: 1\nThread(s) per core: 2\n' ;;
    esac
)");
    stub("df", R"(case "$*" in
        *--output=source*) printf 'header\n/dev/a btrfs 100 40 60 /\n/dev/a btrfs 100 40 60 /home\n/dev/b ext4 200 20 175 /srv/share one\n' ;;
        *) printf 'Use%%\n32%%\n' ;;
    esac
)");
    for (auto name : {"php-fpm", "php-fpm8.3", "php-fpm8.4"})
        stub(name, "exit 1\n");
    stub("ps", R"SH(test "$SCAN_TEST" != hidden || exit 1
case "$2" in
    php-fpm|php-fpm8.4) printf '10 php-fpm: pool first\n11 php-fpm: pool second\n' ;;
    *) echo '10 php-fpm: pool unexpected' ;;
esac
)SH");
    stub("systemctl", R"(case "$*" in
    is-enabled*php*fpm*.service*)
        case "$SCAN_TEST:$2" in
            enabled:php-fpm.service|hidden:php-fpm.service) echo enabled ;;
            mixed:php8.4-fpm.service) echo enabled-runtime ;;
            static:*) echo static ;;
            *) echo disabled; exit 1 ;;
        esac ;;
    *aidecheck.timer*LoadState*) echo loaded ;;
    *aidecheck.service*)
        case "$SCAN_TEST" in
            wrapper) echo 'ExecStart={ path=/bin/sh ; argv[]=/bin/sh /example ; }' ;;
            *) echo 'ExecStart={ path=/usr/bin/aide ; argv[]=/usr/bin/aide --check ; ignore_errors=no ; }' ;;
        esac
        echo InvocationID=aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa
        echo ExecMainExitTimestamp=@1700000000
        echo ExecMainCode=1
        case "$SCAN_TEST" in
            running) echo ActiveState=active ;;
            clean) printf 'ActiveState=inactive\nResult=success\nExecMainStatus=0\n' ;;
            conflict) printf 'ActiveState=failed\nResult=success\nExecMainStatus=0\n' ;;
            *) printf 'ActiveState=failed\nResult=exit-code\nExecMainStatus=7\n' ;;
        esac ;;
    *NFailedUnits*) echo 2 ;;
    *InactiveExitTimestamp*sshd.service*)
        printf 'NRestarts=0\nId=nftables.service\nLoadState=loaded\nActiveState=active\n\n'
        printf 'NRestarts=10\nId=sshd.service\nLoadState=loaded\nActiveState=activating\n' ;;
    list-units*) printf 'nginx.service loaded failed failed Web server\nbackup.timer loaded failed failed Backup\n' ;;
    is-active*) echo active ;;
    *) printf 'Id=nftables.service\nLoadState=loaded\nActiveState=active\n' ;;
esac
)");
    stub("paru", "test \"$1\" = -Qua || exit 42\necho 'example-bin 1 -> 2'\n");
    for (auto shell : {"fish", "bash"}) {
        Host h;
        h.policy.endpoint = L"https://service.example";
        h.watch = {L"unbound"};
        h.policy.dot = L"ns1.example";
        auto run = [&](wstring cmd, std::string scenario = "") {
            const wstring release = L"/etc/os-release";
            for (auto at = cmd.find(release); at != wstring::npos; at = cmd.find(release))
                cmd.replace(at, release.size(), wide(dir + "/arch-release"));
            return monitor::execute({"/usr/bin/env", "PATH=" + dir + ":/usr/bin", "SCAN_TEST=" + scenario, shell,
                                     shell == std::string("fish") ? "--no-config" : "--norc", "-c", utf8(cmd)},
                                    5000, nullptr);
        };
        auto result = run(monitor::journalQuery);
        assert(result.output.find(L"example") == wstring::npos && result.output.find(L"sample") == wstring::npos);
        monitor::parseJournal(h, split(result.output, L'\n'));
        assert(h.journalAvailable && h.sshEvents.size() == 2);
        for (auto task : {monitor::Task::Poll, monitor::Task::Routine, monitor::Task::Extended}) {
            auto command = monitor::sshArguments(h, task).back();
            auto response = run(command);
            assert(monitor::parse(h, task, response));
            assert(h.evidence.get(L"aideRun") == L"exit-code,1,7,1700000000");
            assert(h.evidence.get(L"aideCounts") == L"5,2,8");
            assert(h.evidence.aideFiles.size() == 3 && h.evidence.aideFiles[0].path == L"/etc/new file");
            assert(h.evidence.aideFiles[1].kind == 1 && h.evidence.aideFiles[2].kind == 2);
            assert(response.output.find(L"/etc/private") == wstring::npos);
            assert(response.output.find(L"aaaaaaaaaaaaaaaa") == wstring::npos);
            if (task != monitor::Task::Extended) {
                auto units = monitor::readUnits(h, split(response.output, L'\n'), 0, 0);
                assert(units[L"nftables"].restarts == 0 && units[L"sshd"].restarts == 10);
            }
            assert(h.evidence.get(L"startupUnit") == L"sshd" && h.evidence.get(L"startupStatus") == L"Restart loop");
            assert(h.hardware.diskSize() == 3145728 && h.hardware.disks.size() == 2);
            assert(h.hardware.cpu == L"Test CPU" && h.hardware.sockets == 2 && h.hardware.cores == 2);
            assert(h.hardware.threads == 4 && h.hardware.storage().total == 300);
            auto layout = hardware::topology(Fleet{}, h);
            assert(layout.guest && layout.values[0] == 2 && layout.values[1] == 1 && layout.values[2] == 2);
            assert(h.hardware.mounts.size() == 2 && h.hardware.mounts.back().path == L"/srv/share one");
            assert(h.evidence.items.size() == 2);
            assert(h.evidence.items[0].socket == L"yes" && h.evidence.items[1].cpus == L"4");
            assert(h.evidence.items[1].memory == L"4194304");
            assert(h.evidence.get(L"tls") == L"X25519MLKEM768" && h.evidence.get(L"tmp") == L"nodev,nosuid");
            assert(h.evidence.get(L"dot") == L"X25519" && h.evidence.get(L"dotOffer") == L"X25519MLKEM768");
            assert(h.evidence.get(L"links") == L"strict");
            auto &p = h.protection;
            assert(p[Protection::Failed] == 2 && p[Protection::Loader] == 1 && p[Protection::Synced] == 1);
            assert(p.failedUnits.size() == 2 && p.failedUnits[0] == L"backup.timer" && p.failedUnits[1] == L"nginx.service");
            assert(p.pendingFiles.size() == 2 && p.pendingFiles[0] == L"/etc/one file.pacnew" && !p.filesPartial);
            assert(p.observed[1] == 1);
            assert(p[Protection::Logs] == 32 && p[Protection::Pacnew] == 2 && p[Protection::Baseline] == 3);
            assert(p[Protection::Armor] == 1 && p[Protection::Audit] == 1 && h.sshEvents.size() == 2);
        }
        {
            Host sample = h;
            sample.policy.endpoint.clear();
            auto response = run(monitor::sshArguments(sample, monitor::Task::Extended).back());
            assert(monitor::parse(sample, monitor::Task::Extended, response));
            assert(sample.evidence.get(L"dot") == L"X25519" && sample.evidence.get(L"dotOrigin") == L"ns1.example");
            assert(sample.evidence.get(L"tls").empty() && sample.evidence.get(L"tlsOffer").empty());
        }
        for (auto scenario : {"invalid", "timeout"}) {
            Host sample = h;
            auto response = run(monitor::sshArguments(sample, monitor::Task::Extended).back(), scenario);
            assert(monitor::parse(sample, monitor::Task::Extended, response));
            assert(sample.evidence.get(L"dot").empty() && sample.evidence.get(L"tls") == L"X25519MLKEM768");
        }
        auto securityTime = h.securityAttempt;
        for (auto key : {L"base0", L"base1", L"base2", L"base3", L"base4", L"base5", L"base6", L"base7",
                         L"tmp", L"dns", L"aide", L"docker", L"vm", L"hardware", L"journal", L"startup/sshd"}) {
            auto reply = run(monitor::sshArguments(h, monitor::Task::Check, key).back());
            assert(monitor::applyCheck(h, key, reply));
            assert(h.checkTimes.at(key) && h.securityAttempt == securityTime);
        }
        assert(h.evidence.get(L"aideCounts") == L"5,2,8" && h.evidence.items.size() == 2);
        assert(h.hardware.storage().total == 300 && h.evidence.get(L"sockets") == L"2");
        assert(h.journalAvailable && h.sshEvents.size() == 2);
        assert(h.protection[Protection::Logs] == 32 && h.protection[Protection::Baseline] == 3);
        assert(h.protection.failedUnits.size() == 2 && h.protection.pendingFiles.size() == 2);
        // A visible worker is not enough if its unit is disabled. A hidden worker
        // on an enabled unit must still count as an unverified observation.
        auto pools = monitor::sshArguments(h, monitor::Task::Check, L"pools").back();
        auto checkPools = [&](const char *state, const wstring &expected) {
            auto reply = run(pools, state);
            assert(monitor::applyCheck(h, L"pools", reply));
            assert(h.evidence.get(L"pools") == expected);
            assert((security::assess(h, Prefs{}, wallNow()).find(L"pools") != nullptr) == !expected.empty());
        };
        checkPools("enabled", L"2,2");
        checkPools("disabled", L"");
        checkPools("static", L"");
        checkPools("hidden", L"unknown");
        auto release = pools.find(L"/etc/os-release");
        pools.replace(release, wcslen(L"/etc/os-release"), wide(dir + "/debian-release"));
        auto bins = pools.find(L"/usr/sbin/php-fpm");
        pools.replace(bins, wcslen(L"/usr/sbin/php-fpm"), wide(dir + "/php-fpm"));
        checkPools("mixed", L"2,2");
        checkPools("disabled", L"");
        Host services = h;
        services.watch = {L"sshd", L"nftables"};
        auto serviceReply = run(monitor::sshArguments(services, monitor::Task::Check, L"services").back());
        assert(monitor::applyCheck(services, L"services", serviceReply));
        assert(services.units.size() == 2 && services.units[0].startup == Unit::Startup::Loop);
        assert(services.units[1].good() && services.securityAttempt == securityTime);
        auto scan = [&](std::string scenario, const wstring &expected) {
            auto reply = run(monitor::sshArguments(h, monitor::Task::Extended).back(), scenario);
            assert(monitor::parse(h, monitor::Task::Extended, reply));
            assert(h.evidence.get(L"aideRun") == expected && h.evidence.get(L"aideCounts").empty());
            assert(h.evidence.aideFiles.empty());
        };
        scan("rotated", L"exit-code,1,7,1700000000");
        scan("running", L"running");
        scan("clean", L"success,1,0,1700000000");
        scan("conflict", L"failure,failed");
        scan("wrapper", L"");
        auto files = run(monitor::sshArguments(h, monitor::Task::Files).back());
        assert(monitor::parse(h, monitor::Task::Files, files) && h.protection.pendingFiles.size() == 2);
        for (auto task : {monitor::Task::Files, monitor::Task::Extended}) {
            auto check = [&](std::string scenario, int count, bool partial) {
                auto reply = run(monitor::sshArguments(h, task).back(), scenario);
                assert(reply.output.find(L"private") == wstring::npos && reply.error.empty());
                assert(monitor::parse(h, task, reply));
                assert(h.protection[Protection::Pacnew] == count && h.protection.filesPartial == partial);
                assert(h.protection.filesRestricted == !partial);
            };
            check("denied", 0, false);
            check("found", 1, false);
            check("mixed", -1, true);
            check("timeout", -1, true);
        }
        h.detectedHelper = L"paru";
        auto packageCommand = [&](const char *fixture) {
            auto cmd = monitor::sshArguments(h, monitor::Task::Packages).back();
            const wstring release = L"/etc/os-release";
            cmd.replace(cmd.find(release), release.size(), wide(dir + "/" + fixture));
            return cmd;
        };
        result = run(packageCommand("arch-release"));
        assert(monitor::parse(h, monitor::Task::Packages, result));
        assert(h.packages.size() == 1 && h.packages[0].aur);
        auto apt = packageCommand("debian-release");
        auto deb = run(apt);
        assert(monitor::parse(h, monitor::Task::Packages, deb));
        assert(h.packages.size() == 1 && !h.packages[0].aur && h.packages[0].name == L"libfoo:amd64");
        assert(h.packages[0].from == L"1:1.1~rc1" && h.packages[0].to == L"1:1.1+deb13u1");
        assert(deb.output.find(L"Debian:stable") == wstring::npos);
        for (auto failure : {"absent", "error", "malformed"}) {
            assert(!monitor::parse(h, monitor::Task::Packages, run(apt, failure)));
            assert(h.packages.size() == 1 && !h.currentPackages());
        }
        assert(monitor::parse(h, monitor::Task::Packages, run(apt, "empty")) && h.packages.empty());
    }
    for (auto file : {"php-fpm", "php-fpm8.3", "php-fpm8.4", "ps", "aide", "virsh", "docker", "openssl", "findmnt", "pacman", "resolvectl", "journalctl", "arch-release", "debian-release", "apt-get", "checkupdates", "paru", "find", "sysctl", "cat", "timedatectl", "df", "lsblk", "lscpu", "systemd-detect-virt", "systemctl"})
        assert(!unlink((dir + "/" + file).c_str()));
}

static void checkAgent(const std::string &dir) {
    // Simulate gpgconf and an existing socket without accessing a key or a live agent.
    auto helper = dir + "/mock-gpgconf";
    auto out = fopen(helper.c_str(), "wx");
    assert(out);
    fputs(R"(#!/bin/sh
test "$1" = --list-dirs && test "$2" = agent-ssh-socket || exit 1
printf '%s/agent.sock\n' "${0%/*}"
)",
          out);
    assert(!fclose(out) && !chmod(helper.c_str(), 0700));
    auto path = dir + "/agent.sock";
    sockaddr_un addr{};
    addr.sun_family = AF_UNIX;
    assert(path.size() < sizeof(addr.sun_path));
    strcpy(addr.sun_path, path.c_str());
    int fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    assert(fd >= 0 && !bind(fd, reinterpret_cast<sockaddr *>(&addr), sizeof(addr)));
    for (bool fish : {false, true}) {
        auto invocation = monitor::loginCommand(Prefs{L"/bin/printenv", fish}, helper);
        invocation.push_back("SSH_AUTH_SOCK");
        invocation.insert(invocation.begin(), {"/usr/bin/env", "-u", "SSH_AUTH_SOCK"});
        auto result = monitor::execute(invocation, 4000, nullptr);
        assert(!result.code && trim(result.output).ends_with(wide(path)));
        invocation.insert(invocation.begin() + 3, "SSH_AUTH_SOCK=existing-selection");
        result = monitor::execute(invocation, 4000, nullptr);
        assert(!result.code && trim(result.output).ends_with(L"existing-selection"));
    }
    close(fd);
    assert(!unlink(path.c_str()) && !unlink(helper.c_str()));
}

static void checkTrayTheme(const std::string &dir) {
    TrayTheme theme;
    theme.config = dir;
    theme.dataDirs = {dir};
    auto globals = dir + "/kdeglobals", rc = dir + "/plasmarc";
    auto styles = dir + "/plasma/desktoptheme", style = styles + "/Fixture";
    assert(!g_mkdir_with_parents(style.c_str(), 0700));
    std::ofstream(globals) << "[Nested][Group]\nKey[$e]=test\n"
                              "[Colors:View]\nForegroundNormal=0,0,0\n"
                              "[Colors:Window]\nForegroundNormal=144,144,171\n";
    theme.refresh(1);
    assert(theme.foreground() == 0x9090ab);
    std::ofstream(rc) << "[Theme]\nname=Fixture\n";
    auto colors = style + "/colors";
    std::ofstream(colors) << "[Colors:Window]\nForegroundNormal=50, 61, 72\n";
    theme.refresh(10001);
    assert(theme.foreground() == 0x323d48 && theme.darkInk());
    // Same brightness preference, different foreground. Editors often replace the file.
    std::ofstream(colors + ".new") << "[Colors:Window]\nForegroundNormal=#334455\n";
    assert(!rename((colors + ".new").c_str(), colors.c_str()));
    theme.refresh(20001);
    assert(theme.foreground() == 0x334455);
    assert(!unlink(colors.c_str()) && !unlink(rc.c_str()) && !unlink(globals.c_str()));
    std::ofstream(globals) << "[Colors:Window]\nForegroundNormal=1,999,3\n";
    theme.refresh(30001);
    assert(!theme.plasmaColor && !theme.darkInk());
    assert(!unlink(globals.c_str()) && !rmdir(style.c_str()) && !rmdir(styles.c_str()));
    assert(!rmdir((dir + "/plasma").c_str()));
}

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
    assert(sd_bus_request_name(watch, TrayTheme::portal, 0) >= 0);
    static const sd_bus_vtable settings[] = {
        SD_BUS_VTABLE_START(0),
        SD_BUS_METHOD("ReadOne", "ss", "v", [](sd_bus_message *m, void *, sd_bus_error *) {
            const char *group = nullptr;
            const char *key = nullptr;
            assert(sd_bus_message_read(m, "ss", &group, &key) > 0);
            assert(!strcmp(group, "org.freedesktop.appearance") && !strcmp(key, "color-scheme"));
            return sd_bus_reply_method_return(m, "v", "u", 2u);
        }, SD_BUS_VTABLE_UNPRIVILEGED),
        SD_BUS_SIGNAL("SettingChanged", "ssv", 0),
        SD_BUS_VTABLE_END};
    assert(sd_bus_add_object_vtable(watch, nullptr, TrayTheme::path, TrayTheme::settings,
                                   settings, nullptr) >= 0);
    setenv("XDG_CURRENT_DESKTOP", "KDE", 1);
    Tray plasma;
    plasma.sync(examples());
    assert(plasma.tooltip.starts_with("<img "));
    assert(plasma.tooltip.find("data:image/png;base64,iVBOR") != std::string::npos);
    setenv("XDG_CURRENT_DESKTOP", "ubuntu:GNOME", 1);
    Tray tray;
    int triggered = 0;
    tray.action = [&](int id) { triggered = id; };
    bool visible = false;
    tray.toggle = [&] { visible = !visible; };
    tray.sync(examples(), true);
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
    assert(!tray.graphical && !tray.tooltip.starts_with("<img "));
    bool notified = false;
    constexpr auto notifications = "org.freedesktop.Notifications";
    assert(sd_bus_request_name(watch, notifications, 0) >= 0);
    static const sd_bus_vtable banners[] = {
        SD_BUS_VTABLE_START(0),
        SD_BUS_METHOD("Notify", "susssasa{sv}i", "u",
                      [](sd_bus_message *m, void *p, sd_bus_error *) {
                          const char *icon = nullptr;
                          const char *hint = nullptr;
                          const char *entry = nullptr;
                          assert(sd_bus_message_skip(m, "su") > 0);
                          assert(sd_bus_message_read(m, "s", &icon) > 0 && !strcmp(icon, desktop::appId));
                          assert(sd_bus_message_skip(m, "ssas") > 0);
                          assert(sd_bus_message_enter_container(m, 'a', "{sv}") > 0);
                          assert(sd_bus_message_enter_container(m, 'e', "sv") > 0);
                          assert(sd_bus_message_read(m, "s", &hint) > 0 && !strcmp(hint, "desktop-entry"));
                          assert(sd_bus_message_read(m, "v", "s", &entry) > 0 && !strcmp(entry, desktop::appId));
                          *static_cast<bool *>(p) = true;
                          return sd_bus_reply_method_return(m, "u", 1u);
                      }, SD_BUS_VTABLE_UNPRIVILEGED),
        SD_BUS_VTABLE_END};
    assert(sd_bus_add_object_vtable(watch, nullptr, "/org/freedesktop/Notifications", notifications,
                                    banners, &notified) >= 0);
    assert(tray.test());
    for (int i = 0; i < 500 && !notified; ++i)
        drain();
    assert(notified);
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
    auto pixmaps = [&] { return request({"get-property", dest, Tray::path, Tray::item, "IconPixmap"}); };
    auto color = pixmaps();
    assert(color.starts_with(L"a(iiay) 5"));
    tray.monochrome = true;
    tray.sync(examples());
    for (int i = 0; i < 500 && !tray.theme.darkInk(); ++i)
        drain();
    assert(tray.theme.darkInk());
    auto darkIcon = pixmaps();
    assert(darkIcon != color);
    assert(sd_bus_emit_signal(watch, TrayTheme::path, TrayTheme::settings, "SettingChanged",
                              "ssv", "org.freedesktop.appearance", "color-scheme", "u", 1u) >= 0);
    for (int i = 0; i < 500 && tray.theme.darkInk(); ++i)
        drain();
    assert(!tray.theme.darkInk() && tray.shownTint == tray.iconTint());
    auto lightIcon = pixmaps();
    assert(lightIcon != darkIcon);
    tray.blackIcon = true;
    tray.sync(examples());
    assert(pixmaps() == lightIcon); // Legacy manual ink setting has no effect on Linux.
    tray.monochrome = false;
    tray.sync(examples());
    assert(pixmaps() == color);
    auto checkTip = [&](const std::string &body) {
        assert(tray.tooltip == body);
        auto value = request({"get-property", dest, Tray::path, Tray::item, "ToolTip"});
        assert(value.find(L"\"COSMOS\" \"Online: ") != wstring::npos);
        assert(value.find(L"COSMOS") == value.rfind(L"COSMOS"));
    };
    Fleet fleet;
    tray.sync(fleet);
    checkTip("Online: 0/0\nIssue: 0\nUpdates: 0");
    Host sample;
    sample.state = State::Online;
    sample.units.push_back({L"nginx", L"loaded", L"failed", L"failed"});
    sample.lastPackages = 1;
    sample.packages.resize(144);
    fleet.hosts.push_back(sample);
    tray.sync(fleet);
    checkTip("Online: 1/1\nIssue: 1\nUpdates: 144");
    sample.paused = true;
    fleet.hosts.push_back(sample);
    tray.sync(fleet);
    checkTip("Online: 1/2 (1 paused)\nIssue: 1\nUpdates: 144");
    auto revision = tray.revision;
    tray.enabled = false;
    tray.sync(fleet);
    assert(tray.revision > revision);
    checkTip("Online: 1/2 (1 paused)\nIssue: 1\nUpdates: 144");
    fleet.hosts.front().paused = true;
    tray.sync(fleet);
    checkTip("Online: 0/2 (2 paused)\nIssue: 0\nUpdates: 0");
    fleet.hosts.front().paused = false;
    fleet.hosts.back().paused = false;
    fleet.hosts.back().state = State::Offline;
    tray.sync(fleet);
    assert(tray.shown == Badge::Offline);
    checkTip("Online: 1/2\nIssue: 1\nUpdates: 144");
    tray.graphical = true;
    tray.sync(fleet, true);
    auto graphical = request({"get-property", dest, Tray::path, Tray::item, "ToolTip"});
    assert(graphical.find(L"data:image/png;base64,iVBOR") != wstring::npos);
    assert(graphical.find(L"Online: 1/2 Issue: 1 Updates: 144") != wstring::npos);
    auto offlineTip = tray.tooltip;
    fleet.hosts.back().paused = true;
    tray.sync(fleet);
    assert(tray.shown == Badge::Attention && tray.tooltip != offlineTip);
    auto pausedTip = tray.tooltip;
    fleet.hosts.push_back(sample);
    fleet.hosts.back().paused = false;
    fleet.hosts.back().state = State::Offline;
    tray.sync(fleet);
    assert(tray.shown == Badge::Offline && tray.tooltip != pausedTip);
    auto both = tray.tooltip;
    fleet.hosts.back().state = State::Pending;
    tray.sync(fleet);
    assert(tray.shown == Badge::Attention && tray.tooltip != both);
    assert(tray.tooltip.find("1/3 (1 paused)") != std::string::npos);
    auto layout = [&] {
        return request({"call", dest, "/Menu", Tray::menu, "GetLayout", "iias", "0", "1", "0"});
    };
    auto items = layout();
    assert(items.find(L"Exit COSMOS") != wstring::npos);
    assert(items.find(L"icon-data") < items.find(L"separator") &&
           items.find(L"separator") < items.find(L"Check now"));
    assert(items.find(L"137 80 78 71") != wstring::npos);
    tray.sync(Fleet{});
    assert(layout().find(L"false") != wstring::npos);
    for (auto &h : fleet.hosts)
        h.paused = true;
    tray.sync(fleet);
    assert(!tray.canRefresh);
    fleet.hosts.front().paused = false;
    tray.syncMenu(false);
    request({"call", dest, "/Menu", Tray::menu, "Event", "isvu", "2", "clicked", "s", "test", "0"});
    assert(triggered != 2);
    tray.sync(fleet);
    request({"call", dest, "/Menu", Tray::menu, "Event", "isvu", "2", "clicked", "s", "test", "0"});
    assert(triggered == 2);
    checkGnomeMenu(tray, watch, request, drain);
    request({"call", dest, Tray::path, Tray::item, "Activate", "ii", "0", "0"});
    assert(visible && triggered == 2);
    request({"call", dest, Tray::path, Tray::item, "Activate", "ii", "10", "50"});
    assert(!visible && triggered == 2);
    request({"call", dest, "/Menu", Tray::menu, "Event", "isvu", "1", "clicked", "s", "test", "0"});
    assert(triggered == 1 && !visible);
    triggered = 0;
    Tray second;
    assert(!second.connect());
    for (int i = 0; i < 500 && !triggered; ++i)
        drain();
    assert(triggered == 1 && !visible);
    triggered = 0;
    Tray relaunch;
    assert(!relaunch.connect("test-launch-token"));
    for (int i = 0; i < 500 && !triggered; ++i)
        drain();
    assert(triggered == 1 && tray.activationToken == "test-launch-token");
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
    checkSharing();
    if (access(profile::credentials::endpoint, F_OK) == 0)
        checkSharedSession();
    checkGnomeDesktop();
    checkResizeGrips();
    checkDistroSecurity();
    checkWordNavigation();
    checkServerEdits();
    char temp[] = "/tmp/cosmos-test-XXXXXX";
    assert(mkdtemp(temp));
    checkTrayTheme(temp);
    wstring dir = wide(temp);
    checkWindowState(dir);
    auto placement = utf8(dir + L"/profile.cosmos.window");
    assert(!unlink(placement.c_str()));
    {
        App app;
        Window window(app);
        auto resize = [&](int w, int h, uint32_t state) {
            wl_array states{sizeof(state), sizeof(state), &state};
            window.configure(w, h, states);
        };
        resize(1440, 1100, XDG_TOPLEVEL_STATE_RESIZING);
        resize(1440, 1118, XDG_TOPLEVEL_STATE_ACTIVATED);
        resize(1920, 1200, XDG_TOPLEVEL_STATE_MAXIMIZED);
        assert(app.maximized && app.windowState.height == 1118);
        resize(960, 1200, XDG_TOPLEVEL_STATE_TILED_LEFT);
        window.boundW = 1280;
        window.boundH = 720;
        window.configure(0, 0, {});
        assert(window.width == 1280 && window.height == 720 && app.windowState.height == 1118);
        window.boundW = window.boundH = 0;
        window.configure(0, 0, {});
        assert(window.width == 1440 && window.height == 1118);
        app.tray.installed = true;
        window.hide();
        assert(app.windowState.hidden && !window.needsWindow());
        app.tray.installed = false;
        assert(window.needsWindow());
    }
    checkRemoteQueries(temp);
    auto client = dir + L"/ssh $sample; Ω";
    {
        // A 0.0.3 Linux profile stored a fixed /usr prefix. Retain the remaining fields.
        profile::Options legacy, restored;
        legacy.prefs.root = L"/usr";
        legacy.prefs.seconds = 300;
        profile::Writer writer;
        Fleet sample = examples(), empty;
        writer.encode(legacy, sample, empty);
        profile::Reader reader{writer.bytes};
        assert(reader.decode(restored, sample, empty));
        assert(restored.prefs.root == L"/bin/ssh" && restored.prefs.seconds == 300);
    }
    {
        App app;
        app.init();
        assert(app.openProfile(dir) && !app.live);
        auto image = surface(cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 1440, 920));
        auto render = [&] { paintFrame(app, image.get(), 1440, 920, 1); };
        render();
        for (int weight : {400, 600, -400, -600, 400}) {
            bool mono = weight < 0;
            app.layoutText(L"office flight 123", 14, abs(weight), mono);
            assert((pango_layout_get_attributes(app.layout) != nullptr) == mono);
            auto iter = pango_layout_get_iter(app.layout);
            auto run = pango_layout_iter_get_run(iter);
            assert(run);
            auto desc = pango_font_describe(run->item->analysis.font);
            auto expected = mono ? "Operator Mono" : "Neo Sans Pro";
            assert(!strcmp(pango_font_description_get_family(desc), expected));
            assert(pango_font_description_get_style(desc) == (mono ? PANGO_STYLE_ITALIC : PANGO_STYLE_NORMAL));
            assert(pango_font_description_get_weight(desc) ==
                   (mono ? app.typefaces->weights[weight == -600] : weight == 600 ? 700 : 400));
            pango_font_description_free(desc);
            pango_layout_iter_free(iter);
        }
        auto click = [&](float x, float y) {
            int id = app.locate(x, y);
            assert(id >= 0);
            app.invoke(id);
            render();
        };
        checkLists(app, render);
        checkIntervals();
    checkTransfer();
        render();
        click(85, 166);
        assert(app.page == Inventory);
        click(1380, 75);
        assert(app.overlay == ServerForm && app.editing == 1);
        app.key(0, false, false, L"first");
        assert(app.inputs[1].value == L"first");
        app.key(XKB_KEY_Escape, false, false, L"");
        app.key(XKB_KEY_n, true, false, L"");
        assert(app.editing == 1 && app.inputs[1].value.empty());
        app.key(0, false, false, L"fixture Ω");
        render();
        app.key(XKB_KEY_Tab, false, false, L"");
        render();
        assert(app.editing == 2);
        app.key(0, false, false, L"node.example.test");
        app.setInput(7, L"192.0.2.201");
        app.key(XKB_KEY_Return, false, false, L"");
        app.mockAt = 1;
        app.update();
        render();
        assert(app.overlay == Closed && app.reportId == app.selected && app.demo.hosts.size() == 9);
        app.togglePause(app.selected);
        app.showReport(0);
        app.groupForm(false);
        app.edit(1);
        app.key(0, false, false, L"Test group");
        app.key(XKB_KEY_Return, false, false, L"");
        assert(app.groupId == 5);
        app.go(Preferences);
        render();
        assert(app.inputs[6].value == L"/bin/ssh");
        click(360, 270);
        assert(app.editing == 6);
        auto replace = [&](const wstring &path) {
            app.key(XKB_KEY_a, true, false, L"");
            app.key(0, false, false, path);
            assert(app.pathInfo.empty());
        };
        for (auto &path : {wstring(L"ssh"), dir, client}) {
            replace(path);
            app.checkPath(true);
            assert(!app.okPath && app.prefs.root == L"/bin/ssh");
        }
        auto file = fopen(utf8(client).c_str(), "wx");
        assert(file);
        fputs(R"(#!/bin/sh
test "$1" = "-nT" || exit 41
path=primary
while test "$#" -gt 0 && test "$1" != "--"; do
    case "$1" in
        HostName=192.0.2.201) path=tunnel ;;
    esac
    shift
done
if test "$2" = "away.example.test"; then
    if test "$path" = primary; then echo 'ssh: connect to host away.example.test port 22: No route to host' >&2; exit 255; fi
    printf 'COSMOS_START\nLinux\n6.12\n'
    exit 0
fi
test "$#" = 3 && test "$2" = "node.example.test" || exit 42
case "$3" in
  *checkupdates*) printf 'COSMOS_START\n'; exit 2 ;;
  *uname*) printf 'COSMOS_START\nLinux\n6.12\n' ;;
  *) exit 43 ;;
esac
)",
              file);
        assert(fclose(file) == 0);
        app.checkPath(true);
        assert(!app.okPath);
        assert(chmod(utf8(client).c_str(), 0700) == 0);
        app.checkPath(false);
        assert(app.okPath && app.prefs.root == L"/bin/ssh");
        click(443, 382);
        click(app.W - 203, 534);
        click(app.W - 245, 592);
        click(1340, 78);
        assert(app.prefs.seconds == 900);
        assert(!app.prefs.fish && app.okPath && app.prefs.root == client);
        for (bool fish : {false, true}) {
            auto prefs = app.prefs;
            prefs.fish = fish;
            Host h;
            h.address = L"node.example.test";
            h.name = L"sample";
            for (auto task : {monitor::Task::Verify, monitor::Task::Poll, monitor::Task::Packages}) {
                auto response = monitor::run(prefs, h, task, nullptr);
                assert(monitor::parse(h, task, response));
            }
            h.address = L"away.example.test";
            h.wireguard = L"192.0.2.201";
            auto result = monitor::collect(h, prefs, monitor::Task::Poll, nullptr);
            assert(result.online() && result.viaWireguard && result.address == h.address);
        }
        app.changeMode();
        assert(!app.storage.unsaved && app.real.hosts.empty());
        App second;
        assert(!second.openProfile(dir) && second.storage.inUse);
        struct stat st{};
        assert(!stat(utf8(app.storage.file).c_str(), &st) && (st.st_mode & 0777) == 0600);
        auto saved = readProfile(app.storage.file);
        assert(saved.starts_with("COSMOS-PROFILE/2\n"));
        assert(saved.find(std::string(reinterpret_cast<const char *>(client.data()),
                                      client.size() * sizeof(wchar_t))) == std::string::npos);
        app.persist();
        assert(!app.storage.unsaved && readProfile(app.storage.file) != saved);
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
        assert(app.prefs.root == client && app.prefs.seconds == 900 && app.prefs.securityHours == 12);
        assert(unlink(utf8(client).c_str()) == 0);
        assert(!toolsReady(app.prefs));
        assert(app.demo.hosts.front().name == L"fixture Ω" && app.demo.hosts.front().paused);
        assert(app.demo.hosts.front().wireguard == L"192.0.2.201");
        assert(app.demo.group(5) && app.demo.group(5)->name == L"Test group");
        assert(!truncate(utf8(app.storage.file).c_str(), 8));
    }
    {
        App app;
        assert(!app.openProfile(dir) && app.storage.blocked && !app.live);
        assert(unlink(utf8(app.storage.file).c_str()) == 0);
    }
    checkEncryption(dir);
    checkAgent(temp);
    assert(!rmdir(temp));
    auto result = monitor::execute({"/usr/bin/printf", "%s", "offline fixture"}, 1000, nullptr);
    assert(!result.code && result.output == L"offline fixture");
    assert(monitor::execute({"/usr/bin/sleep", "10"}, 60, nullptr).code == 254);
    for (auto state : {Badge::Attention, Badge::Offline}) {
        auto image = trayIcon(int(state), 32);
        auto pixels = reinterpret_cast<unsigned *>(cairo_image_surface_get_data(image.get()));
        assert(pixels[24 * 32 + 24] == (state == Badge::Offline ? 0xffff334a : 0xffffce24));
    }
    for (int size : {16, 22, 32, 48, 64})
        for (auto ink : {TrayInk::Black, TrayInk::White})
            for (auto state : {Badge::Clear, Badge::Attention, Badge::Offline}) {
                auto image = trayIcon(int(state), size, ink == TrayInk::Black ? 0u : 0xffffffu);
                checkTrayInk(reinterpret_cast<unsigned *>(cairo_image_surface_get_data(image.get())),
                             size, ink, state);
            }
    for (auto state : {Badge::Clear, Badge::Attention, Badge::Offline}) {
        auto image = trayIcon(int(state), 32, 0x9090abu);
        auto pixels = reinterpret_cast<unsigned *>(cairo_image_surface_get_data(image.get()));
        assert(std::count(pixels, pixels + 32 * 16, 0xff9090abu) > 0);
        if (state != Badge::Clear)
            assert(pixels[24 * 32 + 24] == (state == Badge::Offline ? 0xffff334a : 0xffffce24));
    }
    checkBus();
    puts("Wayland UI, private profile, child deadline, tray pixels, watcher and menu tests passed.");
}
