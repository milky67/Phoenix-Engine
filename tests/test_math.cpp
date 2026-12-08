#include "TestHarness.hpp"

#include "phoenix/math/Math.hpp"

using namespace phx;

TEST_CASE("math/vector basics") {
    const Vec3 a{1, 2, 3};
    const Vec3 b{4, 5, 6};
    CHECK_NEAR((a + b).x, 5.0f, 1e-6f);
    CHECK_NEAR(a.dot(b), 32.0f, 1e-6f);
    const Vec3 c = a.cross(b);
    CHECK_NEAR(c.x, -3.0f, 1e-6f);
    CHECK_NEAR(c.y, 6.0f, 1e-6f);
    CHECK_NEAR(c.z, -3.0f, 1e-6f);
    CHECK_NEAR((Vec3{3, 4, 0}.length()), 5.0f, 1e-6f);
    CHECK_NEAR((Vec3{3, 4, 0}.normalized().length()), 1.0f, 1e-6f);
    CHECK(Vec3{}.normalized() == Vec3{});
}

TEST_CASE("math/matrix multiply and inverse") {
    const Mat4 t = Mat4::translation({2, 3, 4});
    const Mat4 r = Mat4::rotation(radians(90.0f), kAxisY);
    const Mat4 s = Mat4::scale({2, 2, 2});
    const Mat4 m = t * r * s;
    const Mat4 inv = m.inverse();
    const Mat4 id = m * inv;
    for (int c = 0; c < 4; ++c)
        for (int row = 0; row < 4; ++row)
            CHECK_NEAR(id.at(static_cast<usize>(row), static_cast<usize>(c)),
                       row == c ? 1.0f : 0.0f, 1e-4f);

    const Vec3 p{1, 0, 0};
    const Vec3 transformed = m.transformPoint(p);
    const Vec3 restored = inv.transformPoint(transformed);
    CHECK_NEAR(restored.x, p.x, 1e-4f);
    CHECK_NEAR(restored.y, p.y, 1e-4f);
    CHECK_NEAR(restored.z, p.z, 1e-4f);
}

TEST_CASE("math/perspective vulkan depth range") {
    const Mat4 proj = Mat4::perspective(radians(60.0f), 16.0f / 9.0f, 0.1f, 100.0f);
    const Vec4 nearPoint = proj * Vec4{0, 0, -0.1f, 1.0f};
    const Vec4 farPoint = proj * Vec4{0, 0, -100.0f, 1.0f};
    CHECK_NEAR(nearPoint.z / nearPoint.w, 0.0f, 1e-4f);
    CHECK_NEAR(farPoint.z / farPoint.w, 1.0f, 1e-4f);
    // Right-handed: points in front have negative view-space z.
    CHECK(nearPoint.w > 0.0f);
}

TEST_CASE("math/perspective vulkan y orientation") {
    const Mat4 proj = Mat4::perspective(radians(60.0f), 1.0f, 0.1f, 100.0f);
    const Vec4 above = proj * Vec4{0.0f, 1.0f, -5.0f, 1.0f};
    const Vec4 below = proj * Vec4{0.0f, -1.0f, -5.0f, 1.0f};
    // Vulkan framebuffer Y grows downward: a point above the camera must map
    // to negative NDC Y so it is drawn in the upper half of the image.
    CHECK(above.y / above.w < 0.0f);
    CHECK(below.y / below.w > 0.0f);
}

TEST_CASE("math/lookAt") {
    const Vec3 eye{3, 4, 5};
    const Vec3 target{0, 0, 0};
    const Mat4 view = Mat4::lookAt(eye, target, kAxisY);
    const Vec3 eyeInView = view.transformPoint(eye);
    CHECK_NEAR(eyeInView.x, 0.0f, 1e-5f);
    CHECK_NEAR(eyeInView.y, 0.0f, 1e-5f);
    CHECK_NEAR(eyeInView.z, 0.0f, 1e-5f);
    const Vec3 targetInView = view.transformPoint(target);
    CHECK(targetInView.z < 0.0f); // in front of the camera
}

TEST_CASE("math/quaternion euler roundtrip") {
    const Vec3 euler{radians(20.0f), radians(-35.0f), radians(10.0f)};
    const Quat q = Quat::fromEuler(euler);
    const Vec3 back = q.toEuler();
    CHECK_NEAR(back.x, euler.x, 1e-3f);
    CHECK_NEAR(back.y, euler.y, 1e-3f);
    CHECK_NEAR(back.z, euler.z, 1e-3f);
    CHECK_NEAR(q.normalized().toMat4().at(3, 3), 1.0f, 1e-5f);
}

TEST_CASE("math/quaternion rotation") {
    const Quat q = Quat::fromAxisAngle(kAxisZ, radians(90.0f));
    const Vec3 r = q.rotate({1, 0, 0});
    CHECK_NEAR(r.x, 0.0f, 1e-5f);
    CHECK_NEAR(r.y, 1.0f, 1e-5f);
    CHECK_NEAR(r.z, 0.0f, 1e-5f);
}

TEST_CASE("math/slerp") {
    const Quat a = Quat::fromAxisAngle(kAxisY, 0.0f);
    const Quat b = Quat::fromAxisAngle(kAxisY, radians(90.0f));
    const Quat mid = slerp(a, b, 0.5f);
    const Vec3 rotated = mid.rotate({1, 0, 0});
    CHECK_NEAR(rotated.x, std::cos(radians(45.0f)), 1e-4f);
    CHECK_NEAR(rotated.z, -std::sin(radians(45.0f)), 1e-4f);
}

TEST_CASE("math/ray aabb") {
    const AABB box{{-1, -1, -1}, {1, 1, 1}};
    Ray ray;
    ray.origin = {0, 0, 5};
    ray.direction = {0, 0, -1};
    f32 t = 0;
    CHECK(intersectRayAABB(ray, box, t));
    CHECK_NEAR(t, 4.0f, 1e-5f);

    Ray miss;
    miss.origin = {5, 5, 5};
    miss.direction = {0, 0, -1};
    CHECK(!intersectRayAABB(miss, box, t));
}

TEST_CASE("math/ray sphere") {
    Ray ray;
    ray.origin = {0, 0, 10};
    ray.direction = {0, 0, -1};
    f32 t = 0;
    CHECK(intersectRaySphere(ray, {0, 0, 0}, 2.0f, t));
    CHECK_NEAR(t, 8.0f, 1e-5f);

    Ray miss;
    miss.origin = {5, 0, 10};
    miss.direction = {0, 0, -1};
    CHECK(!intersectRaySphere(miss, {0, 0, 0}, 2.0f, t));
}

TEST_CASE("math/transform hierarchy") {
    Transform parent;
    parent.position = {10, 0, 0};
    Transform child;
    child.position = {0, 5, 0};
    const Transform world = parent * child;
    CHECK_NEAR(world.position.x, 10.0f, 1e-5f);
    CHECK_NEAR(world.position.y, 5.0f, 1e-5f);

    const Mat4 mat = child.matrix();
    CHECK_NEAR(mat.at(0, 3), 0.0f, 1e-6f);
    CHECK_NEAR(mat.at(1, 3), 5.0f, 1e-6f);
}

TEST_CASE("math/aabb transform") {
    const AABB unit{{-1, -1, -1}, {1, 1, 1}};
    const AABB moved = unit.transformed(Mat4::translation({10, -2, 0}));
    CHECK_NEAR(moved.center().x, 10.0f, 1e-5f);
    CHECK_NEAR(moved.center().y, -2.0f, 1e-5f);
    CHECK(moved.contains({10, -2, 0}));
}
