#include "Tests/TestFramework.h"
#include "Core/Math/Math.h"

static bool ApproxEq(f32 a, f32 b, f32 eps = 1e-4f) { f32 d = a - b; return (d < 0 ? -d : d) <= eps; }
static bool ApproxEq(Vec3 a, Vec3 b, f32 eps = 1e-4f)
{
    return ApproxEq(a.x, b.x, eps) && ApproxEq(a.y, b.y, eps) && ApproxEq(a.z, b.z, eps);
}

TEST(Math_MatMulIdentity)
{
    Mat44 a = Mat44::Translation({ 1, 2, 3 }) * Mat44{};
    CHECK(ApproxEq(TransformPoint(a, { 0, 0, 0 }), { 1, 2, 3 }));

    Mat44 b = Mat44::Translation({ 1, 0, 0 }) * Mat44::Translation({ 0, 1, 0 });
    CHECK(ApproxEq(TransformPoint(b, { 0, 0, 0 }), { 1, 1, 0 }));
}

TEST(Math_QuatMatrixConsistency)
{
    // Rotating by quat directly and by its matrix must agree (row-vector form).
    Quat q = Quat::FromAxisAngle(Vec3{ 0, 1, 0 }.Normalized(), RadFromDeg(90))
           * Quat::FromAxisAngle(Vec3{ 1, 0, 0 }.Normalized(), RadFromDeg(30));
    Vec3 v{ 1, 2, 3 };
    CHECK(ApproxEq(q.Rotate(v), TransformPoint(Mat44::FromQuat(q), v)));

    // 90° about +Y maps +X to -Z (right-handed)
    Quat qy = Quat::FromAxisAngle({ 0, 1, 0 }, RadFromDeg(90));
    CHECK(ApproxEq(qy.Rotate({ 1, 0, 0 }), { 0, 0, -1 }));
}

TEST(Math_TransformCompose)
{
    Transform t;
    t.pos = { 10, 0, 0 };
    t.rot = Quat::FromAxisAngle({ 0, 1, 0 }, RadFromDeg(90));
    t.scale = 2.0f;
    // S then R then T: (1,0,0) -> (2,0,0) -> (0,0,-2) -> (10,0,-2)
    CHECK(ApproxEq(TransformPoint(Mat44::FromTransform(t), { 1, 0, 0 }), { 10, 0, -2 }));
}

TEST(Math_LookAtPerspective)
{
    Vec3 eye{ 4, 3, 6 };
    Mat44 view = Mat44::LookAtRH(eye, { 0, 0, 0 }, { 0, 1, 0 });
    // eye maps to origin; the look target lands on -Z in view space
    CHECK(ApproxEq(TransformPoint(view, eye), { 0, 0, 0 }));
    Vec3 vAt = TransformPoint(view, { 0, 0, 0 });
    CHECK(ApproxEq(vAt.x, 0) && ApproxEq(vAt.y, 0) && vAt.z < 0);

    // D3D depth range: z=-zn -> ndc 0, z=-zf -> ndc 1
    Mat44 proj = Mat44::PerspectiveFovRH(RadFromDeg(75), 16.0f / 9.0f, 0.1f, 100.0f);
    Vec4 clipNear = TransformPoint4(proj, { 0, 0, -0.1f });
    Vec4 clipFar  = TransformPoint4(proj, { 0, 0, -100.0f });
    CHECK(ApproxEq(clipNear.z / clipNear.w, 0));
    CHECK(ApproxEq(clipFar.z / clipFar.w, 1));
    CHECK(clipNear.w > 0);   // in front of camera
}
