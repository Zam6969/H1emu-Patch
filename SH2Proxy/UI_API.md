# H1emu Patch UI API

The menu is registered from C++ and rendered by Dear ImGui in the DX11 overlay.

Open/close the menu with:

- `/ui` server plugin command
- `UI::Toggle()` / `UI::SetVisible(true)` from client code

## Include The API

```cpp
#include "UI.h"
```

Register controls once during startup, usually inside `VCPatcher::Init()` after hooks are created.

## Add A Toggle

A toggle binds directly to a `bool`. The menu updates the bool when clicked, and your code can read the bool anywhere.

```cpp
bool g_showEsp = false;

void RegisterMyMenu() {
    UI::AddToggle("Show ESP", &g_showEsp);
}

void SomeGameHook() {
    if (g_showEsp) {
        // draw/run your feature
    }
}
```

## Add A Toggle With Callback

Use the callback overload when changing the value should immediately run code.

```cpp
bool g_verboseLogs = false;

UI::AddToggle("Verbose logs", &g_verboseLogs, [](bool enabled) {
    printf("Verbose logs %s\n", enabled ? "enabled" : "disabled");
});
```

## Add A Button

A button runs a callback when clicked.

```cpp
UI::AddButton("Open debug console", []() {
    if (L) {
        executeLuaFunc_orig(L, "Console:Show", 0, 0);
    }
});
```

## Add A Slider

A slider binds directly to a `float` and can run a callback when changed.

```cpp
float g_runSpeed = 1.0f;

UI::AddSlider("Run speed", &g_runSpeed, 1.0f, 100.0f, [](float value) {
    printf("Run speed %.1f\n", value);
});
```

## Real Example From `VCPatcher::Init()`

```cpp
bool g_showPackets = true;
bool g_showLoginPackets = true;
bool g_verboseFiles = false;

UI::AddToggle("Show zone packet logging", &g_showPackets);
UI::AddToggle("Show login packet logging", &g_showLoginPackets);
UI::AddToggle("Verbose file logging", &g_verboseFiles);
UI::AddButton("Open debug console", []() {
    if (L) executeLuaFunc_orig(L, "Console:Show", 0, 0);
});
```

## Show Or Hide The Menu From Client Code

```cpp
UI::SetVisible(true);   // show
UI::SetVisible(false);  // hide
UI::Toggle();           // flip current state

if (UI::IsVisible()) {
    // menu is open
}
```

## Server Plugin API

The included server plugin is loaded server-side from `plugins/h1emu-ui`. It exposes helpers on the zone server object:

```js
server.h1emuUi.open(client);
server.h1emuUi.close(client);
server.h1emuUi.setVisible(client, true);
server.h1emuUi.clear(client);

server.h1emuUi.addToggle(client, "godmode", "God mode", false, (server, client, enabled) => {
    server.sendChatText(client, `God mode ${enabled ? "enabled" : "disabled"}`);
});

server.h1emuUi.addButton(client, "hello", "Say hello", (server, client) => {
    server.sendChatText(client, "Hello from the server plugin UI.");
});

server.h1emuUi.addSlider(client, "runspeed", "Run speed", 1, 1, 100, (server, client, value) => {
    server.sendData(client, "ClientUpdate.ModifyMovementSpeed", { speed: value });
});
```

Use `rebuild` when you want to replace the player's dynamic menu in one call:

```js
server.h1emuUi.rebuild(client, [
    {
        type: "toggle",
        id: "packet_logs",
        label: "Packet logs",
        value: false,
        onChange: (server, client, enabled) => server.sendChatText(client, `Packet logs: ${enabled}`),
    },
    {
        type: "button",
        id: "spawn_item",
        label: "Spawn item",
        onClick: (server, client) => server.sendChatText(client, "Spawn clicked."),
    },
    {
        type: "slider",
        id: "run_speed",
        label: "Run speed",
        value: 1,
        min: 1,
        max: 100,
        onChange: (server, client, value) => server.sendChatText(client, `Run speed: ${value}`),
    },
]);
```

The included plugin also registers `/ui`, which opens the client menu.

An example plugin is included at `plugins/h1emu-ui-example`. Use `/uiexample` as an admin to open a menu with `God Mode`, a `Run Speed` slider from `1` to `100`, a `Time of Day` slider from `0` to `24` hours, and a player-management submenu. The player submenu has `Show All Connected Players`, clickable player names, and selected-player actions for `Kick`, `Silent Ban`, and `Ban`.

## Raw Packet Protocol

The client patch handles these custom zone packets:

- `0x99 0x04`: legacy marker, ignored (menu does NOT auto-open on join).
- `0x99 0x10 0x04 1`: open the menu.
- `0x99 0x10 0x04 0`: close the menu.
- `0x99 0x10 0x01`: clear dynamic server/plugin controls.
- `0x99 0x10 0x02 <id:string> <label:string>`: add a button.
- `0x99 0x10 0x03 <id:string> <label:string> <initial:byte>`: add a toggle.
- `0x99 0x10 0x04 <visible:byte>`: set menu visibility.
- `0x99 0x10 0x05 <id:string> <label:string> <initial:float> <min:float> <max:float>`: add a slider.

When a player clicks a server-created control, the client sends a custom command back to the zone server:

```text
!!h1custom!! 0A{"type":"toggle","id":"godmode","value":true}
!!h1custom!! 0A{"type":"button","id":"hello","value":true}
!!h1custom!! 0A{"type":"slider","id":"runspeed","value":25.000}
```

`plugins/h1emu-ui` intercepts opcode `0A` and routes it to the callback registered for that client/control ID.

## Notes

- Add controls once, not every frame.
- Keep the backing `bool` alive for the lifetime of the menu. Global/static bools are best.
- Button callbacks run on the render thread, so keep them short and avoid blocking work.
- Toggle callbacks also run on the render thread.
- Server plugin callbacks run server-side in Node.js after the client event packet arrives.
- The UI renders only after the DX11 swapchain hook initializes.
