#pragma once

#include "phoenix/core/Types.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace phx {

inline constexpr f32 kPi = 3.14159265358979323846f;
inline constexpr f32 kTwoPi = 2.0f * kPi;
inline constexpr f32 kEpsilon = 1e-6f;
inline constexpr f32 kDegToRad = kPi / 180.0f;
inline constexpr f32 kRadToDeg = 180.0f / kPi;

constexpr f32 radians(f32 degrees) noexcept { return degrees * kDegToRad; }
constexpr f32 degrees(f32 rad) noexcept { return rad * kRadToDeg; }

template <class T>
constexpr T clamp(T v, T lo, T hi) noexcept {
    return v < lo ? lo : (v > hi ? hi : v);
}
template <class T>
constexpr T min(T a, T b) noexcept {
    return b < a ? b : a;
}
template <class T>
constexpr T max(T a, T b) noexcept {
    return a < b ? b : a;
}
template <class T>
constexpr T lerp(T a, T b, f32 t) noexcept {
    return a + (b - a) * t;
}
constexpr f32 saturate(f32 v) noexcept { return clamp(v, 0.0f, 1.0f); }

// ---------------------------------------------------------------------------
// Vec2
// ---------------------------------------------------------------------------
struct Vec2 {
    f32 x = 0.0f, y = 0.0f;
    constexpr Vec2() = default;
    constexpr Vec2(f32 x_, f32 y_) : x(x_), y(y_) {}

    constexpr Vec2 operator+(const Vec2& o) const { return {x + o.x, y + o.y}; }
    constexpr Vec2 operator-(const Vec2& o) const { return {x - o.x, y - o.y}; }
    constexpr Vec2 operator*(f32 s) const { return {x * s, y * s}; }
    constexpr Vec2& operator+=(const Vec2& o) { x += o.x; y += o.y; return *this; }
    friend bool operator==(const Vec2&, const Vec2&) = default;

    [[nodiscard]] constexpr f32 lengthSquared() const { return x * x + y * y; }
    [[nodiscard]] f32 length() const { return std::sqrt(lengthSquared()); }
};

// ---------------------------------------------------------------------------
// Vec3
// ---------------------------------------------------------------------------
struct Vec3 {
    f32 x = 0.0f, y = 0.0f, z = 0.0f;
    constexpr Vec3() = default;
    constexpr Vec3(f32 x_, f32 y_, f32 z_) : x(x_), y(y_), z(z_) {}
    explicit constexpr Vec3(f32 s) : x(s), y(s), z(s) {}

    constexpr Vec3 operator+(const Vec3& o) const { return {x + o.x, y + o.y, z + o.z}; }
    constexpr Vec3 operator-(const Vec3& o) const { return {x - o.x, y - o.y, z - o.z}; }
    constexpr Vec3 operator*(f32 s) const { return {x * s, y * s, z * s}; }
    constexpr Vec3 operator*(const Vec3& o) const { return {x * o.x, y * o.y, z * o.z}; }
    constexpr Vec3 operator/(f32 s) const { return {x / s, y / s, z / s}; }
    constexpr Vec3 operator-() const { return {-x, -y, -z}; }
    constexpr Vec3& operator+=(const Vec3& o) { x += o.x; y += o.y; z += o.z; return *this; }
    constexpr Vec3& operator-=(const Vec3& o) { x -= o.x; y -= o.y; z -= o.z; return *this; }
    constexpr Vec3& operator*=(f32 s) { x *= s; y *= s; z *= s; return *this; }
    friend bool operator==(const Vec3&, const Vec3&) = default;

