#pragma once
// Included by monitor. Keep only the negotiated algorithms and the client's
// offer. Never put OpenSSH diagnostics, key material or paths into a profile.
inline bool hybrid(const wstring &name, bool tls = false) {
    if (tls)
        return name == L"X25519MLKEM768" || name == L"SecP256r1MLKEM768" || name == L"SecP384r1MLKEM1024";
    return name == L"mlkem768x25519-sha256" || name == L"sntrup761x25519-sha512" ||
           name == L"sntrup761x25519-sha512@openssh.com";
}
inline bool quantumBadge(const Host &h, const Prefs &p, Tick current) {
    auto &e = h.evidence;
    auto verified = [&](const wstring &endpoint, const wchar_t *origin, const wchar_t *group) {
        return endpoint.empty() || (e.get(origin) == endpoint && !p.securityDue(h.securityAttempt, current) &&
                                    hybrid(e.get(group), true));
    };
    return h.online() && !h.busy && h.checked && !p.servicesDue(h.lastGood, current) &&
           hybrid(e.get(L"ssh")) && verified(h.policy.endpoint, L"origin", L"tls") &&
           (!h.canCheckDot() || verified(h.policy.dot, L"dotOrigin", L"dot"));
}
inline void session(Evidence &e, const wstring &diagnostics) {
    for (auto k : {L"ssh", L"hostKey", L"userKey", L"offer", L"sshPolicy", L"fallback"})
        e.facts.erase(k);
    bool local = false, ambiguous = false;
    wstring signing;
    for (auto &line : split(diagnostics, L'\n')) {
        if (line.starts_with(L"Authenticated to ") || line.starts_with(L"debug1: Authentication succeeded")) {
            if (!signing.empty() && line.find(L"publickey") != wstring::npos)
                e.facts[L"userKey"] = signing;
            break;
        }
        if (line == L"debug2: local client KEXINIT proposal")
            local = true;
        if (line.starts_with(L"debug2: peer server KEXINIT"))
            local = false;
        auto value = [&](const wstring &prefix) -> wstring {
            if (!line.starts_with(prefix))
                return {};
            auto word = line.substr(prefix.size(), line.find(L' ', prefix.size()) - prefix.size());
            return word.size() <= 96 && token(word, L"@._+-") ? word : L"";
        };
        if (local && line.starts_with(L"debug2: KEX algorithms: ")) {
            local = false;
            auto names = split(line.substr(wstring(L"debug2: KEX algorithms: ").size()), L',');
            bool fallback = false, offered = false;
            for (auto &n : names) {
                if (n.starts_with(L"ext-info-") || n.starts_with(L"kex-strict-"))
                    continue;
                if (!hybrid(n))
                    fallback = true;
                else if (!offered) {
                    e.facts[L"offer"] = n;
                    offered = true;
                }
            }
            if (!names.empty()) {
                e.facts[L"sshPolicy"] = hybrid(names[0]) ? L"Preferred" : offered ? L"Allowed" : L"Not offered";
                e.facts[L"fallback"] = fallback ? L"Yes" : L"No";
            }
        }
        if (auto k = value(L"debug1: kex: algorithm: "); !k.empty()) {
            ambiguous |= e.facts.contains(L"ssh");
            e.facts[L"ssh"] = k;
        }
        if (auto k = value(L"debug1: kex: host key algorithm: "); !k.empty())
            e.facts[L"hostKey"] = k;
        if (auto k = value(L"debug3: sign_and_send_pubkey: signing using "); !k.empty())
            signing = k;
    }
    // Proxy helpers may also print verbose traces. Never attribute a jump
    // host's exchange to the destination when there are multiple handshakes.
    if (ambiguous) {
        for (auto k : {L"ssh", L"hostKey", L"userKey", L"offer", L"sshPolicy", L"fallback"})
            e.facts.erase(k);
    }
}

