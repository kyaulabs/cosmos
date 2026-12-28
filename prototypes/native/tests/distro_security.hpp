#pragma once

static void checkDistroSecurity() {
    Protection files;
    assert(monitor::pendingPaths(files, L"2f6574632f612e64706b672d64697374002f6574632f622e64706b672d6f6c6400300a"));
    assert(files.pendingFiles.size() == 2 && files.pendingFiles[0] == L"/etc/a.dpkg-dist" &&
           files.pendingFiles[1] == L"/etc/b.dpkg-old");
    assert(!monitor::pendingPaths(files, L"2f6574632f612e64706b672d746d7000300a"));

    // Exercise the actual shell filters without consulting system packages, units or databases.
    wstring script = monitor::policyHeader;
    script.replace(script.find(monitor::debianCheck), wstring(monitor::debianCheck).size(), L"true");
    script += LR"SH(
uname() { echo 6.12.9+deb13-amd64; }
packages() {
    echo 'installed linux-image-6.12.9+deb13-amd64'
    echo 'installed linux-image-6.12.10+deb13-amd64'
    echo 'installed linux-image-6.12.20+deb13-cloud-amd64'
    echo 'config-files linux-image-6.12.21+deb13-amd64'
}
aide() { return 1; }
systemctl() {
    case "$*" in
        *dailyaidecheck.timer*LoadState*) echo loaded ;;
        is-active*) echo active ;;
        *dailyaidecheck.service*) echo 'ExecStart={ path=/bin/sh ; argv[]=/bin/sh /wrapper ; }' ;;
    esac
}
)SH";
    script += monitor::rebootScript;
    script += monitor::aideScript;
    for (wstring path : {L"/run/reboot-required", L"/etc/aide/aide.conf", L"/etc/aide.conf"})
        script.replace(script.find(path), path.size(), L"/dev/null/unused");
    script.replace(script.find(L"dpkg-query"), 10, L"packages");
    auto result = monitor::execute({"/bin/sh", "-c", utf8(script)}, 5000, nullptr);
    Host h;
    h.os = L"Debian GNU/Linux 13 (trixie)";
    h.kernel = L"6.12.9+deb13-amd64";
    monitor::readEvidence(h, split(result.output, L'\n'), false, true);
    assert(h.debian() && h.evidence.get(L"kernel") == L"6.12.10+deb13-amd64");
    assert(h.evidence.get(L"timer") == L"dailyaidecheck.timer" && h.evidence.get(L"aideRun").empty());
    auto status = [&] { return security::assess(h, Prefs{}, wallNow()).find(L"reboot")->status; };
    assert(status() == security::Review);
    h.kernel = h.evidence.get(L"kernel");
    assert(status() == security::Passed);
    h.evidence.facts[L"rebootRequired"] = L"1";
    assert(status() == security::Review);
    monitor::readEvidence(h, {}, false, true);
    assert(status() == security::Unknown);

    h.watch = {L"ssh"};
    wstring unit = L"Id=ssh.service\nLoadState=loaded\nActiveState=active\n";
    assert(monitor::parse(h, monitor::Task::Routine, {0, L"COSMOS_START\nLinux\n6.12\nID=debian\n" +
                          unit + L"COSMOS_LOOP=ssh.service\n", L""}));
    auto report = security::assess(h, Prefs{}, wallNow());
    assert(report.find(L"startup/sshd") && !report.find(L"startup/ssh"));
    assert(monitor::applyCheck(h, L"startup/sshd", {0, L"COSMOS_START\n" + unit, L""}));
    assert(h.units[0].name == L"ssh" && h.units[0].good() && h.evidence.get(L"startupUnit").empty());
}
