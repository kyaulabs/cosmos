#include "../src/monitor.hpp"
#include <cassert>
#include <cstdio>
using namespace monitor;
#ifdef _WIN32
int wmain(int argc, wchar_t **argv) {
#else
int main(int argc, char **argv) {
#endif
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
                wprintf(L"%ls %ls %.200ls\n", h.reason.c_str(), h.packageNote.c_str(), r.error.c_str());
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