    [[nodiscard]] constexpr f32 lengthSquared() const { return x * x + y * y + z * z; }
    [[nodiscard]] f32 length() const { return std::sqrt(lengthSquared()); }
    [[nodiscard]] Vec3 normalized() const {
        const f32 len = length();
        return len > kEpsilon ? *this / len : Vec3{};
    }
    [[nodiscard]] constexpr f32 dot(const Vec3& o) const { return x * o.x + y * o.y + z * o.z; }
    [[nodiscard]] constexpr Vec3 cross(const Vec3& o) const {
        return {y * o.z - z * o.y, z * o.x - x * o.z, x * o.y - y * o.x};
    }
    [[nodiscard]] constexpr f32& operator[](usize i) { return (&x)[i]; }
    [[nodiscard]] constexpr const f32& operator[](usize i) const { return (&x)[i]; }
};

inline constexpr Vec3 operator*(f32 s, const Vec3& v) { return v * s; }
inline constexpr Vec3 kAxisX{1, 0, 0};
inline constexpr Vec3 kAxisY{0, 1, 0};
inline constexpr Vec3 kAxisZ{0, 0, 1};

// ---------------------------------------------------------------------------
// Vec4
// ---------------------------------------------------------------------------
struct Vec4 {
    f32 x = 0.0f, y = 0.0f, z = 0.0f, w = 0.0f;
    constexpr Vec4() = default;
    constexpr Vec4(f32 x_, f32 y_, f32 z_, f32 w_) : x(x_), y(y_), z(z_), w(w_) {}
    constexpr Vec4(const Vec3& v, f32 w_) : x(v.x), y(v.y), z(v.z), w(w_) {}

    constexpr Vec4 operator+(const Vec4& o) const { return {x + o.x, y + o.y, z + o.z, w + o.w}; }
    constexpr Vec4 operator-(const Vec4& o) const { return {x - o.x, y - o.y, z - o.z, w - o.w}; }
    constexpr Vec4 operator*(f32 s) const { return {x * s, y * s, z * s, w * s}; }
    friend bool operator==(const Vec4&, const Vec4&) = default;

    [[nodiscard]] constexpr Vec3 xyz() const { return {x, y, z}; }
    [[nodiscard]] constexpr f32 dot(const Vec4& o) const {
        return x * o.x + y * o.y + z * o.z + w * o.w;
    }
};

inline Vec4 mix(const Vec4& a, const Vec4& b, f32 t) { return a + (b - a) * t; }
inline Vec3 mix(const Vec3& a, const Vec3& b, f32 t) { return a + (b - a) * t; }

// ---------------------------------------------------------------------------
// Mat4 - column-major (Vulkan/OpenGL convention), m[col * 4 + row]
// ---------------------------------------------------------------------------
struct Mat4 {
    f32 m[16]{};

    constexpr Mat4() = default;

    [[nodiscard]] constexpr f32& at(usize row, usize col) { return m[col * 4 + row]; }
    [[nodiscard]] constexpr f32 at(usize row, usize col) const { return m[col * 4 + row]; }

    static constexpr Mat4 identity() {
        Mat4 r;
        r.m[0] = r.m[5] = r.m[10] = r.m[15] = 1.0f;
        return r;
    }

    static constexpr Mat4 zero() { return Mat4{}; }

    constexpr Mat4 operator*(const Mat4& o) const {
        Mat4 r;
        for (usize c = 0; c < 4; ++c) {
            for (usize row = 0; row < 4; ++row) {
                f32 sum = 0.0f;
                for (usize k = 0; k < 4; ++k) sum += at(row, k) * o.at(k, c);
                r.at(row, c) = sum;
            }
        }
        return r;
    }

    constexpr Vec4 operator*(const Vec4& v) const {
        return {at(0, 0) * v.x + at(0, 1) * v.y + at(0, 2) * v.z + at(0, 3) * v.w,
                at(1, 0) * v.x + at(1, 1) * v.y + at(1, 2) * v.z + at(1, 3) * v.w,
                at(2, 0) * v.x + at(2, 1) * v.y + at(2, 2) * v.z + at(2, 3) * v.w,
                at(3, 0) * v.x + at(3, 1) * v.y + at(3, 2) * v.z + at(3, 3) * v.w};
    }

