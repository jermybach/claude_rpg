#pragma once
#include "Core/CoreTypes.h"
#include <cmath>

// Minimal math kit — grows on demand. Right-handed, +Y up, -Z forward (glTF).
//
// TODO ROADMAP (Math):
//  - [D4]  Mat44 perspective/lookat for renderer
//  - [ ]   AABB, Frustum + cull test (D6 visibility)
//  - [ ]   SIMD pass once profiles justify it (Vec4/Mat44 first)
//  - [ ]   spline/easing helpers for camera + UI

inline constexpr f32 kPi = 3.14159265358979323846f;
inline f32 RadFromDeg(f32 deg) { return deg * (kPi / 180.0f); }
inline f32 DegFromRad(f32 rad) { return rad * (180.0f / kPi); }
template <typename T> T Min(T a, T b) { return a < b ? a : b; }
template <typename T> T Max(T a, T b) { return a > b ? a : b; }
template <typename T> T Clamp(T v, T lo, T hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline f32 Lerp(f32 a, f32 b, f32 t) { return a + (b - a) * t; }

struct Vec2 { f32 x = 0, y = 0; };

struct Vec3 {
    f32 x = 0, y = 0, z = 0;
    Vec3 operator+(Vec3 v) const { return { x + v.x, y + v.y, z + v.z }; }
    Vec3 operator-(Vec3 v) const { return { x - v.x, y - v.y, z - v.z }; }
    Vec3 operator*(f32 s) const  { return { x * s, y * s, z * s }; }
    f32  Dot(Vec3 v) const       { return x * v.x + y * v.y + z * v.z; }
    Vec3 Cross(Vec3 v) const     { return { y * v.z - z * v.y, z * v.x - x * v.z, x * v.y - y * v.x }; }
    f32  Length() const          { return sqrtf(Dot(*this)); }
    Vec3 Normalized() const      { f32 l = Length(); return l > 1e-6f ? *this * (1.0f / l) : Vec3{}; }
};

struct Vec4 { f32 x = 0, y = 0, z = 0, w = 0; };

struct Quat {
    f32 x = 0, y = 0, z = 0, w = 1;
    static Quat FromAxisAngle(Vec3 axis, f32 rad)
    {
        f32 s = sinf(rad * 0.5f);
        return { axis.x * s, axis.y * s, axis.z * s, cosf(rad * 0.5f) };
    }
    Quat operator*(Quat q) const
    {
        return { w * q.x + x * q.w + y * q.z - z * q.y,
                 w * q.y - x * q.z + y * q.w + z * q.x,
                 w * q.z + x * q.y - y * q.x + z * q.w,
                 w * q.w - x * q.x - y * q.y - z * q.z };
    }
    Vec3 Rotate(Vec3 v) const
    {
        Vec3 u{ x, y, z };
        Vec3 uv = u.Cross(v);
        return v + (uv * w + u.Cross(uv)) * 2.0f;
    }
};

struct Mat44 {
    f32 m[4][4] = { { 1, 0, 0, 0 }, { 0, 1, 0, 0 }, { 0, 0, 1, 0 }, { 0, 0, 0, 1 } };
    // TODO(D4): Mul, Perspective, LookAt, FromTransform — with renderer bring-up
};

struct Transform {
    Vec3 pos;
    Quat rot;
    f32  scale = 1.0f;    // uniform scale only — non-uniform breaks physics/nav assumptions
};
