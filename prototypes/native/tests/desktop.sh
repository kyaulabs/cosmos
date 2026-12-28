#!/usr/bin/env bash
set -euo pipefail
scratch=$(mktemp -d)
trap 'rm -rf -- "$scratch"' EXIT
export XDG_DATA_HOME="$scratch/data" XDG_CONFIG_HOME="$scratch/config"
app="$scratch/COSMOS 100% test"
cp dist/cosmos "$app"
entry="$XDG_DATA_HOME/applications/org.cosmos.Monitor.desktop"
icon="$XDG_DATA_HOME/icons/hicolor/256x256/apps/org.cosmos.Monitor.png"
mime="$XDG_DATA_HOME/mime/packages/org.cosmos.Monitor.xml"
"$app" --install-desktop
"$app" --install-desktop
desktop-file-validate "$entry"
grep -F 'Icon=org.cosmos.Monitor' "$entry"
grep -Fx 'X-GNOME-UsesNotifications=true' "$entry"
grep -F 'COSMOS 100%% test"' "$entry"
test -s "$icon"
test -s "$mime"
gio info -a standard::icon "$app" | grep -F 'org.cosmos.Monitor'
test ! -e "$XDG_CONFIG_HOME/cosmos/profile.cosmos"
gio info -a standard::content-type "$app" | grep -F 'application/x-cosmos-monitor'
if gio info -a standard::content-type /usr/bin/true | grep -Fq 'application/x-cosmos-monitor'; then
  exit 1
fi
"$app" --remove-desktop
test ! -e "$entry"
test ! -e "$icon"
test ! -e "$mime"
# A different launcher using the same ID must survive both operations.
printf 'unrelated launcher\n' > "$entry"
if "$app" --install-desktop || "$app" --remove-desktop; then exit 1; fi
grep -Fxq 'unrelated launcher' "$entry"
test ! -e "$icon"
test ! -e "$mime"
echo 'Desktop launcher, scoped executable icon and removal passed.'
