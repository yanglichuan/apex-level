#pragma once

#include "math_types.hpp"

namespace apex {

/**
 * Simulates viscous fluid bubble kinematics with sub-stepped spring-damper physics,
 * meniscus wall compression, velocity deformation, and level-lock pulse waves.
 */
class BubblePhysics {
public:
    BubblePhysics() noexcept = default;

    /** Resets bubble position, velocity, and lock pulse to resting center. */
    void reset() noexcept;

    /** Advances fluid kinematics by frame delta seconds using current tilt measurement. */
    BubbleState step(const TiltMeasurement& tilt, InstrumentMode mode, float dtSec) noexcept;

    /** Maps a tilt angle in degrees to normalized radial dial fraction [0, 1). */
    static float angleToRadialFraction(float angleDeg) noexcept;

private:
    static void computeTargetPosition(
        const TiltMeasurement& tilt,
        InstrumentMode mode,
        float& outTargetX,
        float& outTargetY
    ) noexcept;

    void integrateSubStep(float targetX, float targetY, float stepDt) noexcept;
    void updateSquash(float targetX, float targetY) noexcept;

    BubbleState state_{};
    bool wasLevelLocked_ = false;
};

} // namespace apex
