#pragma once

#include "phoenix/math/Math.hpp"

#include <vector>

namespace phx {

// Joint chain IK solvers operating on world-space joint positions.
// A chain is a list of joints from root (index 0, usually fixed) to end
// effector (last index). Bone lengths are preserved by all solvers.

struct IKResult {
    bool reached = false;
    f32 error = 0.0f;
    u32 iterations = 0;
};

// Analytic two-bone IK (upper arm + forearm). `joints` must contain exactly
// three positions and `target` must be reachable within the bone lengths;
// otherwise the chain stretches toward the target.
IKResult solveTwoBoneIK(std::vector<Vec3>& joints, const Vec3& target,
                        const Vec3& poleVector, u32 iterations = 16,
                        f32 tolerance = 1e-3f);

// FABRIK: fast iterative solver, good for long chains.
IKResult solveFABRIK(std::vector<Vec3>& joints, const Vec3& target,
                     u32 iterations = 16, f32 tolerance = 1e-3f);

// Cyclic Coordinate Descent. `maxAngles` (optional, per joint) limits the
// rotation of each joint per iteration, approximating joint constraints.
IKResult solveCCD(std::vector<Vec3>& joints, const Vec3& target,
                  u32 iterations = 16, f32 tolerance = 1e-3f,
                  const std::vector<f32>* maxAngles = nullptr);

// Rotation that aims the -Z forward axis at the target (look-at IK).
Quat solveLookAt(const Vec3& eye, const Vec3& target, const Vec3& up = kAxisY);

// Applies a look-at rotation to a bone transform without moving it.
void applyLookAt(Transform& bone, const Vec3& target, const Vec3& up = kAxisY);

} // namespace phx