// A single quoted argument survives both fish and bash. Dynamic parameters
// are individually validated and passed as positional arguments to sh.
inline wstring query(const wstring &script, int seconds, const wstring &args = {}) {
    wstring quoted;
    for (auto ch : script) {
        if (ch == L'\'')
            quoted += L"'\\''";
        else
            quoted += ch;
    }
    return L"; env LC_ALL=C timeout " + to_wstring(seconds) + L" sh -c '" + quoted +
           L"' sh " + args + L" 2>/dev/null; true";
}

constexpr auto dockerScript = LR"SH(
set -f
if command -v docker >/dev/null; then
    docker_local() { docker --host unix:///var/run/docker.sock "$@"; }
    ids=$(docker_local ps -aq --no-trunc) && {
        set -- $ids
        if [ "$#" -le 256 ]; then
            if [ "$#" -eq 0 ] || docker_local inspect --type container --format \
'COSMOS_BOX|{{.Name}}|{{.State.Status}}|{{if .State.Health}}{{.State.Health.Status}}{{else}}none{{end}}|{{.HostConfig.RestartPolicy.Name}}|{{printf "%q" .Config.Image}}|{{printf "%q" .Config.User}}|{{.HostConfig.Privileged}}|{{len .HostConfig.CapAdd}}|{{.HostConfig.Memory}}|no{{range .Mounts}}{{if or (eq .Source "/var/run/docker.sock") (eq .Source "/run/docker.sock") (eq .Destination "/var/run/docker.sock") (eq .Destination "/run/docker.sock")}}+yes{{end}}{{end}}' "$@"; then
                echo COSMOS_FACT=docker=ok
            fi
        fi
    }
else
    echo COSMOS_FACT=docker=absent
fi
)SH";
constexpr auto vmScript = LR"SH(
set -f
if command -v virsh >/dev/null; then
    v() { virsh --readonly --connect qemu:///system "$@"; }
    ids=$(v list --all --uuid) || exit
    set -- $ids
    [ "$#" -le 128 ] || exit
    for uuid do
        info=$(v dominfo "$uuid") || exit
        name=$(printf '%s\n' "$info" | awk '/^Name:/{sub(/^Name: +/,"");print}')
        state=$(printf '%s\n' "$info" | awk '/^State:/{sub(/^State: +/,"");print}')
        auto=$(printf '%s\n' "$info" | awk '/^Autostart:/{print $2}')
        cpu=$(v vcpucount "$uuid" --config --active) || cpu=unknown
        ram=$(v dumpxml --inactive "$uuid" | awk -F'[<>]' '/<memory unit=/{m=$3} /<currentMemory unit=/{m=$3} END{print m+0}')
        printf 'COSMOS_VM|%s|%s|%s|%s|%s\n' "$name" "$state" "$auto" "$cpu" "$ram"
    done
    echo COSMOS_FACT=vm=ok
else
    echo COSMOS_FACT=vm=absent
fi
)SH";
inline const wstring inventoryScript = wstring(dockerScript) + vmScript;

// Scheduled and individual checks share each command. A manual refresh sends only its own section.
inline const wstring policyHeader = L"\nset -f\nPATH=$PATH:/usr/sbin\ndebian=0\n" +
    wstring(debianCheck) + LR"SH( && debian=1
fact() { printf 'COSMOS_FACT=%s=%s\n' "$1" "$2"; }
)SH";
constexpr auto tmpScript = LR"SH(
if flags=$(findmnt -no OPTIONS -T /tmp); then
    flags=$(printf '%s\n' "$flags" | tr ',' '\n' | grep -Ex 'nodev|nosuid|noexec' | sort | paste -sd, -)
    fact tmp "${flags:-none}"
