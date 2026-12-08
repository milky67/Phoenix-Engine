#include "phoenix/renderer/Renderer.hpp"

#include <algorithm>
#include <cmath>

namespace phx {

Vec3 Camera::forward() const {
    const f32 cp = std::cos(pitch);
    return {-cp * std::sin(yaw), std::sin(pitch), -cp * std::cos(yaw)};
}

Vec3 Camera::position() const { return target - forward() * distance; }

Mat4 Camera::view() const { return Mat4::lookAt(position(), target, kAxisY); }

Mat4 Camera::projection(f32 aspect) const {
    return Mat4::perspective(fovY, aspect < 0.0001f ? 1.0f : aspect, nearZ, farZ);
}

Mat4 Camera::viewProjection(f32 aspect) const { return projection(aspect) * view(); }

void Camera::orbit(Vec2 mouseDelta, f32 speed) {
    yaw -= mouseDelta.x * speed * kDegToRad;
    pitch -= mouseDelta.y * speed * kDegToRad;
    pitch = clamp(pitch, radians(-89.0f), radians(89.0f));
    // Keep yaw bounded to avoid float precision drift.
    if (yaw > kTwoPi) yaw -= kTwoPi;
    if (yaw < -kTwoPi) yaw += kTwoPi;
}

void Camera::zoom(f32 wheelDelta) {
    distance *= std::pow(0.9f, wheelDelta);
    distance = clamp(distance, 0.25f, 500.0f);
}

void Camera::pan(Vec2 mouseDelta, f32 viewportHeight) {
    const f32 worldPerPixel =
        2.0f * distance * std::tan(fovY * 0.5f) / std::max(viewportHeight, 1.0f);
    const Vec3 right = forward().cross(kAxisY).normalized();
    const Vec3 up = right.cross(forward()).normalized();
    target += right * (-mouseDelta.x * worldPerPixel);
    target += up * (mouseDelta.y * worldPerPixel);
}

void Camera::focus(const Vec3& center, f32 radius) {
    target = center;
    distance = clamp(radius * 3.0f, 1.0f, 200.0f);
}

Ray Camera::screenRay(Vec2 screenPos, Vec2 viewportSize) const {
    const f32 aspectRatio =
        viewportSize.y > 0.0f ? viewportSize.x / viewportSize.y : 1.0f;
    const f32 ndcX = (screenPos.x / std::max(viewportSize.x, 1.0f)) * 2.0f - 1.0f;
    const f32 ndcY = 1.0f - (screenPos.y / std::max(viewportSize.y, 1.0f)) * 2.0f;

    const Mat4 inv = viewProjection(aspectRatio).inverse();
    // Vulkan depth range is 0..1: near plane at z=0, far at z=1.
    const Vec4 nearPoint = inv * Vec4{ndcX, ndcY, 0.0f, 1.0f};
    const Vec4 farPoint = inv * Vec4{ndcX, ndcY, 1.0f, 1.0f};
    const Vec3 nearWorld = nearPoint.xyz() / nearPoint.w;
    const Vec3 farWorld = farPoint.xyz() / farPoint.w;

    Ray ray;
    ray.origin = nearWorld;
    ray.direction = (farWorld - nearWorld).normalized();
    return ray;
}

} // namespace phx