    [[nodiscard]] Vec3 transformPoint(const Vec3& p) const {
        const Vec4 r = *this * Vec4(p, 1.0f);
        return {r.x, r.y, r.z};
    }
    [[nodiscard]] Vec3 transformDirection(const Vec3& d) const {
        const Vec4 r = *this * Vec4(d, 0.0f);
        return {r.x, r.y, r.z};
    }

    [[nodiscard]] Mat4 transposed() const {
        Mat4 r;
        for (usize c = 0; c < 4; ++c)
            for (usize row = 0; row < 4; ++row) r.at(row, c) = at(c, row);
        return r;
    }

    [[nodiscard]] Vec3 translation() const { return {m[12], m[13], m[14]}; }

    [[nodiscard]] Mat4 inverse() const;

    // Normal matrix = transpose(inverse(upper 3x3)).
    [[nodiscard]] Mat4 normalMatrix() const {
        Mat4 r = inverse().transposed();
        r.m[3] = r.m[7] = r.m[11] = 0.0f;
        r.m[12] = r.m[13] = r.m[14] = 0.0f;
        r.m[15] = 1.0f;
        return r;
    }

    static constexpr Mat4 translation(const Vec3& t) {
        Mat4 r = identity();
        r.at(0, 3) = t.x;
        r.at(1, 3) = t.y;
        r.at(2, 3) = t.z;
        return r;
    }
    static constexpr Mat4 scale(const Vec3& s) {
        Mat4 r = identity();
        r.at(0, 0) = s.x;
        r.at(1, 1) = s.y;
        r.at(2, 2) = s.z;
        return r;
    }
    static constexpr Mat4 scale(f32 s) { return scale({s, s, s}); }

    static Mat4 rotation(f32 angleRad, const Vec3& axis);

    // Perspective projection matching Vulkan clip space (depth 0..1).
    static Mat4 perspective(f32 fovYRad, f32 aspect, f32 nearZ, f32 farZ);

    // Right-handed view matrix.
    static Mat4 lookAt(const Vec3& eye, const Vec3& center, const Vec3& up);

    static Mat4 orthographic(f32 left, f32 right, f32 bottom, f32 top, f32 nearZ, f32 farZ);
};

