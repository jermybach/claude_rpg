#pragma once
#include "Core/CoreTypes.h"
#include "Core/Math/Math.h"
#include "Core/String/String.h"
#include "Core/Containers/TArray.h"

// Remappable action input, Enhanced-Input-lite (docs/03 §12). Two layers:
//   RAW   — scancode/button/mouse state fed by the platform loop (D3, done).
//   ACTION— named actions resolved through a stack of contexts; topmost
//           consuming context stops propagation (Console > Menu > Dialogue >
//           Gameplay). Bindings from Data/Base/input.json overlaid by
//           user_input.json (same last-write-wins idea as records).
//
// Scancodes are SDL scancode values passed as plain u32 — SDL headers never
// appear here (the client loop is the only SDL-facing code).
//
// TODO ROADMAP (Input):
//  - [D3]  raw state: key/mouse edges + deltas                       (done)
//  - [D6]  action resolution + context stack + JSON bindings; fly camera
//  - [D17] hotkeys 1-9 as actions bound to inventory slots
//  - [ ]   gamepad device layer (design supports it; slice is kb/m only)
//  - [ ]   rebind UI (post-slice; remap via JSON/console until then)

inline constexpr u32 kcScancodes = 512;
inline constexpr u32 kcMouseButtons = 5;

// Scancode constants for engine/game code. Values are USB HID usage ids —
// identical to SDL scancodes by design, so the client's SDL pump needs no
// translation table and Game never includes SDL headers.
namespace Key {
    inline constexpr u32 A = 4, B = 5, C = 6, D = 7, E = 8, F = 9, Q = 20, R = 21, S = 22, W = 26;
    inline constexpr u32 Num1 = 30, Num9 = 38;          // 1..9 are contiguous
    inline constexpr u32 Space = 44, Tab = 43, Grave = 53;
    inline constexpr u32 F5 = 62, F9 = 66;
    inline constexpr u32 LCtrl = 224, LShift = 225;
}
// Mouse button indices as fed by the client pump (SDL button - 1).
namespace MouseBtn {
    inline constexpr u32 Left = 0, Middle = 1, Right = 2;
}

enum class EActionTrigger : u8 { Pressed, Released, Held, Axis1D, Axis2D };

struct InputBinding {
    Name actionName;
    u32  scancode = 0;
    f32  fScale = 1.0f;        // axis contribution (-1 for the S in a WS pair)
};

class InputContext {
public:
    Name m_name;               // "Gameplay", "Menu", "Console"
    TArray<InputBinding> m_bindings;
    bool m_bBlocksLower = false;   // menus swallow everything below them
};

class InputSystem {
public:
    static InputSystem& Get();

    // -- platform loop feed (client owns the SDL event pump) --
    void BeginFrame();                          // clears per-frame edges + deltas
    void OnKey(u32 scancode, bool bDown);
    void OnMouseButton(u32 iButton, bool bDown);
    void OnMouseMotion(f32 dx, f32 dy);
    void OnMouseWheel(f32 dy);

    // -- raw queries --
    bool IsKeyDown(u32 scancode) const      { return scancode < kcScancodes && m_abKeyDown[scancode]; }
    bool WasKeyPressed(u32 scancode) const  { return scancode < kcScancodes && m_abKeyPressed[scancode]; }
    bool WasKeyReleased(u32 scancode) const { return scancode < kcScancodes && m_abKeyReleased[scancode]; }
    bool IsMouseDown(u32 iButton) const     { return iButton < kcMouseButtons && m_abMouseDown[iButton]; }
    bool WasMousePressed(u32 iButton) const { return iButton < kcMouseButtons && m_abMousePressed[iButton]; }
    Vec2 MouseDelta() const                 { return m_v2MouseDelta; }
    f32  WheelDelta() const                 { return m_fWheelDelta; }

    // -- action layer (TODO D6: resolves through m_contextStack) --
    bool WasTriggered(Name action) const;
    f32  AxisValue(Name action) const;

private:
    bool m_abKeyDown[kcScancodes] = {};
    bool m_abKeyPressed[kcScancodes] = {};
    bool m_abKeyReleased[kcScancodes] = {};
    bool m_abMouseDown[kcMouseButtons] = {};
    bool m_abMousePressed[kcMouseButtons] = {};
    Vec2 m_v2MouseDelta;
    f32  m_fWheelDelta = 0;
    TArray<InputContext> m_contextStack;
};
