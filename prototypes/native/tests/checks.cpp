#include "../src/monitor.hpp"
#include <cassert>
#include <cstdio>
using namespace monitor;
#ifdef _WIN32
#include <shellapi.h>
#pragma comment(lib, "shell32.lib")

static void checkWindowsCommand(const Host &h, Task task) {
    auto expected = sshArguments(h, task);
    auto remote = expected.back();
    expected.pop_back();
    for (bool fish : {true, false}) {
        Prefs prefs;
        prefs.fish = fish;
        auto line = command(prefs, h, task);
        int count = 0;
        auto argv = CommandLineToArgvW(line.c_str(), &count);
        assert(argv && count > 4 && line.size() < 32767);
        // Skip shell.exe -lc <launcher> --. OpenSSH joins the remaining
        // arguments after the destination with exactly one space.
        vector<wstring> words(argv + 4, argv + count);
        LocalFree(argv);
        assert(words.size() > expected.size());
        assert(std::equal(expected.begin(), expected.end(), words.begin()));
        words.erase(words.begin(), words.begin() + expected.size());
        for (const auto &word : words)
            assert(!word.empty() && word.size() < 8186);
        assert(join(words, L" ") == remote);
    }
}
#endif

static void checkQuantum() {
    Host h;
    h.policy.endpoint = L"https://service.example:8443";
    auto cmd = sshArguments(h, Task::Poll).back();
    assert(cmd.size() < 24000);
    assert(cmd.find(L"SecureBoot-") == wstring::npos && cmd.find(L"lsblk -srno TYPE") == wstring::npos);
    auto out = L"COSMOS_START\nLinux\n6.12\nCOSMOS_FACT=tls=X25519MLKEM768\nCOSMOS_FACT=docker=ok\n"
               L"COSMOS_BOX|/sample|running|healthy|always|\"nginx\"|\"\"|false|0|0|no+yes\n"
               L"COSMOS_VM|guest|shut off|yes|2|4194304\nCOSMOS_FACT=vm=ok\n";
    auto trace = L"debug2: local client KEXINIT proposal\r\ndebug2: KEX algorithms: mlkem768x25519-sha256,curve25519-sha256,ext-info-c\r\n"
                 L"debug2: peer server KEXINIT proposal\r\ndebug2: KEX algorithms: curve25519-sha256\r\n"
                 L"debug1: kex: algorithm: mlkem768x25519-sha256\r\ndebug1: kex: host key algorithm: ssh-ed25519\r\n"
                 L"debug3: sign_and_send_pubkey: signing using sk-ssh-ed25519@openssh.com SHA256:example\r\n"
                 L"Authenticated to host.example using \"publickey\".\r\ndebug1: kex: algorithm: unexpected\n";
    assert(parse(h, Task::Poll, {0, out, trace}));
    auto good = [&]() { return quantumBadge(h, Prefs{}, wallNow()); };
    assert(good() && h.evidence.get(L"hostKey") == L"ssh-ed25519");
    assert(h.evidence.get(L"userKey") == L"sk-ssh-ed25519@openssh.com");
    assert(h.evidence.get(L"sshPolicy") == L"Preferred" && h.evidence.get(L"fallback") == L"Yes");
    assert(h.evidence.items.size() == 2 && h.evidence.items[0].socket == L"yes");
    assert(h.evidence.items[1].required(h.policy) && h.evidence.items[1].cpus == L"2");
    assert(!quantumBadge(h, Prefs{}, h.lastGood + 300000));
    h.paused = true;
    assert(!good());
    h.paused = false;
    h.policy.endpoint = L"https://new.example";
    assert(!good());
    h.policy.endpoint = L"https://service.example:8443";
    h.evidence.facts[L"tls"] = L"X25519";
    assert(!good());
    assert(parse(h, Task::Poll, {0, L"COSMOS_START\nLinux\n6.12\n", trace}));
    assert(!good() && h.evidence.items.empty());
    h.policy.endpoint.clear();
    assert(good() && sshArguments(h, Task::Poll).back().find(L"s_client") == wstring::npos);
    h.watch = {L"unbound"};
    assert(sshArguments(h, Task::Poll).back().find(L"s_client") == wstring::npos);
    h.policy.dot = L"ns1.example";
    auto dnsOnly = sshArguments(h, Task::Extended).back();
    assert(dnsOnly.find(L"ns1.example 853") != wstring::npos && !good());
    assert(sshArguments(h, Task::Routine).back().find(L"s_client") == wstring::npos);
    assert(policyQuery(h, L"dns").find(L"s_client") == wstring::npos);
    h.groups = {1, 4};
    assert(good() && sshArguments(h, Task::Poll).back().find(L"s_client") == wstring::npos);
    h.groups = {2};
    h.wireguard = L"192.0.2.1";
    readEvidence(h, {L"COSMOS_FACT=dot=X25519MLKEM768"}, false, true);
    assert(good() && h.evidence.get(L"dotOrigin") == h.policy.dot);
    h.policy.dot = L"ns2.example:8853";
    assert(!good());
    h.policy.endpoint = L"https://service.example:8443";
    auto both = sshArguments(h, Task::Poll).back();
    assert(both.find(L"ns2.example 8853") != wstring::npos && both.find(L"service.example 8443") != wstring::npos);
    readEvidence(h, {L"COSMOS_FACT=tls=X25519MLKEM768", L"COSMOS_FACT=dot=X25519"}, false, true);
    assert(!good());
    readEvidence(h, {L"COSMOS_FACT=tls=X25519MLKEM768", L"COSMOS_FACT=dot=SecP256r1MLKEM768"}, false, true);
    assert(good());
    readEvidence(h, {L"COSMOS_FACT=tls=X25519MLKEM768"}, false, true);
    assert(!good() && h.evidence.get(L"dot").empty());
    h.policy.endpoint.clear();
    for (auto bad : {L"192.0.2.1", L"tls://host", L"host/", L"host:0", L"host:65536", L"host;id",
                     L"host\nid", L"-option", L"user@host", L"two words", L"ns..example"}) {
        h.policy.dot = bad;
        assert(sshArguments(h, Task::Poll).back().find(L"s_client") == wstring::npos);
    }
    h.policy.dot.clear();
    for (auto value : {L"curve25519-sha256", L"", L"mlkem768x25519-sha256-extra"}) {
        h.evidence.facts[L"ssh"] = value;
        assert(!good());
    }
    h.evidence.facts[L"ssh"] = L"sntrup761x25519-sha512@openssh.com";
    assert(good());
    assert(parse(h, Task::Routine, {0, out, L""}) && !good());
    h.policy.boot = h.policy.disk = true;
    assert(sshArguments(h, Task::Extended).back().find(L"SecureBoot-") != wstring::npos);
    assert(cmd.find(L"openssl s_client") != wstring::npos);
    assert(cmd.find(L"-verify_hostname") != wstring::npos);
    assert(cmd.find(L"sudo") == wstring::npos);
    assert(cmd.find(L"virsh") != wstring::npos && cmd.find(L"--readonly") != wstring::npos);
    for (auto bad : {L"http://host", L"https://host;id", L"https://-help", L"https://host:65536",
                     L"https://user@host", L"https://host/path", L"https://host\nid"}) {
        h.policy.endpoint = bad;
        assert(sshArguments(h, Task::Poll).back().find(L"openssl s_client") == wstring::npos);
    }
}

