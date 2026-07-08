# h1emu-patch-2016

Patch / injected client DLL (`dinput8.dll`) for the H1emu 2016 client. It hooks the
game's D3D11/DXGI `Present` and adds an in-game Dear ImGui overlay menu, plus a
server-driven UI protocol so server plugins can create controls on the client.

## What was added / changed

### In-game UI overlay (Dear ImGui + DX11)
- Hooks `IDXGISwapChain::Present` via MinHook and renders a Dear ImGui menu.
- Toggle the menu with:
  - `/ui` server plugin command
  - `UI::Toggle()` / `UI::SetVisible(true)` (C++)
- Default menu controls registered in `VCPatcher::Init()`:
  - Show zone packet logging
  - Show login packet logging
  - Verbose file logging
  - Open debug console

### C++ UI API (`SH2Proxy/UI.h`, `SH2Proxy/UI.cpp`)
Controls are registered once, then rendered by the overlay.

- `UI::AddToggle(label, bool*)`
- `UI::AddToggle(label, bool*, onChanged)`
- `UI::AddButton(label, onClick)`
- `UI::AddSlider(label, float*, min, max, onChanged)`
- Dynamic (server-created) variants that can be cleared separately:
  - `UI::AddDynamicToggle(...)`
  - `UI::AddDynamicButton(...)`
  - `UI::AddDynamicSlider(...)`
  - `UI::ClearDynamicControls()`

### Server-driven UI protocol (custom packets)
Server plugins cannot call client C++ directly, so the client parses raw custom
zone packets `0x99` and builds/clears ImGui controls:

| Packet | Meaning |
|--------|---------|
| `0x99 0x04` | Legacy "open UI" marker (ignored by client; menu no longer auto-opens) |
| `0x99 0x10 0x04 1` | Open the in-game UI menu |
| `0x99 0x10 0x04 0` | Close the in-game UI menu |
| `0x99 0x10 0x01` | Clear dynamic server/plugin controls |
| `0x99 0x10 0x02 <id:string> <label:string>` | Add a button |
| `0x99 0x10 0x03 <id:string> <label:string> <initial:byte>` | Add a toggle |
| `0x99 0x10 0x04 <visible:byte>` | Set menu visibility |
| `0x99 0x10 0x05 <id:string> <label:string> <initial:float> <min:float> <max:float>` | Add a slider |

When a player clicks a server-created control, the client sends a custom command
back to the zone server:

```text
!!h1custom!! 0A{"type":"toggle","id":"<id>","value":true}
!!h1custom!! 0A{"type":"button","id":"<id>","value":true}
!!h1custom!! 0A{"type":"slider","id":"<id>","value":25.000}
```

The `h1emu-ui` server plugin intercepts opcode `0A` and routes it to the
registered callback for that client/control ID.

Packet opcodes are defined in `H1Z1/enums.h` (`cPacketIdOpenUI`, `cPacketIdUiControl`).

### Server plugins (loaded server-side)
Located under the H1emu server `plugins/` folder (not in this repo):

- `h1emu-ui` — exposes `server.h1emuUi` with:
  - `open(client)`, `close(client)`, `setVisible(client, bool)`
  - `clear(client)`
  - `addButton(client, id, label, onClick)`
  - `addToggle(client, id, label, value, onChange)`
  - `addSlider(client, id, label, value, min, max, onChange)`
  - `rebuild(client, controls)`
- `h1emu-ui-example` — admin-only example (`/uiexample`) with:
  - God Mode toggle
  - Run Speed slider (1–100)
  - Time of Day slider (0–24h, sets `server.inGameTimeManager.time` and
    broadcasts `GameTimeSync`)
  - Connected players list (`Show All Connected Players`) with per-player
    actions: Kick, Silent Ban, Ban

All example/admin actions are gated on `client.permissionLevel >= 2` (ADMIN)
and send no UI data to non-admins.

## Build

Requires Visual Studio Build Tools 18 (toolset `v145`):

```bat
"C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\MSBuild\Current\Bin\MSBuild.exe" VCProxy.sln /p:Configuration=Release /p:Platform=x64 /p:PlatformToolset=v145 /m /v:minimal
```

Output: `x64\Release\dinput8.dll`

> Note: the project warns that the output directory lives under a temp folder;
> that is expected for this dev setup.

## Key files

| Path | Purpose |
|------|---------|
| `VCProxy.sln`, `SH2Proxy/SH2Proxy.vcxproj` | Build |
| `SH2Proxy/VCPatcher.cpp` | Hooks, custom packet handling, default UI |
| `SH2Proxy/UI.cpp`, `SH2Proxy/UI.h` | In-game control model / C++ API |
| `SH2Proxy/Overlay.cpp`, `SH2Proxy/Overlay.h` | Dear ImGui DX11/DXGI renderer |
| `SH2Proxy/Vendor/imgui` | Dear ImGui (vendored) |
| `H1Z1/enums.h` | H1emu custom packet IDs |
| `SH2Proxy/UI_API.md` | Detailed UI API docs |
