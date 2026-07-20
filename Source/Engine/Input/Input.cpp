#include "Engine/Input/Input.h"
#include <cstring>

InputSystem& InputSystem::Get()
{
    static InputSystem s_input;
    return s_input;
}

void InputSystem::BeginFrame()
{
    memset(m_abKeyPressed, 0, sizeof(m_abKeyPressed));
    memset(m_abKeyReleased, 0, sizeof(m_abKeyReleased));
    memset(m_abMousePressed, 0, sizeof(m_abMousePressed));
    m_v2MouseDelta = Vec2{};
    m_fWheelDelta = 0;
}

void InputSystem::OnKey(u32 scancode, bool bDown)
{
    if (scancode >= kcScancodes) return;
    if (bDown && !m_abKeyDown[scancode]) m_abKeyPressed[scancode] = true;
    if (!bDown && m_abKeyDown[scancode]) m_abKeyReleased[scancode] = true;
    m_abKeyDown[scancode] = bDown;
}

void InputSystem::OnMouseButton(u32 iButton, bool bDown)
{
    if (iButton >= kcMouseButtons) return;
    if (bDown && !m_abMouseDown[iButton]) m_abMousePressed[iButton] = true;
    m_abMouseDown[iButton] = bDown;
}

void InputSystem::OnMouseMotion(f32 dx, f32 dy)
{
    m_v2MouseDelta.x += dx;
    m_v2MouseDelta.y += dy;
}

void InputSystem::OnMouseWheel(f32 dy) { m_fWheelDelta += dy; }

bool InputSystem::WasTriggered(Name /*action*/) const
{
    // TODO(D6): resolve through context stack bindings
    return false;
}

f32 InputSystem::AxisValue(Name /*action*/) const
{
    // TODO(D6)
    return 0;
}
