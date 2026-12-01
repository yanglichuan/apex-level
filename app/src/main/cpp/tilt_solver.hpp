#pragma once

#include "math_types.hpp"

namespace apex {

/**
 * Solves planar dual-axis roll/pitch, upright edge clinometer angles,
 * hysteresis lock states, and 3D Rodrigues calibration offsets.
 */
class TiltSolver {
public:
    TiltSolver() noexcept = default;

    /** Solves tilt angles from raw normalized gravity-reaction vector. */
    TiltMeasurement solve(const Vec3& rawGravity, float rmsJitterDeg, float peakTiltDeg) noexcept;

    /** Calibrates relative zero offset against the given raw gravity vector. */
    void calibrateTo(const Vec3& rawGravity) noexcept;

    /** Installs an explicit calibration rotation matrix (e.g., restored from storage). */
    void setCalibrationMatrix(const Mat3& matrix, bool isActive) noexcept;

    /** Clears relative calibration back to true absolute Earth gravity. */
    void clearCalibration() noexcept;

    bool hasCalibration() const noexcept { return hasCalibration_; }
    const Mat3& calibrationMatrix() const noexcept { return calibrationMat_; }

    /** Computes shortest 3D rotation matrix mapping unit vector `from` to `to`. */
    static Mat3 rotationFromTo(const Vec3& from, const Vec3& to) noexcept;

private:
    static Vec3 resolveCalibrationTarget(const Vec3& rawUnit) noexcept;
    static float wrapTo180(float deg) noexcept;
    void updateUprightState(float absGz) noexcept;
    void updateLockStates(float deviationDeg, float edgeAngleDeg) noexcept;

    Mat3 calibrationMat_ = Mat3::identity();
    bool hasCalibration_ = false;
    bool isUprightEdge_ = false;
    bool isLevelLocked_ = false;
    bool isFortyFiveLocked_ = false;
};

} // namespace apex