inline Mat4 Mat4::inverse() const {
    // General 4x4 inverse (column-major, mirrors the classic GLM implementation).
    const f32* a = m;
    f32 inv[16];
    inv[0] = a[5] * a[10] * a[15] - a[5] * a[11] * a[14] - a[9] * a[6] * a[15] +
             a[9] * a[7] * a[14] + a[13] * a[6] * a[11] - a[13] * a[7] * a[10];
    inv[4] = -a[4] * a[10] * a[15] + a[4] * a[11] * a[14] + a[8] * a[6] * a[15] -
             a[8] * a[7] * a[14] - a[12] * a[6] * a[11] + a[12] * a[7] * a[10];
    inv[8] = a[4] * a[9] * a[15] - a[4] * a[11] * a[13] - a[8] * a[5] * a[15] +
             a[8] * a[7] * a[13] + a[12] * a[5] * a[11] - a[12] * a[7] * a[9];
    inv[12] = -a[4] * a[9] * a[14] + a[4] * a[10] * a[13] + a[8] * a[5] * a[14] -
              a[8] * a[6] * a[13] - a[12] * a[5] * a[10] + a[12] * a[6] * a[9];
    inv[1] = -a[1] * a[10] * a[15] + a[1] * a[11] * a[14] + a[9] * a[2] * a[15] -
             a[9] * a[3] * a[14] - a[13] * a[2] * a[11] + a[13] * a[3] * a[10];
    inv[5] = a[0] * a[10] * a[15] - a[0] * a[11] * a[14] - a[8] * a[2] * a[15] +
             a[8] * a[3] * a[14] + a[12] * a[2] * a[11] - a[12] * a[3] * a[10];
    inv[9] = -a[0] * a[9] * a[15] + a[0] * a[11] * a[13] + a[8] * a[1] * a[15] -
             a[8] * a[3] * a[13] - a[12] * a[1] * a[11] + a[12] * a[3] * a[9];
    inv[13] = a[0] * a[9] * a[14] - a[0] * a[10] * a[13] - a[8] * a[1] * a[14] +
              a[8] * a[2] * a[13] + a[12] * a[1] * a[10] - a[12] * a[2] * a[9];
    inv[2] = a[1] * a[6] * a[15] - a[1] * a[7] * a[14] - a[5] * a[2] * a[15] +
             a[5] * a[3] * a[14] + a[13] * a[2] * a[7] - a[13] * a[3] * a[6];
    inv[6] = -a[0] * a[6] * a[15] + a[0] * a[7] * a[14] + a[4] * a[2] * a[15] -
             a[4] * a[3] * a[14] - a[12] * a[2] * a[7] + a[12] * a[3] * a[6];
    inv[10] = a[0] * a[5] * a[15] - a[0] * a[7] * a[13] - a[4] * a[1] * a[15] +
              a[4] * a[3] * a[13] + a[12] * a[1] * a[7] - a[12] * a[3] * a[5];
    inv[14] = -a[0] * a[5] * a[14] + a[0] * a[6] * a[13] + a[4] * a[1] * a[14] -
              a[4] * a[2] * a[13] - a[12] * a[1] * a[6] + a[12] * a[2] * a[5];
    inv[3] = -a[1] * a[6] * a[11] + a[1] * a[7] * a[10] + a[5] * a[2] * a[11] -
             a[5] * a[3] * a[10] - a[9] * a[2] * a[7] + a[9] * a[3] * a[6];
    inv[7] = a[0] * a[6] * a[11] - a[0] * a[7] * a[10] - a[4] * a[2] * a[11] +
             a[4] * a[3] * a[10] + a[8] * a[2] * a[7] - a[8] * a[3] * a[6];
    inv[11] = -a[0] * a[5] * a[11] + a[0] * a[7] * a[9] + a[4] * a[1] * a[11] -
              a[4] * a[3] * a[9] - a[8] * a[1] * a[7] + a[8] * a[3] * a[5];
    inv[15] = a[0] * a[5] * a[10] - a[0] * a[6] * a[9] - a[4] * a[1] * a[10] +
              a[4] * a[2] * a[9] + a[8] * a[1] * a[6] - a[8] * a[2] * a[5];

    const f32 det = a[0] * inv[0] + a[1] * inv[4] + a[2] * inv[8] + a[3] * inv[12];
    Mat4 r;
    if (std::abs(det) < 1e-12f) return identity();
    const f32 invDet = 1.0f / det;
    for (usize i = 0; i < 16; ++i) r.m[i] = inv[i] * invDet;
    return r;
}

inline Mat4 Mat4::rotation(f32 angleRad, const Vec3& axis) {
    const Vec3 a = axis.normalized();
    const f32 c = std::cos(angleRad);
    const f32 s = std::sin(angleRad);
    const f32 t = 1.0f - c;
    Mat4 r = identity();
    r.at(0, 0) = c + a.x * a.x * t;
    r.at(0, 1) = a.x * a.y * t - a.z * s;
    r.at(0, 2) = a.x * a.z * t + a.y * s;
    r.at(1, 0) = a.y * a.x * t + a.z * s;
    r.at(1, 1) = c + a.y * a.y * t;
    r.at(1, 2) = a.y * a.z * t - a.x * s;
    r.at(2, 0) = a.z * a.x * t - a.y * s;
    r.at(2, 1) = a.z * a.y * t + a.x * s;
    r.at(2, 2) = c + a.z * a.z * t;
    return r;
}

