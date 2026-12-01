#include "../app/src/main/cpp/bubble_physics.hpp"
#include "../app/src/main/cpp/sensor_fusion.hpp"
#include "../app/src/main/cpp/tilt_solver.hpp"
#include "../app/src/main/cpp/waveform_buffer.hpp"

#include <cassert>
#include <cmath>
#include <iostream>
#include <vector>

using namespace apex;

namespace {

bool near(float actual, float expected, float tol = 0.05f) {
    return std::fabs(actual - expected) <= tol;
}

void testSensorFusionInitAndNaNGuard() {
    SensorFusion fusion;
    const Vec3 g0 = fusion.update(SensorSample{1000000LL, {0.0f, 0.0f, GRAVITY_STANDARD_MPS2}, {}, false});
    assert(near(g0.x, 0.0f, 1e-4f));
    assert(near(g0.y, 0.0f, 1e-4f));
    assert(near(g0.z, 1.0f, 1e-4f));

    // NaN and zero-length samples must be ignored safely.
    const Vec3 gNan = fusion.update(SensorSample{2000000LL, {NAN, 0.0f, 9.8f}, {}, false});
    assert(gNan.isFinite() && near(gNan.z, 1.0f, 1e-4f));

    const Vec3 gZero = fusion.update(SensorSample{3000000LL, {0.0f, 0.0f, 0.0f}, {}, false});
    assert(near(gZero.z, 1.0f, 1e-4f));
}

void testSensorFusionGyroRotationAndShockRejection() {
    SensorFusion fusion;
    int64_t ts = 1000000000LL;
    fusion.update(SensorSample{ts, {0.0f, 0.0f, GRAVITY_STANDARD_MPS2}, {0.0f, 0.0f, 0.0f}, true});

    // Pure +X angular velocity lifts +Y edge -> +Y gravity component increases.
    for (int i = 0; i < 20; ++i) {
        ts += 5000000LL; // 5 ms -> 200 Hz
        const Vec3 g = fusion.update(SensorSample{ts, {0.0f, 0.0f, GRAVITY_STANDARD_MPS2}, {1.0f, 0.0f, 0.0f}, true});
        assert(g.isFinite());
    }
    const Vec3 tilted = fusion.gravity();
    assert(tilted.y > 0.04f);

    // Sudden linear shock acceleration (22 m/s^2) should be damped heavily.
    const float yBeforeShock = tilted.y;
    const Vec3 gAfterShock = fusion.update(
        SensorSample{ts + 5000000LL, {20.0f, -10.0f, 5.0f}, {0.0f, 0.0f, 0.0f}, true}
    );
    assert(std::fabs(gAfterShock.y - yBeforeShock) < 0.02f);
}

void testSensorFusionStaticStepConvergence() {
    SensorFusion fusion;
    int64_t ts = 1000000000LL;
    fusion.update(SensorSample{ts, {0.0f, 0.0f, GRAVITY_STANDARD_MPS2}, {0.0f, 0.0f, 0.0f}, true});

    // Simulate static step jump to 30 degrees roll.
    const float rad = 30.0f * DEG_TO_RAD;
    const Vec3 targetAccel{
        std::sin(rad) * GRAVITY_STANDARD_MPS2,
        0.0f,
        std::cos(rad) * GRAVITY_STANDARD_MPS2
    };
    for (int i = 0; i < 40; ++i) {
        ts += 5000000LL; // 200ms total
        fusion.update(SensorSample{ts, targetAccel, {0.0f, 0.0f, 0.0f}, true});
    }
    const Vec3 g = fusion.gravity();
    const float solvedDeg = std::atan2(g.x, g.z) * RAD_TO_DEG;
    assert(near(solvedDeg, 30.0f, 1.0f));
}

void testTiltSolverCalibrationAndHysteresis() {
    TiltSolver solver;

    // Flat 0 deg -> locked.
    const TiltMeasurement flat = solver.solve({0.0f, 0.0f, 1.0f}, 0.01f, 0.0f);
    assert(near(flat.totalTiltDeg, 0.0f, 0.01f));
    assert(flat.isLevelLocked);
    assert(!flat.isUprightEdge);

    // Hysteresis: 0.20 deg stays locked, 0.26 deg unlocks, 0.18 deg stays unlocked.
    const float deg20 = 0.20f * DEG_TO_RAD;
    assert(solver.solve({std::sin(deg20), 0.0f, std::cos(deg20)}, 0.0f, 0.2f).isLevelLocked);
    const float deg26 = 0.26f * DEG_TO_RAD;
    assert(!solver.solve({std::sin(deg26), 0.0f, std::cos(deg26)}, 0.0f, 0.26f).isLevelLocked);
    const float deg18 = 0.18f * DEG_TO_RAD;
    assert(!solver.solve({std::sin(deg18), 0.0f, std::cos(deg18)}, 0.0f, 0.26f).isLevelLocked);

    // Calibrate on a 7.5 degree tilted surface -> reads 0.00 deg!
    const float rad75 = 7.5f * DEG_TO_RAD;
    const Vec3 tiltedSurface{std::sin(rad75), 0.0f, std::cos(rad75)};
    solver.calibrateTo(tiltedSurface);
    assert(solver.hasCalibration());
    const TiltMeasurement zeroed = solver.solve(tiltedSurface, 0.0f, 0.0f);
    assert(near(zeroed.totalTiltDeg, 0.0f, 0.02f));
    assert(zeroed.isLevelLocked);

    // Clear calibration restores 7.5 deg.
    solver.clearCalibration();
    assert(!solver.hasCalibration());
    const TiltMeasurement restored = solver.solve(tiltedSurface, 0.0f, 0.0f);
    assert(near(restored.rollDeg, 7.5f, 0.05f));

    // Antiparallel 180 deg calibration rotation edge case must remain valid orthogonal matrix.
    const Mat3 flip = TiltSolver::rotationFromTo({0.0f, 0.0f, -1.0f}, {0.0f, 0.0f, 1.0f});
    const Vec3 flipped = flip.multiply({0.0f, 0.0f, -1.0f});
    assert(near(flipped.z, 1.0f, 1e-4f));
}

void testTiltSolverUprightEdgeAnd45Lock() {
    TiltSolver solver;
    const float rad45 = 45.0f * DEG_TO_RAD;
    const TiltMeasurement edge45 = solver.solve({std::sin(rad45), std::cos(rad45), 0.0f}, 0.0f, 0.0f);
    assert(edge45.isUprightEdge);
    assert(edge45.isFortyFiveLocked);
    assert(near(edge45.edgeAngleDeg, 45.0f, 0.05f));
}

void testBubblePhysicsConvergenceAndPulse() {
    BubblePhysics physics;
    TiltMeasurement unlocked{};
    unlocked.totalTiltDeg = 5.0f;
    unlocked.azimuthRad = 0.0f;
    unlocked.isLevelLocked = false;

    BubbleState state{};
    for (int i = 0; i < 120; ++i) {
        state = physics.step(unlocked, InstrumentMode::BULLSEYE_2D, 0.008f);
    }
    const float expectedX = BubblePhysics::angleToRadialFraction(5.0f) * 0.78f;
    assert(near(state.posX, expectedX, 0.02f));
    assert(near(state.posY, 0.0f, 0.01f));

    // Trigger lock transition -> pulse spikes to 1.0 and decays smoothly.
    TiltMeasurement locked{};
    locked.totalTiltDeg = 0.05f;
    locked.isLevelLocked = true;
    const BubbleState pulseStart = physics.step(locked, InstrumentMode::BULLSEYE_2D, 0.008f);
    assert(near(pulseStart.lockPulse, 1.0f, 1e-4f));
    const BubbleState pulseLater = physics.step(locked, InstrumentMode::BULLSEYE_2D, 0.25f);
    assert(pulseLater.lockPulse < pulseStart.lockPulse && pulseLater.lockPulse > 0.0f);

    // Extreme tilt clamps cleanly inside MAX_TRAVEL_RADIUS and induces wall squash.
    TiltMeasurement extreme{};
    extreme.totalTiltDeg = 40.0f;
    extreme.azimuthRad = 0.5f;
    BubbleState clamped{};
    for (int i = 0; i < 80; ++i) {
        clamped = physics.step(extreme, InstrumentMode::BULLSEYE_2D, 0.008f);
    }
    assert(std::hypot(clamped.posX, clamped.posY) <= 0.7801f);
    assert(clamped.squashAmount > 0.05f);
}

void testWaveformBufferRingOrderAndRms() {
    WaveformBuffer rmsBuf;
    for (int i = 1; i <= 60; ++i) {
        const float sign = (i % 2 == 0) ? 0.5f : -0.5f;
        rmsBuf.push(0.0f, sign, std::fabs(sign));
    }
    assert(near(rmsBuf.peakTiltDeg(), 0.5f, 1e-4f));
    assert(near(rmsBuf.computeRmsJitterDeg(), 0.5f, 0.02f));

    WaveformBuffer ringBuf;
    for (int i = 1; i <= 200; ++i) {
        ringBuf.push(static_cast<float>(i), static_cast<float>(-i), 1.0f);
    }
    float out[128 * 2]{};
    ringBuf.copyRecentOrdered(out, 128);
    // Newest 128 out of 1..200 are 73..200.
    assert(near(out[0], 73.0f, 1e-4f));
    assert(near(out[1], -73.0f, 1e-4f));
    assert(near(out[127 * 2], 200.0f, 1e-4f));
    assert(near(out[127 * 2 + 1], -200.0f, 1e-4f));

    rmsBuf.resetPeak();
    assert(near(rmsBuf.peakTiltDeg(), 0.0f, 1e-4f));
}

} // namespace

int main() {
    testSensorFusionInitAndNaNGuard();
    testSensorFusionGyroRotationAndShockRejection();
    testSensorFusionStaticStepConvergence();
    testTiltSolverCalibrationAndHysteresis();
    testTiltSolverUprightEdgeAnd45Lock();
    testBubblePhysicsConvergenceAndPulse();
    testWaveformBufferRingOrderAndRms();
    std::cout << "All 7 native C++ engine test suites PASSED." << std::endl;
    return 0;
}
