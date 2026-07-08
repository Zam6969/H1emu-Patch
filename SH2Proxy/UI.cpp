#include "stdafx.h"
#include "UI.h"

namespace UI {

// ---- internal state -------------------------------------------------------
static std::vector<Control> s_controls;
static CRITICAL_SECTION s_cs;
static bool s_csInit = false;
static bool s_visible = false;
static void EnsureCS() {
    if (!s_csInit) {
        InitializeCriticalSection(&s_cs);
        s_csInit = true;
    }
}

// ---- public API -----------------------------------------------------------
static void AddToggleInternal(const std::string& label, bool* state,
    std::function<void(bool)> onChanged, bool dynamicControl) {
    EnsureCS();
    EnterCriticalSection(&s_cs);
    s_controls.push_back({ Control::Toggle, label, state, nullptr, 0.0f, 0.0f, nullptr, onChanged, nullptr, dynamicControl });
    LeaveCriticalSection(&s_cs);
}

static void AddButtonInternal(const std::string& label, std::function<void()> onClick,
    bool dynamicControl) {
    EnsureCS();
    EnterCriticalSection(&s_cs);
    s_controls.push_back({ Control::Button, label, nullptr, nullptr, 0.0f, 0.0f, onClick, nullptr, nullptr, dynamicControl });
    LeaveCriticalSection(&s_cs);
}

static void AddSliderInternal(const std::string& label, float* state, float minValue, float maxValue,
    std::function<void(float)> onChanged, bool dynamicControl) {
    EnsureCS();
    EnterCriticalSection(&s_cs);
    s_controls.push_back({ Control::Slider, label, nullptr, state, minValue, maxValue, nullptr, nullptr, onChanged, dynamicControl });
    LeaveCriticalSection(&s_cs);
}

void AddToggle(const std::string& label, bool* state) {
    AddToggleInternal(label, state, nullptr, false);
}

void AddToggle(const std::string& label, bool* state, std::function<void(bool)> onChanged) {
    AddToggleInternal(label, state, onChanged, false);
}

void AddButton(const std::string& label, std::function<void()> onClick) {
    AddButtonInternal(label, onClick, false);
}

void AddSlider(const std::string& label, float* state, float minValue, float maxValue, std::function<void(float)> onChanged) {
    AddSliderInternal(label, state, minValue, maxValue, onChanged, false);
}

void AddDynamicToggle(const std::string& label, bool* state, std::function<void(bool)> onChanged) {
    AddToggleInternal(label, state, onChanged, true);
}

void AddDynamicButton(const std::string& label, std::function<void()> onClick) {
    AddButtonInternal(label, onClick, true);
}

void AddDynamicSlider(const std::string& label, float* state, float minValue, float maxValue, std::function<void(float)> onChanged) {
    AddSliderInternal(label, state, minValue, maxValue, onChanged, true);
}

void ClearDynamicControls() {
    EnsureCS();
    EnterCriticalSection(&s_cs);
    for (auto it = s_controls.begin(); it != s_controls.end();) {
        if (it->dynamicControl)
            it = s_controls.erase(it);
        else
            ++it;
    }
    LeaveCriticalSection(&s_cs);
}

void Toggle() {
    EnsureCS();
    EnterCriticalSection(&s_cs);
    s_visible = !s_visible;
    LeaveCriticalSection(&s_cs);
}

void SetVisible(bool v) {
    EnsureCS();
    EnterCriticalSection(&s_cs);
    s_visible = v;
    LeaveCriticalSection(&s_cs);
}

bool IsVisible() {
    return s_visible;
}

const std::vector<Control>& GetControls() {
    return s_controls;
}

std::vector<Control> GetControlsSnapshot() {
    EnsureCS();
    EnterCriticalSection(&s_cs);
    std::vector<Control> controls = s_controls;
    LeaveCriticalSection(&s_cs);
    return controls;
}

// ---- input init (kept for compatibility; no global hotkey) ----------------
void InitInput() {
}

} // namespace UI
