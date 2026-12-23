# COSMOS on Wayland

Start with Arch Linux x86-64 and KDE Plasma. Ship one native C++ executable with embedded artwork. Use the desktop's shared libraries, fonts, SSH client and existing agent. This keeps installation to one file without a separate application runtime or UI framework. A clean Plasma machine must pass the dependency check before claiming that target works.

Share inventory rules, service and package parsing, scheduling and badge priority. The Windows model currently uses `windows.h`, `GetTickCount64` and Windows string functions. Move those details behind platform interfaces and use UTF-8 and a monotonic clock in shared code. Leave the Windows renderer, tray and encrypted profile intact.

| Component | Linux implementation |
| --- | --- |
| Window | Use `libwayland-client` and [xdg-shell](https://wayland-book.com/xdg-shell-basics/xdg-toplevel.html). Generate protocol bindings at build time. Present double-buffered [shared memory surfaces](https://wayland.freedesktop.org/docs/html/apa.html) and honor compositor scaling. |
| Drawing and input | Draw into [Cairo image surfaces](https://www.cairographics.org/manual/cairo-Image-Surfaces.html). Use [PangoCairo](https://docs.gtk.org/PangoCairo/) for text and [libxkbcommon](https://xkbcommon.org/doc/current/) for keyboard layouts. COSMOS still owns text editing, clipboard handling, focus and accessibility. |
| Plasma tray | Use [sd-bus](https://www.freedesktop.org/software/systemd/man/latest/sd-bus.html) on the session bus. Implement KDE's [StatusNotifierItem](https://github.com/KDE/kstatusnotifieritem/blob/master/src/org.kde.StatusNotifierItem.xml) and a [D-Bus menu](https://specifications.freedesktop.org/status-notifier-item/latest-single/). Supply the embedded icon as pixels at multiple sizes with the existing red and yellow badges. Send [desktop notifications](https://specifications.freedesktop.org/notification/latest/) separately. |
| Monitoring | Start system OpenSSH through the selected login shell with a fixed argument vector. Keep fish as the default and bash as an option. Replace the MSYS2 folder picker with local tool checks. Reuse the user's SSH configuration and YubiKey agent. |
| Profile | Store inventory and preferences under [`$XDG_CONFIG_HOME/cosmos`](https://specifications.freedesktop.org/basedir/latest/) with a private directory and owner-only files. Evaluate desktop keyring support before storing real hosts. Keep previews independent of user data. |

Prototype the tray first with a synthetic inventory. Test click-to-restore, mute, exit, badge changes and recovery after Plasma restarts. Keep the window accessible whenever the tray host disappears. Then try the dashboard and a working server form at 100%, 150% and 200% scaling.

Measure the stripped executable with `stat` and inspect imported libraries with `readelf -d`. Record package requirements on a clean Plasma install, memory use and idle CPU with the window hidden. Compare those results with the Windows build before committing to a file-size target.
