// dragevents: Hyprland plugin that publishes window drags to the Lua config.
//
//   hl.on("dragevents.start",  function(window, mode, x, y) end)
//   hl.on("dragevents.motion", function(window, mode, x, y) end)
//   hl.on("dragevents.end",    function(window, mode, x, y) end)
//
// window is the dragged window, mode "move" or "resize", x/y the pointer in
// global logical coordinates. Every window drag goes through Hyprland's drag
// controller (Super + drag, titlebar drags from plugins, ...), so this listens
// to its motion and ended signals rather than hooking any function.

#include <hyprland/src/plugins/PluginAPI.hpp>
#include <hyprland/src/event/EventBus.hpp>
#include <hyprland/src/layout/LayoutManager.hpp>
#include <hyprland/src/layout/target/Target.hpp>
#include <hyprland/src/managers/input/InputManager.hpp>
#include <hyprland/src/desktop/view/window/Window.hpp>
#include <hyprland/src/desktop/state/FocusState.hpp>

#include <string>
#include <vector>

using CustomEvent = Event::CEventBus::CCustomEvent;

namespace {
    HANDLE               g_handle = nullptr;

    SP<CustomEvent>      g_start;
    SP<CustomEvent>      g_motion;
    SP<CustomEvent>      g_end;

    CHyprSignalListener  g_motionListener;
    CHyprSignalListener  g_endedListener;
    CHyprSignalListener  g_mouseMoveListener;
    CHyprSignalListener  g_tickListener;
    CHyprSignalListener  g_reloadListener;

    // Failures show as a Hyprland notification.
    void debug(const std::string& line) {
        HyprlandAPI::addNotification(g_handle, "[dragevents] " + line, CHyprColor{1.0, 0.3, 0.3, 1.0}, 5000);
    }

    // The drag in progress: its window and mode, read when it starts, since the
    // controller may have let go of its target by the time "ended" fires.
    bool                 g_dragging = false;
    PHLWINDOWREF         g_window;
    std::string          g_mode;

    std::string modeName(eMouseBindMode mode) {
        switch (mode) {
            case MBIND_MOVE: return "move";
            case MBIND_RESIZE:
            case MBIND_RESIZE_BLOCK_RATIO:
            case MBIND_RESIZE_FORCE_RATIO: return "resize";
            default: return "other";
        }
    }

    void emit(const SP<CustomEvent>& event) {
        if (!event || !g_window)
            return;
        const auto pos    = g_pInputManager->getMouseCoordsInternal();
        const auto result = event->emit({g_window, g_mode, pos.x, pos.y});
        if (!result)
            debug("emit " + event->m_name + " failed: " + result.error());
    }

    // The drag controller has a target exactly while a drag is in progress.
    PHLWINDOW currentDragWindow() {
        const auto& controller = g_layoutManager->dragController();
        if (!controller)
            return nullptr;
        const auto target = controller->target();
        return target ? target->window() : nullptr;
    }

    void poll(const char* from) {
        const auto window = currentDragWindow();
        if (!g_dragging && window) {
            g_dragging = true;
            g_window   = window;
            g_mode     = modeName(g_layoutManager->dragController()->mode());
            emit(g_start);
        } else if (g_dragging && !window) {
            emit(g_end);
            g_dragging = false;
            g_window.reset();
            g_mode.clear();
        } else if (g_dragging) {
            emit(g_motion);
        }
    }

    void onMotion() {
        const auto& controller = g_layoutManager->dragController();
        if (!controller)
            return;

        if (!g_dragging) {
            const auto target = controller->target();
            if (!target)
                return;
            const auto window = target->window();
            if (!window)
                return;
            g_dragging = true;
            g_window   = window;
            g_mode     = modeName(controller->mode());
            emit(g_start);
        }

        emit(g_motion);
    }

    void onEnded() {
        if (!g_dragging)
            return;
        emit(g_end);
        g_dragging = false;
        g_window.reset();
        g_mode.clear();
    }

