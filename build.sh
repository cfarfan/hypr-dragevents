#!/bin/bash
# Builds dragevents.so for the Hyprland that is installed now and installs it to
# ~/.local/share/hypr-dragevents/. Hyprland only loads a plugin built against its
# exact version, so run this again after every Hyprland update (on Omarchy,
# post-update-hook.sh does that).
set -euo pipefail

here=$(cd "$(dirname "$0")" && pwd)
out_dir="${XDG_DATA_HOME:-$HOME/.local/share}/hypr-dragevents"
mkdir -p "$here/build" "$out_dir"

g++ -shared -fPIC --no-gnu-unique -std=c++2b -O2 -g \
  "$here/dragevents.cpp" -o "$here/build/dragevents.so" \
  $(pkg-config --cflags pixman-1 libdrm hyprland pangocairo libinput libudev wayland-server xkbcommon)

# Install under a new name, then swap: Hyprland keeps the loaded file mapped.
install -m 0755 "$here/build/dragevents.so" "$out_dir/dragevents.so.new"
mv -f "$out_dir/dragevents.so.new" "$out_dir/dragevents.so"
pkg-config --modversion hyprland > "$out_dir/built-for"
echo "dragevents built for Hyprland $(cat "$out_dir/built-for"): $out_dir/dragevents.so"