static void checkNftables() {
    Host h;
    h.address = L"host.example.test";
    h.watch = {L"sshd", L"nftables"};
    const wstring history =
        L"Type=oneshot\nRemainAfterExit=no\nResult=success\nExecMainCode=1\nExecMainStatus=0\n"
        L"ExecMainStartTimestampMonotonic=100\nExecMainExitTimestampMonotonic=120\n";
    auto poll = [&](const wstring &properties, const wstring &active = L"inactive") {
        auto output = L"COSMOS_START\nLinux\n6.12\nId=nftables.service\nLoadState=loaded\nActiveState=" +
                      active + L"\nSubState=dead\n" + properties +
                      L"\nId=sshd.service\nLoadState=loaded\nActiveState=inactive\nSubState=dead\n" + history;
        assert(parse(h, Task::Poll, {0, output, L""}));
        assert(h.units[0].issue() && h.units[0].status() == L"Inactive");
        return h.units[1];
    };
    auto loaded = poll(history);
    assert(loaded.status() == L"Loaded" && loaded.good() && !loaded.issue());
    assert(h.healthy() == 1 && h.issues() == 1);
    assert(poll(history, L"failed").issue());
    auto change = [&](const wstring &from, const wstring &to) {
        return poll(wstring(history).replace(history.find(from), from.size(), to));
    };
    assert(change(L"Result=success", L"Result=exit-code").status() == L"Failed");
    assert(change(L"ExecMainStatus=0", L"ExecMainStatus=1").issue());
    assert(change(L"ExecMainCode=1", L"ExecMainCode=2").issue());
    assert(change(L"RemainAfterExit=no", L"RemainAfterExit=yes").status() == L"Inactive");
    assert(change(L"Type=oneshot", L"Type=simple").status() == L"Inactive");
    assert(change(L"=120", L"=80").status() == L"Unknown");
    assert(change(L"=100", L"=invalid").status() == L"Unknown");
    auto unknown = poll(L"Type=oneshot\nRemainAfterExit=no\nResult=success\n");
    assert(unknown.status() == L"Unknown" && !unknown.good() && !unknown.issue());
    auto never = poll(L"Type=oneshot\nRemainAfterExit=no\nResult=success\nExecMainCode=0\nExecMainStatus=0\n"
                      L"ExecMainStartTimestampMonotonic=0\nExecMainExitTimestampMonotonic=0\n");
    assert(never.status() == L"Inactive" && never.issue());
    auto command = sshArguments(h, Task::Poll).back();
    assert(command.find(L"ExecMainStartTimestampMonotonic") != wstring::npos);
    assert(command.find(L"sudo") == wstring::npos && command.find(L"nft ") == wstring::npos);
    h.watch = {L"sshd"};
    auto &p = h.protection;
    parseRoutine(p, {L"COSMOS_PROTECTION 2 1 12"}, loaded);
    parseExtended(h, {L"COSMOS_EXTENDED 3 7 1 1"}, 1);
    assert(p.attention() == 2 && p.unknown() == 0 && p[Protection::Loader] == 1);
    parseRoutine(p, {L"COSMOS_PROTECTION -1 0 90"}, Unit{});
    parseExtended(h, {L"COSMOS_EXTENDED -1 4 9 broken"}, 2);
    assert(p.attention() == 3 && p.unknown() == 5);
    parseRoutine(p, {}, Unit{});
    assert(!parseExtended(h, {}, 3) && p.unknown() == Protection::Count);
    auto security = sshArguments(h, Task::Poll).back();
    assert(security.find(L"COSMOS_PROTECTION") != wstring::npos);
    assert(security.find(L"COSMOS_EXTENDED") != wstring::npos);
    assert(security.find(L"sudo") == wstring::npos);
    assert(sshArguments(h, Task::Verify).back().find(L"COSMOS_PROTECTION") == wstring::npos);
    assert(sshArguments(h, Task::Packages).back().find(L"COSMOS_PROTECTION") == wstring::npos);
}

static void checkDetails() {
    Host h;
    auto &p = h.protection;
    using P = Protection;
    parseRoutine(p, {L"COSMOS_UNIT=service.timer", L"COSMOS_UNIT=backup.service", L"COSMOS_PROTECTION 2 1 45"}, {});
    assert(p.failedUnits.size() == 2 && p.failedUnits.front() == L"backup.service");
    parseRoutine(p, {L"COSMOS_PROTECTION 0 1 15"}, {});
    assert(p.failedUnits.empty());
    vector<wstring> lines{L"COSMOS_EXTENDED -1 -1 1 1", L"COSMOS_PATHS=2f6574632f6120622e7061636e657700310a"};
    for (size_t i = 0; i < P::keys.size(); ++i)
        lines.push_back(wstring(L"COSMOS_SYSCTL=") + P::keys[i] + L"=" + to_wstring(i == 1 ? 1 : P::defaults[i]));
    assert(parseExtended(h, lines, 5));
    assert(p[P::Pacnew] == 1 && p.filesPartial && p.pendingFiles[0] == L"/etc/a b.pacnew");
    assert(p[P::Baseline] == 6 && p.observed[1] == 1);
    h.accepted[1] = 1;
    assert(parseExtended(h, lines, 6) && p[P::Baseline] == 7);
    lines[3] = L"COSMOS_SYSCTL=kernel.kptr_restrict=0";
    assert(parseExtended(h, lines, 7) && p[P::Baseline] == 6);
    lines[3] = L"COSMOS_SYSCTL=kernel.kptr_restrict=";
    lines[1] = L"COSMOS_PATHS=300a";
    assert(parseExtended(h, lines, 8) && p[P::Baseline] == -1);
    assert(!p.filesPartial && p.pendingFiles.empty() && p[P::Pacnew] == 0);
    assert(!pendingPaths(p, L"DEADBEEF") && !pendingPaths(p, L"6100300a"));
    assert(!parse(h, Task::Files, {255, L"", L""}) && h.protection.filesPartial);
    assert(sshArguments(h, Task::Files).back().find(L"sudo") == wstring::npos);
}

