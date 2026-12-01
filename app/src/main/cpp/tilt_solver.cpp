#include "tilt_solver.hpp"
#include <algorithm>
#include <cmath>

namespace apex {

namespace {

constexpr float UPRIGHT_ENTER_GZ = 0.38f;
constexpr float UPRIGHT_EXIT_GZ = 0.48f;
constexpr float LOCK_ENTER_DEG = 0.15f;
constexpr float LOCK_EXIT_DEG = 0.25f;
constexpr float FORTYFIVE_TARGET_DEG = 45.0f;

float sanitizeZero(float value) noexcept {
    return std::fabs(value) < 0.004f ? 0.0f : value;
}

} // namespace

TiltMeasurement TiltSolver::solve(
    const Vec3& rawGravity,
    float rmsJitterDeg,
    float peakTiltDeg
) noexcept {
    const Vec3 unitRaw = rawGravity.normalized();
    const Vec3 gCal = hasCalibration_
        ? calibrationMat_.multiply(unitRaw).normalized()
        : unitRaw;

    updateUprightState(std::fabs(gCal.z));

    const float zRef = gCal.z >= 0.0f ? std::max(gCal.z, 0.001f) : std::min(gCal.z, -0.001f);
    const float rollDeg = sanitizeZero(std::atan2(gCal.x, std::fabs(zRef)) * RAD_TO_DEG);
    const float pitchDeg = sanitizeZero(std::atan2(gCal.y, std::fabs(zRef)) * RAD_TO_DEG);
    const float totalTiltDeg = sanitizeZero(
        std::acos(std::clamp(std::fabs(gCal.z), 0.0f, 1.0f)) * RAD_TO_DEG
    );

    const float edgeAngleDeg = std::atan2(gCal.x, gCal.y) * RAD_TO_DEG;
    const float nearestCardinal = std::round(edgeAngleDeg / 90.0f) * 90.0f;
    const float edgeDeviationDeg = sanitizeZero(wrapTo180(edgeAngleDeg - nearestCardinal));

    const float activeDev = isUprightEdge_ ? std::fabs(edgeDeviationDeg) : totalTiltDeg;
    updateLockStates(activeDev, edgeAngleDeg);

    const float azimuthRad = std::atan2(gCal.y, gCal.x);

    return TiltMeasurement{
        rollDeg,
        pitchDeg,
        totalTiltDeg,
        edgeAngleDeg,
        edgeDeviationDeg,
        azimuthRad,
        rmsJitterDeg,
        peakTiltDeg,
        isUprightEdge_,
        isLevelLocked_,
        isFortyFiveLocked_
    };
}

void TiltSolver::calibrateTo(const Vec3& rawGravity) noexcept {
    const Vec3 rawUnit = rawGravity.normalized();
    const Vec3 target = resolveCalibrationTarget(rawUnit);
    calibrationMat_ = rotationFromTo(rawUnit, target);
    hasCalibration_ = true;
}

void TiltSolver::setCalibrationMatrix(const Mat3& matrix, bool isActive) noexcept {
    calibrationMat_ = matrix;
    hasCalibration_ = isActive;
}

void TiltSolver::clearCalibration() noexcept {
    calibrationMat_ = Mat3::identity();
    hasCalibration_ = false;
}

Vec3 TiltSolver::resolveCalibrationTarget(const Vec3& rawUnit) noexcept {
    if (std::fabs(rawUnit.z) >= UPRIGHT_EXIT_GZ) {
        return {0.0f, 0.0f, rawUnit.z >= 0.0f ? 1.0f : -1.0f};
    }
    if (std::fabs(rawUnit.x) >= std::fabs(rawUnit.y)) {
        return {rawUnit.x >= 0.0f ? 1.0f : -1.0f, 0.0f, 0.0f};
    }
    return {0.0f, rawUnit.y >= 0.0f ? 1.0f : -1.0f, 0.0f};
}

Mat3 TiltSolver::rotationFromTo(const Vec3& from, const Vec3& to) noexcept {
    const Vec3 a = from.normalized();
    const Vec3 b = to.normalized();
    const float cosT = std::clamp(a.dot(b), -1.0f, 1.0f);

    if (cosT > 0.999999f) {
        return Mat3::identity();
    }
    if (cosT < -0.999999f) {
        Vec3 ortho = std::fabs(a.x) < 0.9f ? Vec3{1.0f, 0.0f, 0.0f} : Vec3{0.0f, 1.0f, 0.0f};
        Vec3 axis = a.cross(ortho).normalized();
        return Mat3{{
            2.0f * axis.x * axis.x - 1.0f, 2.0f * axis.x * axis.y, 2.0f * axis.x * axis.z,
            2.0f * axis.y * axis.x, 2.0f * axis.y * axis.y - 1.0f, 2.0f * axis.y * axis.z,
            2.0f * axis.z * axis.x, 2.0f * axis.z * axis.y, 2.0f * axis.z * axis.z - 1.0f
        }};
    }

    const Vec3 v = a.cross(b);
    const float factor = 1.0f / (1.0f + cosT);
    const float vx = v.x, vy = v.y, vz = v.z;

    return Mat3{{
        1.0f - (vy * vy + vz * vz) * factor, vx * vy * factor - vz, vx * vz * factor + vy,
        vx * vy * factor + vz, 1.0f - (vx * vx + vz * vz) * factor, vy * vz * factor - vx,
        vx * vz * factor - vy, vy * vz * factor + vx, 1.0f - (vx * vx + vy * vy) * factor
    }};
}

float TiltSolver::wrapTo180(float deg) noexcept {
    float wrapped = std::fmod(deg + 180.0f, 360.0f);
    if (wrapped < 0.0f) {
        wrapped += 360.0f;
    }
    return wrapped - 180.0f;
}

void TiltSolver::updateUprightState(float absGz) noexcept {
    if (!isUprightEdge_ && absGz < UPRIGHT_ENTER_GZ) {
        isUprightEdge_ = true;
    } else if (isUprightEdge_ && absGz > UPRIGHT_EXIT_GZ) {
        isUprightEdge_ = false;
    }
}

void TiltSolver::updateLockStates(float deviationDeg, float edgeAngleDeg) noexcept {
    if (!isLevelLocked_ && deviationDeg <= LOCK_ENTER_DEG) {
        isLevelLocked_ = true;
    } else if (isLevelLocked_ && deviationDeg >= LOCK_EXIT_DEG) {
        isLevelLocked_ = false;
    }

    const float absMod90 = std::fabs(std::fmod(std::fabs(edgeAngleDeg), 90.0f) - FORTYFIVE_TARGET_DEG);
    if (!isFortyFiveLocked_ && isUprightEdge_ && absMod90 <= LOCK_ENTER_DEG) {
        isFortyFiveLocked_ = true;
    } else if (isFortyFiveLocked_ && (!isUprightEdge_ || absMod90 >= LOCK_EXIT_DEG)) {
        isFortyFiveLocked_ = false;
    }
}

} // namespace apex
