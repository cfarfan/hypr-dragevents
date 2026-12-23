# hypr-dragevents

A small Hyprland plugin that tells your Lua config when a window is dragged:

```lua
hl.on("dragevents.start",  function(window, mode, x, y) end)  -- mode: "move" or "resize"
hl.on("dragevents.motion", function(window, mode, x, y) end)  -- x, y: pointer, global logical px
hl.on("dragevents.end",    function(window, mode, x, y) end)
hl.plugin.dragevents.test()  -- fires a fake start/motion/end for the focused window
```

Hyprland's Lua config has no drag events, and window drags (Super + drag, titlebar
drags from plugins such as hyprbars) take the mouse button away from every binding,
so a config can't otherwise tell when a drag starts or, above all, when it ends.

It was written for a Windows-style Snap (drag a window to an edge or corner, see a
preview, release to snap) on [Omarchy](https://omarchy.org/), but works with any
Hyprland 0.57 Lua config.

## How it works

Every window drag goes through Hyprland's drag controller. The plugin listens to
its `motion` and `ended` signals, and also checks whether it has a target on each
pointer move and tick. No functions are hooked.

## Requirements

- Hyprland **0.57** with the Lua config (`hyprland.lua`)
- Hyprland headers (`/usr/include/hyprland`; on Arch they come with `hyprland`)
- `g++`, `pkg-config`

## Install

```bash
git clone https://github.com/cfarfan/hypr-dragevents.git ~/src/hypr-dragevents
~/src/hypr-dragevents/build.sh
```

`build.sh` installs the plugin to `~/.local/share/hypr-dragevents/dragevents.so`.
Load it from your config and check that it loaded before subscribing:

```lua
local path = os.getenv("HOME") .. "/.local/share/hypr-dragevents/dragevents.so"
pcall(hl.plugin.load, path)

-- Config plugins load after the config has run, which then runs again, so the
-- first pass has no plugin yet. Subscribe only once it is there.
if hl.plugin.dragevents then
  hl.on("dragevents.end", function(window, mode, x, y)
    -- e.g. snap the window if (x, y) is at a screen edge
  end)
end
```

## Rebuilding after Hyprland updates

Hyprland only loads plugins built for its exact version. `post-update-hook.sh`
rebuilds when the installed Hyprland differs from the one the plugin was built
for. On Omarchy, run it after every update:

```bash
omarchy hook install post-update ~/src/hypr-dragevents/post-update-hook.sh
```

Elsewhere, run `build.sh` after updating Hyprland. The new build loads at the next
Hyprland start.

## Hyprland 0.57 workaround

Hyprland builds a new Lua event handler on every config reload, and the handler
only connects plugin events that were registered while it existed. After a reload,
`hl.on("dragevents.*")` is accepted but never called. The plugin works around this
by registering its events again on every `config.reloaded`.

## License

[MIT](LICENSE)
