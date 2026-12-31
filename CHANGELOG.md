# Changelog

## 0.0.28

**Security** now shows DNS over TLS alongside SSH and HTTPS. Check whether your Unbound resolver negotiated a hybrid key exchange.

- Choose **Customize** on a server that watches `unbound`. Enter the certificate hostname in **Unbound hostname**. COSMOS uses port 853 by default and accepts a custom port such as `ns1.example.com:8853`.
- Open **Post-Quantum** to see the negotiated group. The monitored server verifies the certificate and hostname during the TLS handshake. The check sends no DNS query to the resolver.
- The green atom requires a verified hybrid exchange for every configured endpoint. Leaving the hostname blank skips DNS. Servers in the built-in **Local** group are exempt.

Exit COSMOS and back up `profile.cosmos` before upgrading. Update paired clients and the COSMOS server before entering an Unbound hostname. Older builds cannot read profiles or sync reports saved with this check enabled.

### 0.0.28 commits

- 🚀 **Security** — Check hybrid key exchange for Unbound DNS over TLS ([1cb0aa2](https://github.com/kyaulabs/cosmos/commit/1cb0aa224bb2caa9312ea4506de3c197ed35e40c)).

## 0.0.27

Monitor local hosts and several paired COSMOS servers from one desktop. The selected profile and any profiles with **Background** enabled stay active.

- Open the profile picker and choose **New local** for SSH checks on this computer or **Add sync** for each COSMOS server. Sync profiles let you view reports and request refreshes. Each server manages its own hosts.
- On Linux, the **Monochrome tray icon** follows the Plasma theme or the desktop’s light or dark preference. Status dots keep their colors.
- Windows loads tray icons directly from the embedded artwork to prevent intermittent missing icons.

Exit COSMOS and back up `profile.cosmos` before upgrading. Existing clients reopen their pairing as **Sync**. Local SSH stays off until you select a local profile or enable its background checks. Older versions cannot read profiles saved with sync connections.

### 0.0.27 commits

- 🚀 **Profiles** — Monitor local and paired inventories independently ([c54adbf](https://github.com/kyaulabs/cosmos/commit/c54adbfdab88f046cb23c0e636870044b114901b)).

## 0.0.26

Choose a white or black tray icon on Windows and Linux. On Wayland, resize the window by dragging any edge or corner.

- Turn on **Monochrome tray icon** in **Settings → Tray & alerts** and choose **White** or **Black**. Each computer remembers its own choice. Attention and offline dots keep their colors.
- Linux packages point the application menu directly to the full-color COSMOS icon. Only portable builds offer **Install icon**.
- On Wayland, the pointer changes shape over each resize handle. Drag an edge or corner of the restored window to resize it.

Exit COSMOS from the tray before upgrading. The full-color tray icon remains the default. Linux packages install the launcher icon automatically.

### 0.0.26 commits

- 🚀 **Desktop** — Add monochrome tray icons and improve Wayland resizing ([a314591](https://github.com/kyaulabs/cosmos/commit/a3145911d15c49621928a33f97baf216f04bce8c)).

## 0.0.25

Run SSH checks on one desktop and view the results from your other computers.

- Choose **Settings → Sync → Server** to share the active profile over TLS. Pair each client with a five-minute code. Clients can view reports and request refreshes. Only the server manages hosts and saves monitoring results.
- Open **AIDE integrity** to see which files were added, removed or changed. COSMOS labels partial lists when the journal omits paths.
- SSH login banners no longer cause a false **AUR unavailable** warning when `paru` or `yay` finds no updates. Helper errors still appear.

Exit COSMOS before upgrading. Existing profiles stay in Standalone mode. To share a profile, update both desktops and allow trusted clients to reach the server on TCP port **47826** or your chosen port. Refresh **Updates** to clear an old banner warning.

### 0.0.25 commits

- 🚀 **Sync** — Share monitoring over TLS and list AIDE file changes ([5c04dcb](https://github.com/kyaulabs/cosmos/commit/5c04dcbe2c54e41c5a55e4fa893248e65e2440e6)).
- 🐛 **Updates** — Separate SSH banners from AUR helper errors ([b517e9c](https://github.com/kyaulabs/cosmos/commit/b517e9cf1af9bfdea6f7ccd5fb34acb2e2e6d8a8)).

## 0.0.24

Server tooltips now follow the pointer on Windows and Linux.

- Hover over the SSH destination, fallback address or kernel version in a server report to see the full value just above the pointer.
- See long CPU model names in the same position in **Servers → Hardware**. Tooltips stay within the window near its edges.

Exit COSMOS before upgrading. Your profiles and monitoring schedules carry over.

### 0.0.24 commits

- 🐛 **Reports** — Center server tooltips above the pointer ([9317a1a](https://github.com/kyaulabs/cosmos/commit/9317a1a4ba7dbc07d64018144b42e9723e9bf9ac)).

## 0.0.23

Refresh **Hardware**, **SSH Activity**, **Containers** or **Virtual Machines** for one server without running a full check.

- Choose **Refresh** inside a tab to update just that report. Other checks keep their schedules.
- See the CPU count, total RAM and combined disk capacity beside the last hardware check. The server list also shows when hardware was last checked.
- Keep the last complete hardware or SSH activity results if a manual refresh returns an incomplete reply.

Exit COSMOS before upgrading. Your saved profiles and monitoring schedules carry over.

### 0.0.23 commits

- 🚀 **Reports** — Refresh hardware, SSH activity and workloads independently ([be391ab](https://github.com/kyaulabs/cosmos/commit/be391ab1e0a84da19517e44c03a9912603b4ba87)).

## 0.0.22

Refresh **Services** or **Updates** for one server without running a full check.

- Use **Refresh** inside either tab to check watched services or available packages. Other checks keep their schedules. An incomplete service check keeps the last complete results.
- Find **Overview** first in each server report, followed by the remaining tabs in alphabetical order.
- **PHP-FPM pool users** appears only for enabled PHP-FPM services on Arch Linux and Debian. If the SSH account cannot see the workers of an enabled service, the check remains **Unverified**.

Exit COSMOS before upgrading. To clear an old PHP-FPM finding, refresh it in **Host Checks** or wait for the next extended check.

### 0.0.22 commits

- 🚀 **Reports** — Refresh services and updates independently ([a0dc8ff](https://github.com/kyaulabs/cosmos/commit/a0dc8ff58f3ff9eaf7ff214ffa8685c8a1516d1a)).

## 0.0.21

Monitor Debian and Arch Linux servers together on Windows, KDE Plasma or GNOME.

- Run the same Wayland executable on GNOME and Plasma. GNOME supports desktop notifications and an optional AppIndicator tray menu.
- Check Debian updates against local APT indexes without installing packages. Review pending dpkg configuration files, kernel changes and reboot requests in **Host checks**.
- Follow Debian’s `ssh.service` with the default SSH watch. Keep restart counters with the correct service even when systemd reports the count before the unit name.

Exit COSMOS before upgrading. On GNOME without a tray extension, minimize to keep monitoring. Closing the window exits COSMOS.

### 0.0.21 commits

- 🐧 **Linux** — Support GNOME Wayland and Debian server monitoring ([0400ee7](https://github.com/kyaulabs/cosmos/commit/0400ee70cb29367256cd7f69ae04cda68f772f8a)).

## 0.0.20

Open a server’s **Host checks**, select a row and choose **Refresh** to check just that result.

- Refresh a single check in the side panel or in the failed units, pending configuration and kernel baseline dialogs. Each check keeps its own timestamp in the encrypted local cache.
- **AIDE integrity** reads the latest scan result without starting a scan. **Package freshness** runs the package check. Other checks keep their schedules.
- Extended security checks now default to **Daily** (every 24 hours). Routine checks still default to 5 minutes and package checks to 6 hours.

Choose **Exit COSMOS** from the tray before upgrading. Saved intervals stay in effect. To switch an existing hourly schedule, select **Settings → Monitoring → Extended security checks → Daily** and save.

### 0.0.20 commits

- 🛡️ **Security** — Refresh individual host checks and default extended checks to daily ([012b1fc](https://github.com/kyaulabs/cosmos/commit/012b1fca32dac0fbe79f93c244dbd2e857b1e995)).

## 0.0.19

Open **Security → Host checks → AIDE integrity** to see how the last scan ended and whether the timer is active.

- **Verified** requires a completed clean scan. **Changes detected** identifies added, removed and changed entries. **Check failed** highlights execution errors in red.
- Exact counts come from the same run in the system journal. When the journal is unavailable, COSMOS shows the affected categories from the exit code. Missing or unfinished scans stay unverified.
- The baseline date appears only when the SSH account can read its timestamp. A baseline replaced after a clean scan needs a new check. COSMOS never updates the database.

Choose **Exit COSMOS** from the tray before upgrading. Select **Check now** to refresh older results. No extra permissions are needed.

### 0.0.19 commits

- 🛡️ **Security** — Show the last AIDE integrity result and change counts ([d450c84](https://github.com/kyaulabs/cosmos/commit/d450c845f652c7481326b28c6ca9ea9abbea3827)).

## 0.0.18

COSMOS now flags services that stall or keep restarting. The pending configuration check reports what your SSH account could verify.

- **Stuck starting** appears when a service has been activating for at least three minutes. **Restart loop** flags three or more automatic restarts in ten minutes.
- [Services](https://github.com/kyaulabs/cosmos/blob/v0.0.18/prototypes/native/preview/services.png), Security and the tray surface startup issues. COSMOS uses recent systemd journal events or compares restart counts between polls up to ten minutes apart.
- An empty `.pacnew` scan passes for accessible folders when permissions are the only limitation. The details explain why folders were skipped. Timeouts and other errors leave an empty scan unverified. Files found always need review.

Choose **Exit COSMOS** from the tray before upgrading. Your profiles and encrypted results carry over. Select **Check now** to refresh older observations. No changes to SSH permissions are required.

### 0.0.18 commits

- 🐛 **Monitoring** — Distinguish restricted scans and flag unstable services ([1df292b](https://github.com/kyaulabs/cosmos/commit/1df292b851179f45c4f058a36492422768765f87)).

## 0.0.17

Fixes a Windows monitoring failure that could affect every server even when SSH worked in an MSYS2 terminal.

- Full checks now reach the server intact through fish and Bash, including long service lists and optional security checks.
- COSMOS still collects routine and extended results in one SSH session. Linux monitoring is unchanged.

Choose **Exit COSMOS** from the tray before upgrading. Open the new build and select **Check now** to refresh saved results. Keep your existing SSH configuration and server profiles.

### 0.0.17 commits

- 🐛 **Windows** — Preserve long SSH commands through MSYS2 ([15cb229](https://github.com/kyaulabs/cosmos/commit/15cb229d01e9768c3e3f0a9e6e378adf1e0383d5)).

## 0.0.16

Every COSMOS download now includes Neo Sans Pro and Operator Mono. The Windows and Linux builds use the same four compressed font faces without a separate installation.

- Neo Sans Pro Regular and Bold display labels, headings and counts in the [dashboard](https://github.com/kyaulabs/cosmos/blob/v0.0.16/prototypes/native/preview/overview.png) and tray.
- Operator Mono Medium Italic displays technical values. Bold Italic highlights the active SSH address and [available package versions](https://github.com/kyaulabs/cosmos/blob/v0.0.16/prototypes/native/preview/updates.png).
- DirectWrite and FreeType unpack the fonts in memory. The four subsets total 48,608 bytes before executable compression.

Choose **Exit COSMOS** from the tray before upgrading. Your profiles, results and window preferences carry over. COSMOS leaves any older personal font files in place and uses the embedded faces automatically.

### 0.0.16 commits

- ✍️ **Typography** — Embed Neo Sans Pro and Operator Mono on Windows and Linux ([c71b1da](https://github.com/kyaulabs/cosmos/commit/c71b1daa5a55773c661a59bb28fe953c5869e4ef)).

## 0.0.15

COSMOS remembers your window size and whether you left it in the tray. Windows centers the restored window in the available work area. On Plasma Wayland, the compositor chooses its position.

- Read the full online count in the [tray card](https://github.com/kyaulabs/cosmos/blob/v0.0.15/prototypes/native/preview/tray-card.png), including double-digit totals such as **10/10**.
- Find server details in the [report header](https://github.com/kyaulabs/cosmos/blob/v0.0.15/prototypes/native/preview/server.png). Services and Updates have more room for their lists.
- Read longer CPU names and grouped disk sizes in [Servers → Hardware](https://github.com/kyaulabs/cosmos/blob/v0.0.15/prototypes/native/preview/wayland/hardware.png). Hover over a CPU model to see the full name.
- Hover over the green atom in Security to see **Post-Quantum Safe**. The badge still reflects the key exchange observed for SSH and any configured HTTPS endpoints.
- The COSMOS logo now uses embedded vector paths for sharper edges at different display scales.

Choose **Exit COSMOS** from the tray before upgrading. Existing profiles and cached results carry over. Resize the window once to save your preferred size. If the tray is unavailable at startup, COSMOS opens the window.

### 0.0.15 commits

- 🪟 **Window and tray** — Restore size and visibility ([c90039c](https://github.com/kyaulabs/cosmos/commit/c90039c057859e303f6929dffaa8584326aa57c9)). Test smaller displays ([cac9215](https://github.com/kyaulabs/cosmos/commit/cac9215627b1bc5d71db4e01393898655f2bd914)). Keep full counts visible ([17806c2](https://github.com/kyaulabs/cosmos/commit/17806c2cfa15ed1a646ce42031fd84cd77825a1c)).
- 🖥️ **Reports** — Consolidate server details ([109fdbe](https://github.com/kyaulabs/cosmos/commit/109fdbec0985db2ad3fa2fbc64043236f921243b)), improve hardware rows ([70207eb](https://github.com/kyaulabs/cosmos/commit/70207ebe196d468db8ccfa159225e19d797b9b45)) and shorten the security badge tooltip ([36347c6](https://github.com/kyaulabs/cosmos/commit/36347c662607cf79d8c2b33c9751e250c781c8c5)).
- 🌀 **Design and documentation** — Draw the vector logo ([5cf28d8](https://github.com/kyaulabs/cosmos/commit/5cf28d8820fb2e4702c3b0f0fb91e660d5bed2fe)) and update the README with native build details and screenshots ([b771645](https://github.com/kyaulabs/cosmos/commit/b771645e37cb7756ddeb40f8100b7cc5dfba485d)).

## 0.0.14

Open [Servers → Hardware](https://github.com/kyaulabs/cosmos/blob/v0.0.14/prototypes/native/preview/hardware.png) to compare CPUs, memory and disk capacity across your fleet. Select a server to see its hardware, services, updates, SSH activity and security checks in one report.

- Compare [virtual sockets, cores per socket and threads per core](https://github.com/kyaulabs/cosmos/blob/v0.0.14/prototypes/native/preview/wayland/hardware-detail.png) as Linux reports them. The report lists online vCPUs separately. Bare-metal rows keep their socket, core and thread totals.
- Check individual drive sizes and see used and available space for each local filesystem. Sort the fleet by any hardware column.
- Find [Hardware beside Overview](https://github.com/kyaulabs/cosmos/blob/v0.0.14/prototypes/native/preview/server.png). Tabs show counts only when they have items. Hover over the [kernel baseline help icons](https://github.com/kyaulabs/cosmos/blob/v0.0.14/prototypes/native/preview/baseline-help.png) to see what each setting does.
- Look for the active SSH address in lavender, even on servers with one address. The sidebar and report use **VM** for the Virtual machines group. Both names work in search.

Quit COSMOS from the tray before upgrading. Existing profiles carry over. Hardware readings appear after the next routine check. Select **Refresh** to collect them sooner. A dash means Linux did not report a value.

### 0.0.14 commits

- 🖥️ **Hardware** — Combine server reports and compare hardware ([19e55cc](https://github.com/kyaulabs/cosmos/commit/19e55cc5a8640c9a75f7254be27b1f9716b486a7)). Show the CPU layout reported by each guest ([bdefad9](https://github.com/kyaulabs/cosmos/commit/bdefad911ffd2c4e7013fd61955eb0a3f84a298e)).
- 🛰️ **Server reports** — Move Hardware beside Overview and hide zero counts ([d74bae6](https://github.com/kyaulabs/cosmos/commit/d74bae6b5a5202cad3ab4913089ba4f824df9790)). Align report totals, shorten VM labels and highlight active addresses ([6cdebbb](https://github.com/kyaulabs/cosmos/commit/6cdebbb2ac84c9498783cc802d6aa11ba7c315bc)).

## 0.0.13

Open [Security](https://github.com/kyaulabs/cosmos/blob/v0.0.13/prototypes/native/preview/wayland/security.png) on Windows or Plasma to review a server's connections, host policy and workloads. The green atom appears only when recent checks observed hybrid key exchange on SSH and any configured HTTPS endpoint.

- Compare [client preferences and negotiated exchanges](https://github.com/kyaulabs/cosmos/blob/v0.0.13/prototypes/native/preview/exchange.png). Check SSH signatures separately. Classical fallback prompts review.
- [Customize each server](https://github.com/kyaulabs/cosmos/blob/v0.0.13/prototypes/native/preview/customize.png). Set an HTTPS origin, choose mount flags and service isolation, or opt in to Secure Boot and root volume checks.
- Search findings, review hourly SSH activity and accept specific policy differences. Check package freshness, kernel changes, AIDE timers and visible PHP-FPM pool owners.
- Inspect [Docker health and socket mounts](https://github.com/kyaulabs/cosmos/blob/v0.0.13/prototypes/native/preview/containers.png) and [libvirt guest resources](https://github.com/kyaulabs/cosmos/blob/v0.0.13/prototypes/native/preview/wayland/guests.png). Mark workloads required or on demand.

Quit COSMOS from the tray before upgrading. Existing profiles and cached results carry over. Earlier versions cannot open profiles saved with new security settings. Report policies and observations stay local when you export servers.

### 0.0.13 commits

- 🛡️ **Security** — Add exchange evidence, policy checks and workload inventories ([ee660af](https://github.com/kyaulabs/cosmos/commit/ee660afabcce1715180527d02f1aa30ea0d04ba0))
- 📝 **Documentation** — Match the README and release logos to the GitHub theme ([4f3dcec](https://github.com/kyaulabs/cosmos/commit/4f3dcec), [176a5d8](https://github.com/kyaulabs/cosmos/commit/176a5d8))

## 0.0.12

Click the COSMOS tray icon to show the window. Click again to hide it. Monitoring continues on Windows and Plasma.

- Use **Open COSMOS** from the tray menu to keep the window open. Launching COSMOS again or clicking a Windows notification also opens it.
- See the same colored group icons and Arch Linux logo in the server list and the [server details](https://github.com/kyaulabs/cosmos/blob/v0.0.12/prototypes/native/preview/server.png). Longer group lists wrap onto extra lines.

Quit COSMOS from the tray before upgrading. Your saved profiles, schedules and check history carry over from v0.0.11.

### 0.0.12 commits

- 🖥️ **Desktop** — Toggle the tray window and match server detail icons ([88ec706](https://github.com/kyaulabs/cosmos/commit/88ec7065dc4874e8ceb3ccdb8139948903015956))

## 0.0.11

Organize servers into [profiles](https://github.com/kyaulabs/cosmos/blob/v0.0.11/prototypes/native/preview/profiles.png) on Windows and Plasma. Your Live SSH servers move to **Default**. Switch profiles beside the page title or create a new one.

- Enable **Background** for any additional profile you want to monitor. The tray counts all monitored servers. **Settings → Monitoring → Demo mode** pauses every live check.
- Open a [security report](https://github.com/kyaulabs/cosmos/blob/v0.0.11/prototypes/native/preview/security-report.png) and select **Failed units** for systemd names or **Pending configuration** for full `.pacnew` paths. Search beyond `/etc` on demand with your existing SSH permissions.
- Compare [kernel settings](https://github.com/kyaulabs/cosmos/blob/v0.0.11/prototypes/native/preview/baseline.png) and accept individual values per server. Reset an exception at any time. The server stays unchanged.
- Look for the green circled check in **Updates** when a successful check finds no pending packages.

Quit COSMOS from the tray before upgrading. Earlier builds cannot open configurations with multiple profiles, renamed profiles, background preferences or kernel exceptions. Export each profile separately to move servers between desktops. New imports start paused.

### 0.0.11 commits

- 🛰️ **Monitoring** — Manage server profiles and inspect security findings ([bbfd8aa](https://github.com/kyaulabs/cosmos/commit/bbfd8aabe0e3c9d789a514f53588287ecd5e48ef))

## 0.0.10

Extended security checks now run hourly by default. Choose a different interval in [Settings → Monitoring](https://github.com/kyaulabs/cosmos/blob/v0.0.10/prototypes/native/preview/settings.png) on Windows or [Plasma](https://github.com/kyaulabs/cosmos/blob/v0.0.10/prototypes/native/preview/wayland/settings.png).

- Schedule the kernel baseline, AppArmor, auditd and pending `.pacnew` files every **1h, 3h, 6h, 12h, Daily or Weekly**.
- Keep failed units, the nftables loader, clock sync, log space and SSH activity on the service timer. COSMOS combines checks due together into one SSH session.
- See both timestamps in the [server report](https://github.com/kyaulabs/cosmos/blob/v0.0.10/prototypes/native/preview/security-report.png). **Check now** in Security refreshes both sets without changing the package schedule.
- Resume each timer from encrypted local observations after a restart. Inventory transfers leave schedules and results on the original desktop.

Quit COSMOS from the tray before upgrading. Existing profiles default to hourly extended checks. COSMOS uses the last successful v0.0.9 service poll as the starting point. Before downgrading, save **1h** for extended checks so v0.0.9 can read the profile. Older versions may need to refresh cached results.

### 0.0.10 commits

- 🛡️ **Monitoring** — Schedule extended security checks independently ([8666d81](https://github.com/kyaulabs/cosmos/commit/8666d8159e85ee5d420ef83042acc9088e2f4232))

## 0.0.9

The new [Security view](https://github.com/kyaulabs/cosmos/blob/v0.0.9/prototypes/native/preview/security.png) shows which servers need a closer look. COSMOS remembers recent results across restarts and ships smaller executables on Windows and Linux.

- Select a server to open its [full report](https://github.com/kyaulabs/cosmos/blob/v0.0.9/prototypes/native/preview/security-report.png). The [Security tab](https://github.com/kyaulabs/cosmos/blob/v0.0.9/prototypes/native/preview/security-panel.png) shows eight read-only checks and a 24-hour SSH activity chart. Select the chart to review the events.
- Service and update schedules resume from their own timestamps. The encrypted local cache keeps up to 200 SSH events from the last 24 hours. Server exports exclude these results.
- The server list groups Remote before Local and Bare metal before Virtual machines, then sorts by name. Click a column to override that order.
- SSH activity recognizes journal timestamps with colon-separated UTC offsets. Technical text can use locally installed Operator Mono italics.
- Release builds use UPX compression. The Windows ZIP still contains one executable and each Linux package includes the launcher and icon.

Quit COSMOS from the tray before upgrading. Existing profiles carry over. The first service check populates the new report. Missing permissions can leave checks unverified. COSMOS never requests elevated SSH access. To discard saved results, quit COSMOS and remove only `observations.cosmos` from the local configuration directory.

### 0.0.9 commits

- 🛡️ **Security** — Add fleet and individual protection reports ([4b3ab28](https://github.com/kyaulabs/cosmos/commit/4b3ab2879e93a8766deecf74e321c4aba52745db))
- 📦 **Packaging** — Compress Windows and Linux executables ([e977266](https://github.com/kyaulabs/cosmos/commit/e97726613ed7409880379e99b62a614f7a5bf70a))
- 🕒 **Monitoring** — Resume checks after restart and group server rows ([0bb76b9](https://github.com/kyaulabs/cosmos/commit/0bb76b9151db01a8c1d7e7430d8585dfb2ce86fc))
- 🔎 **SSH activity** — Read colon-separated UTC offsets ([5a56e9b](https://github.com/kyaulabs/cosmos/commit/5a56e9b27fac44f2df3c331ccdd74507fa3c5fe6))
- ✍️ **Fonts** — Use locally installed Operator Mono italics ([0e01723](https://github.com/kyaulabs/cosmos/commit/0e0172345df2ab972d45965410153d4c4c3794b3))

## 0.0.8

COSMOS now ships as a portable Windows ZIP and native packages for Arch Linux, Ubuntu 26.04 and Fedora 43 and 44. Take your server list between computers without moving desktop settings.

- Choose **Settings → [Import / Export](https://github.com/kyaulabs/cosmos/blob/v0.0.8/prototypes/native/preview/transfer.png)** to transfer Live SSH servers and their groups with a passphrase. Imports skip duplicates and start paused. SSH paths, schedules, observations and credentials stay local.
- Set package checks to **1h, 3h, 6h, 12h, Daily or Weekly**. The default is 6h, independent of service checks.
- [Updates](https://github.com/kyaulabs/cosmos/blob/v0.0.8/prototypes/native/preview/updates.png) labels AUR packages. COSMOS uses `checkupdates` for official packages and detects `paru` or `yay` for AUR queries. Set a helper per server or enter `none` to skip AUR requests.
- Open [SSH activity](https://github.com/kyaulabs/cosmos/blob/v0.0.8/prototypes/native/preview/ssh-activity.png) on a server to review up to 200 authentication events from the last 24 hours. Journal access is required. Failed logins alone do not establish a breach.

Exit COSMOS before upgrading. If you installed a per-user Linux launcher, run `./cosmos --remove-desktop` from the previous executable’s folder first. Existing profiles default to 6h and automatic AUR detection. Before downgrading to v0.0.7, restore 6h and clear any helper overrides. Keep transfer passphrases separate from their files.

### 0.0.8 commits

- 📦 **Packaging** — Build four native Linux packages from the source archive ([76b108f](https://github.com/kyaulabs/cosmos/commit/76b108fa5472c164d7a35c3cb154f9e3111a7fac))
- 🚀 **Monitoring** — Add update schedules, AUR packages and SSH activity ([c03d9af](https://github.com/kyaulabs/cosmos/commit/c03d9af2924d4ac925d37830a69c1b115324b491))
- 🔒 **Settings** — Transfer encrypted server inventories across platforms ([46b0f98](https://github.com/kyaulabs/cosmos/commit/46b0f98dd51bbed72cf06c94b48e947f74fcb158))

## 0.0.7

COSMOS now recognizes successful one-shot loads of `nftables.service`. A green **Loaded** status counts as healthy even when systemd reports the unit as inactive after it exits.

- COSMOS checks systemd execution details over ordinary SSH without sudo. **Loaded** confirms a successful run this boot. It cannot confirm that rules are still present or handling packets.
- Click any column heading in [Services](https://github.com/kyaulabs/cosmos/blob/v0.0.7/prototypes/native/preview/services.png) or [Updates](https://github.com/kyaulabs/cosmos/blob/v0.0.7/prototypes/native/preview/updates.png) to sort. Click again to reverse the order. Search and filters stay in place.
- Choose **5, 10, 15 or 30 minutes** for SSH and service checks in [Settings](https://github.com/kyaulabs/cosmos/blob/v0.0.7/prototypes/native/preview/settings.png). Repository updates still run hourly.

Choose **Exit COSMOS** before replacing the executable. Existing 30-second and 1-minute intervals move to the new 5-minute default. **Save 5 minutes before returning to v0.0.6.** Older builds cannot open profiles with longer intervals. Linux profiles from v0.0.3 and v0.0.4 upgrade to encrypted storage on first launch.

### 0.0.7 commits

- 🐛 **Monitor** — Recognize successful nftables one-shot loads ([76d31ef](https://github.com/kyaulabs/cosmos/commit/76d31ef5bba47a9cf3e259ed0e1bba064eed173f))
- 🚀 **Desktop** — Sort services and updates and extend check intervals ([432d7fc](https://github.com/kyaulabs/cosmos/commit/432d7fc84acab4be982f85055f56c5279dfd1d6d))

## 0.0.6

Keep one server row at home and away. Add a [WireGuard IP](https://github.com/kyaulabs/cosmos/blob/v0.0.6/prototypes/native/preview/wireguard-edit.png) and COSMOS will try it if the regular address cannot be reached. Both paths share history, counts and alerts.

- Find dual-address servers in the [WireGuard group](https://github.com/kyaulabs/cosmos/blob/v0.0.6/prototypes/native/preview/wireguard.png) or search for either address. The address that worked is lavender. Direct SSH shows **Online** and leaves the standby IP at normal brightness. A purple spiral before **Connected** means the fallback succeeded.
- Try it in Demo with `home.invalid` and `198.51.100.42`. In Live SSH, connect your tunnel separately. Authentication and host-key failures stop the check.
- The [Windows tray menu](https://github.com/kyaulabs/cosmos/blob/v0.0.6/prototypes/native/preview/tray-menu.png) has rounded corners without the bright frame. Plasma receives the COSMOS icon, a separator and a disabled **Check now** action when no check can start.

Choose **Exit COSMOS** before replacing the executable. Existing profiles open in v0.0.6. **After you save a WireGuard IP, older builds cannot read the profile.** Clear all fallback IPs in both workspaces before returning to v0.0.5. Linux profiles from v0.0.3 and v0.0.4 also upgrade to encrypted storage on first launch.

### 0.0.6 commits

- 🚀 **Desktop** — Distinguish an active fallback from direct SSH ([c4376b1](https://github.com/kyaulabs/cosmos/commit/c4376b1f0a1daf6bc372527b57cb090eff361845))
- 🚀 **Desktop** — Add WireGuard fallback and refine both tray menus ([0a9e31a](https://github.com/kyaulabs/cosmos/commit/0a9e31a131c2a95c476d28fbe3d7217daf8b8b67))
- 🐛 **Desktop** — Identify WireGuard connections with the purple spiral gate ([ed084d0](https://github.com/kyaulabs/cosmos/commit/ed084d0a3ea6813aff62fd0e690955a88c251d59))

## 0.0.5

Edit a server without repeating the SSH test. COSMOS now tests access only when you add a server or change **Hostname, IP or SSH alias**.

- Save names, groups, services, SSH users and ports while keeping history and pause state. The next scheduled check uses the new settings.
- On Linux, use **Ctrl+Left** or **Ctrl+Right** to move by word in any input. Add **Shift** to select text.
- On Windows, right-click the tray icon for a [dark menu](https://github.com/kyaulabs/cosmos/blob/v0.0.5/prototypes/native/preview/tray-menu.png) with the COSMOS icon and notification checkmark.
- On Arch Linux, systemd credentials encrypt settings, groups and server details for the current account and installation.

Choose **Exit COSMOS** in the tray before replacing the executable. **Linux v0.0.3 and v0.0.4 profiles upgrade in place on first launch.** Older builds cannot open the encrypted profile. If you need to roll back, keep a private backup of the old file before upgrading. It contains plaintext. Windows profiles stay in place.

### 0.0.5 commits

- 🐛 **Desktop** — Save server edits locally and improve keyboard and tray controls ([63a87a3](https://github.com/kyaulabs/cosmos/commit/63a87a3df3467db0ecf8fb5fbd2d480d66f4e020))
- 🚀 **Linux** — Encrypt local profiles with systemd credentials ([12c8e17](https://github.com/kyaulabs/cosmos/commit/12c8e171cfe71689872113dfb47e4adf82be9251))

## 0.0.4

Hover over the COSMOS tray icon on Windows or KDE Plasma 6 to see the new [status card](https://github.com/kyaulabs/cosmos/blob/v0.0.4/prototypes/native/preview/tray-card.png). A pixel-art sky sits above the online, issue and update counts.

- See how many servers are offline or paused without showing names or addresses. The red offline badge still takes priority over yellow alerts.
- Start typing in **Display name** as soon as you open **Add server**.
- On Arch Linux, choose the SSH executable in Settings and use your login shell’s SSH agent. Use **Install icon** to add the launcher and Dolphin icon.

Choose **Exit COSMOS** in the tray before replacing the executable. Your existing profile stays in place. On Linux, keep the executable at its registered path or run **Install icon** again after moving it.

### 0.0.4 commits

- 🚀 **Tray** — Draw the same status card on Windows and Plasma ([a1ea2ce](https://github.com/kyaulabs/cosmos/commit/a1ea2cedb3c370cdfed9091a54b093b843a56ef1))
- 🐛 **Tray** — Share the tooltip counts across desktops ([2f23bb9](https://github.com/kyaulabs/cosmos/commit/2f23bb941c2ae664c72ba16cc099ad9007f5dfd2))
- 🐛 **Servers** — Focus Display name on open ([fe1eff2](https://github.com/kyaulabs/cosmos/commit/fe1eff27e632f55b2e42ba1c5a18b46ef70b2ee6))
- 🐛 **Linux** — Find the SSH agent and register the desktop icon ([ba9b28f](https://github.com/kyaulabs/cosmos/commit/ba9b28fadff12790984d2a3d7daaf92608086aef))

## 0.0.3

COSMOS now runs on Arch Linux with KDE Plasma on Wayland. Both desktops share the same dashboard, monitoring logic and embedded typefaces.

- Open a native Wayland window and use the Plasma tray to check status, mute alerts or reopen the dashboard.
- Pick fish or bash and use your existing OpenSSH setup. Linux saves settings, servers and groups in an owner-only local profile.
- Get Selawik for the interface and DM Mono for addresses and versions in each download. No font installation is needed.

On Windows, choose **Exit COSMOS** in the tray and replace the previous executable. Your 0.0.2 profile stays in place. On Linux, start in Demo and add your servers in Live SSH. The Linux profile uses file permissions without encryption. Keep each profile on its original platform.

### 0.0.3 commits

- 🚀 **Desktop** — Share the monitor and embedded fonts across Windows and Plasma ([bde6b4c](https://github.com/kyaulabs/cosmos/commit/bde6b4c1acdb82ed16f5775b1acaef68e4ecd600))

## 0.0.2

COSMOS 0.0.2 remembers your settings, servers and groups between sessions. Windows encrypts the profile in `%LOCALAPPDATA%\COSMOS` for the signed-in user.

- Reopen the last workspace with group icons, service lists, paused servers, layout and alert preferences intact.
- Resume fresh checks for unpaused servers when starting in Live SSH. Switch to Demo before exiting to keep live checks stopped on the next launch.
- Generate public previews from built-in samples. Monitoring results, credentials and unsaved edits stay out of the profile.

Choose **Exit COSMOS** from the tray before replacing the previous executable. Version 0.0.1 kept settings and inventory in memory, so you will need to enter them once in 0.0.2.

### 0.0.2 commits

- 🚀 **Profile** — Remember settings and inventories between sessions ([e767b7e](https://github.com/kyaulabs/cosmos/commit/e767b7eeebcfa0afe032ca2606987c98c6092d80))

## 0.0.1

COSMOS 0.0.1 is the first Windows x64 prototype. Monitor Arch Linux servers from the system tray and open the dashboard to see which hosts need attention.

- Monitor SSH availability, systemd services, Linux kernel versions and Arch repository updates.
- Group servers, inspect check history and compare two desktop layouts.
- Use the existing MSYS2 login environment with fish or bash.
- Keep monitoring in the tray with offline and attention badges, notifications and a mute control.

Start with the sample servers in **Demo data**. Choose **Live SSH** to add your own servers. This version keeps settings and inventory in memory until you choose **Exit COSMOS** from the tray.

### 0.0.1 commits

- 🚀 **Prototype** — Introduce the native COSMOS monitor and prerelease pipeline ([44ab5d7](https://github.com/kyaulabs/cosmos/commit/44ab5d79a884e605a9a11ccbcabd3fbe49c84c7b))
- 🐛 **CI** — Validate new merge tips and enumerate source commits with Git ([762b4d5](https://github.com/kyaulabs/cosmos/commit/762b4d5be069c546bfcce2ffbdc7f344aadb17cd))