inline Mat4 Mat4::perspective(f32 fovYRad, f32 aspect, f32 nearZ, f32 farZ) {
    Mat4 r; // zero
    const f32 f = 1.0f / std::tan(fovYRad * 0.5f);
    r.at(0, 0) = f / aspect;
    // Vulkan's clip space has +Y pointing down while world/view space is
    // Y-up, so the Y row is negated here. This also restores the expected
    // counter-clockwise front-face winding after the framebuffer transform.
    r.at(1, 1) = -f;
    r.at(2, 2) = farZ / (nearZ - farZ);
    r.at(2, 3) = farZ * nearZ / (nearZ - farZ);
    r.at(3, 2) = -1.0f;
    return r;
}

inline Mat4 Mat4::lookAt(const Vec3& eye, const Vec3& center, const Vec3& up) {
    const Vec3 f = (center - eye).normalized();
    Vec3 s = f.cross(up);
    if (s.lengthSquared() < kEpsilon) s = f.cross(Vec3{1, 0, 0});
    s = s.normalized();
    const Vec3 u = s.cross(f);
    Mat4 r = identity();
    r.at(0, 0) = s.x; r.at(0, 1) = s.y; r.at(0, 2) = s.z;
    r.at(1, 0) = u.x; r.at(1, 1) = u.y; r.at(1, 2) = u.z;
    r.at(2, 0) = -f.x; r.at(2, 1) = -f.y; r.at(2, 2) = -f.z;
    r.at(0, 3) = -s.dot(eye);
    r.at(1, 3) = -u.dot(eye);
    r.at(2, 3) = f.dot(eye);
    return r;
}

inline Mat4 Mat4::orthographic(f32 left, f32 right, f32 bottom, f32 top, f32 nearZ, f32 farZ) {
    Mat4 r = identity();
    r.at(0, 0) = 2.0f / (right - left);
    // Same Vulkan Y-down convention as perspective().
    r.at(1, 1) = -2.0f / (top - bottom);
    r.at(2, 2) = 1.0f / (nearZ - farZ);
    r.at(0, 3) = -(right + left) / (right - left);
    r.at(1, 3) = (top + bottom) / (top - bottom);
    r.at(2, 3) = nearZ / (nearZ - farZ);
    return r;
}

// ---------------------------------------------------------------------------
// Quaternion (x, y, z, w), right-handed rotation
// ---------------------------------------------------------------------------
struct Quat {
    f32 x = 0.0f, y = 0.0f, z = 0.0f, w = 1.0f;
    constexpr Quat() = default;
    constexpr Quat(f32 x_, f32 y_, f32 z_, f32 w_) : x(x_), y(y_), z(z_), w(w_) {}

    static constexpr Quat identity() { return {}; }

    static Quat fromAxisAngle(const Vec3& axis, f32 angleRad) {
        const Vec3 a = axis.normalized();
        const f32 half = angleRad * 0.5f;
        const f32 s = std::sin(half);
        return {a.x * s, a.y * s, a.z * s, std::cos(half)};
    }

    // Yaw (Y), pitch (X), roll (Z) applied in that order (YXZ intrinsic).
    static Quat fromEuler(const Vec3& eulerRad);

    // Returns {pitch, yaw, roll} in radians.
    [[nodiscard]] Vec3 toEuler() const;

    [[nodiscard]] Quat operator*(const Quat& o) const {
        return {w * o.x + x * o.w + y * o.z - z * o.y,
                w * o.y - x * o.z + y * o.w + z * o.x,
                w * o.z + x * o.y - y * o.x + z * o.w,
                w * o.w - x * o.x - y * o.y - z * o.z};
    }

    [[nodiscard]] Vec3 rotate(const Vec3& v) const {
        const Vec3 qv{x, y, z};
        const Vec3 t = qv.cross(v) * 2.0f;
        return v + t * w + qv.cross(t);
    }

