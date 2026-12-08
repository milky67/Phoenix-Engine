#include "phoenix/animation/IK.hpp"

#include <algorithm>
#include <cmath>

namespace phx {
namespace {

f32 chainError(const std::vector<Vec3>& joints, const Vec3& target) {
    return joints.empty() ? 0.0f : (joints.back() - target).length();
}

// Clamps a point `p` so that |p - origin| == length.
Vec3 clampLength(const Vec3& origin, const Vec3& p, f32 length) {
    const Vec3 delta = p - origin;
    const f32 distance = delta.length();
    if (distance < 1e-6f) return origin + Vec3{0, length, 0};
    return origin + delta * (length / distance);
}

} // namespace

IKResult solveTwoBoneIK(std::vector<Vec3>& joints, const Vec3& target,
                        const Vec3& poleVector, u32 iterations, f32 tolerance) {
    IKResult result;
    if (joints.size() != 3) return result;

    const Vec3& root = joints[0];
    const f32 upperLength = (joints[1] - joints[0]).length();
    const f32 lowerLength = (joints[2] - joints[1]).length();
    if (upperLength < 1e-6f || lowerLength < 1e-6f) return result;

    Vec3 toTarget = target - root;
    f32 targetDistance = toTarget.length();
    if (targetDistance < 1e-6f) return result;

    // Clamp into the reachable range.
    const f32 minReach = std::abs(upperLength - lowerLength) + 1e-3f;
    const f32 maxReach = upperLength + lowerLength - 1e-3f;
    targetDistance = clamp(targetDistance, minReach, maxReach);
    const Vec3 direction = toTarget.normalized();
    const Vec3 clampedTarget = root + direction * targetDistance;

    // Law of cosines for the elbow angle.
    const f32 cosElbow =
        clamp((upperLength * upperLength + lowerLength * lowerLength -
               targetDistance * targetDistance) /
                  (2.0f * upperLength * lowerLength),
              -1.0f, 1.0f);
    const f32 elbowAngle = std::acos(cosElbow);
    const f32 cosShoulder =
        clamp((upperLength * upperLength + targetDistance * targetDistance -
               lowerLength * lowerLength) /
                  (2.0f * upperLength * targetDistance),
              -1.0f, 1.0f);
    const f32 shoulderAngle = std::acos(cosShoulder);

    // Build the plane from the target direction and the pole vector.
    Vec3 pole = poleVector - root;
    pole = pole - direction * pole.dot(direction);
    if (pole.lengthSquared() < 1e-8f) {
        const Vec3 fallback = std::abs(direction.y) > 0.99f ? kAxisX : kAxisY;
        pole = fallback - direction * fallback.dot(direction);
    }
    pole = pole.normalized();

    const Vec3 mid =
        root + (direction * std::cos(shoulderAngle) + pole * std::sin(shoulderAngle)) *
                   upperLength;
    const Vec3 end =
        mid + (clampedTarget - mid).normalized() * lowerLength;

    joints[0] = root;
    joints[1] = mid;
    joints[2] = end;

    result.error = chainError(joints, target);
    result.reached = result.error <= tolerance;
    result.iterations = 1;
    (void)elbowAngle;
    (void)iterations;
    return result;
}

IKResult solveFABRIK(std::vector<Vec3>& joints, const Vec3& target, u32 iterations,
                     f32 tolerance) {
    IKResult result;
    if (joints.size() < 2) return result;

    const usize count = joints.size();
    std::vector<f32> lengths(count - 1);
    f32 totalLength = 0.0f;
    for (usize i = 0; i + 1 < count; ++i) {
        lengths[i] = (joints[i + 1] - joints[i]).length();
        totalLength += lengths[i];
    }
    const Vec3 root = joints[0];
    if ((target - root).length() > totalLength) {
        // Unreachable: stretch straight toward the target.
        const Vec3 direction = (target - root).normalized();
        for (usize i = 0; i + 1 < count; ++i)
            joints[i + 1] = joints[i] + direction * lengths[i];
        result.error = chainError(joints, target);
        result.reached = false;
        return result;
    }

    for (u32 iteration = 0; iteration < iterations; ++iteration) {
        // Backward pass: end effector to target.
        joints[count - 1] = target;
        for (usize i = count - 1; i > 0; --i)
            joints[i - 1] = clampLength(joints[i], joints[i - 1], lengths[i - 1]);
        // Forward pass: root back to its place.
        joints[0] = root;
        for (usize i = 0; i + 1 < count; ++i)
            joints[i + 1] = clampLength(joints[i], joints[i + 1], lengths[i]);

        result.error = chainError(joints, target);
        result.iterations = iteration + 1;
        if (result.error <= tolerance) {
            result.reached = true;
            return result;
        }
    }
    return result;
}

IKResult solveCCD(std::vector<Vec3>& joints, const Vec3& target, u32 iterations,
                  f32 tolerance, const std::vector<f32>* maxAngles) {
    IKResult result;
    if (joints.size() < 2) return result;

    std::vector<f32> originalLengths(joints.size() - 1);
    for (usize i = 0; i + 1 < joints.size(); ++i)
        originalLengths[i] = (joints[i + 1] - joints[i]).length();

    for (u32 iteration = 0; iteration < iterations; ++iteration) {
        for (usize joint = joints.size() - 2; joint + 1 > 0; --joint) {
            const Vec3 pivot = joints[joint];
            const Vec3 toEnd = joints.back() - pivot;
            const Vec3 toTarget = target - pivot;
            if (toEnd.lengthSquared() < 1e-8f || toTarget.lengthSquared() < 1e-8f) continue;

            Vec3 from = toEnd.normalized();
            Vec3 to = toTarget.normalized();
            f32 angle = std::acos(clamp(from.dot(to), -1.0f, 1.0f));
            if (maxAngles && joint < maxAngles->size())
                angle = std::min(angle, (*maxAngles)[joint]);
            if (angle < 1e-6f) continue;

            const Quat rotation = Quat::fromAxisAngle(from.cross(to).normalized(), angle);
            // Rotate all joints after the pivot.
            for (usize k = joint + 1; k < joints.size(); ++k) {
                joints[k] = pivot + rotation.rotate(joints[k] - pivot);
            }
            // Re-enforce bone lengths (CCD does not guarantee them).
            for (usize k = joint; k + 1 < joints.size(); ++k)
                joints[k + 1] = clampLength(joints[k], joints[k + 1], originalLengths[k]);
        }
        result.error = chainError(joints, target);
        result.iterations = iteration + 1;
        if (result.error <= tolerance) {
            result.reached = true;
            return result;
        }
    }
    return result;
}

Quat solveLookAt(const Vec3& eye, const Vec3& target, const Vec3& up) {
    const Vec3 forward = (target - eye).normalized();
    if (forward.lengthSquared() < 1e-8f) return Quat::identity();
    const Vec3 right = forward.cross(up).normalized();
    const Vec3 correctedUp = right.cross(forward);

    // Build a basis whose -Z column is `forward`.
    Mat4 basis = Mat4::identity();
    basis.at(0, 0) = right.x;
    basis.at(1, 0) = right.y;
    basis.at(2, 0) = right.z;
    basis.at(0, 1) = correctedUp.x;
    basis.at(1, 1) = correctedUp.y;
    basis.at(2, 1) = correctedUp.z;
    basis.at(0, 2) = -forward.x;
    basis.at(1, 2) = -forward.y;
    basis.at(2, 2) = -forward.z;

    // Extract the quaternion from the rotation matrix.
    const f32 trace = basis.at(0, 0) + basis.at(1, 1) + basis.at(2, 2);
    Quat q;
    if (trace > 0.0f) {
        const f32 s = std::sqrt(trace + 1.0f) * 2.0f;
        q.w = 0.25f * s;
        q.x = (basis.at(2, 1) - basis.at(1, 2)) / s;
        q.y = (basis.at(0, 2) - basis.at(2, 0)) / s;
        q.z = (basis.at(1, 0) - basis.at(0, 1)) / s;
    } else if (basis.at(0, 0) > basis.at(1, 1) && basis.at(0, 0) > basis.at(2, 2)) {
        const f32 s = std::sqrt(1.0f + basis.at(0, 0) - basis.at(1, 1) - basis.at(2, 2)) * 2.0f;
        q.w = (basis.at(2, 1) - basis.at(1, 2)) / s;
        q.x = 0.25f * s;
        q.y = (basis.at(0, 1) + basis.at(1, 0)) / s;
        q.z = (basis.at(0, 2) + basis.at(2, 0)) / s;
    } else if (basis.at(1, 1) > basis.at(2, 2)) {
        const f32 s = std::sqrt(1.0f + basis.at(1, 1) - basis.at(0, 0) - basis.at(2, 2)) * 2.0f;
        q.w = (basis.at(0, 2) - basis.at(2, 0)) / s;
        q.x = (basis.at(0, 1) + basis.at(1, 0)) / s;
        q.y = 0.25f * s;
        q.z = (basis.at(1, 2) + basis.at(2, 1)) / s;
    } else {
        const f32 s = std::sqrt(1.0f + basis.at(2, 2) - basis.at(0, 0) - basis.at(1, 1)) * 2.0f;
        q.w = (basis.at(1, 0) - basis.at(0, 1)) / s;
        q.x = (basis.at(0, 2) + basis.at(2, 0)) / s;
        q.y = (basis.at(1, 2) + basis.at(2, 1)) / s;
        q.z = 0.25f * s;
    }
    return q.normalized();
}

void applyLookAt(Transform& bone, const Vec3& target, const Vec3& up) {
    bone.rotation = solveLookAt(bone.position, target, up);
}

} // namespace phx
