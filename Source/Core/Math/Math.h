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

struct Transform;

// Row-major storage, ROW-VECTOR convention: v' = v * M, so compositions read
// left to right (world = S * R * T; clip = world * view * proj). Shaders declare
// row_major float4x4 and our memory uploads without transpose.
struct Mat44 {
    f32 m[4][4] = { { 1, 0, 0, 0 }, { 0, 1, 0, 0 }, { 0, 0, 1, 0 }, { 0, 0, 0, 1 } };

    Mat44 operator*(const Mat44& rhs) const
    {
        Mat44 r;
        for (u32 i = 0; i < 4; ++i)
            for (u32 j = 0; j < 4; ++j)
                r.m[i][j] = m[i][0] * rhs.m[0][j] + m[i][1] * rhs.m[1][j]
                          + m[i][2] * rhs.m[2][j] + m[i][3] * rhs.m[3][j];
        return r;
    }

    Mat44 Transposed() const
    {
        Mat44 r;
        for (u32 i = 0; i < 4; ++i)
            for (u32 j = 0; j < 4; ++j)
                r.m[i][j] = m[j][i];
        return r;
    }

    static Mat44 Translation(Vec3 t)
    {
        Mat44 r;
        r.m[3][0] = t.x; r.m[3][1] = t.y; r.m[3][2] = t.z;
        return r;
    }

    static Mat44 Scale(f32 s)
    {
        Mat44 r;
        r.m[0][0] = s; r.m[1][1] = s; r.m[2][2] = s;
        return r;
    }

    static Mat44 FromQuat(Quat q)
    {
        // Row-vector rotation = transpose of the column-vector form.
        Mat44 r;
        f32 xx = q.x * q.x, yy = q.y * q.y, zz = q.z * q.z;
        f32 xy = q.x * q.y, xz = q.x * q.z, yz = q.y * q.z;
        f32 wx = q.w * q.x, wy = q.w * q.y, wz = q.w * q.z;
        r.m[0][0] = 1 - 2 * (yy + zz); r.m[0][1] = 2 * (xy + wz);     r.m[0][2] = 2 * (xz - wy);
        r.m[1][0] = 2 * (xy - wz);     r.m[1][1] = 1 - 2 * (xx + zz); r.m[1][2] = 2 * (yz + wx);
        r.m[2][0] = 2 * (xz + wy);     r.m[2][1] = 2 * (yz - wx);     r.m[2][2] = 1 - 2 * (xx + yy);
        return r;
    }

    static Mat44 FromTransform(const Transform& t);   // S * R * T (defined after Transform)

    // Right-handed, depth 0..1 (D3D). Forward is -Z.
    static Mat44 PerspectiveFovRH(f32 radFovY, f32 aspect, f32 zNear, f32 zFar)
    {
        f32 ys = 1.0f / tanf(radFovY * 0.5f);
        f32 xs = ys / aspect;
        Mat44 r;
        r.m[0][0] = xs;
        r.m[1][1] = ys;
        r.m[2][2] = zFar / (zNear - zFar);      r.m[2][3] = -1.0f;
        r.m[3][2] = zNear * zFar / (zNear - zFar); r.m[3][3] = 0.0f;
        return r;
    }

    static Mat44 LookAtRH(Vec3 eye, Vec3 at, Vec3 up)
    {
        Vec3 zaxis = (eye - at).Normalized();
        Vec3 xaxis = up.Cross(zaxis).Normalized();
        Vec3 yaxis = zaxis.Cross(xaxis);
        Mat44 r;
        r.m[0][0] = xaxis.x; r.m[0][1] = yaxis.x; r.m[0][2] = zaxis.x;
        r.m[1][0] = xaxis.y; r.m[1][1] = yaxis.y; r.m[1][2] = zaxis.y;
        r.m[2][0] = xaxis.z; r.m[2][1] = yaxis.z; r.m[2][2] = zaxis.z;
        r.m[3][0] = -xaxis.Dot(eye); r.m[3][1] = -yaxis.Dot(eye); r.m[3][2] = -zaxis.Dot(eye);
        return r;
    }
};

inline Vec3 TransformPoint(const Mat44& mat, Vec3 v)
{
    return { v.x * mat.m[0][0] + v.y * mat.m[1][0] + v.z * mat.m[2][0] + mat.m[3][0],
             v.x * mat.m[0][1] + v.y * mat.m[1][1] + v.z * mat.m[2][1] + mat.m[3][1],
             v.x * mat.m[0][2] + v.y * mat.m[1][2] + v.z * mat.m[2][2] + mat.m[3][2] };
}

inline Vec4 TransformPoint4(const Mat44& mat, Vec3 v)
{
    return { v.x * mat.m[0][0] + v.y * mat.m[1][0] + v.z * mat.m[2][0] + mat.m[3][0],
             v.x * mat.m[0][1] + v.y * mat.m[1][1] + v.z * mat.m[2][1] + mat.m[3][1],
             v.x * mat.m[0][2] + v.y * mat.m[1][2] + v.z * mat.m[2][2] + mat.m[3][2],
             v.x * mat.m[0][3] + v.y * mat.m[1][3] + v.z * mat.m[2][3] + mat.m[3][3] };
}

struct Transform {
    Vec3 pos;
    Quat rot;
    f32  scale = 1.0f;    // uniform scale only — non-uniform breaks physics/nav assumptions
};

inline Mat44 Mat44::FromTransform(const Transform& t)
{
    return Mat44::Scale(t.scale) * Mat44::FromQuat(t.rot) * Mat44::Translation(t.pos);
}
