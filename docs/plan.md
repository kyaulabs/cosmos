# COSMOS product and engineering plan

Check the system tray to decide whether the fleet needs attention. If it does, open one window, identify the affected server and see the evidence. Manage the local inventory without installing a remote agent.

The prototype runs on Windows x64 and [Linux with KDE Plasma or GNOME on Wayland](wayland.md). See the [walkthrough](../prototypes/native/README.md) for the build and first-run flow. This document separates behavior you can try today from proposed release work.

## 1. Product decisions

| Area | Prototype behavior | Proposed first release |
| --- | --- | --- |
| Delivery | One native executable per desktop with embedded artwork and fonts | Keep the same distribution model. Add signed release builds and an import audit. |
| UI | Win32, Direct2D, DirectWrite, native text fields and folder picker | Add UI Automation, system contrast support and full keyboard navigation. |
| Data | Named server profiles, background monitoring and offline Demo | Add optional bounded history with a retention policy. |
| SSH | MSYS2 on Windows and system OpenSSH on Linux. Fish is the default. Bash is selectable. | Keep the selector and add diagnostics for the selected shell, agent and trust failures. |
| Monitoring | Linux identity, running kernel, systemd units, SSH availability and activity, Arch, AUR and Debian updates | Improve freshness and distinguish required units. |
| Management | Add, edit, remove, group, pause, resume and refresh server records | Add bulk assignment, maintenance windows and configuration backup. Keep remote checks read-only. |
| Background | Tray icon, notifications and a single running instance per session | Optional start at sign-in, event history, alert grouping and policies per host. |

The executable owns its UI and scheduler. Windows supplies Direct2D and DirectWrite. Linux supplies Wayland, Cairo, Pango and D-Bus. Both builds use the local SSH client and agent. No web server, browser engine, bundled SSH implementation, application service or companion executable is required.

