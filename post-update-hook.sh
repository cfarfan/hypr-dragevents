#!/bin/bash
# Omarchy post-update hook: rebuild the dragevents Hyprland plugin when the
# installed Hyprland is not the one it was built for. The new build loads at
# the next Hyprland start.
built_for_file="${XDG_DATA_HOME:-$HOME/.local/share}/hypr-dragevents/built-for"
installed=$(pkg-config --modversion hyprland 2>/dev/null) || exit 0
[[ -f $built_for_file && $(cat "$built_for_file") == "$installed" ]] && exit 0

if "$HOME/src/hypr-dragevents/build.sh" >/tmp/hypr-dragevents-build.log 2>&1; then
  notify-send -t 4000 "hypr-dragevents" "Rebuilt the plugin for Hyprland $installed. It loads at the next Hyprland start."
else
  notify-send -u critical "hypr-dragevents" "Could not rebuild the plugin for Hyprland $installed; see /tmp/hypr-dragevents-build.log."
fi
