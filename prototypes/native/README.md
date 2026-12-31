# COSMOS

A Windows and Linux desktop monitor for Arch Linux and Debian servers. The prototype starts in Demo with sample data. Turn off **Demo mode** in Settings to monitor your own servers.

[Open the product and engineering plan](../../docs/plan.md) · [Overview](preview/overview.png) · [Compact layout](preview/minimal.png) · [Tray and alerts](preview/tray.png)

![COSMOS overview using sample data](preview/overview.png)

## Try it

Choose a [release](https://github.com/kyaulabs/cosmos/releases) for Windows, Arch Linux, Ubuntu 26.04 or Fedora 43/44. The [GNOME and Plasma Wayland guide](../../docs/wayland.md) covers Linux installation and testing.

Run `dist\COSMOS.exe` after [building the prototype](#build-and-test) on x64 Windows. The executable contains the artwork and all application code. It needs no installer, web view, .NET installation or additional VC++ redistributable. Live checks use your own MSYS2 installation.

On GNOME without a tray extension, minimize to keep monitoring. Closing the window quits COSMOS. With a tray, Close and Minimize leave COSMOS running. Choose **Exit COSMOS** on the tray menu to stop it. Click the tray icon to show or hide the window. Launching another copy opens the existing window.

COSMOS remembers the last normal window size and whether you exited with the window hidden. If the tray is unavailable, the window opens. Windows centers it in the available work area. On Wayland, the compositor chooses its position. COSMOS saves these preferences in an encrypted `profile.cosmos.window` file beside the local profile.

1. Open **nebula** to see a failed service on a reachable host. Compare **umbra** to see an offline server. Choose **Updates** in the details panel to review installed and available versions.
2. Try the **Service issues** card, search for a service, or select a group. Use **+** beside Server groups to create an icon group. Select the group and choose **Edit group** to rename or remove it. Assign a server to multiple groups from its editor.
3. Try **Add server** in demo mode. Use `home.invalid` to simulate a failed connection. Supply `198.51.100.42` in **WireGuard IP** to simulate a successful fallback. Demo makes no connections.
4. Compare **Settings → Row height** and **Artwork**. Compact and Minimal are independent. **Tray & alerts** previews all three tray icons and can send a local test notification.
5. To see all the badges in demo mode, pause **umbra** to turn the red badge yellow. Pause **nebula** and **helios**, then turn off **Include pending updates** to clear the badge. Resume **umbra** to restore red.

## Monitor from several desktops

Each **Local** profile runs SSH checks on this computer. Each **Sync** profile connects to one COSMOS server. You can switch between both kinds without disconnecting or pairing again.

1. On the computer that runs the checks, select a local profile. In **Settings → Sync → Server**, enter its LAN or VPN IPv4 address and choose **Start server**. Allow only trusted clients on TCP **47826** or your chosen port.
2. Choose **Pair device**. Keep the panel open and share the code privately. It expires in five minutes.
3. On the other desktop, open the profile picker and choose **Add sync**. Enter the server address, port, profile name, device name and code. Choose **Connect**. Repeat with a new code for each server.

A sync profile follows the server’s selected local profile. You can read reports and request refreshes. The server manages its inventory, runs SSH checks and saves results. If the connection drops, the client keeps reports in memory and never switches to SSH.

To change an address, select the sync profile and open **Settings → Connection**. To disconnect a device, choose **Revoke** on the server. Switching the server to **Local** removes its paired devices.

## Server profiles

Open the [profile picker](preview/profiles.png) beside the page title. Choose **New local** for a separate SSH inventory. Use the pencil to rename a profile. Select a different profile before removing one.

The selected profile runs alongside any with **Background** enabled. The tray counts all monitored servers. **Demo mode** suspends both SSH and sync.

Existing clients open their saved connection as **Sync**. Local SSH stays off until you select a local profile or enable its background checks. Older versions cannot read the new profile format once you save a sync profile.

## Local profile

On Linux, COSMOS saves an encrypted, owner-only file in the [XDG configuration directory](../../docs/wayland.md#local-profile). The systemd credentials service protects it for your local account. Profiles from Linux v0.0.3 and v0.0.4 upgrade on first open. Those releases cannot read the encrypted format. Windows and Linux profiles are separate.

On Windows, COSMOS saves your server profiles and Demo inventory in `%LOCALAPPDATA%\COSMOS\profile.cosmos`. Windows [Data Protection](https://learn.microsoft.com/en-us/windows/win32/api/dpapi/nf-dpapi-cryptprotectdata) encrypts the contents for your account. Treat this file as private. Never attach it to an issue or include it in a build.

- Click **Save settings** to apply the MSYS2 folder, shell and check intervals. Appearance, profile and alert changes save as you make them.
- Server edits, service lists, group assignments, group icons and pauses persist. COSMOS remembers your selected profile and background choices on restart.
- COSMOS saves the last service states, hardware measurements, package results, recent check history and their timestamps in an encrypted file named `observations.cosmos` beside the profile. Treat both files as private. Credentials, keys and trust decisions stay with SSH.
- The service, extended security and update schedules resume independently from each server’s last check. Time spent closed counts toward each interval. Missing or unreadable results trigger new checks for unpaused servers in monitored profiles. To discard cached results, exit COSMOS from the tray and remove only `observations.cosmos`.

On Windows, if saving fails, retry after checking disk space and folder permissions. Cancel leaves the latest changes in memory. If COSMOS cannot read the profile, it warns you, opens Demo and preserves the file. To start over, exit from the tray and move the file to a private backup location before reopening COSMOS. Version 0.0.1 had no profile to migrate.

## Monitor a real machine

1. Under **[Settings](preview/settings.png)**, select your MSYS2 root on Windows, normally `C:\msys64`. On Linux, set the [SSH executable](../../docs/wayland.md) if it differs from `/bin/ssh`. Choose **fish** (default) or **bash**, click **Check path** (**Check tools** on Linux), then **Save settings**. This verifies the two executables. Authentication happens when a server is tested.
2. Turn off **Demo mode** under **Monitoring**. Choose a profile beside the page title.
3. Choose **[Add server](preview/add-server.png)**. Give the host a name and enter its SSH alias, DNS name or IP. Blank user and port fields inherit SSH configuration. Select groups and edit the comma-separated list of service names.
4. Choose **Test SSH & save**. The existing SSH setup must trust the host and allow noninteractive public-key authentication. A YubiKey may still require a touch. If the host key is unknown or has changed, verify the fingerprint independently with your SSH client. COSMOS cannot approve a key or enter a PIN for you.
5. A successful test starts system and service checks. In [Settings](preview/settings.png), choose 5, 10, 15 or 30 minutes. The default is 5 minutes. Existing 30-second and 1-minute profiles use 5 minutes on upgrade. Save 5 minutes before returning to v0.0.6, which cannot read longer intervals. Package checks run separately every **6 hours** by default. Choose 1h, 3h, 6h, 12h, Daily (24h) or Weekly (168h). **Check now** requests a fresh check.

**Debian** uses an [APT simulation](https://manpages.debian.org/trixie/apt/apt-get.8.en.html) against the server’s existing package indexes. Keep those indexes current on the server. COSMOS counts upgrades to installed packages and skips new dependencies and held packages. A failed check keeps the last good list.

The default `sshd` watch follows Debian’s `ssh.service`. Security checks use the same refresh controls as Arch. Pending configuration lists `.dpkg-dist` and `.dpkg-old`. Pending reboot checks the installed kernel for the running flavor and `/run/reboot-required`. COSMOS recognizes `dailyaidecheck.timer`. A wrapper with no readable scan result remains unverified. SSH activity requires access to the system journal.

**Arch Linux** requires `pacman-contrib` on each server. `checkupdates` uses a separate pacman database. COSMOS detects `paru`, then `yay`, on the server. The **AUR helper** field shows the detected name. Enter either name to override it, `none` to skip AUR checks or clear it to detect again. The helper queries the AUR from the server and can disclose installed foreign package names to that service. Results carry an **AUR** tag. If the helper fails, the server panel shows a warning and retains valid official updates. COSMOS never installs updates.

Open [SSH Activity](preview/ssh-activity.png) on a server to see up to 200 recent failed login, invalid user and attempt limit events. Each row shows UTC time, event type and source IP. One connection can produce several events. These entries alone cannot establish a break-in. COSMOS queries the last 24 hours of the system journal during service checks. The SSH account needs journal access, for example through `systemd-journal`. No usernames or full messages are returned. COSMOS encrypts these summaries locally and removes events older than 24 hours when running or next opened. Server exports exclude them.

When editing a server, **Save changes** keeps its history and pause state. User, port, WireGuard IP and service changes apply on the next check. Only changing **Hostname, IP or SSH alias** switches the button back to **Test SSH & save**. A failed test leaves the saved server unchanged.

Overview and Servers list Remote before Local, then Bare metal before VM within each location. Search for `VM` or `Virtual machines` to find the group. Each set sorts A–Z by display name. Servers missing a group in either category sort last in that category. Click a column heading to override this order. Leaving the view resets the sort.

Click a column heading in [Services](preview/services.png) or [Updates](preview/updates.png) to sort. Click again to reverse the order. **Checked** starts with the most recent result. Version numbers sort by numeric parts, so 1.9 comes before 1.10.

**Loaded** means systemd recorded a successful one-shot run of `nftables.service` this boot. COSMOS uses the normal SSH account. A later firewall flush or a change in packet counts is outside this check. Missing execution details show **Unknown**, and an unsuccessful run shows **Failed**.

### Transfer servers

1. In [Settings → Import / Export](preview/transfer.png), choose **Export**. Use a new file ending in `.cosmosx`. The default `~/servers.cosmosx` goes in your home folder. Enter and confirm a unique passphrase of at least 12 characters.
2. Copy the encrypted file to the other computer. Keep the passphrase separate. On that desktop, choose **Import**, enter the file path and passphrase, and import.
3. Review the new servers in the selected profile. They start paused. Check the local SSH setup and trusted host keys before resuming them.

Only the selected profile’s servers and their group memberships travel. COSMOS matches groups by name, skips duplicate names and SSH destinations and leaves existing servers unchanged. Profile names, kernel exceptions, SSH client paths, check intervals, credentials and observations stay local. Windows CNG and Linux OpenSSL 3 use the same UTF-8 format with PBKDF2-HMAC-SHA256 (600,000 rounds), a random salt and AES-256-GCM. The passphrase cannot be recovered.

### WireGuard fallback

In [Edit server](preview/wireguard-edit.png), enter the server’s **WireGuard IP** without a port or prefix. COSMOS adds the server to the [WireGuard group](preview/wireguard.png) automatically. Clear the field to remove the fallback. You can search for either address. Both share one history, pause state and set of alerts.

Connect your WireGuard tunnel separately. COSMOS tries the regular address first on each check. A DNS or connection failure allows one retry with the tunnel IP as the [OpenSSH HostName](https://man.openbsd.org/ssh_config.5#Hostname). The original alias still selects SSH settings. Check that your client trusts the tunnel destination. Authentication, signing and host-key failures stop the check. COSMOS never starts WireGuard or inspects the route taken by the OS.

A purple spiral followed by **Connected** means the last check succeeded on the fallback IP. Direct connections show **Online**. In Overview and Servers, the active SSH address appears in lavender even when it’s the only address. If the regular address works, COSMOS leaves the tunnel IP at normal brightness and skips the second login. Unreachable addresses appear in dark gray. Only one result counts. The profile stays encrypted. Once you save a WireGuard IP in either workspace, older versions cannot open that profile. Clear all fallback IPs to save in the previous format.

### Reading the results

**Offline** means the SSH endpoint was unreachable from this PC. **Access** covers authentication, trust and refused connections. For an access failure, correct the cause and click Refresh to retry. A dash in Updates means there is no current successful result. **Current** means the repository check completed and found no updates.

## Tray behavior

Enable **Monochrome tray icon** in **Settings → Tray & alerts**. Windows offers **White** or **Black**. Linux follows the desktop theme automatically. The status dots and launcher keep their colors.

Hover over the tray icon to see the [status card](preview/tray-card.png). It shows online servers out of the total, issues and available updates. The header shows offline and paused counts when present. Paused servers stay in the total but contribute no issues or updates. The card contains no server names or addresses.

The bottom-right badge covers the selected profile and any profiles monitored in the background. Red takes priority over yellow. Right-click for Open COSMOS, Check now, Notifications, Test notification and Exit. **Open COSMOS** always shows the window. The [Windows menu](preview/tray-menu.png) uses COSMOS colors and rounded corners unless Windows high contrast is on. **Check now** is unavailable while verifying a server or when every server is paused or busy. Muting alerts leaves the badge active. Desktop notification preferences and Do Not Disturb can suppress banners.

| Badge | Meaning |
| --- | --- |
| No dot | No active alerts. Paused and pending hosts do not contribute. |
| Yellow | A service is inactive or failed, access needs attention, a check failed, or updates are pending when enabled. |
| Red | At least one monitored SSH endpoint is offline. |

## Controls and previews

Use **Ctrl+F** to search, **Ctrl+N** to add a server, **F5** to request checks, **Esc** to dismiss a panel, and the wheel or Page Up and Page Down to scroll. Click table headings to sort servers. The check-time card sorts by elapsed SSH check time.

[Server details](preview/server.png) · [Services](preview/services.png) · [Packages](preview/updates.png) · [Live mode](preview/live.png) · [Smaller window](preview/compact.png)

## Hardware

In **[Servers → Hardware](preview/hardware.png)**, sort by CPU model, socket count, cores, threads, RAM, disk count or total capacity. Select a row to see [drive sizes and mounted filesystems](preview/hardware-detail.png). The table counts whole disks. The report shows used and available space for each local filesystem. Reserved blocks can make those figures add up to less than the total.

On bare metal, the CPU columns show sockets, total cores and total online threads. For a VM they show virtual sockets, cores per socket and threads per core as reported by the guest. The detail view lists online vCPUs separately. Sorts use the displayed values.

COSMOS recognizes the VM group and checks [systemd-detect-virt](https://man.archlinux.org/man/systemd-detect-virt.1.en) for untagged guests. The Bare metal group takes precedence. Older saved results can lack per-socket or per-core counts until the next routine check.

Routine checks use [lscpu](https://man7.org/linux/man-pages/man1/lscpu.1.html), `/proc/meminfo`, `lsblk` and [df](https://www.gnu.org/software/coreutils/manual/html_node/df-invocation.html). COSMOS skips RAM disks, loop devices and network mounts. A dash means a measurement is unavailable.

## Security

Open [Security](preview/security.png) to compare servers. Filter by **Needs review** or **Incomplete**, then select a row to see its [report](preview/security-report.png). Selecting a server in **Servers** opens the same report on [Services](preview/server.png). The tabs start with **Overview**, followed by the rest in alphabetical order. The tabs show counts for containers, virtual machines, SSH events, services and [updates](preview/server-updates.png) when the count is above zero. Select [Review](preview/security-panel.png) for all findings that need attention. **Back** restores the previous list, search and sort order. Totals use the available results from online servers. Missing access shows **Unverified**. Offline and paused reports label their last results as stale.

Select a group to filter the fleet. Click a server name in the report to switch servers. The back arrow returns to the filtered table. Search checks by name, evidence or expected value.

The green atom appears when SSH and every configured TLS endpoint negotiate a recognized hybrid key exchange. It stays hidden during checks and when evidence is stale, incomplete or classical. The [Post-Quantum tab](preview/exchange.png) separates client preferences, fallback and negotiation from authentication. COSMOS reads the [OpenSSH exchange](https://www.openssh.org/pq.html) from the monitoring connection and discards the diagnostic output.

Use [Customize](preview/customize.png) to set a server's policy. Leave either endpoint blank to skip its check. Secure Boot and root device encryption are off by default.

- **HTTPS endpoint** accepts an origin such as `https://service.example:8443`.
- **Unbound hostname** appears on servers that watch `unbound` and are outside the built-in **Local** group. Enter a certificate hostname such as `ns1.example.com` for port 853 or `ns1.example.com:8853` for a custom port. Update paired COSMOS clients before enabling this check so they can read the new report format.

During extended checks, the monitored server uses [OpenSSL](https://docs.openssl.org/3.5/man1/openssl-s_client/) to verify each certificate and hostname and record the negotiated group. The checks stop at the TLS handshake. They send no HTTP request or DNS query to the endpoint. **DNS policy** separately checks the server's own resolver settings.

Choose required `/tmp` flags, a watched service for AppArmor and systemd isolation, and a DNS policy. Strict DNS checks per-link DNS over TLS. Accept a specific observed difference or undo it later. These settings and workload expectations stay in the local encrypted profile. Earlier versions cannot read profiles saved with the new settings.

In **Settings → Monitoring**, choose an interval for **Extended security checks** and select **Save settings**. The default is **Daily** (every 24 hours). You can also choose 1h, 3h, 6h, 12h or Weekly. Saved intervals stay in effect. Both the [Windows](preview/settings.png) and [Plasma](preview/wayland/settings.png) settings apply to all servers on that desktop.

- **Routine** runs with SSH and service checks. It covers failed units, the nftables loader, time sync, log space and SSH activity.
- **Extended** checks for pending configuration files, kernel settings, AppArmor and auditd. It also checks the selected policy, AIDE when installed, visible pool owners for enabled PHP-FPM services and the installed kernel. Package freshness follows the last update check. Unmatched kernels stay unverified.

The routine inventory uses existing access to the local [Docker socket](https://docs.docker.com/engine/install/linux-postinstall/) and a [read-only libvirt connection](https://www.libvirt.org/manpages/virsh.html). The [Containers tab](preview/containers.png) flags unhealthy containers and management socket mounts. [Virtual machines](preview/guests.png) shows configured vCPUs and RAM, including stopped guests. Select a workload to mark it required or on demand. Required workloads trigger review when stopped. COSMOS never changes their state.

Use **Refresh** inside **Hardware**, **SSH Activity**, **Containers**, **Virtual Machines**, **Services** or **Updates** to refresh just that tab for one server. The other checks keep their schedules.

To refresh one result, open a server’s **Host Checks**, select a row and choose **Refresh** in its details. Only that check runs. Its timestamp survives a restart, and the routine and extended schedules stay on track. **Package freshness** runs the package check. **AIDE integrity** reads the latest result without starting a scan.

The two schedules share one SSH connection when both are due. If only the extended checks are due, COSMOS skips watched services and SSH activity. The report shows when each set last ran. **Check now** on the Security table refreshes both sets for the filtered fleet. **Refresh** on a server also requests a package check. Paused servers stay paused.

- Select **Failed units** for the systemd names, including units outside the service watch list.
- Open **AIDE integrity** to compare the last scan with the timer state. A clean scan is verified. [AIDE exit codes](https://manpages.debian.org/trixie/aide/aide.1.en.html#EXIT_STATUS) 1–7 indicate differences. A failed check appears in red. An active timer alone stays unverified.
- **Files in last scan** lists added, removed and changed paths from the same AIDE journal report. COSMOS labels incomplete lists and keeps the available counts when paths are missing. If the report is unavailable, the exit code still identifies the affected categories. The baseline date appears only when the SSH account can read its timestamp. COSMOS never updates it.
- **Stuck starting** means a service has spent at least three minutes activating. **Restart loop** means systemd scheduled at least three restarts in ten minutes. COSMOS checks recent journal entries or compares restart counters from polls up to ten minutes apart.
- Select [Pending configuration](preview/pending-files.png) for full paths under `/etc`. **Search local disks** checks other locations on demand for up to 20 seconds. The search skips virtual trees and common network mounts. COSMOS reads filenames only. If permission errors are the only limitation, an empty scan passes for accessible folders. Other errors and timeouts leave an empty scan unverified. Any files found need review. The wider list lasts until you close the panel.
- The kernel comparison checks `kernel.dmesg_restrict=1`, `kernel.kptr_restrict=2`, `fs.protected_regular=2`, `fs.protected_fifos=2`, `fs.suid_dumpable=0`, `kernel.unprivileged_bpf_disabled=1` and `net.ipv4.tcp_syncookies=1`. Open [Kernel baseline](preview/baseline.png) to compare expected and actual values. Hover over a [question mark](preview/baseline-help.png) to see what a setting does. Linux documents the [kernel](https://docs.kernel.org/admin-guide/sysctl/kernel.html), [filesystem](https://docs.kernel.org/admin-guide/sysctl/fs.html) and [TCP](https://docs.kernel.org/networking/ip-sysctl.html) controls in detail. **Accept** allows exactly that value for that server. **Reset** removes the exception. Other differences still prompt review. COSMOS never changes kernel settings. These seven checks exclude IP forwarding and bridge settings.
- Check AppArmor kernel enablement and service state, auditd activity and system clock synchronization. Review the filesystem holding `/var/log` at 90% usage or higher.
- The firewall check reports the nftables loader result. It cannot verify current rules or packet filtering.

## Build and test

For Linux, see [Build and test on Arch](../../docs/wayland.md#build-and-test). For Windows, use Visual Studio 2022 C++ Build Tools with the x64 toolchain and a Windows SDK. From PowerShell in this folder, run the following commands.

```powershell
.\build.cmd
.\build.cmd test
.\dist\COSMOS.exe --preview | Out-Null
```

The release build uses C++20 and [MSVC static linking with /MT](https://learn.microsoft.com/en-us/cpp/build/reference/md-mt-ld-use-run-time-library?view=msvc-170). The build prints its DLL imports. Distribute only `dist\COSMOS.exe`. The runtime never reads the preview PNGs. The preview command writes screenshots into the existing `preview` folder using the same Direct2D drawing code as the window. It always uses built-in samples and skips profile loading and saving.

The normal tests use synthetic fixtures, temporary profiles and a hidden Win32 window. Two extra tests are opt-in. Run `.\build\ui.exe --tray` to briefly register the icon with Explorer and request a Windows test notification. Run `.\build\checks.exe <trusted-ssh-alias>` with a real alias to perform a fish-based SSH test, a systemd query and a package check. The latter uses the default MSYS2 root.

Windows and Linux use Neo Sans Pro Regular and Bold for the interface. Operator Mono Medium Italic displays technical values. Bold Italic highlights the active SSH address and package versions. Both italic faces use standard ligatures and contextual alternates.

The four [WOFF2 subsets](art/fonts/) total 48,608 bytes. DirectWrite and FreeType unpack them in memory. COSMOS needs no font installation and ignores older copies in the local fonts folder. Characters outside the subsets may use a system font. Keep the [font notices](art/fonts/font-notices.txt) with the subsets.

Direct2D and Cairo draw the [COSMOS logo](art/COSMOS.svg) and [monochrome tray icon](art/blackhole.svg) at the display scale. Windows uses `art/blackhole-color.ico` for the executable and color tray icon. After editing either SVG, run `node tools/wordmark.mjs` here and commit the updated `src/wordmark_data.hpp`. Run `node tools/wordmark.mjs --check` to verify the paths. Building and running COSMOS require no SVG library or Node.js.
