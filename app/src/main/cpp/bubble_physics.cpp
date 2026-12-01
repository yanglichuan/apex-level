#include "bubble_physics.hpp"
#include <algorithm>
#include <cmath>

namespace apex {

namespace {

constexpr float MAX_TRAVEL_RADIUS = 0.78f;
constexpr float DIAL_SCALE_DEG = 8.5f;
constexpr float SPRING_OMEGA = 26.0f;
constexpr float DAMPING_ZETA = 0.80f;
constexpr float MAX_SUBSTEP_DT = 0.004f;
constexpr float PULSE_DECAY_PER_SEC = 1.85f;

} // namespace

void BubblePhysics::reset() noexcept {
    state_ = BubbleState{};
    wasLevelLocked_ = false;
}

float BubblePhysics::angleToRadialFraction(float angleDeg) noexcept {
    return std::tanh(std::fabs(angleDeg) / DIAL_SCALE_DEG);
}

BubbleState BubblePhysics::step(
    const TiltMeasurement& tilt,
    InstrumentMode mode,
    float dtSec
) noexcept {
    const float clampedDt = std::clamp(dtSec, 0.0005f, 0.05f);
    float targetX = 0.0f;
    float targetY = 0.0f;
    computeTargetPosition(tilt, mode, targetX, targetY);

    const int subSteps = std::max(1, static_cast<int>(std::ceil(clampedDt / MAX_SUBSTEP_DT)));
    const float subDt = clampedDt / static_cast<float>(subSteps);
    for (int i = 0; i < subSteps; ++i) {
        integrateSubStep(targetX, targetY, subDt);
    }

    updateSquash(targetX, targetY);

    if (tilt.isLevelLocked && !wasLevelLocked_) {
        state_.lockPulse = 1.0f;
    } else if (state_.lockPulse > 0.0f) {
        state_.lockPulse = std::max(0.0f, state_.lockPulse - PULSE_DECAY_PER_SEC * clampedDt);
    }
    wasLevelLocked_ = tilt.isLevelLocked;

    return state_;
}

void BubblePhysics::computeTargetPosition(
    const TiltMeasurement& tilt,
    InstrumentMode mode,
    float& outTargetX,
    float& outTargetY
) noexcept {
    if (mode == InstrumentMode::EDGE_VIAL_1D && tilt.isUprightEdge) {
        const float sign = tilt.edgeDeviationDeg >= 0.0f ? 1.0f : -1.0f;
        const float frac = angleToRadialFraction(tilt.edgeDeviationDeg);
        outTargetX = sign * frac * MAX_TRAVEL_RADIUS;
        outTargetY = 0.0f;
        return;
    }

    const float frac = angleToRadialFraction(tilt.totalTiltDeg);
    const float radius = frac * MAX_TRAVEL_RADIUS;
    outTargetX = std::cos(tilt.azimuthRad) * radius;
    outTargetY = std::sin(tilt.azimuthRad) * radius;
}

void BubblePhysics::integrateSubStep(float targetX, float targetY, float stepDt) noexcept {
    const float k = SPRING_OMEGA * SPRING_OMEGA;
    const float c = 2.0f * DAMPING_ZETA * SPRING_OMEGA;

    const float accelX = k * (targetX - state_.posX) - c * state_.velX;
    const float accelY = k * (targetY - state_.posY) - c * state_.velY;

    state_.velX += accelX * stepDt;
    state_.velY += accelY * stepDt;
    state_.posX += state_.velX * stepDt;
    state_.posY += state_.velY * stepDt;

    const float dist = std::hypot(state_.posX, state_.posY);
    if (dist > MAX_TRAVEL_RADIUS) {
        const float inv = MAX_TRAVEL_RADIUS / dist;
        state_.posX *= inv;
        state_.posY *= inv;
        state_.velX *= 0.55f;
        state_.velY *= 0.55f;
    }
}

void BubblePhysics::updateSquash(float targetX, float targetY) noexcept {
    const float speed = std::hypot(state_.velX, state_.velY);
    const float radial = std::hypot(state_.posX, state_.posY);
    const float targetDist = std::hypot(targetX, targetY);

    const float motionSquash = std::min(0.16f, speed * 0.032f);
    const float wallPush = std::max(0.0f, targetDist - MAX_TRAVEL_RADIUS * 0.88f);
    const float wallSquash = std::min(0.18f, wallPush * 1.1f);

    if (wallSquash >= motionSquash && radial > 0.01f) {
        state_.squashAmount = wallSquash;
        state_.squashAngleRad = std::atan2(state_.posY, state_.posX);
    } else {
        state_.squashAmount = motionSquash;
        state_.squashAngleRad = speed > 0.02f
            ? std::atan2(state_.velY, state_.velX)
            : 0.0f;
    }
}

} // namespace apex