fi
)SH";
constexpr auto serviceHeader = LR"SH(
fact service "$1"
unit="$1.service"
if [ "$debian" = 1 ] && [ "$1" = sshd ]; then unit=ssh.service; fi
if [ "$(systemctl show "$unit" -p LoadState --value)" = loaded ]; then
)SH";
constexpr auto isolationScript = LR"SH(
    private=$(systemctl show "$unit" -p PrivateTmp --value)
    system=$(systemctl show "$unit" -p ProtectSystem --value)
    fact unit "$private,$system"
)SH";
constexpr auto coverageScript = LR"SH(
    pid=$(systemctl show "$unit" -p MainPID --value)
    if [ "$pid" -gt 0 ]; then
        awk '/\(enforce\)$/{print "COSMOS_FACT=aa=enforce"} /\(complain\)$/{print "COSMOS_FACT=aa=complain"} /^unconfined$/{print "COSMOS_FACT=aa=unconfined"}' "/proc/$pid/attr/apparmor/current"
    fi
)SH";
constexpr auto dnsScript = LR"SH(
if [ -s /etc/resolv.conf ]; then
    fact dns default
    if dns=$(resolvectl dnsovertls); then
        printf '%s\n' "$dns" | awk '/^Link /{n++; if ($NF!="yes") bad++} END{if(n) print "COSMOS_FACT=links=" (bad?"mixed":"strict")}'
    fi
fi
)SH";
constexpr auto aideScript = LR"SH(
if command -v aide >/dev/null || pacman -Q aide >/dev/null; then
    fact aide unknown
    timer=
    for t in aidecheck.timer aide-check.timer aide.timer dailyaidecheck.timer; do
        [ "$(systemctl show "$t" -p LoadState --value)" = loaded ] || continue
        timer=$t
        state=$(systemctl is-active "$t")
        [ "$state" = active ] && break
    done
    if [ -n "$timer" ]; then
        fact timer "$timer"
        fact aide "$state"
        service=${timer%.timer}.service
        # Read one service snapshot. Only interpret exit bits for a direct AIDE check.
        systemctl show "$service" --timestamp=unix -p Result -p ActiveState -p ExecStart -p InvocationID \
            -p ExecMainCode -p ExecMainStatus -p ExecMainExitTimestamp |
        awk -F= '
          /^ExecStart=/ {n++; if (/^ExecStart=[{] path=\/(usr\/)?s?bin\/aide ; argv\[\]=\/(usr\/)?s?bin\/aide (--check|-C) ;/) direct=1}
          /^ActiveState=/{state=$2}
          /^Result=/{result=$2}
          /^InvocationID=/{id=$2}
          /^ExecMainCode=/{code=$2}
          /^ExecMainStatus=/{status=$2}
          /^ExecMainExitTimestamp=@[0-9]+$/{t=substr($2,2)}
          END {
            if (n!=1 || !direct) exit
            if (state=="active" || state=="activating") {print "running"; exit}
            if (state!="inactive" && state!="failed") exit
            if (state=="failed" && result=="success" && status==0) {print "failure,failed"; exit}
            if (result!="" && code>0 && status!="" && t>0)
                print result "," code "," status "," t, id
            else if (state=="failed" && result!="" && result!="success") print "failure," result
          }' | while read -r run id; do
            fact aideRun "$run"
            case "$run" in *,1,[1-7],*) ;; *) continue;; esac
            case "$id" in *[!0-9a-f]*|00000000000000000000000000000000) continue;; esac
            [ "${#id}" = 32 ] || continue
            # Only the summary and path list from this invocation. Never send the detail section.
            timeout 2 journalctl -qb --system --no-pager -o cat \
                _SYSTEMD_INVOCATION_ID="$id" _SYSTEMD_UNIT="$service" _COMM=aide | awk '
              /^(Detailed information|End timestamp|The attributes of the)/ || NR>10000 {exit}
              $2=="entries:" && $3~/^[0-9]+$/ && NF==3 {
                  v[$1]=$3; next
              }
              /^(Added|Removed|Changed).* entries:$/ {list=1; next}
              list && /: \// {
                  i=index($0,": /")
                  tag=substr($0,1,i-1); path=substr($0,i+2)
                  if (tag=="added" || tag~/^.[+]+$/) k=0
                  else if (tag=="removed" || tag~/^.-+$/) k=1
                  else if (tag=="changed" || (i>10 && i<42 && tag~/^[[:alpha:]?][-[:alnum:] .+<>?!_]+$/)) k=2
                  else next
                  if (length(path)>4096 || path~/[[:cntrl:]]/) next
                  if (++n>8192 || (bytes+=length(path))>131072) exit
                  print "COSMOS_AIDE=" k path "|"
              }
              END {if(("Added" in v) && ("Removed" in v) && ("Changed" in v))
                  print "COSMOS_FACT=aideCounts=" v["Added"] "," v["Removed"] "," v["Changed"]}'
        done
    fi
    # Only stat a known input database. Never evaluate config directives or read its contents.
    cfg=/etc/aide.conf
    if [ "$debian" = 1 ]; then cfg=/etc/aide/aide.conf; fi
    if [ -r "$cfg" ]; then
        db=$(awk '
          $1=="@@define" && $2=="DBDIR" {dir=$3}
          /^[ \t]*database_in[ \t]*=[ \t]*file:\// {sub(/^[^:]+:/,""); print; exit}
          /^[ \t]*database_in[ \t]*=[ \t]*file:@@[{]DBDIR[}]\// && dir!="" {sub(/^[^}]+}/,""); print dir $0; exit}
          /^[ \t]*(@@include|database_in)/ {exit}' "$cfg")
        case "$db" in /*) if [ -f "$db" ]; then fact aideDb "$(stat -Lc %Y -- "$db")"; fi;; esac
    fi
else
    fact aide absent
fi
)SH";
constexpr auto poolsScript = LR"SH(
fpm=
# is-enabled can also succeed for static units. Only include explicitly enabled services.
add_fpm() {
    case "$(systemctl is-enabled "$2.service")" in
        enabled|enabled-runtime) fpm=${fpm:+$fpm,}$1 ;;
    esac
}
command -v php-fpm >/dev/null && add_fpm php-fpm php-fpm
if [ "$debian" = 1 ]; then
    set +f
    for bin in /usr/sbin/php-fpm[0-9]*; do
        [ -x "$bin" ] || continue
        name=${bin##*/}
        add_fpm "$name" "php${name#php-fpm}-fpm"
    done
    set -f
