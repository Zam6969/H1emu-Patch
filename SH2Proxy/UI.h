#pragma once
#include <windows.h>
#include <string>
#include <functional>
#include <vector>

// ---------------------------------------------------------------------------
// UI - in-game menu control model
//
// Controls are registered once (typically from VCPatcher::Init). The actual
// rendering and mouse input are handled by the Overlay module, which reads
// this model. UI::Toggle() flips visibility (driven by a hotkey and by the
// server "/ui" packet).
// ---------------------------------------------------------------------------

namespace UI {

struct Control {
    enum Type { Toggle, Button, Slider } type;
    std::string label;
    bool* boolState;              // Toggle
    float* floatState;            // Slider
    float minValue;               // Slider
    float maxValue;               // Slider
    std::function<void()> action; // Button
    std::function<void(bool)> onToggleChanged; // Optional Toggle callback
    std::function<void(float)> onSliderChanged; // Optional Slider callback
    bool dynamicControl;          // Server/plugin-created controls can be cleared separately
};

// Checkbox bound directly to a bool. The renderer reads/writes the bool live.
void AddToggle(const std::string& label, bool* state);

// Checkbox bound to a bool with an optional callback when the user changes it.
void AddToggle(const std::string& label, bool* state, std::function<void(bool)> onChanged);

// Button that runs a callback when clicked.
void AddButton(const std::string& label, std::function<void()> onClick);

// Slider bound directly to a float.
void AddSlider(const std::string& label, float* state, float minValue, float maxValue, std::function<void(float)> onChanged);

// Dynamic controls are intended for server/plugin-created menus.
void AddDynamicToggle(const std::string& label, bool* state, std::function<void(bool)> onChanged);
void AddDynamicButton(const std::string& label, std::function<void()> onClick);
void AddDynamicSlider(const std::string& label, float* state, float minValue, float maxValue, std::function<void(float)> onChanged);
void ClearDynamicControls();

// Show/hide the overlay. Safe to call from any thread.
void Toggle();
void SetVisible(bool v);
bool IsVisible();

// Read-only access for the renderer.
const std::vector<Control>& GetControls();
std::vector<Control> GetControlsSnapshot();

// Install the Ctrl+Shift+M hotkey that toggles visibility. Call once at init.
void InitInput();

} // namespace UI