    [[nodiscard]] Quat conjugate() const { return {-x, -y, -z, w}; }
    [[nodiscard]] Quat normalized() const {
        const f32 len = std::sqrt(x * x + y * y + z * z + w * w);
        return len > kEpsilon ? Quat{x / len, y / len, z / len, w / len} : identity();
    }

    [[nodiscard]] Mat4 toMat4() const {
        Mat4 r = Mat4::identity();
        const f32 xx = x * x, yy = y * y, zz = z * z;
        const f32 xy = x * y, xz = x * z, yz = y * z;
        const f32 wx = w * x, wy = w * y, wz = w * z;
        r.at(0, 0) = 1.0f - 2.0f * (yy + zz);
        r.at(0, 1) = 2.0f * (xy - wz);
        r.at(0, 2) = 2.0f * (xz + wy);
        r.at(1, 0) = 2.0f * (xy + wz);
        r.at(1, 1) = 1.0f - 2.0f * (xx + zz);
        r.at(1, 2) = 2.0f * (yz - wx);
        r.at(2, 0) = 2.0f * (xz - wy);
        r.at(2, 1) = 2.0f * (yz + wx);
        r.at(2, 2) = 1.0f - 2.0f * (xx + yy);
        return r;
    }
};

inline Quat Quat::fromEuler(const Vec3& eulerRad) {
    const Quat qy = fromAxisAngle(kAxisY, eulerRad.y);
    const Quat qx = fromAxisAngle(kAxisX, eulerRad.x);
    const Quat qz = fromAxisAngle(kAxisZ, eulerRad.z);
    return (qy * qx * qz).normalized();
}

inline Vec3 Quat::toEuler() const {
    // YXZ order (matches fromEuler).
    const f32 sinPitch = clamp(2.0f * (w * x - y * z), -1.0f, 1.0f);
    const f32 pitch = std::asin(sinPitch);
    if (std::abs(sinPitch) > 0.9999f) {
        return {pitch, std::atan2(-2.0f * (x * z - w * y), 1.0f - 2.0f * (y * y + z * z)),
                0.0f};
    }
    const f32 yaw = std::atan2(2.0f * (w * y + x * z), 1.0f - 2.0f * (x * x + y * y));
    const f32 roll = std::atan2(2.0f * (w * z + x * y), 1.0f - 2.0f * (x * x + z * z));
    return {pitch, yaw, roll};
}

inline Quat slerp(const Quat& a, const Quat& b, f32 t) {
    Quat bb = b;
    f32 cosTheta = a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w;
    if (cosTheta < 0.0f) {
        bb = {-b.x, -b.y, -b.z, -b.w};
        cosTheta = -cosTheta;
    }
    if (cosTheta > 0.9995f) {
        return Quat{lerp(a.x, bb.x, t), lerp(a.y, bb.y, t), lerp(a.z, bb.z, t),
                    lerp(a.w, bb.w, t)}
            .normalized();
    }
    const f32 theta = std::acos(clamp(cosTheta, -1.0f, 1.0f));
    const f32 sinTheta = std::sin(theta);
    const f32 wa = std::sin((1.0f - t) * theta) / sinTheta;
    const f32 wb = std::sin(t * theta) / sinTheta;
    return {a.x * wa + bb.x * wb, a.y * wa + bb.y * wb, a.z * wa + bb.z * wb,
            a.w * wa + bb.w * wb};
}

// ---------------------------------------------------------------------------
// Transform
// ---------------------------------------------------------------------------
struct Transform {
    Vec3 position{};
    Quat rotation{};
    Vec3 scale{1, 1, 1};

    [[nodiscard]] Mat4 matrix() const {
        return Mat4::translation(position) * rotation.toMat4() * Mat4::scale(scale);
    }

    [[nodiscard]] Transform operator*(const Transform& child) const {
        Transform r;
        r.position = position + rotation.rotate(child.position * scale);
        r.rotation = (rotation * child.rotation).normalized();
        r.scale = scale * child.scale;
        return r;
    }
};