fi
if [ -n "$fpm" ]; then
    fact pools unknown
    ps -C "$fpm" -o uid=,args= | awk '$2~/^php-fpm([0-9.]+)?:$/ && $3=="pool" && NF==4 {p[$4]=1;u[$1]=1}
      END{if(length(p)) print "COSMOS_FACT=pools=" length(p) "," length(u)}'
else
    fact pools absent
fi
)SH";
constexpr auto rebootScript = LR"SH(
release=$(uname -r)
if [ "$debian" = 1 ]; then
    [ -f /run/reboot-required ] && fact rebootRequired 1
    if kernels=$(dpkg-query -W -f='${db:Status-Status} ${Package}\n' 'linux-image-[0-9]*'); then
        latest=$(printf '%s\n' "$kernels" | awk -v r="$release" '
          function flavor(v){return sub(/^[0-9][0-9.]*(-[0-9]+|[+]deb[0-9.]+)?-/,"",v) ? v : ""}
          $1=="installed" && sub(/^linux-image-/,"",$2) {
              sub(/-unsigned$/,"",$2)
              if(flavor(r)!="" && flavor(r)==flavor($2)) print $2
          }' | sort -V | tail -1)
        [ -n "$latest" ] && fact kernel "$latest"
    fi
else
case "$release" in
    *-lts) pkg=linux-lts;; *-zen) pkg=linux-zen;; *-hardened) pkg=linux-hardened;;
    *-arch[0-9]*-[0-9]*) pkg=linux;; *) pkg=;;
esac
if [ -n "$pkg" ]; then
    pacman -Ql "$pkg" | awk '$2 ~ /^\/usr\/lib\/modules\/[^/]+\/pkgbase$/ {split($2,a,"/"); k=a[5]; n++} END{if(n==1)print "COSMOS_FACT=kernel=" k}'
fi
fi
)SH";