Optional desktop sharing uses direct TLS through Windows Schannel or Linux OpenSSL. Pairing pins the server certificate and registers a separate device credential. Store connection settings in the encrypted local profile and exclude them from inventory exports. Each sync profile follows one paired server and can request predefined refreshes. Only that server checks and saves its inventory. Clients poll selected and background connections every six seconds and keep reports in memory. Local profiles use their own SSH schedules. See [pairing instructions](../prototypes/native/README.md#monitor-from-several-desktops).

## 2. Design review

![Overview with planetary identities](../prototypes/native/preview/overview.png)

Use the combined wordmark from `COSMOS.svg` on the navigation rail. Keep the color icon on the executable, taskbar and launcher. The tray defaults to color. The monochrome icon uses `blackhole.svg` in white or black on Windows and follows the desktop theme on Linux. The dark background, lavender selection and cyan details come from the logo. Mint, amber and red carry status, backed by text and symbols.

The [default view](../prototypes/native/preview/overview.png) gives each server a planet for quick visual recognition. The [minimal variant](../prototypes/native/preview/minimal.png) uses a common server glyph and tighter rows. Settings lets reviewers mix the two choices. Native code draws the pixel-art scene in the lower sidebar.

| Surface | Question it should answer | Interaction to review |
| --- | --- | --- |
| Overview | Can I leave the fleet alone? | Compare counts, status, service ratios and the last 36 checks. Select an issue count to narrow the list. |
| Servers | Which machines belong together? | Filter by a group, search by host or unit, sort and inspect. |
| [Details](../prototypes/native/preview/server.png) | Is the machine unreachable, or did a unit fail? | Show the same group and operating system icons as the list. Compare SSH state, last success, running kernel, services and package versions in the full server report. |
| [Hardware](../prototypes/native/preview/hardware.png) | Which servers have room to grow? | Compare processors, memory and whole disks. Open a server to check space on each local filesystem. |
| [Security](../prototypes/native/preview/security.png) | What needs review across the fleet? | Select a server to open its report. Compare protection checks and inspect recent SSH activity. |
| [Services](../prototypes/native/preview/services.png) | Where is a specific unit unhealthy? | Search for nginx, then filter by issues. Verify that uninstalled optional units stay separate. |
| [Updates](../prototypes/native/preview/updates.png) | Which installed versions have upgrades? | Search for a package across machines and inspect the destination version. |
| [Settings](../prototypes/native/preview/settings.png) | Which tools will run and how often? | Select the root and shell, validate paths, change cadence and compare artwork. |

For the design review, try one small window and one maximized window. Compare how quickly the same host can be found in both visual styles. Check that a hardened or LTS kernel remains legible in the report, and that an address copied from SSH config needs no unnecessary edits. Keep the final defaults open until that comparison is complete.

## 3. Inventory and connection workflow

1. First launch opens Demo. Later launches reopen the saved profile or Demo. Use Settings to turn Demo off. Turning it on stops all live checks.
2. Choose the MSYS2 root on Windows. Choose the login shell on either platform. Validate the two local executable paths. A successful path check only confirms the files exist.
3. Enter a display name, SSH alias or address, optional username and optional port. Leaving both overrides blank preserves SSH config decisions. Group membership is many-to-many. A remote VM is one record with two labels.
4. Choose units to observe. Start with `nftables`, `sshd`, `unbound`, `nginx`, `mariadb`, `postgresql` and `docker`. Each server can have its own list. Accept names with or without the `.service` suffix.
5. Validate every save. Test SSH when adding a server or changing its hostname, IP or SSH alias. Keep the draft on failure. Other edits preserve history and pause state. Apply user, port, WireGuard IP and service changes at the next check.
6. Removing a group detaches its label from servers. Removing a server stops its monitoring. Neither action changes the remote machine.

**Proposed refinement** — Move service selection after verification. Detect installed units from the candidate list, then let the user mark each as **Required**, **Observe** or **Ignore**. A required service that disappears deserves an alert. An optional database engine that was never installed should stay quiet. Preserve the distinction between a stopped service and a firewall whose one-shot initialization finished successfully.

## 4. Monitoring contract

| Check | Prototype cadence and limits | Interpretation |
| --- | --- | --- |
| Add or change address | 5 s connect timeout, 15 s per path | Require the SSH command marker and Linux kernel response before accepting the record. |
| Routine security | With service checks | Collect failed units, clock sync, log space, nftables loader status and the 24-hour SSH summary. |
| Extended security | Daily by default, also 1h, 3h, 6h, 12h or weekly | Check pending configuration, kernel settings, AppArmor and auditd. Share one SSH session when the service poll is also due. |
| Identity and services | Every 5 min by default, also 10, 15 or 30 min, 20 s per path | Collect kernel release, OS name and systemd properties in one session. |
| Arch, AUR or Debian APT | Initially and every 1, 3, 6 (default), 12, 24 or 168 hours, 60 s per path | Compare installed and available package versions. Preserve the last good snapshot on error. |
| Manual refresh | Requested on demand | Refresh a server’s health and packages, or refresh one row from Host checks without rescheduling other checks. Skip paused hosts. |

Each check starts with the usual address. If DNS fails or the SSH connection is unreachable, times out or is refused, retry once using the optional WireGuard IP. Never switch on a host-key or login error, a canceled check, a local process timeout or a remote command failure. Record only the final result. Both paths share one server record and one alert history.

The rollup measures elapsed local process and SSH check time. It includes shell startup and authentication, so it should never be labeled network round-trip latency. Each server history strip represents observations, oldest on the left. Empty positions have no sample. Illustrative sparklines appear only in the demo. Live totals use collected data.

### Availability

| State | Evidence | Operator action |
| --- | --- | --- |
| Online | SSH returned the expected Linux response | Inspect individual unit and update results separately. |
| Offline | OpenSSH reported a timeout or network route failure | Check the route and host. The remote machine may still be powered on. |
| Access | Authentication failed, the host key needs verification or the connection was refused | Repair access in your SSH client, then use Refresh. Automatic login retries are suspended. |
| Unknown | DNS, shell, collector or overall timeout failure | Inspect the reason. Avoid interpreting a missing agent as a fleet outage. |
| Paused | Explicit user action | Keep historical data visible and exclude the host from current alerts. |

For release, retain separate attempt and successful timestamps for each collector. Mark results stale after two missed intervals. On sleep, VPN changes or agent failure, group correlated faults into a local connectivity warning. Schedule a fresh check after resume. Avoid turning every row red when the local workstation is disconnected.

### Systemd

Use the properties returned by [systemctl show](https://man.archlinux.org/man/systemctl.1.en) for machine-readable state. Associate each unit by `Id`, recording `LoadState`, `ActiveState` and `SubState`. Count active units including active/exited. Keep inactive and failed distinguishable. Flag services still activating after three minutes and services with at least three automatic restarts in ten minutes. Use current-boot journal events or changes in the restart counter between recent checks. Show not-found separately and exclude those entries from the installed-service ratio. A successful systemd status alone cannot establish that DNS, HTTP or SQL requests work.

For an inactive `nftables.service` with `Type=oneshot` and `RemainAfterExit=no`, require a successful result, a normal exit with status zero and a completed execution this boot before counting it as **Loaded**. Missing execution evidence gives **Unknown**. Zero start and exit times mean **Inactive**. This unprivileged check reports the loader’s last result. It cannot detect later rule changes or inspect traffic.

### Packages

On Debian, simulate an APT upgrade against the existing package indexes. Count installed packages with upgrade candidates. Skip new dependencies and held packages. Retain the previous snapshot if indexes are missing or the simulation fails. Map the default SSH watch to `ssh.service` and check dpkg configuration files and installed kernels in the same security report.

On Arch, use [checkupdates from pacman-contrib](https://man.archlinux.org/man/extra/pacman-contrib/checkupdates.8.en) on the remote host. It refreshes a separate package database. Exit 0 carries pending versions, 2 means none available and 1 means failure. A missing binary, invalid output, timeout or mirror error must never be displayed as up to date.

Use the detected [paru](https://github.com/Morganamilo/paru) or [yay](https://github.com/Jguer/yay) helper for AUR-only queries. Allow per-server overrides or disabling the query. Deduplicate by package name and keep official updates visible when the helper fails.

For installed AIDE, check the timer and the last completed integrity scan separately. Read added, removed and changed counts and paths from that service invocation’s journal. Exclude file contents and detailed attribute comparisons. Label incomplete lists and suppress unavailable baseline dates. Never promote a baseline remotely.

Filter SSH journal entries on the server. Limit the view to the latest 200 matching events in 24 hours. Distinguish unavailable data from an empty journal. Encrypt timestamps, categories and source IPs in the local results cache. Drop expired entries at startup and while running. Exclude the cache from server transfers.

## 5. Tray and notification design

![Status overlays and alert controls](../prototypes/native/preview/tray.png)

Keep the lower-right status dot in color for every icon style. Select a badge from all servers in the selected profile and profiles with background monitoring enabled, independent of the selected table filter. Paused hosts do not contribute.

1. **Red wins** when any SSH endpoint is offline.
2. **Yellow** covers access and collector problems, inactive or failed services, or pending package updates if enabled.
3. **Clear** shows the chosen icon without a dot. The tooltip distinguishes zero servers, paused servers and an online fleet.

GNOME uses the same executable as Plasma. Without a tray watcher, Minimize keeps monitoring and Close exits. With an AppIndicator extension, the tray menu is available.

On Windows and Plasma, click the tray icon to show or hide the window. Windows notification clicks always open COSMOS. Right-click for Open, Check now, Notifications, Test notification or Exit. Close and Minimize hide the window while monitoring continues. Opening a second copy restores the first window. Restore the tray registration after Explorer restarts. If Windows cannot register an icon, leave the ordinary window controls usable.

Live notifications compare successive observations. A server becoming unreachable, a change in access, a failed unit, recovery or a higher package count after the baseline can trigger an alert. A steady problem keeps its badge without repeated banners. Muting leaves visual indicators active. Demo data drives the badge for review without emitting incident alerts. The first hide can display a local tray reminder.

The implementation uses [Shell_NotifyIconW](https://learn.microsoft.com/en-us/windows/win32/api/shellapi/nf-shellapi-shell_notifyiconw) and [NOTIFYICONDATAW](https://learn.microsoft.com/en-us/windows/win32/api/shellapi/ns-shellapi-notifyicondataw). Windows controls notification delivery. For release, add an in-app event list, combine simultaneous incidents, debounce brief disconnects, link notifications to the affected host and let users suppress update alerts until a chosen time.

## 6. Native implementation

All paths below are relative to [the native prototype](../prototypes/native/).

| Source | Responsibility |
| --- | --- |
| `src/main.cpp` | Win32 window, DPI, input, tray callbacks, message pump and off-screen preview output |
| `src/graphics.hpp`, `src/art.hpp` | Direct2D device resources, DirectWrite, WIC, icons, charts and procedural artwork |
| `src/views.hpp`, `src/panels.hpp` | Tables, details, forms, settings and layout |
| `src/model.hpp`, `src/app.hpp` | Inventory, validation, sample data, state transitions and scheduling |
| `src/profile.hpp` | Profile serialization, validation and Windows data protection |
| `src/wayland/` | Linux window, drawing, input, tray, file storage and processes |
| `src/fonts.hpp` | In-memory typeface loading for both desktops |
| `src/monitor.hpp` | Process supervision, SSH arguments, output decoding and structured parsing |
| `src/tray.hpp` | Badge priority, icon composition, Windows notification area and change detection |
| `tests/` | Collector fixtures, hidden-window interaction tests and opt-in integration checks |

The UI thread draws snapshots and accepts edits. A single worker currently serializes SSH commands to limit simultaneous YubiKey requests. It uses a supervised child process, capped output and separate stdout and stderr. Cancellation closes the job. For larger inventories, introduce fair scheduling and independent deadlines so a slow repository check cannot delay reachability checks for the whole fleet. Measure actual token behavior before allowing parallel authentication.

**Trust boundary** — Use the system OpenSSH binary on Arch and the selected MSYS2 installation on Windows. Start the local [login environment](https://www.msys2.org/wiki/Launchers/) with a fixed argument-forwarding script. Validate connection fields and unit tokens. Honor the user's existing SSH alias configuration. Use [OpenSSH batch mode and strict host-key checking](https://man.openbsd.org/ssh_config), disable agent and port forwarding for these probes and never accept an unknown or changed host key automatically. The user owns MSYS2 profiles, SSH config and any configured jump hosts. COSMOS stores no private key, GPG material, PIN or SSH password. A key requiring a touch for every signature may make frequent unattended checks impractical. Show that explicitly and allow a slower cadence or pause.

## 7. Local storage

Windows saves one versioned [local profile](../prototypes/native/README.md#local-profile) per Windows user. The app resolves Local AppData through Windows, encrypts the profile with DPAPI and flushes a temporary file in the same directory before replacing the saved copy. A failed read leaves the file untouched and starts a temporary Demo session. On Arch, [the Linux profile](wayland.md) uses systemd credentials, owner-only permissions and atomic replacement. Preview generation skips profile access on both platforms.

| Record | Fields to retain |
| --- | --- |
| Settings | Schema version, selected profile ID, Demo mode, MSYS2 root, shell, cadence, appearance, per-category notification preferences |
| Profile | Stable ID, unique name, background monitoring preference, servers and groups |
| Group | Stable ID, display name, icon key, order |
| Server | Stable ID, name, target, optional user and port, group IDs, artwork, pause state, watch rules and accepted kernel values |

Support up to 32 profiles with eight groups and up to 1,024 servers each, subject to the encrypted file size limit. Validate all records, limits and group references before applying the profile. Restore each server’s most recent results from a separate encrypted cache when its connection and monitoring configuration still match. Resume the service, extended security and package schedules from their own timestamps. Refresh due, unpaused servers in the selected profile and any profiles with background monitoring enabled. Use profile and host IDs together to route replies and restore results. Demo suspends all live checks and regenerates simulated results. Keep credentials, SSH configuration, command output, history and incidents outside the profile. COSMOS registers no startup task.

## 8. Release sequence and acceptance gates

| Milestone | Acceptance gate |
| --- | --- |
| **0 · Design prototype** | Compare both visual treatments, test server and group CRUD, confirm fish login, validate all badge states and try the read-only collector on an authorized Arch host. |
| **1 · Durable inventory** | Restart without losing edits. Preserve a truncated profile and start safely in Demo. A removed or changed host cannot receive a late result from an old job. |
| **2 · Reliable checks** | Test offline, blocked authentication, changed host keys, suspend/resume, unsupported Linux tools, aliased units, package failure and slow hosts. Failed checks never erase valid history. |
| **3 · Alerts and history** | Prove red priority, muted behavior, alert grouping, recovery and Explorer restart. Test several hours in the tray with a touch-required token and a disconnected VPN. |
| **4 · Release readiness** | Test clean x64 Windows machines, 100–200% DPI, keyboard and screen reader flows, high contrast, resource use and long-running handle counts. Check Plasma scaling, tray registration and desktop notifications. Verify one executable per platform and inspect its library dependencies. |

The first release should prioritize reliable visibility. Remote service control, privileged package installation, terminal embedding, network discovery and a cloud backend are outside the proposed scope. Each remote action would need its own explicit design and permissions.