static void checkMonitoringStatus() {
    Host h;
    h.watch = {L"sample"};
    auto files = [&](const wstring &hex) {
        assert(parseExtended(h, {L"COSMOS_EXTENDED -1 -1 1 1", L"COSMOS_PATHS=" + hex}, 1));
        return h.protection[Protection::Pacnew];
    };
    assert(files(L"31330a") == 0 && !h.protection.filesPartial); // permissions only
    assert(files(L"2f6574632f612e7061636e65770031330a") == 1 && h.protection.review(Protection::Pacnew));
    assert(files(L"310a") == -1 && h.protection.filesPartial);
    assert(files(L"3132340a") == -1 && h.protection.filesPartial);
    assert(files(L"ffff") == -1);
    assert(files(L"300a") == 0 && !h.protection.filesPartial);

    auto poll = [&](wstring state, wstring sub, wstring count, wstring since, bool repeated = false) {
        auto output = L"COSMOS_START\nLinux\n6.12\nId=sample.service\nLoadState=loaded\nActiveState=" +
                      state + L"\nSubState=" + sub + L"\nNRestarts=" + count +
                      L"\nInactiveExitTimestamp=" + since + L"\nCOSMOS_TIME=1000\n";
        if (repeated)
            output += L"COSMOS_LOOP=sample.service\n";
        assert(parse(h, Task::Routine, {0, output, L""}));
        assert(h.units.size() == 1);
        return h.units.front();
    };
    assert(!poll(L"activating", L"start", L"80", L"@821").issue());
    auto slow = poll(L"activating", L"start", L"80", L"@820");
    assert(slow.issue() && !slow.good() && slow.status() == L"Stuck starting");
    assert(h.issues() == 1 && !h.healthy());
    assert(!poll(L"activating", L"start", L"80", L"@1001").issue());
    assert(!poll(L"activating", L"start", L"80", L"@oops").issue());
    assert(poll(L"active", L"running", L"80", L"@2").good());
    assert(!poll(L"activating", L"auto-restart", L"81", L"@999").issue());
    auto loop = poll(L"activating", L"start", L"84", L"@990");
    assert(loop.issue() && loop.status() == L"Restart loop");
    assert(poll(L"active", L"running", L"0", L"@990").good());
    assert(poll(L"active", L"running", L"3", L"@990", true).issue());
    assert(poll(L"active", L"running", L"3", L"@990").good());
    h.lastGood -= 700000;
    assert(poll(L"active", L"running", L"99", L"@990").good());
    assert(poll(L"failed", L"failed", L"101", L"@990", true).status() == L"Failed");
    auto cmd = sshArguments(h, Task::Routine).back();
    assert(cmd.find(L"NRestarts") != wstring::npos && cmd.find(L"InactiveExitTimestamp") != wstring::npos);

    auto &e = h.evidence;
    e.facts[L"aideResult"] = L"success";
    readEvidence(h, {L"COSMOS_FACT=aide=active", L"COSMOS_FACT=aideRun=exit-code,1,7,1700000000",
                     L"COSMOS_FACT=aideCounts=1,7,42", L"COSMOS_FACT=aideDb=1690000000",
                     L"COSMOS_AIDE=0/etc/new file|", L"COSMOS_AIDE=1/etc/old|", L"COSMOS_AIDE=2/etc/a=b|c |",
                     L"COSMOS_AIDE=0/etc/new file|", L"COSMOS_AIDE=3/etc/extra|", L"COSMOS_AIDE=2relative|",
                     L"COSMOS_AIDE=2/bad\tname|", L"COSMOS_AIDE=2/incomplete"}, false, true);
    assert(e.get(L"aideResult").empty() && e.get(L"aideDb") == L"1690000000");
    readEvidence(h, {}, true, false);
    assert(e.get(L"aideCounts") == L"1,7,42");
    assert(e.aideFiles.size() == 3 && e.aideFiles[0].kind == 0 && e.aideFiles[1].kind == 1);
    assert(e.aideFiles[2].kind == 2 && e.aideFiles[2].path == L"/etc/a=b|c ");
    readEvidence(h, {}, false, true);
    assert(e.aideFiles.empty());
    assert(e.get(L"aide") == L"unknown" && e.get(L"aideRun").empty() && e.get(L"aideCounts").empty());
    assert(e.get(L"aideDb").empty());
    readEvidence(h, {L"COSMOS_FACT=aide=absent"}, false, true);
    assert(e.get(L"aide").empty());
}

static void checkSingleRefresh() {
    Host h = *examples().get(3);
    auto queryFor = [&](const wstring &key) { return sshArguments(h, Task::Check, key).back(); };
    auto old = h;
    h.policy.boot = h.policy.disk = true;
    std::map<wstring, wstring> marker = {
        {L"base0", L"NFailedUnits"}, {L"base1", L"find /etc"}, {L"base2", L"sysctl -n"},
        {L"base3", L"active apparmor"}, {L"base4", L"active auditd"}, {L"base5", L"timedatectl"},
        {L"base6", L"/var/log"}, {L"base7", L"nftables.service"}, {L"aide", L"aidecheck.timer"},
        {L"tmp", L"OPTIONS -T /tmp"}, {L"unit", L"PrivateTmp"}, {L"aa", L"/attr/apparmor"},
        {L"dns", L"resolvectl"}, {L"reboot", L"uname -r"}, {L"pools", L"php-fpm"},
        {L"boot", L"SecureBoot-"}, {L"disk", L"lsblk"}, {L"docker", L"docker_local"},
        {L"vm", L"virsh"}, {L"startup/sshd", L"sshd.service"}};
    for (auto &[key, unused] : marker) {
        auto cmd = queryFor(key);
        for (auto &[other, fragment] : marker)
            assert((cmd.find(fragment) != wstring::npos) == (key == other));
        for (auto unrelated : {L"checkupdates", L"COSMOS_JOURNAL", L"openssl s_client", L"lscpu", L"sudo"})
            assert(cmd.find(unrelated) == wstring::npos);
    }
    for (auto bad : {L"", L"startup/unwatched", L"startup/sshd;id", L"base10", L"unknown"})
        assert(singleQuery(h, bad).empty());
    auto apply = [&](const wstring &key, const wstring &output) {
        return applyCheck(h, key, {0, L"COSMOS_START\n" + output, L""});
    };
    assert(apply(L"base4", L"COSMOS_EXTENDED -1 -1 0 0\n"));
    assert(h.protection[Protection::Audit] == 0 && h.protection[Protection::Armor] == 1);
    assert(apply(L"base0", L"COSMOS_PROTECTION 0 0 99\n"));
    assert(h.protection.failedUnits.empty() && !h.protection[Protection::Failed]);
    assert(h.protection[Protection::Synced] == 1 && h.protection[Protection::Logs] == 18);
    assert(h.protection.pendingFiles == old.protection.pendingFiles && h.protection.observed == old.protection.observed);
    assert(apply(L"dns", L"COSMOS_FACT=dns=default\nCOSMOS_FACT=links=strict\nCOSMOS_FACT=tmp=none\n"));
    assert(h.evidence.get(L"links") == L"strict" && h.evidence.get(L"tmp") == old.evidence.get(L"tmp"));
    assert(apply(L"aide", L"COSMOS_FACT=aide=active\nCOSMOS_FACT=aideRun=exit-code,1,4,1700000000\n"
                         L"COSMOS_FACT=aideCounts=0,0,1\nCOSMOS_AIDE=2/etc/example|\n"));
    assert(h.evidence.aideFiles.size() == 1 && h.evidence.aideFiles[0].path == L"/etc/example");
    assert(!applyCheck(h, L"aide", {255, L"", L""}) && !h.evidence.aideFiles.empty());
    assert(apply(L"aide", L"COSMOS_FACT=aide=active\nCOSMOS_FACT=aideRun=success,1,0,1700000000\n"));
    assert(h.evidence.aideFiles.empty());
    assert(h.evidence.get(L"aideCounts").empty() && h.evidence.get(L"timer").empty());
    assert(h.checked == old.checked && h.lastGood == old.lastGood && h.securityAttempt == old.securityAttempt);
    assert(h.history == old.history && h.packageAttempt == old.packageAttempt && h.lastPackages == old.lastPackages);
    auto times = h.checkTimes;
    assert(times.size() == 4 && times.at(L"base4") && times.at(L"aide"));
    assert(!applyCheck(h, L"base4", {255, L"", L"Connection timed out"}));
    assert(!apply(L"base4", L"COSMOS_EXTENDED broken\n") && !apply(L"dns", L"COSMOS_FACT=tmp=none\n"));
    assert(h.checkTimes == times && h.online() && h.protection[Protection::Audit] == 0);
    assert(apply(L"base1", L"COSMOS_PATHS=31330a\nCOSMOS_EXTENDED -1 -1 -1 -1\n"));
    assert(h.protection.filesRestricted && !h.protection[Protection::Pacnew] && h.protection.pendingFiles.empty());
    assert(apply(L"unit", L"COSMOS_FACT=service=sshd\nCOSMOS_FACT=unit=yes,strict\n"));
    assert(h.evidence.get(L"aa") == old.evidence.get(L"aa"));
    assert(apply(L"aa", L"COSMOS_FACT=service=sshd\n"));
    assert(h.evidence.get(L"aa").empty() && h.evidence.get(L"unit") == L"yes,strict");
    assert(apply(L"pools", L"COSMOS_FACT=pools=absent\n") && h.evidence.get(L"pools").empty());
    assert(apply(L"reboot", L"COSMOS_FACT=kernel=6.17\nCOSMOS_FACT=runningKernel=6.17\n"));
    assert(h.evidence.get(L"runningKernel") == L"6.17" && h.kernel == old.kernel);
    assert(apply(L"startup/sshd", L"Id=sshd.service\nLoadState=loaded\nActiveState=activating\n"
                                  L"InactiveExitTimestamp=@100\nCOSMOS_TIME=500\n"));
    assert(h.units.front().startup == Unit::Startup::Stalled && h.units[2].active == old.units[2].active);
    assert(apply(L"startup/sshd", L"Id=sshd.service\nLoadState=loaded\nActiveState=active\n"));
    assert(h.units.front().good() && h.evidence.get(L"startupUnit").empty());
    assert(apply(L"docker", L"COSMOS_FACT=docker=ok\n"));
    assert(h.evidence.items.size() == 3 && h.evidence.items.front().vm);
}

