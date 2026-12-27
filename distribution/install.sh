#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
[[ $EUID != 0 ]] || { echo 'Run as your normal desktop user, without sudo.'; exit 1; }
sha256sum --check --quiet SHA256SUMS
for tool in omarchy omarchy-launch-or-focus foot python3; do
  command -v "$tool" >/dev/null || { echo "Missing $tool. See README.md."; exit 1; }
done
/usr/bin/python3 -I -c 'import gi,os; gi.require_version("Gtk","4.0"); from gi.repository import Gtk; assert hasattr(os,"pidfd_open")'
omarchy plugin validate "$PWD/pukekohetech.relay"
binary=app/codex-relay
case "${1:-}" in
  --build) bash source/bin/build; binary=source/build/codex-relay ;;
  '') [[ $(uname -m) == x86_64 ]] || { echo 'Use bash install.sh --build'; exit 1; } ;;
  *) echo 'Usage: bash install.sh [--build]'; exit 1 ;;
esac
if ldd "$binary" 2>&1 | grep 'not found'; then echo 'Check Qt packages or use --build.'; exit 1; fi
prefix=$HOME/.local
plugin=${XDG_CONFIG_HOME:-$HOME/.config}/omarchy/plugins/pukekohetech.relay
desktop=$prefix/share/applications/codex-relay.desktop
icon=$prefix/share/icons/hicolor/scalable/apps/codex-relay.svg
for target in "$prefix/bin/codex-relay" "$desktop" "$icon" "$plugin"; do
  if [[ -e $target || -L $target ]]; then echo "Already present: $target. Back up the existing installation first."; exit 1; fi
done
install -Dm755 "$binary" "$prefix/bin/codex-relay"
install -Dm644 source/share/codex-relay.desktop "$desktop"
install -Dm644 source/share/codex-relay.svg "$icon"
mkdir -p "$(dirname "$plugin")"
cp -R pukekohetech.relay "$plugin"
echo 'Installed Codex Relay. Launch it from your app menu.'
if [[ ${RELAY_SKIP_BAR:-0} != 1 ]]; then
  omarchy bar put pukekohetech.relay --section right || echo 'Add the Codex Relay widget manually in Omarchy bar settings.'
fi
