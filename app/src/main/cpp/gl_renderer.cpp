#include "gl_renderer.hpp"
#include "gl_shader_sources.hpp"

#include <android/log.h>
#include <algorithm>
#include <chrono>
#include <cmath>

namespace apex {

namespace {

constexpr char LOG_TAG[] = "ApexGlRenderer";
constexpr size_t WAVE_SAMPLE_COUNT = 128;

int64_t monotonicNowNs() noexcept {
    const auto now = std::chrono::steady_clock::now().time_since_epoch();
    return std::chrono::duration_cast<std::chrono::nanoseconds>(now).count();
}

} // namespace

GlRenderer::~GlRenderer() noexcept {
    if (program_ != 0) {
        glDeleteProgram(program_);
        program_ = 0;
    }
    if (emptyVao_ != 0) {
        glDeleteVertexArrays(1, &emptyVao_);
        emptyVao_ = 0;
    }
}

void GlRenderer::attachSensorLoop(NativeSensorLoop* sensorLoop) noexcept {
    sensorLoop_ = sensorLoop;
}

void GlRenderer::onSurfaceCreated() noexcept {
    const GLuint vert = compileShader(GL_VERTEX_SHADER, shaders::FULLSCREEN_VERTEX_SHADER);
    const GLuint frag = compileShader(GL_FRAGMENT_SHADER, shaders::INSTRUMENT_FRAGMENT_SHADER);
    if (vert == 0 || frag == 0) {
        return;
    }
    program_ = linkProgram(vert, frag);
    glDeleteShader(vert);
    glDeleteShader(frag);

    if (program_ != 0) {
        glGenVertexArrays(1, &emptyVao_);
        cacheUniformLocations();
    }
    startTimeNs_ = monotonicNowNs();
    lastFrameNs_ = startTimeNs_;
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
}

void GlRenderer::onSurfaceChanged(int width, int height) noexcept {
    viewportWidth_ = std::max(1, width);
    viewportHeight_ = std::max(1, height);
    glViewport(0, 0, viewportWidth_, viewportHeight_);
}

void GlRenderer::onDrawFrame() noexcept {
    if (program_ == 0) {
        glClearColor(0.03f, 0.04f, 0.06f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        return;
    }

    const int64_t nowNs = monotonicNowNs();
    updateFrameStep(nowNs);

    glUseProgram(program_);
    glBindVertexArray(emptyVao_);

    HudTelemetry snapTelemetry;
    BubbleState bubble;
    InstrumentMode mode;
    Vec3 rawGravity;
    {
        std::lock_guard<std::mutex> lock(controlMutex_);
        snapTelemetry = latestTelemetry_;
        bubble = currentBubble_;
        mode = mode_;
        rawGravity = lastRawGravity_;
    }

    bindFrameUniforms(nowNs, snapTelemetry, bubble, mode, rawGravity);
    if (mode == InstrumentMode::WAVEFORM_SCOPE) {
        uploadWaveUniforms();
    }

    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    glBindVertexArray(0);
}

void GlRenderer::bindFrameUniforms(
    int64_t nowNs,
    const HudTelemetry& snapTelemetry,
    const BubbleState& bubble,
    InstrumentMode mode,
    const Vec3& rawGravity
) const noexcept {
    const float timeSec = static_cast<float>(nowNs - startTimeNs_) * 1e-9f;
    const float lockBlend = snapTelemetry.isLevelLocked ? 1.0f : 0.0f;

    glUniform2f(locResolution_, static_cast<float>(viewportWidth_), static_cast<float>(viewportHeight_));
    glUniform2f(locBubblePos_, bubble.posX, bubble.posY);
    glUniform2f(locGravityXY_, rawGravity.x, rawGravity.y);
    glUniform4f(
        locReticleRadii_,
        BubblePhysics::angleToRadialFraction(0.5f) * 0.78f,
        BubblePhysics::angleToRadialFraction(2.0f) * 0.78f,
        BubblePhysics::angleToRadialFraction(5.0f) * 0.78f,
        BubblePhysics::angleToRadialFraction(10.0f) * 0.78f
    );
    glUniform1f(locSquashAngle_, bubble.squashAngleRad);
    glUniform1f(locSquashAmount_, bubble.squashAmount);
    glUniform1f(locLockBlend_, lockBlend);
    glUniform1f(locLockPulse_, bubble.lockPulse);
    glUniform1f(locEdgeAngleRad_, snapTelemetry.edgeAngleDeg * DEG_TO_RAD);
    glUniform1f(locTotalTiltDeg_, snapTelemetry.totalTiltDeg);
    glUniform1f(locRollDeg_, snapTelemetry.rollDeg);
    glUniform1f(locPitchDeg_, snapTelemetry.pitchDeg);
    glUniform1f(locTimeSec_, timeSec);
    glUniform1i(locMode_, static_cast<int>(mode));
    glUniform1i(locIsUpright_, snapTelemetry.isUprightEdge ? 1 : 0);
    glUniform1i(locIsHold_, snapTelemetry.isHoldActive ? 1 : 0);
    glUniform1i(locIsFortyFiveLock_, snapTelemetry.isFortyFiveLocked ? 1 : 0);
}

void GlRenderer::updateFrameStep(int64_t nowNs) noexcept {
    const float rawDt = lastFrameNs_ > 0
        ? static_cast<float>(nowNs - lastFrameNs_) * 1e-9f
        : 0.016f;
    lastFrameNs_ = nowNs;
    const float frameDt = std::clamp(rawDt, 0.001f, 0.05f);
    if (rawDt > 0.001f && rawDt < 0.25f) {
        const float instantFps = 1.0f / rawDt;
        smoothedFps_ = smoothedFps_ * 0.88f + instantFps * 0.12f;
    }

    SensorSnapshot snap{};
    if (sensorLoop_ != nullptr) {
        snap = sensorLoop_->readSnapshot();
    }

    std::lock_guard<std::mutex> lock(controlMutex_);
    if (hasSyntheticOverride_) {
        snap = syntheticSnapshot_;
    }
    lastRawGravity_ = snap.rawGravity;

    TiltMeasurement tilt = heldTilt_;
    if (!isHoldActive_) {
        tilt = tiltSolver_.solve(
            snap.rawGravity,
            waveform_.computeRmsJitterDeg(),
            waveform_.peakTiltDeg()
        );
        waveform_.push(tilt.rollDeg, tilt.pitchDeg, tilt.totalTiltDeg);
        tilt.rmsJitterDeg = waveform_.computeRmsJitterDeg();
        tilt.peakTiltDeg = waveform_.peakTiltDeg();
        heldTilt_ = tilt;
    }

    currentBubble_ = bubblePhysics_.step(tilt, mode_, frameDt);
    publishTelemetry(tilt, snap.sampleRateHz, snap);
}

void GlRenderer::publishTelemetry(
    const TiltMeasurement& tilt,
    float sensorHz,
    const SensorSnapshot& snap
) noexcept {
    latestTelemetry_ = HudTelemetry{
        tilt.rollDeg,
        tilt.pitchDeg,
        tilt.totalTiltDeg,
        tilt.edgeAngleDeg,
        tilt.edgeDeviationDeg,
        tilt.rmsJitterDeg,
        tilt.peakTiltDeg,
        smoothedFps_,
        sensorHz,
        tilt.isUprightEdge,
        tilt.isLevelLocked,
        tilt.isFortyFiveLocked,
        tiltSolver_.hasCalibration(),
        isHoldActive_,
        snap.isGyroActive,
        snap.hasAccelerometer
    };
}

void GlRenderer::uploadWaveUniforms() const noexcept {
    if (locWavePacked_ < 0) {
        return;
    }
    std::array<float, WAVE_SAMPLE_COUNT * 2> interleaved{};
    {
        std::lock_guard<std::mutex> lock(controlMutex_);
        waveform_.copyRecentOrdered(interleaved.data(), WAVE_SAMPLE_COUNT);
    }
    glUniform4fv(locWavePacked_, 64, interleaved.data());
}

void GlRenderer::setMode(InstrumentMode mode) noexcept {
    std::lock_guard<std::mutex> lock(controlMutex_);
    mode_ = mode;
}

void GlRenderer::setHoldActive(bool isHold) noexcept {
    std::lock_guard<std::mutex> lock(controlMutex_);
    isHoldActive_ = isHold;
}

void GlRenderer::triggerCalibrate() noexcept {
    std::lock_guard<std::mutex> lock(controlMutex_);
    tiltSolver_.calibrateTo(lastRawGravity_);
    waveform_.resetPeak();
}

void GlRenderer::clearCalibration() noexcept {
    std::lock_guard<std::mutex> lock(controlMutex_);
    tiltSolver_.clearCalibration();
    waveform_.resetPeak();
}

void GlRenderer::setCalibrationMatrix(const float* matrix9, bool isActive) noexcept {
    if (matrix9 == nullptr) {
        return;
    }
    Mat3 mat{};
    for (int i = 0; i < 9; ++i) {
        if (!std::isfinite(matrix9[i])) {
            return;
        }
        mat.m[i] = matrix9[i];
    }
    std::lock_guard<std::mutex> lock(controlMutex_);
    tiltSolver_.setCalibrationMatrix(mat, isActive);
}

void GlRenderer::getCalibrationMatrix(float* outMatrix9) const noexcept {
    if (outMatrix9 == nullptr) {
        return;
    }
    std::lock_guard<std::mutex> lock(controlMutex_);
    const Mat3& mat = tiltSolver_.calibrationMatrix();
    for (int i = 0; i < 9; ++i) {
        outMatrix9[i] = mat.m[i];
    }
}

void GlRenderer::resetPeak() noexcept {
    std::lock_guard<std::mutex> lock(controlMutex_);
    waveform_.resetPeak();
}

void GlRenderer::injectSyntheticSample(const SensorSample& sample) noexcept {
    std::lock_guard<std::mutex> lock(controlMutex_);
    hasSyntheticOverride_ = true;
    const Vec3 fused = syntheticFusion_.update(sample);
    syntheticSnapshot_ = SensorSnapshot{
        fused,
        syntheticFusion_.sampleRateHz(),
        syntheticSnapshot_.sampleCount + 1,
        sample.hasGyro,
        true
    };
}

HudTelemetry GlRenderer::getTelemetry() const noexcept {
    std::lock_guard<std::mutex> lock(controlMutex_);
    return latestTelemetry_;
}

GLuint GlRenderer::compileShader(GLenum type, const char* source) noexcept {
    const GLuint shader = glCreateShader(type);
    if (shader == 0) {
        return 0;
    }
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);

    GLint compiled = GL_FALSE;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
    if (compiled != GL_TRUE) {
        char infoLog[512]{};
        glGetShaderInfoLog(shader, sizeof(infoLog), nullptr, infoLog);
        __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, "Shader compile failed: %s", infoLog);
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}

GLuint GlRenderer::linkProgram(GLuint vertShader, GLuint fragShader) noexcept {
    const GLuint program = glCreateProgram();
    if (program == 0) {
        return 0;
    }
    glAttachShader(program, vertShader);
    glAttachShader(program, fragShader);
    glLinkProgram(program);

    GLint linked = GL_FALSE;
    glGetProgramiv(program, GL_LINK_STATUS, &linked);
    if (linked != GL_TRUE) {
        char infoLog[512]{};
        glGetProgramInfoLog(program, sizeof(infoLog), nullptr, infoLog);
        __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, "Program link failed: %s", infoLog);
        glDeleteProgram(program);
        return 0;
    }
    return program;
}