static void checkTabRefresh() {
    Host h = *examples().get(3);
    h.lastGood = wallNow() - 60000;
    auto old = h;
    const std::map<wstring, wstring> markers = {
        {L"hardware", L"lscpu"}, {L"journal", L"COSMOS_JOURNAL"},
        {L"docker", L"docker_local"}, {L"vm", L"virsh"}};
    for (const auto &[key, marker] : markers) {
        auto cmd = sshArguments(h, Task::Check, key).back();
        assert(cmd.find(marker) != wstring::npos);
        for (const auto &[other, needle] : markers)
            assert((cmd.find(needle) != wstring::npos) == (key == other));
        for (auto unrelated : {L"checkupdates", L"apt-get", L"systemctl show", L"sysctl", L"sudo"})
            assert(cmd.find(unrelated) == wstring::npos);
    }
    auto apply = [&](const wstring &key, const wstring &output) {
        return applyCheck(h, key, {0, L"COSMOS_START\n" + output, L""});
    };
    wstring hw = L"COSMOS_CPU=Fixture\nCOSMOS_FACT=guest=vm\nCOSMOS_FACT=sockets=2\n"
                 L"COSMOS_FACT=coresPerSocket=3\nCOSMOS_FACT=threadsPerCore=1\n"
                 L"COSMOS_TOPOLOGY 2 6 6\nCOSMOS_RAM 1000 250\nCOSMOS_DRIVE=1200\n"
                 L"COSMOS_DRIVES_END\nCOSMOS_DISK|ext4|100|50|49|/\n";
    assert(!apply(L"hardware", hw) && h.hardware.cpu == old.hardware.cpu);
    assert(!apply(L"hardware", L"COSMOS_DISKS_END\n") && !h.checkTimes.contains(L"hardware"));
    assert(apply(L"hardware", hw + L"COSMOS_DISKS_END\n"));
    assert(h.hardware.cpu == L"Fixture" && h.hardware.threads == 6 && h.hardware.available == 250);
    assert(h.hardware.diskSize() == 1200 && h.hardware.storage().used == 50);
    assert(h.evidence.get(L"guest") == L"vm" && h.evidence.get(L"coresPerSocket") == L"3");
    assert(h.evidence.get(L"sockets") == L"2" && h.evidence.get(L"threadsPerCore") == L"1");
    assert(h.evidence.items.size() == old.evidence.items.size() && h.sshEvents.size() == old.sshEvents.size());
    assert(h.checkTimes.at(L"hardware") > h.lastGood);
    assert(apply(L"hardware", hw.substr(hw.find(L"COSMOS_TOPOLOGY")) + L"COSMOS_DISKS_END\n"));
    assert(h.evidence.get(L"guest").empty() && h.evidence.get(L"sockets").empty());
    h.journalLimited = true;
    assert(!apply(L"journal", L"COSMOS_JOURNAL\nCOSMOS_JOURNAL_END=124\n"));
    assert(h.sshEvents.size() == old.sshEvents.size() && h.journalLimited && !h.checkTimes.contains(L"journal"));
    assert(apply(L"journal", L"COSMOS_JOURNAL\n2026-01-01T08:31:22+0000 1 192.0.2.5\nCOSMOS_JOURNAL_END=0\n"));
    assert(h.journalAvailable && !h.journalLimited && h.sshEvents.size() == 1 && h.checkTimes.at(L"journal"));
    assert(apply(L"journal", L"COSMOS_JOURNAL\nCOSMOS_JOURNAL_END=1\n"));
    assert(h.journalAvailable && h.sshEvents.empty() && h.hardware.threads == 6);
    assert(!apply(L"vm", L"COSMOS_VM|partial\nCOSMOS_FACT=vm=ok\n"));
    assert(h.evidence.items.size() == old.evidence.items.size());
    assert(apply(L"vm", L"COSMOS_FACT=vm=ok\n"));
    assert(h.evidence.items.size() == 4 && !h.evidence.items.front().vm);
    assert(h.checked == old.checked && h.lastGood == old.lastGood && h.history == old.history);
    assert(h.securityAttempt == old.securityAttempt && h.packageAttempt == old.packageAttempt);
    assert(h.lastPackages == old.lastPackages && h.units.size() == old.units.size());
}

