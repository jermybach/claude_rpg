#pragma once
#include "Core/CoreTypes.h"
#include "Core/Math/Math.h"
#include "Engine/Physics/Physics.h"

class InputSystem;
class WorldDB;
struct Actor;

// First-person player controller (docs/06 D10). Owns velocity integration
// (accel/friction/gravity/jump) and look; delegates collision movement to
// CharacterMover. Quake-lineage ground friction + acceleration model — feels
// immediate, no momentum sludge.
//
// TODO ROADMAP (PlayerController):
//  - [D10] walk/run/jump/crouch + interact raycast                  (done)
//  - [D11] carry StatsPart (hp) once the player becomes an Actor
//  - [D15] weapon fire hooks (hitscan from EyePos/Forward)
//  - [D17] hotkeys 1-9 -> inventory slots
//  - [ ]   crouch capsule resize + stand-up headroom check (eye-only now)
//  - [ ]   footstep events by distance accumulated on ground (D22 audio)

class PlayerController {
public:
    void Init();
    void Teleport(Vec3 feetPos, f32 radYaw);

    // One sim tick: look + move + interact probe. Call before rendering.
    void Update(InputSystem& input, WorldDB& world, f32 secDt);

    Vec3 EyePos() const;
    Vec3 Forward() const;
    Mat44 ViewMatrix() const;
    Vec3 FeetPos() const { return m_mover.FeetPos(); }
    bool IsGrounded() const { return m_mover.IsGrounded(); }

    // Set when Update saw an interactable under the crosshair within reach.
    Actor* InteractTarget() const { return m_pInteractTarget; }
    // Any actor under the crosshair within reach (usable or not) — debug tools.
    Actor* LookTarget() const { return m_pLookTarget; }

private:
    // ---- FEEL TWEAKABLES (docs/06 D10 feel-pass) ---------------------------
    // Speeds are on-ground horizontal targets in m/s.
    static constexpr f32 kfWalkSpeed    = 4.4f;    // FEEL: default move speed
    static constexpr f32 kfRunSpeed     = 7.2f;    // FEEL: LShift held
    static constexpr f32 kfCrouchSpeed  = 2.2f;    // FEEL: LCtrl held
    static constexpr f32 kfAccelGround  = 60.0f;   // FEEL: m/s^2 toward wish dir; higher = snappier starts
    static constexpr f32 kfAccelAir     = 9.0f;    // FEEL: air control authority
    static constexpr f32 kfFriction     = 9.0f;    // FEEL: ground velocity decay (1/s); higher = harder stops
    static constexpr f32 kfGravity      = 21.0f;   // FEEL: m/s^2. Heavier than 9.8 reads better in first person.
    static constexpr f32 kfJumpSpeed    = 7.0f;    // FEEL: launch velocity -> ~1.15 m apex with kfGravity
    static constexpr f32 kfEyeStand     = 1.68f;   // FEEL: eye height above feet, standing (capsule is 1.80)
    static constexpr f32 kfEyeCrouch    = 1.18f;   // FEEL: eye height crouched (visual-only crouch v1)
    static constexpr f32 kfEyeLerp      = 12.0f;   // FEEL: crouch/stand eye transition speed (1/s)
    static constexpr f32 kfMouseSens    = 0.0022f; // FEEL: radians per mouse count
    static constexpr f32 kfPitchLimit   = 1.55f;   // FEEL(safety): just shy of straight up/down (rad)
    static constexpr f32 kfInteractDist = 2.6f;    // FEEL: crosshair reach for doors/loot (m)
    // ------------------------------------------------------------------------

    CharacterMover m_mover;
    Vec3 m_velocity;
    f32  m_radYaw = 0;
    f32  m_radPitch = 0;
    f32  m_fEyeHeight = kfEyeStand;
    bool m_bCrouched = false;
    Actor* m_pInteractTarget = nullptr;
    Actor* m_pLookTarget = nullptr;
};