constexpr auto bootScript = LR"SH(
od -An -tu1 -j4 -N1 /sys/firmware/efi/efivars/SecureBoot-8be4df61-93ca-11d2-aa0d-00e098032b8c |
    awk 'NF==1 {print "COSMOS_FACT=boot=" $1}'
)SH";
constexpr auto diskScript = LR"SH(
root=$(findmnt -nro SOURCE -T / | cut -d '[' -f 1)
case "$root" in /dev/*)
    if types=$(lsblk -srno TYPE "$root"); then
        printf '%s\n' "$types" | awk '$1=="crypt"{c=1} $1=="disk"{d=1} END{if(c||d)print "COSMOS_FACT=disk=" (c?1:0)}'
    fi;;
esac
)SH";

inline wstring policyQuery(const Host &h, const wstring &only = {}) {
    const auto &p = h.policy;
    auto wants = [&](const wchar_t *key) { return only.empty() || only == key; };
    wstring script, service;
    if (wants(L"tmp"))
        script += tmpScript;
    if (wants(L"unit") || wants(L"aa")) {
        service = p.service.empty() ? L"sshd" : p.service;
        if (!token(service, L"._-@") || service.size() > 80)
            return {};
        script += serviceHeader;
        if (wants(L"unit"))
            script += isolationScript;
        if (wants(L"aa"))
            script += coverageScript;
        script += L"fi\n";
    }
    if (wants(L"dns"))
        script += dnsScript;
    if (wants(L"aide"))
        script += aideScript;
    if (wants(L"pools"))
        script += poolsScript;
    if (wants(L"reboot")) {
        script += rebootScript;
        if (!only.empty())
            script += L"fact runningKernel \"$release\"\n";
    }
    if (p.boot && wants(L"boot"))
        script += bootScript;
    if (p.disk && wants(L"disk"))
        script += diskScript;
    if (script.empty())
        return {};
    script.insert(0, policyHeader);
    if (!only.empty())
        return query(script, 10, service);
    // Pass only validated, explicit TLS destinations. No HTTP or DNS payload is sent.
    wstring name, port, targets;
    int seconds = 10;
    auto target = [&](const wchar_t *key) {
        targets += L" " + wstring(key) + L" " + name + L" " + port;
        seconds += 7;
    };
    if (httpsOrigin(p.endpoint, name, port))
        target(L"tls");
    if (h.canCheckDot() && tlsHost(p.dot, name, port))
        target(L"dot");
    if (targets.empty())
        return query(script, 10, service);
    script += LR"SH(
shift
groups=
if openssl list -tls-groups -tls1_3 | grep -qw X25519MLKEM768; then
    groups='-groups X25519MLKEM768:X25519:P-256:P-384'
fi
while [ "$#" -ge 3 ]; do
    [ -z "$groups" ] || fact "$1Offer" X25519MLKEM768
    if tls=$(timeout 6 openssl s_client -connect "$2:$3" -servername "$2" -verify_hostname "$2" -verify_return_error -brief $groups </dev/null 2>&1); then
        printf '%s\n' "$tls" | awk -v key="$1" '/^Negotiated TLS1.3 group: / {g=$4} /^(Peer|Server) Temp Key: /{if(!g)g=$4=="ECDH,"?$5:$4}
            /^Verification: OK$/{ok=1} END{sub(/,$/,"",g); if(ok && g!="")print "COSMOS_FACT=" key "=" g}'
    fi
    shift 3
done
)SH";
    return query(script, seconds, service + targets);
}

inline bool digits(const wstring &v) {
    return !v.empty() && v.size() <= 18 && v.find_first_not_of(L"0123456789") == wstring::npos;
}
inline void readEvidence(Host &h, const vector<wstring> &lines, bool routine, bool extended) {
    auto &e = h.evidence;
    if (routine) {
        e.items.clear();
        for (auto k : {L"docker", L"vm", L"guest", L"sockets", L"coresPerSocket", L"threadsPerCore"})
            e.facts.erase(k);
    }
    static constexpr const wchar_t *extendedKeys[] = {
        L"tmp", L"aa", L"unit", L"service", L"dns", L"links", L"aide", L"timer", L"aideRun", L"aideCounts",
        L"aideDb", L"pools", L"kernel", L"runningKernel", L"rebootRequired", L"boot", L"disk", L"tls", L"tlsOffer",
        L"dot", L"dotOffer"};
    if (extended) {
        bool hadAide = e.facts.contains(L"aide");
        e.aideFiles.clear();
        for (auto k : extendedKeys)
            e.facts.erase(k);
        e.facts.erase(L"origin");
        e.facts.erase(L"dotOrigin");
        e.facts.erase(L"aideResult"); // Pre-0.0.19 cache lacked the scan exit status.
        if (hadAide)
            e.facts[L"aide"] = L"unknown";
    }
    std::set<wstring> seen;
    bool partial[2]{};
    for (auto &line : lines) {
        if (extended && line.starts_with(L"COSMOS_AIDE=") && line.size() >= 15 && line.back() == L'|' &&
            e.aideFiles.size() < Protection::maxDetails) {
            AideFile file{int(line[12]) - '0', line.substr(13, line.size() - 14)};
            if (file.valid() && seen.insert(line).second)
                e.aideFiles.push_back(std::move(file));
            continue;
        }
        if (line.starts_with(L"COSMOS_FACT=")) {
            auto f = split(line, L'=');
            if (f.size() != 3 || f[2].size() > 128 || !token(f[2], L"._,@+-"))
                continue;
            if (routine && f[1] == L"guest" && f[2] == L"vm")
                e.facts[f[1]] = f[2];
            if (routine && (f[1] == L"sockets" || f[1] == L"coresPerSocket" || f[1] == L"threadsPerCore") &&
                f[2].size() <= 7 && digits(f[2]))
                e.facts[f[1]] = f[2];
            bool inventory = f[1] == L"docker" || f[1] == L"vm";
            if (inventory && routine && (f[2] == L"absent" || f[2] == L"ok"))
                e.facts[f[1]] = f[2];
            if (extended && (f[1] == L"aide" || f[1] == L"pools") && f[2] == L"absent")
                e.facts.erase(f[1]);
            else if (extended)
                for (auto k : extendedKeys)
                    if (f[1] == k)
                        e.facts[k] = f[2];
            continue;
        }
        bool vm = line.starts_with(L"COSMOS_VM|");
        if (!routine || !(vm || line.starts_with(L"COSMOS_BOX|")))
            continue;
        auto f = split(line, L'|');
        if (f.size() != size_t(vm ? 6 : 11) || e.items.size() >= 384 ||
            std::any_of(f.begin(), f.end(), [](auto &v) {
                return v.size() > 256 || v.find_first_of(L"\t\r\n") != wstring::npos;
            })) {
            partial[vm] = true;
            continue;
        }
        Workload w;
        w.vm = vm;
        w.name = !vm && f[1].starts_with(L"/") ? f[1].substr(1) : f[1];
        w.state = f[2];
        if (w.name.empty() || !seen.insert(w.key()).second) {
            partial[vm] = true;
            continue;
        }
        if (vm) {
            w.autostart = f[3] == L"enable" ? L"yes" : f[3] == L"disable" ? L"no" : f[3];
            w.cpus = digits(f[4]) ? f[4] : L"";
            w.memory = digits(f[5]) && f[5] != L"0" ? f[5] : L"";
        } else {
            auto unquote = [](const wstring &v) {
                return v.size() >= 2 && v.front() == L'"' && v.back() == L'"' ? v.substr(1, v.size() - 2) : L"";
            };
            w.health = f[3];
            w.restart = f[4];
            w.image = unquote(f[5]);
            w.user = unquote(f[6]);
            w.privileged = f[7];
            w.caps = f[8];
            w.memory = digits(f[9]) ? f[9] : L"";
            w.socket = f[10] == L"no" ? L"no" : f[10].starts_with(L"no+yes") ? L"yes" : L"";
        }
        e.items.push_back(std::move(w));
    }
    if (extended && !h.policy.endpoint.empty())
        e.facts[L"origin"] = h.policy.endpoint;
    if (extended && h.canCheckDot() && !h.policy.dot.empty())
        e.facts[L"dotOrigin"] = h.policy.dot;
    for (int i = 0; i < 2; ++i)
        if (partial[i])
            e.facts.erase(i ? L"vm" : L"docker");
}