static void checkServiceRefresh() {
    Host h = *examples().get(3);
    h.watch = {L"sshd", L"nftables"};
    h.os = L"Debian GNU/Linux 13";
    h.lastGood = h.checked = wallNow() - 60000;
    auto old = h;
    auto cmd = singleQuery(h, L"services");
    assert(cmd.find(L"ssh.service") != wstring::npos && cmd.find(L"nftables.service") != wstring::npos);
    for (auto unrelated : {L"sshd.service", L"checkupdates", L"apt-get", L"COSMOS_JOURNAL",
                           L"lscpu", L"NFailedUnits", L"sysctl", L"openssl", L"sudo"})
        assert(cmd.find(unrelated) == wstring::npos);
    auto apply = [&](const wstring &reply) {
        return applyCheck(h, L"services", {0, L"COSMOS_START\n" + reply, L""});
    };
    wstring ssh = L"Id=ssh.service\nLoadState=loaded\nActiveState=active\nSubState=running\n";
    assert(!apply(ssh) && h.units.size() == old.units.size() && !h.checkTimes.contains(L"services"));
    assert(apply(ssh + L"COSMOS_LOOP=ssh.service\nId=nftables.service\nLoadState=loaded\nActiveState=failed\n"));
    assert(h.units.size() == 2 && h.units[0].name == L"sshd" && h.units[0].startup == Unit::Startup::Loop);
    assert(h.evidence.get(L"startupUnit") == L"sshd" && h.protection[Protection::Loader] == 0);
    auto when = h.checkTimes.at(L"services");
    assert(when > old.lastGood && h.lastGood == old.lastGood && h.checked == old.checked);
    assert(h.packageAttempt == old.packageAttempt && h.lastPackages == old.lastPackages &&
           h.securityAttempt == old.securityAttempt && h.history == old.history);
    assert(h.protection.pendingFiles == old.protection.pendingFiles && h.sshEvents.size() == old.sshEvents.size());
    assert(!apply(ssh) && h.checkTimes.at(L"services") == when && h.units[0].startup == Unit::Startup::Loop);
    assert(apply(ssh + L"Id=nftables.service\nLoadState=loaded\nActiveState=active\n"));
    assert(h.units[0].good() && h.evidence.get(L"startupUnit").empty() && h.protection[Protection::Loader] == 1);
    h.watch.clear();
    assert(singleQuery(h, L"services").empty() && !apply(ssh));
}

static void checkSecuritySchedule() {
    using P = Protection;
    Host h;
    Prefs prefs;
    constexpr Tick hour = 3600000;
    auto next = [&](Tick t) { return scheduledTask(h, prefs, t); };
    assert(next(hour) == Task::Poll);
    assert(parse(h, Task::Poll, {0, L"COSMOS_START\nLinux\n6.12\nCOSMOS_PROTECTION 2 1 12\n"
                                  L"COSMOS_EXTENDED 3 7 1 0\n", L""}));
    assert(h.securityAttempt && h.securityAttempt == h.lastGood);
    h.securityAttempt = h.checked = h.packageAttempt = hour;
    assert(next(hour) == Task::Idle && next(hour + 300000) == Task::Routine);
    auto quick = sshArguments(h, Task::Routine).back();
    auto extended = sshArguments(h, Task::Extended).back();
    for (auto cmd : {L"find /etc", L"sysctl", L"active apparmor", L"active auditd"}) {
        assert(quick.find(cmd) == wstring::npos && extended.find(cmd) != wstring::npos);
    }
    for (auto cmd : {L"NFailedUnits", L"-u sshd.service", L"nftables.service", L"timedatectl", L"/var/log"}) {
        assert(quick.find(cmd) != wstring::npos && extended.find(cmd) == wstring::npos);
    }
    assert(quick.find(L"aidecheck.timer") == wstring::npos && extended.find(L"_SYSTEMD_INVOCATION_ID=") != wstring::npos);
    assert(extended.find(L"sudo") == wstring::npos && extended.find(L"checkupdates") == wstring::npos);
    assert(parse(h, Task::Routine, {0, L"COSMOS_START\nLinux\n6.12\nCOSMOS_PROTECTION 0 0 25\n", L""}));
    auto &p = h.protection;
    assert(h.securityAttempt == hour && p[P::Failed] == 0 && p[P::Synced] == 0 && p[P::Logs] == 25);
    assert(p[P::Pacnew] == 3 && p[P::Baseline] == 7 && p[P::Armor] == 1 && p[P::Audit] == 0);
    h.checked = h.lastGood = 2 * hour - 1000;
    assert(next(2 * hour) == Task::Idle);
    prefs.securityHours = 1;
    assert(next(2 * hour - 1) == Task::Idle && next(2 * hour) == Task::Extended);
    h.paused = true;
    assert(next(2 * hour) == Task::Idle);
    h.paused = false;
    h.busy = true;
    assert(next(2 * hour) == Task::Idle);
    h.busy = false;
    auto history = h.history;
    assert(parse(h, Task::Extended, {0, L"COSMOS_START\nCOSMOS_EXTENDED 0 6 0 1\n", L""}));
    assert(h.checked == 2 * hour - 1000 && h.packageAttempt == hour && h.history == history);
    assert(p[P::Logs] == 25 && p[P::Baseline] == 6 && p[P::Audit] == 1 && !p[P::Pacnew]);
    assert(!parse(h, Task::Extended, {255, L"", L"Connection timed out"}));
    assert(h.securityAttempt && h.online() && p[P::Logs] == 25 && p[P::Baseline] == -1);
    h.checked = h.packageAttempt = h.securityAttempt;
    assert(next(h.securityAttempt) == Task::Idle && next(h.securityAttempt + hour) == Task::Poll);
    h.checked = 0;
    assert(next(h.securityAttempt) == Task::Poll);
}

static void checkJournal() {
    Host h;
    auto poll = [&](wstring events) {
        assert(parse(h, Task::Poll, {0, L"COSMOS_START\nLinux\n6.12\n" + events, L""}));
        assert(h.online());
    };
    poll(L"");
    assert(!h.journalAvailable);
    poll(L"COSMOS_JOURNAL\nCOSMOS_JOURNAL_END=1\n");
    assert(h.journalAvailable && h.sshEvents.empty());
    poll(L"COSMOS_JOURNAL\n2026-01-01T08:31:22+0000 1 192.0.2.5\n"
         L"2026-01-01T08:20:01+0000 2 2001:db8::1\nCOSMOS_JOURNAL_END=0\n");
    assert(h.journalAvailable && h.sshEvents.size() == 2 && h.sshEvents[0].time == L"08:31:22");
    assert(h.sshEvents[1].address == L"2001:db8::1" && h.sshEvents[1].kind == L"Invalid user");
    // journalctl short-iso uses both +0000 and +00:00 across systemd versions.
    poll(L"COSMOS_JOURNAL\n2026-01-01T08:31:22+00:00 1 192.0.2.5\n"
         L"2026-01-01T08:20:01+00:00 2 2001:db8::1\nCOSMOS_JOURNAL_END=0\n");
    assert(h.journalAvailable && h.sshEvents.size() == 2 && h.sshEvents[0].time == L"08:31:22");
    poll(L"COSMOS_JOURNAL\n2026-01-01T08:31:22+00000 1 192.0.2.5\nCOSMOS_JOURNAL_END=0\n");
    assert(!h.journalAvailable && h.sshEvents.empty());
    poll(L"COSMOS_JOURNAL\n2026-01-01T08:31:22+0000 1 bad\nCOSMOS_JOURNAL_END=0\n");
    assert(!h.journalAvailable && h.sshEvents.empty());
    poll(L"COSMOS_JOURNAL\nCOSMOS_JOURNAL_END=124\n");
    assert(!h.journalAvailable);
    wstring many = L"COSMOS_JOURNAL\n";
    for (int i = 0; i < 201; ++i)
        many += L"2026-01-01T08:31:22+0000 3 198.51.100.5\n";
    poll(many + L"COSMOS_JOURNAL_END=0\n");
    assert(h.journalAvailable && h.journalLimited && h.sshEvents.size() == 200);
    assert(sshArguments(h, Task::Verify).back().find(L"journalctl") == wstring::npos);
}

