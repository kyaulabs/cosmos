#pragma once
// Included inside monitor. Count topology exported by the guest, never infer
// physical processors from a thread count. Keep device names off the wire.
constexpr auto hardwareScript = LR"SH(
systemd-detect-virt --vm --quiet && echo COSMOS_FACT=guest=vm
lscpu | awk '
/^Model name:/ && !model++ {sub(/^[^:]+:[ \t]*/,"");gsub(/[[:cntrl:]]/," ");print "COSMOS_CPU=" substr($0,1,160)}
/^Socket\(s\):/ {print "COSMOS_FACT=sockets=" $NF}
/^Core\(s\) per socket:/ {print "COSMOS_FACT=coresPerSocket=" $NF}
/^Thread\(s\) per core:/ {print "COSMOS_FACT=threadsPerCore=" $NF}'
lscpu -b -p=CPU,SOCKET,CORE | awk -F, '
/^[0-9]+,/ {
    n++
    if ($2~/^[0-9]+$/) s[$2]=1; else bads=1
    if ($3~/^[0-9]+$/) c[$2,$3]=1; else badc=1
}
END {print "COSMOS_TOPOLOGY",bads?0:length(s),badc?0:length(c),n+0}'
awk '/^MemTotal:/ {t=$2} /^MemAvailable:/ {a=$2} END {print "COSMOS_RAM",t,a}' /proc/meminfo
if devices=$(lsblk -bdn -o KNAME,TYPE,SIZE); then
    printf "%s\n" "$devices" | awk '$2=="disk" && $1!~/^(zram|ram)[0-9]+$/ && $3>0 {
        if (++n>128) exit 1
        printf "COSMOS_DRIVE=%.0f\n",int($3/1024)
    }' && echo COSMOS_DRIVES_END
fi
disks=$(df -kl -x tmpfs -x devtmpfs -x squashfs -x overlay -x ramfs -x efivarfs --output=source,fstype,size,used,avail,target)
status=$?
if [ -n "$disks" ]; then
    printf "%s\n" "$disks" | awk 'NR>1 && !seen[$1]++ {
        if (++n>128 || NF<6 || $6!~/^\//) exit 1
        t=$2; b=$3; u=$4; a=$5
        for (i=1;i<=5;i++) sub(/^[^[:space:]]+[[:space:]]+/,"")
        if (length>512 || /[[:cntrl:]]/) exit 1
        print "COSMOS_DISK|" t "|" b "|" u "|" a "|" $0
    }' && [ "$status" = 0 ] && echo COSMOS_DISKS_END
fi
)SH";

inline Hardware parseHardware(const vector<wstring> &lines, bool *snapshotComplete = nullptr) {
    Hardware hw;
    bool valid = true, devicesDone = false, devicesValid = true;
    // Limiting each field to fifteen digits bounds sums across 128 filesystems.
    auto number = [](const wstring &s, size_t limit = 15) -> uint64_t {
        if (s.empty() || s.size() > limit || s.find_first_not_of(L"0123456789") != wstring::npos)
            return 0;
        return std::stoull(s);
    };
    for (const auto &line : lines) {
        if (line.starts_with(L"COSMOS_CPU=")) {
            hw.cpu = trim(line.substr(11, 160));
            std::erase_if(hw.cpu, [](wchar_t ch) { return ch < 32 || ch == 127; });
        } else if (line.starts_with(L"COSMOS_TOPOLOGY ")) {
            auto v = split(line, L' ');
            if (v.size() == 4) {
                hw.threads = int(number(v[3], 7));
                hw.sockets = int(number(v[1], 7));
                hw.cores = int(number(v[2], 7));
                if (hw.sockets > hw.threads || hw.cores > hw.threads)
                    hw.sockets = hw.cores = 0;
            }
        } else if (line.starts_with(L"COSMOS_RAM ")) {
            auto v = split(line, L' ');
            if (v.size() >= 2)
                hw.ram = number(v[1]);
            if (v.size() == 3) {
                hw.available = number(v[2]);
                hw.memoryKnown = hw.ram && (hw.available || v[2] == L"0") && hw.available <= hw.ram;
            }
        } else if (line.starts_with(L"COSMOS_DRIVE=")) {
            auto size = number(line.substr(13));
            if (!size || hw.disks.size() >= Hardware::maxMounts)
                devicesValid = false;
            else
                hw.disks.push_back(size);
        } else if (line == L"COSMOS_DRIVES_END") {
            devicesDone = true;
        } else if (line.starts_with(L"COSMOS_DISK|")) {
            // Split only the fixed fields. The mount point may itself contain a pipe.
            auto path = line.find(L"|/");
            auto v = split(line.substr(0, path), L'|');
            if (path != wstring::npos)
                v.push_back(line.substr(path + 1));
            auto control = [](wchar_t ch) { return ch < 32 || ch == 127; };
            if (v.size() != 6 || v[1].size() > 40 || v[5].size() > 512 ||
                std::any_of(v[1].begin(), v[1].end(), control) || std::any_of(v[5].begin(), v[5].end(), control) ||
                hw.mounts.size() >= Hardware::maxMounts) {
                valid = false;
                continue;
            }
            DiskSpace d{number(v[2]), number(v[3]), number(v[4])};
            if (!d.total || (!d.used && v[3] != L"0") || (!d.available && v[4] != L"0") ||
                d.used > d.total || d.available > d.total - d.used) {
                valid = false;
                continue;
            }
            hw.mounts.push_back({v[5], v[1], d});
        } else if (line == L"COSMOS_DISKS_END")
            hw.complete = true;
    }
    if (!devicesValid || !devicesDone)
        hw.disks.clear();
    std::sort(hw.disks.begin(), hw.disks.end());
    hw.complete &= valid && !hw.mounts.empty();
    // A manual refresh must not replace a good snapshot with a truncated reply.
    if (snapshotComplete)
        *snapshotComplete = hw.threads && hw.memoryKnown && devicesDone && devicesValid && hw.complete;
    return hw;
}
