#!/usr/bin/env bash
# Runs only in the isolated CI desktop, as an unprivileged user on a private bus.
set -euo pipefail

if [[ ${1-} == session ]]; then
  trace="$XDG_RUNTIME_DIR/client.log"
  export XDG_CONFIG_HOME="$XDG_RUNTIME_DIR/config"
  WAYLAND_DEBUG=client /tmp/cosmos 2>"$trace" &
  app=$!
  trap 'kill "$app" 2>/dev/null || true' EXIT
  for _ in {1..150}; do
    if grep -Eq 'wl_keyboard[#@][0-9]+\.enter\(' "$trace" &&
        grep -Eq 'wl_buffer[#@][0-9]+\.release\(' "$trace"; then
      busctl --user --timeout=3s call org.cosmos.Monitor /Menu com.canonical.dbusmenu \
        Event isvu 5 clicked s test 0
      wait "$app"
      trap - EXIT
      echo "KWin focused the window, released a buffer and COSMOS exited from the tray."
      exit 0
    fi
    sleep 0.1
  done
  tail -60 "$trace"
  exit 1
fi

export XDG_RUNTIME_DIR
XDG_RUNTIME_DIR=$(mktemp -d)

if [[ ${1-} == gnome ]]; then
  # A separate bus keeps this GNOME session free of any Plasma tray watcher.
  export XDG_CURRENT_DESKTOP=GNOME XDG_SESSION_TYPE=wayland
  export GSETTINGS_BACKEND=memory LIBGL_ALWAYS_SOFTWARE=1
  timeout --kill-after=5 60 mutter --headless --wayland --no-x11 --virtual-monitor 1440x920 \
    -- /tmp/cosmos --smoke-gnome | tee "$XDG_RUNTIME_DIR/gnome.log"
  grep -Fxq 'GNOME Wayland frame delivery, tray fallback and window controls passed.' "$XDG_RUNTIME_DIR/gnome.log"
  exit 0
fi

# Use Weston for the frame clock. A virtual KWin output may never tick in a GPU-less container.
weston --backend=headless --shell=kiosk --renderer=pixman --width=1440 --height=920 \
  --socket=wayland-weston --no-config &
pid=$!
trap 'kill "$pid" 2>/dev/null || true' EXIT
for _ in {1..100}; do
  if [[ -S "$XDG_RUNTIME_DIR/wayland-weston" ]]; then break; fi
  sleep 0.1
done
WAYLAND_DISPLAY=wayland-weston timeout 20 /tmp/cosmos --smoke
kill "$pid"
wait "$pid" || true
trap - EXIT

# Run the ordinary application in Demo and let the compositor propagate the test status.
export LIBGL_ALWAYS_SOFTWARE=1
timeout 60 /tmp/kwin_wayland --virtual --socket wayland-cosmos --width 1440 --height 920 \
  --exit-with-session "/tmp/test-wayland.sh session"
