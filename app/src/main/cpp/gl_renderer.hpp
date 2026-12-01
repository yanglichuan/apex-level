#pragma once

#include "bubble_physics.hpp"
#include "math_types.hpp"
#include "native_sensor_loop.hpp"
#include "tilt_solver.hpp"
#include "waveform_buffer.hpp"
#include <GLES3/gl3.h>
#include <array>
#include <atomic>
#include <cstdint>
#include <mutex>

namespace apex {

/** Immutable telemetry bundle pulled by Android HUD on Choreographer ticks. */
struct HudTelemetry {
    float rollDeg = 0.0f;
    float pitchDeg = 0.0f;
    float totalTiltDeg = 0.0f;
    float edgeAngleDeg = 0.0f;
    float edgeDeviationDeg = 0.0f;
    float rmsJitterDeg = 0.0f;
    float peakTiltDeg = 0.0f;
    float renderFps = 0.0f;
    float sensorHz = 0.0f;
    bool isUprightEdge = false;
    bool isLevelLocked = false;
    bool isFortyFiveLocked = false;
    bool hasCalibration = false;
    bool isHoldActive = false;
    bool isGyroActive = false;
    bool hasAccelerometer = false;
};

/**
 * High-speed OpenGL ES 3.0 instrument renderer managing shaders, GPU uniforms,
 * fluid bubble stepping, calibration state, and FPS telemetry.
 */
class GlRenderer {
public:
    GlRenderer() noexcept = default;
    ~GlRenderer() noexcept;

    void onSurfaceCreated() noexcept;
    void onSurfaceChanged(int width, int height) noexcept;
    void onDrawFrame() noexcept;

    void setMode(InstrumentMode mode) noexcept;
    void setHoldActive(bool isHold) noexcept;
    void triggerCalibrate() noexcept;
    void clearCalibration() noexcept;
    void setCalibrationMatrix(const float* matrix9, bool isActive) noexcept;
    void getCalibrationMatrix(float* outMatrix9) const noexcept;
    void resetPeak() noexcept;
    void injectSyntheticSample(const SensorSample& sample) noexcept;

    void attachSensorLoop(NativeSensorLoop* sensorLoop) noexcept;
    HudTelemetry getTelemetry() const noexcept;

private:
    static GLuint compileShader(GLenum type, const char* source) noexcept;
    static GLuint linkProgram(GLuint vertShader, GLuint fragShader) noexcept;
    void cacheUniformLocations() noexcept;
    void updateFrameStep(int64_t nowNs) noexcept;
    void bindFrameUniforms(
        int64_t nowNs,
        const HudTelemetry& snapTelemetry,
        const BubbleState& bubble,
        InstrumentMode mode,
        const Vec3& rawGravity
    ) const noexcept;
    void uploadWaveUniforms() const noexcept;
    void publishTelemetry(const TiltMeasurement& tilt, float sensorHz, const SensorSnapshot& snap) noexcept;

    NativeSensorLoop* sensorLoop_ = nullptr;
    TiltSolver tiltSolver_{};
    BubblePhysics bubblePhysics_{};
    WaveformBuffer waveform_{};

    mutable std::mutex controlMutex_{};
    Vec3 lastRawGravity_{0.0f, 0.0f, 1.0f};
    TiltMeasurement heldTilt_{};
    BubbleState currentBubble_{};
    HudTelemetry latestTelemetry_{};

    InstrumentMode mode_ = InstrumentMode::BULLSEYE_2D;
    bool isHoldActive_ = false;
    bool hasSyntheticOverride_ = false;
    SensorSnapshot syntheticSnapshot_{};
    SensorFusion syntheticFusion_{};

    int viewportWidth_ = 1;
    int viewportHeight_ = 1;
    int64_t startTimeNs_ = 0;
    int64_t lastFrameNs_ = 0;
    float smoothedFps_ = 60.0f;

    GLuint program_ = 0;
    GLuint emptyVao_ = 0;
    GLint locResolution_ = -1;
    GLint locBubblePos_ = -1;
    GLint locGravityXY_ = -1;
    GLint locReticleRadii_ = -1;
    GLint locSquashAngle_ = -1;
    GLint locSquashAmount_ = -1;
    GLint locLockBlend_ = -1;
    GLint locLockPulse_ = -1;
    GLint locEdgeAngleRad_ = -1;
    GLint locTotalTiltDeg_ = -1;
    GLint locRollDeg_ = -1;
    GLint locPitchDeg_ = -1;
    GLint locTimeSec_ = -1;
    GLint locMode_ = -1;
    GLint locIsUpright_ = -1;
    GLint locIsHold_ = -1;
    GLint locIsFortyFiveLock_ = -1;
    GLint locWavePacked_ = -1;
};

} // namespace apex