    // hl.plugin.dragevents.test(): a start, motion and end for the focused
    // window, to check the Lua side without dragging anything.
    int luaTest(lua_State*) {
        const auto window = g_pInputManager ? Desktop::focusState()->window() : nullptr;
        if (!window)
            return 0;
        const bool   was = g_dragging;
        PHLWINDOWREF prev = g_window;
        std::string  prevMode = g_mode;
        g_window = window;
        g_mode   = "test";
        emit(g_start);
        emit(g_motion);
        emit(g_end);
        g_dragging = was;
        g_window   = prev;
        g_mode     = prevMode;
        return 0;
    }

    SP<CustomEvent> makeEvent(const std::string& name) {
        using T  = CustomEvent::eType;
        auto ev  = makeShared<CustomEvent>(name, std::vector<T>{T::TYPE_WINDOW, T::TYPE_STRING, T::TYPE_DOUBLE, T::TYPE_DOUBLE});
        if (!HyprlandAPI::addEvent(g_handle, ev))
            HyprlandAPI::addNotification(g_handle, "[dragevents] could not register " + name, CHyprColor{1.0, 0.3, 0.3, 1.0}, 5000);
        return ev;
    }
}

// Hyprland 0.57 builds a new Lua event handler on every config reload, and a
// handler only connects plugin events registered while it exists: after a
// reload hl.on("dragevents.*") is accepted but never called. Registering the
// events again once the reload is done hands them to the new handler.
static void reregisterEvents() {
    for (auto* ev : {&g_start, &g_motion, &g_end}) {
        if (!*ev)
            continue;
        HyprlandAPI::removeEvent(g_handle, (*ev)->m_name);
        if (!HyprlandAPI::addEvent(g_handle, *ev))
            debug("re-register failed: " + (*ev)->m_name);
    }
}

APICALL EXPORT std::string PLUGIN_API_VERSION() {
    return HYPRLAND_API_VERSION;
}

APICALL EXPORT PLUGIN_DESCRIPTION_INFO PLUGIN_INIT(HANDLE handle) {
    g_handle = handle;

    const std::string HASH        = __hyprland_api_get_hash();
    const std::string CLIENT_HASH = __hyprland_api_get_client_hash();
    if (HASH != CLIENT_HASH) {
        HyprlandAPI::addNotification(handle, "[dragevents] built for another Hyprland version; rebuild it (~/src/hypr-dragevents/build.sh)",
                                     CHyprColor{1.0, 0.3, 0.3, 1.0}, 8000);
        throw std::runtime_error("[dragevents] version mismatch");
    }

    g_start  = makeEvent("dragevents.start");
    g_motion = makeEvent("dragevents.motion");
    g_end    = makeEvent("dragevents.end");

    const auto& controller = g_layoutManager->dragController();
    g_motionListener       = controller->m_events.motion.listen([] { onMotion(); });
    g_endedListener        = controller->m_events.ended.listen([] { onEnded(); });

    // Not every build emits the controller's signals, so also look at its state
    // on every pointer move, and on each tick while a drag is open (the release
    // that ends it comes with no move).
    g_mouseMoveListener = Event::bus()->m_events.input.mouse.move.listen([] { poll("move"); });
    g_tickListener      = Event::bus()->m_events.tick.listen([] {
        if (g_dragging)
            poll("tick");
    });
    g_reloadListener = Event::bus()->m_events.config.reloaded.listen([] { reregisterEvents(); });

    HyprlandAPI::addLuaFunction(handle, "dragevents", "test", luaTest);

    return {"dragevents", "Publishes window drag start, motion and end to the Lua config", "cfarfan", "1.0.0"};
}

APICALL EXPORT void PLUGIN_EXIT() {
    HyprlandAPI::removeLuaFunction(g_handle, "dragevents", "test");
    g_motionListener.reset();
    g_endedListener.reset();
    g_mouseMoveListener.reset();
    g_tickListener.reset();
    g_reloadListener.reset();
    HyprlandAPI::removeEvent(g_handle, "dragevents.start");
    HyprlandAPI::removeEvent(g_handle, "dragevents.motion");
    HyprlandAPI::removeEvent(g_handle, "dragevents.end");
    g_start.reset();
    g_motion.reset();
    g_end.reset();
}