void GlRenderer::cacheUniformLocations() noexcept {
    locResolution_ = glGetUniformLocation(program_, "uResolution");
    locBubblePos_ = glGetUniformLocation(program_, "uBubblePos");
    locGravityXY_ = glGetUniformLocation(program_, "uGravityXY");
    locReticleRadii_ = glGetUniformLocation(program_, "uReticleRadii");
    locSquashAngle_ = glGetUniformLocation(program_, "uSquashAngle");
    locSquashAmount_ = glGetUniformLocation(program_, "uSquashAmount");
    locLockBlend_ = glGetUniformLocation(program_, "uLockBlend");
    locLockPulse_ = glGetUniformLocation(program_, "uLockPulse");
    locEdgeAngleRad_ = glGetUniformLocation(program_, "uEdgeAngleRad");
    locTotalTiltDeg_ = glGetUniformLocation(program_, "uTotalTiltDeg");
    locRollDeg_ = glGetUniformLocation(program_, "uRollDeg");
    locPitchDeg_ = glGetUniformLocation(program_, "uPitchDeg");
    locTimeSec_ = glGetUniformLocation(program_, "uTimeSec");
    locMode_ = glGetUniformLocation(program_, "uMode");
    locIsUpright_ = glGetUniformLocation(program_, "uIsUpright");
    locIsHold_ = glGetUniformLocation(program_, "uIsHold");
    locIsFortyFiveLock_ = glGetUniformLocation(program_, "uIsFortyFiveLock");
    locWavePacked_ = glGetUniformLocation(program_, "uWavePacked");
}

} // namespace apex