static void checkRoutes() {
    Host h;
    h.name = L"Gateway";
    h.address = L"home.example.test";
    h.user = L"operator";
    h.port = L"2222";
    for (auto address : {L"192.0.2.19", L"2001:db8::2", L"2001:db8:1:2:3:4:5:6"}) {
        h.wireguard = address;
        assert(validate(h, Fleet{}).empty());
    }
    for (auto address : {L"host", L"10.1", L"192.0.2.01", L"256.0.0.9", L"192.0.2.4/32",
                         L":::", L"fe80::1::2", L"2001:db8::1%eth0", L"192.0.2.4 -v"}) {
        h.wireguard = address;
        assert(!validate(h, Fleet{}).empty());
    }
    h.wireguard = L"192.0.2.19";
    auto copy = h;
    copy.name = L"Another";
    copy.address = L"other.example.test";
    Fleet inventory;
    h.id = 1;
    inventory.hosts.push_back(h);
    assert(!validate(copy, inventory).empty());
    copy.address = copy.wireguard;
    assert(!validate(copy, Fleet{}).empty());
    assert(ipKey(L"2001:db8::1") == ipKey(L"2001:0DB8:0:0:0:0:0:0001"));
    assert(unreachable({255, L"", L"Connection timed out"}));
    assert(!unreachable({255, L"COSMOS_START\n", L"Connection timed out"}));
    assert(!unreachable({254, L"", L"Check timed out. Check the network and YubiKey."}));
    const Result ok{0, L"COSMOS_START\nLinux\n6.12\n", L""};
    for (auto task : {Task::Verify, Task::Poll, Task::Packages}) {
        int calls = 0;
        auto attempt = [&](const Host &target) {
            auto args = sshArguments(target, task);
            assert(args[args.size() - 2] == h.address);
            assert(std::find(args.begin(), args.end(), L"StrictHostKeyChecking=yes") != args.end());
            bool tunnel = std::find(args.begin(), args.end(), L"HostName=192.0.2.19") != args.end();
            assert(tunnel == (calls++ == 1));
            if (!tunnel)
                return Result{255, L"", L"ssh: Could not resolve hostname home.example.test"};
            return task == Task::Packages ? Result{2, L"COSMOS_START\n", L""} : ok;
        };
        auto up = collectRoutes(h, task, nullptr, attempt);
        assert(calls == 2 && up.viaWireguard && up.address == h.address);
        assert(task == Task::Packages ? up.lastPackages != 0 : up.online() && up.history.size() == 1);
        if (task != Task::Packages) {
            assert(up.status() == L"Connected");
            assert(up.addressTint(true) == wireguardColor && up.addressTint(false) == unreachableAddress);
            up.paused = true;
            assert(up.status() == L"Paused");
            assert(up.addressTint(true) == muted && up.addressTint(false) == muted);
            up.paused = false;
        }
        calls = 0;
        auto direct = collectRoutes(up, Task::Poll, nullptr, [&](const Host &target) {
            ++calls;
            assert(!target.viaWireguard);
            return ok;
        });
        assert(calls == 1 && direct.online() && !direct.viaWireguard);
        assert(direct.status() == L"Online");
        assert(direct.addressTint(false) == wireguardColor && direct.addressTint(true) == body);
        direct.wireguard.clear();
        assert(direct.addressTint(false) == wireguardColor);
        direct.paused = true;
        assert(direct.addressTint(false) == muted);
        direct.paused = false;
        direct.state = State::Offline;
        assert(direct.addressTint(false) == unreachableAddress);
        direct.state = State::Pending;
        assert(direct.addressTint(false) == muted);
    }
    for (auto why : {L"Permission denied", L"Host key verification failed", L"signing failed",
                     L"REMOTE HOST IDENTIFICATION HAS CHANGED", L"unknown error"}) {
        int calls = 0;
        auto failed = collectRoutes(h, Task::Verify, nullptr, [&](const Host &) {
            ++calls;
            return Result{255, L"", why};
        });
        assert(!failed.online() && calls == 1);
    }
    auto stop = std::make_shared<std::atomic_bool>(false);
    int calls = 0;
    auto timeout = [&](const Host &) {
        ++calls;
        return Result{255, L"", L"ssh: connect to host home.example.test port 22: Connection timed out"};
    };
    auto down = collectRoutes(h, Task::Poll, stop, timeout);
    assert(calls == 2 && down.state == State::Offline && down.history.size() == 1);
    assert(down.addressTint(true) == unreachableAddress && down.addressTint(false) == unreachableAddress);
    calls = 0;
    collectRoutes(h, Task::Poll, stop, [&](const Host &target) {
        *stop = true;
        return timeout(target);
    });
    assert(calls == 1);
    h.address = L"home.invalid";
    mockCheck(h);
    assert(h.onWireguard());
    h.address = L"home.example.test";
    mockCheck(h);
    assert(h.online() && !h.onWireguard());
    h.wireguard.clear();
    calls = 0;
    collectRoutes(h, Task::Poll, nullptr, timeout);
    assert(calls == 1);
}
#ifdef _WIN32
int wmain(int argc, wchar_t **argv) {
#else
int main(int argc, char **argv) {
#endif
    auto full = sshArguments(Host{}, Task::Poll).back();
    if (full.find(L"COSMOS_CPU") == wstring::npos || full.find(L"COSMOS_DISK") == wstring::npos) {
        fputs("Missing CPU and storage inventory in the SSH poll.\n", stderr);
        return 1;
    }
    assert(parseHardware({L"COSMOS_DRIVE=12288"}).disks.empty());
    assert(parseHardware({L"COSMOS_DRIVE=0", L"COSMOS_DRIVES_END"}).disks.empty());
    auto hw = parseHardware({L"COSMOS_DRIVE=123456", L"COSMOS_DRIVE=123456", L"COSMOS_DRIVES_END",
                             L"COSMOS_CPU=Test CPU", L"COSMOS_TOPOLOGY 2 6 12", L"COSMOS_RAM 8388608 0",
                             L"COSMOS_DISK|ext4|100|80|10|/", L"COSMOS_DISK|xfs|200|35|165|/srv/db files",
                             L"COSMOS_DISKS_END"});
    assert(hw.cpu == L"Test CPU" && hw.sockets == 2 && hw.cores == 6 && hw.threads == 12);
    assert(hw.diskSize() == 246912 && hw.disks.size() == 2);
    Host guest;
    for (auto topology : {L"COSMOS_TOPOLOGY 6 6 6", L"COSMOS_TOPOLOGY 1 6 6", L"COSMOS_TOPOLOGY 1 3 6"}) {
        wstring output = L"COSMOS_START\nLinux\n6.12\nCOSMOS_FACT=guest=vm\n";
        assert(parse(guest, Task::Routine, {0, output + topology + L"\n", L""}));
        assert(guest.hardware.threads == 6 && guest.evidence.get(L"guest") == L"vm");
    }
    readEvidence(guest, {}, false, true);
    assert(guest.evidence.get(L"guest") == L"vm");
    readEvidence(guest, {L"COSMOS_FACT=vm=ok"}, true, false);
    assert(guest.evidence.get(L"guest").empty());
    assert(hw.ram == 8388608 && hw.memoryKnown && !hw.available);
    assert(hw.storage().total == 300 && hw.storage().used == 115 && hw.storage().available == 175);
    assert(hw.mounts[0].space.percent() == 89 && hw.mounts[1].path == L"/srv/db files");
    assert(!parseHardware({L"COSMOS_DISK|xfs|100|30|70|/"}).storage().total);
    auto path = parseHardware({L"COSMOS_DISK|xfs|100|30|70|/srv/a|b", L"COSMOS_DISKS_END"});
    assert(path.complete && path.mounts.front().path == L"/srv/a|b");
    assert(!parseHardware({L"COSMOS_DISK|xfs|100|70|70|/", L"COSMOS_DISKS_END"}).complete);
    assert(!parseHardware({L"COSMOS_RAM 999999999999999999999 0"}).ram);
    for (auto task : {Task::Routine, Task::Extended, Task::Verify, Task::Packages, Task::Files})
        assert((sshArguments(Host{}, task).back().find(L"COSMOS_CPU") != wstring::npos) == (task == Task::Routine));
    if (full.find(L"list-units") == wstring::npos || full.find(L"-print0") == wstring::npos ||
        full.find(L"COSMOS_SYSCTL") == wstring::npos) {
        fputs("Missing failed unit names, full pending paths and per-key values.\n", stderr);
        return 1;
    }
#ifdef _WIN32
    if (argc == 3 && wstring(argv[1]) == L"--report") {
#else
    if (argc == 3 && std::string(argv[1]) == "--report") {
#endif
        Host target;
#ifdef _WIN32
        target.address = argv[2];
#else
        target.address = wide(argv[2]);
#endif
        target.name = L"Integration";
        target.watch = {L"sshd"};
        Prefs settings;
        for (bool fish : {true, false}) {
            settings.fish = fish;
            auto response = run(settings, target, Task::Poll, nullptr);
            if (!parse(target, Task::Poll, response)) {
                puts("Read-only poll failed.");
                return 1;
            }
            printf("AIDE timer %ls, last run %ls, counts %s, baseline timestamp %s\n",
                   target.evidence.get(L"aide").c_str(), target.evidence.get(L"aideRun").c_str(),
                   target.evidence.get(L"aideCounts").empty() ? "not reported" : "parsed",
                   target.evidence.get(L"aideDb").empty() ? "hidden" : "parsed");
            auto &p = target.protection;
            printf("pending %d, restricted %d, partial %d, service %ls, restart counter %s\n",
                   p[Protection::Pacnew], p.filesRestricted, p.filesPartial, target.units.front().status().c_str(),
                   target.units.front().restarts >= 0 ? "parsed" : "unavailable");
            for (auto key : {L"ssh", L"hostKey", L"userKey", L"sshPolicy", L"tmp", L"kernel", L"docker", L"vm"})
                printf("%ls %s\n", key, target.evidence.get(key).empty() ? "unavailable" : "parsed");
        }
        return 0;
    }
    checkQuantum();
    checkDetails();
    checkMonitoringStatus();
    checkSingleRefresh();
    checkServiceRefresh();
    checkTabRefresh();
    checkSecuritySchedule();
    checkNftables();
    {
        Host deb;
        deb.watch = {L"sshd"};
        deb.aurHelper = L"paru";
        wstring header = L"COSMOS_START\nLinux\n6.12\nPRETTY_NAME=\"Debian GNU/Linux 13 (trixie)\"\n";
        assert(parse(deb, Task::Routine, {0, header + L"Id=ssh.service\nLoadState=loaded\n"
                     L"ActiveState=active\nSubState=running\nNRestarts=1\n", L""}));
        assert(deb.healthy() == 1 && deb.units.front().name == L"sshd");
        assert(deb.helper().empty());
        assert(sshArguments(deb, Task::Routine).back().find(L"-u ssh.service") != wstring::npos);
        assert(readUnits(deb, {L"Id=ssh.service", L"LoadState=loaded", L"ActiveState=active",
                               L"COSMOS_LOOP=ssh.service"}, 0, 0)[L"sshd"].startup == Unit::Startup::Loop);
    }
    checkJournal();
    checkRoutes();
    Host h;
    h.name = L"test";
    h.address = L"example.test";
    h.watch = split(defaultWatch, L',');

    assert(validate(h, Fleet{}).empty());
    auto invalid = h;
    invalid.watch = {L"foo;id"};
    assert(!validate(invalid, Fleet{}).empty());
    invalid = h;
    invalid.address = L"-V";
    assert(!validate(invalid, Fleet{}).empty());
    invalid = h;
    invalid.aurHelper = L"paru;id";
    assert(!validate(invalid, Fleet{}).empty());
    assert(sshArguments(invalid, Task::Packages).back().find(L";id") == wstring::npos);
    invalid = h;
    invalid.port = L"65536";
    assert(!validate(invalid, Fleet{}).empty());
    assert(parse(h, Task::Poll,
                 {0,
                  L"banner\nCOSMOS_START\nLinux\n7.2\nPRETTY_NAME=\"Arch "
                  L"Linux\"\nId=nftables.service\nLoadState=loaded\nActiveState=active\nSubState="
                  L"exited\n\nId=sshd.service\nLoadState=not-found\nActiveState=inactive\nSubState=dead\n",
                  L""}));
    assert(h.healthy() == 1 && !h.issues() && h.units.front().status() == L"Not installed");
    assert(parse(h, Task::Packages, {0, L"COSMOS_START\npkg 1 -> 2\n", L""}));
    assert(!parse(h, Task::Packages, {1, L"COSMOS_START\n", L""}));
    assert(h.packages.size() == 1 && !h.currentPackages());
    assert(parse(h, Task::Packages, {2, L"COSMOS_START\n", L""}));
    assert(h.packages.empty() && h.currentPackages());
    Host debian = h;
    debian.aurHelper = L"paru";
    auto apt = sshArguments(debian, Task::Packages).back();
    assert(apt.find(L"apt-get --simulate --no-download") != wstring::npos);
    assert(apt.find(L"sudo") == wstring::npos && apt.find(L"apt-get update") == wstring::npos);
    assert(parse(debian, Task::Packages, {0, L"COSMOS_START\nCOSMOS_APT\nlibc6:i386 2.31 -> 2.36\n", L""}));
    assert(debian.packages.size() == 1 && !debian.packages.front().aur && debian.aurWarning.empty());
    assert(!parse(debian, Task::Packages, {2, L"COSMOS_START\nCOSMOS_APT\n", L""}));
    assert(!debian.currentPackages() && debian.packages.size() == 1);
    assert(parse(debian, Task::Packages, {0, L"COSMOS_START\nCOSMOS_APT\n", L""}));
    assert(debian.currentPackages() && debian.packages.empty());
    Host arch = h;
    assert(parse(arch, Task::Verify, {0, L"COSMOS_START\nLinux\n6.12\nCOSMOS_HELPER=paru\n", L""}));
    assert(arch.helper() == L"paru" && arch.aurHelper.empty());
    auto cmd = sshArguments(arch, Task::Packages).back();
    assert(cmd.find(L"checkupdates --nocolor") != wstring::npos && cmd.find(L"paru -Qua") != wstring::npos);
    assert(parse(arch, Task::Packages, {0, L"COSMOS_START\nrepo 1 -> 2\nCOSMOS_AUR\n"
                                            L"repo 1 -> 2\ncustom 2 -> 3\n", L""}));
    assert(arch.packages.size() == 2 && !arch.packages[0].aur && arch.packages[1].aur);
    // A login notice can precede the command on either stream, even without a final newline.
    for (auto helper : {L"paru", L"yay"}) {
        arch.aurHelper = helper;
        auto query = sshArguments(arch, Task::Packages).back();
        const wchar_t *rows = L"Welcome\r\nCOSMOS_START\nrepo 1 -> 2\nCOSMOS_AUR\n";
        const wchar_t *notice = L"Authorized access only\r\nNotice\nCOSMOS_AUR_BEGIN\n";
        assert(parse(arch, Task::Packages, {1, rows, notice}));
        assert(arch.packages.size() == 1 && !arch.packages[0].aur && arch.aurWarning.empty());
        assert(query.find(L"COSMOS_AUR_BEGIN") < query.find(wstring(helper) + L" -Qua"));
        assert(parse(arch, Task::Packages, {1, L"COSMOS_START\nCOSMOS_AUR\n", L"\nCOSMOS_AUR_BEGIN\n"}));
        assert(arch.aurWarning.empty() && arch.packages.empty());
        assert(parse(arch, Task::Packages, {1, rows, wstring(notice) + L"helper failed\n"}));
        assert(!arch.aurWarning.empty() && arch.packages.size() == 1);
        assert(parse(arch, Task::Packages, {1, rows, L"unframed helper failure\n"}));
        assert(!arch.aurWarning.empty());
        assert(!parse(arch, Task::Packages, {255, L"", L"Notice\nPermission denied\n"}));
    }
    arch.aurHelper = L"yay";
    assert(sshArguments(arch, Task::Packages).back().find(L"yay -Qua") != wstring::npos);
    assert(parse(arch, Task::Packages, {127, L"COSMOS_START\nrepo 1 -> 2\nCOSMOS_AUR\n", L"missing"}));
    assert(arch.currentPackages() && arch.packages.size() == 1 && !arch.aurWarning.empty());
    assert(parse(arch, Task::Packages, {0, L"COSMOS_START\nCOSMOS_AUR\ncustom 1 -> 2\n", L""}));
    assert(arch.packages.size() == 1 && arch.aurWarning.empty());
    assert(!parse(arch, Task::Packages, {127, L"COSMOS_START\n", L"missing"}));
    arch.aurHelper = L"none";
    assert(sshArguments(arch, Task::Packages).back().find(L"-Qua") == wstring::npos);
    assert(!parse(h, Task::Poll, {255, L"", L"Permission denied"}));
    assert(h.state == State::Access && !h.currentPackages());
    assert(!parse(h, Task::Poll, {255, L"", L"Connection timed out"}));
    assert(h.state == State::Offline);
    auto demo = examples();
    // Only the three documentation ranges may appear in the shipped inventory.
    for (const auto &server : demo.hosts) {
        assert(server.address.starts_with(L"192.0.2.") || server.address.starts_with(L"198.51.100.") ||
               server.address.starts_with(L"203.0.113."));
        assert(server.user.empty() && server.port.empty());
    }
    assert(Fleet{}.hosts.empty());
    demo.removeGroup(1);
    assert(!demo.get(1)->groups.count(1) && demo.hosts.size() == 8);
    puts("Model, validation and collector fixtures passed.");
    auto args = sshArguments(h, Task::Poll);
    assert(args.back().find(L"sshd.service") != wstring::npos);
    assert(args[args.size() - 2] == h.address);
#ifdef _WIN32
    for (auto task : {Task::Poll, Task::Routine, Task::Extended, Task::Verify, Task::Files, Task::Packages})
        checkWindowsCommand(h, task);
    auto large = h;
    auto label = wstring(63, L'x') + L".";
    auto longest = label + label + label + wstring(61, L'y') + L":65535";
    large.policy.endpoint = L"https://" + longest;
    large.policy.dot = longest;
    large.policy.boot = large.policy.disk = true;
    large.watch.clear();
    for (int i = 0; i < 24; ++i)
        large.watch.push_back(wstring(78, L'x') + to_wstring(i));
    large.watch.back() = L"unbound";
    large.groups = {2};
    assert(validate(large, Fleet{}).empty());
    checkWindowsCommand(large, Task::Poll);
    checkWindowsCommand(large, Task::Routine);
    Prefs prefs;
    if (argc == 2) {
        h.address = argv[1];
        for (Task task : {Task::Verify, Task::Poll, Task::Packages}) {
            auto r = run(prefs, h, task, nullptr);
            bool success = parse(h, task, r);
            wprintf(L"stage %d, exit %lu, %d ms, %ls / %ls, %zu units, %d active, %zu updates\n", int(task),
                    r.code, r.ms, h.os.c_str(), h.kernel.c_str(), h.units.size(), h.healthy(),
                    h.packages.size());
            if (!success) {
                wprintf(L"%ls %ls\n", h.reason.c_str(), h.packageNote.c_str());
                return 1;
            }
        }
    }
#else
    // Optional read-only probe for a trusted SSH alias. Report no target or server data.
    if (argc == 2) {
        h.address = wide(argv[1]);
        auto response = run(Prefs{}, h, Task::Verify, nullptr);
        if (!parse(h, Task::Verify, response)) {
            fputs("SSH verification failed.\n", stderr);
            return 1;
        }
        puts("SSH verification passed.");
    }
#endif
}
