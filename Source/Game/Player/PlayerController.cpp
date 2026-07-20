#include "Game/Player/PlayerController.h"
#include "Engine/Actor/Actor.h"
#include "Engine/Actor/Parts.h"
#include "Engine/Input/Input.h"
#include "Engine/World/World.h"
#include <cmath>

void PlayerController::Init()
{
    CharacterMoverConfig config;      // defaults documented in Physics.h
    m_mover.Init(config);
}

void PlayerController::Teleport(Vec3 feetPos, f32 radYaw)
{
    m_mover.Teleport(feetPos);
    m_velocity = Vec3{};
    m_radYaw = radYaw;
    m_radPitch = 0;
}

Vec3 PlayerController::Forward() const
{
    f32 cp = cosf(m_radPitch);
    return { -sinf(m_radYaw) * cp, sinf(m_radPitch), -cosf(m_radYaw) * cp };
}

Vec3 PlayerController::EyePos() const
{
    Vec3 pos = m_mover.FeetPos();
    pos.y += m_fEyeHeight;
    return pos;
}

Mat44 PlayerController::ViewMatrix() const
{
    Vec3 eye = EyePos();
    return Mat44::LookAtRH(eye, eye + Forward(), { 0, 1, 0 });
}

void PlayerController::Update(InputSystem& input, WorldDB& world, f32 secDt)
{
    // -- look --
    Vec2 mouse = input.MouseDelta();
    m_radYaw -= mouse.x * kfMouseSens;
    m_radPitch = Clamp(m_radPitch - mouse.y * kfMouseSens, -kfPitchLimit, kfPitchLimit);

    // -- wish direction (yaw plane) --
    Vec3 fwdFlat{ -sinf(m_radYaw), 0, -cosf(m_radYaw) };
    Vec3 right{ -fwdFlat.z, 0, fwdFlat.x };
    Vec3 wish{};
    if (input.IsKeyDown(Key::W)) wish = wish + fwdFlat;
    if (input.IsKeyDown(Key::S)) wish = wish - fwdFlat;
    if (input.IsKeyDown(Key::D)) wish = wish + right;
    if (input.IsKeyDown(Key::A)) wish = wish - right;
    bool bHasWish = wish.Length() > 0.01f;
    if (bHasWish) wish = wish.Normalized();

    m_bCrouched = input.IsKeyDown(Key::LCtrl);
    f32 fTargetSpeed = m_bCrouched ? kfCrouchSpeed
                     : input.IsKeyDown(Key::LShift) ? kfRunSpeed : kfWalkSpeed;

    // -- horizontal velocity: exponential friction, then accelerate toward wish --
    bool bGrounded = m_mover.IsGrounded();
    Vec3 velH{ m_velocity.x, 0, m_velocity.z };
    if (bGrounded)
        velH = velH * (1.0f / (1.0f + kfFriction * secDt));
    if (bHasWish) {
        f32 fAccel = (bGrounded ? kfAccelGround : kfAccelAir);
        f32 fCurrent = velH.Dot(wish);
        f32 fAdd = Min(fAccel * secDt, Max(fTargetSpeed - fCurrent, 0.0f));
        velH = velH + wish * fAdd;
    }
    m_velocity.x = velH.x;
    m_velocity.z = velH.z;

    // -- vertical: gravity + jump --
    bool bJumpLift = false;
    if (bGrounded && input.WasKeyPressed(Key::Space)) {
        m_velocity.y = kfJumpSpeed;
        bJumpLift = true;
    }
    m_velocity.y -= kfGravity * secDt;

    // -- move through the world --
    if (PhysicsWorld* pPhysics = world.ActivePhysics())
        m_mover.Update(*pPhysics, m_velocity, secDt, bJumpLift);

    // -- crouch eye smoothing (visual-only crouch v1; capsule resize TODO) --
    f32 fEyeTarget = m_bCrouched ? kfEyeCrouch : kfEyeStand;
    m_fEyeHeight = Lerp(m_fEyeHeight, fEyeTarget, Min(kfEyeLerp * secDt, 1.0f));

    // -- interact probe: crosshair ray for the HUD prompt + E activation --
    m_pInteractTarget = nullptr;
    m_pLookTarget = nullptr;
    if (PhysicsWorld* pPhysics = world.ActivePhysics()) {
        Vec3 eye = EyePos();
        RayHit hit = pPhysics->RayCast(eye, eye + Forward() * kfInteractDist);
        if (hit.bHit && hit.pUserData) {
            auto* pActor = static_cast<Actor*>(hit.pUserData);
            m_pLookTarget = pActor;
            if (pActor->pUsable) m_pInteractTarget = pActor;
        }
    }
    if (m_pInteractTarget && input.WasKeyPressed(Key::E))
        world.Activate(*m_pInteractTarget);
}
