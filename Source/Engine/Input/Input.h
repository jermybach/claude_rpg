#pragma once
#include "Core/CoreTypes.h"
#include "Core/Math/Math.h"
#include "Core/String/String.h"
#include "Core/Containers/TArray.h"

// Remappable action input, Enhanced-Input-lite (docs/03 §12). Contexts stack;
// topmost context consuming an event stops propagation (Console > Menu >
// Dialogue > Gameplay). Bindings come from Data/Base/input.json overlaid by
// user_input.json (same last-write-wins idea as records).
//
// TODO ROADMAP (Input):
//  - [D3]  SDL event pump -> raw key/mouse state; quit/resize routing
//  - [D6]  action resolution + context stack + JSON bindings; fly camera uses it
//  - [D17] hotkeys 1-9 as actions bound to inventory slots
//  - [ ]   gamepad device layer (design supports it; slice is kb/m only)
//  - [ ]   rebind UI (post-slice; remap via JSON/console until then)

enum class EActionTrigger : u8 { Pressed, Released, Held, Axis1D, Axis2D };

struct InputAction {
    Name name;                 // "Fire", "Move", "Interact"
    EActionTrigger eTrigger = EActionTrigger::Pressed;
    bool bTriggered = false;   // edge for Pressed/Released, level for Held
    f32  fValue = 0;
    Vec2 v2Value;
};

struct InputBinding {
    Name actionName;
    u32  scancode = 0;         // SDL scancode or mouse button id (wrapped)
    f32  fScale = 1.0f;        // axis contribution (-1 for S in WS pair)
};

class InputContext {
public:
    Name m_name;               // "Gameplay", "Menu", "Console"
    TArray<InputBinding> m_bindings;
    bool m_bBlocksLower = false;   // menus swallow everything below them
};

class InputSystem {
public:
    // TODO(D3/D6): Pump(), PushContext/PopContext, WasTriggered(Name),
    //              AxisValue(Name), LoadBindings(json)
    bool WasTriggered(Name action) const;
    TArray<InputContext> m_stack;
};