// ---------------------------------------------------------------------------
// Ray / AABB intersections
// ---------------------------------------------------------------------------
struct Ray {
    Vec3 origin{};
    Vec3 direction{0, 0, -1};

    [[nodiscard]] Vec3 at(f32 t) const { return origin + direction * t; }
};

struct AABB {
    Vec3 min{std::numeric_limits<f32>::max(), std::numeric_limits<f32>::max(),
             std::numeric_limits<f32>::max()};
    Vec3 max{-std::numeric_limits<f32>::max(), -std::numeric_limits<f32>::max(),
             -std::numeric_limits<f32>::max()};

    [[nodiscard]] bool valid() const { return min.x <= max.x; }
    void expand(const Vec3& p) {
        min.x = phx::min(min.x, p.x);
        min.y = phx::min(min.y, p.y);
        min.z = phx::min(min.z, p.z);
        max.x = phx::max(max.x, p.x);
        max.y = phx::max(max.y, p.y);
        max.z = phx::max(max.z, p.z);
    }
    [[nodiscard]] Vec3 center() const { return (min + max) * 0.5f; }
    [[nodiscard]] Vec3 extents() const { return (max - min) * 0.5f; }
    [[nodiscard]] bool contains(const Vec3& p) const {
        return p.x >= min.x && p.x <= max.x && p.y >= min.y && p.y <= max.y && p.z >= min.z &&
               p.z <= max.z;
    }
    [[nodiscard]] AABB transformed(const Mat4& mat) const {
        AABB r;
        for (int i = 0; i < 8; ++i) {
            const Vec3 corner{(i & 1) ? max.x : min.x, (i & 2) ? max.y : min.y,
                              (i & 4) ? max.z : min.z};
            r.expand(mat.transformPoint(corner));
        }
        return r;
    }
};

// Returns true and sets t if the ray hits the AABB within [tMin, tMax].
inline bool intersectRayAABB(const Ray& ray, const AABB& box, f32& t, f32 tMin = 0.0f,
                             f32 tMax = std::numeric_limits<f32>::max()) {
    f32 lo = tMin;
    f32 hi = tMax;
    for (int i = 0; i < 3; ++i) {
        const f32 o = ray.origin[i];
        const f32 d = ray.direction[i];
        if (std::abs(d) < kEpsilon) {
            if (o < box.min[i] || o > box.max[i]) return false;
        } else {
            f32 t1 = (box.min[i] - o) / d;
            f32 t2 = (box.max[i] - o) / d;
            if (t1 > t2) std::swap(t1, t2);
            lo = phx::max(lo, t1);
            hi = phx::min(hi, t2);
            if (lo > hi) return false;
        }
    }
    t = lo;
    return true;
}

inline bool intersectRaySphere(const Ray& ray, const Vec3& center, f32 radius, f32& t) {
    const Vec3 oc = ray.origin - center;
    const f32 a = ray.direction.dot(ray.direction);
    const f32 b = 2.0f * oc.dot(ray.direction);
    const f32 c = oc.dot(oc) - radius * radius;
    const f32 disc = b * b - 4 * a * c;
    if (disc < 0.0f) return false;
    const f32 sq = std::sqrt(disc);
    f32 t0 = (-b - sq) / (2 * a);
    if (t0 < 0.0f) t0 = (-b + sq) / (2 * a);
    if (t0 < 0.0f) return false;
    t = t0;
    return true;
}

inline bool intersectRayPlane(const Ray& ray, const Vec3& normal, f32 planeD, f32& t) {
    const f32 denom = normal.dot(ray.direction);
    if (std::abs(denom) < kEpsilon) return false;
    t = -(normal.dot(ray.origin) + planeD) / denom;
    return t >= 0.0f;
}

// Sphere-triangle etc. are added with the physics module.

} // namespace phx
