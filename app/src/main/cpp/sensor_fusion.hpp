#pragma once

#include "math_types.hpp"

namespace apex {

/**
 * Adaptive complementary IMU gravity observer.
 * Fuses high-rate gyroscope angular velocity with accelerometer gravity vector
 * to achieve zero-lag motion response and sub-0.02 degree static stability.
 */
class SensorFusion {
public:
    SensorFusion() noexcept = default;

    /** Resets estimated gravity and sampling timing state. */
    void reset() noexcept;

    /** Processes an IMU sample and returns normalized gravity-reaction vector. */
    Vec3 update(const SensorSample& sample) noexcept;

    /** Returns the latest normalized gravity-reaction estimate. */
    Vec3 gravity() const noexcept { return gravityEst_; }

    /** Returns smoothed sensor sampling frequency in Hz. */
    float sampleRateHz() const noexcept { return sampleRateHz_; }

    /** Indicates whether gyroscope fusion has contributed valid samples. */
    bool isGyroActive() const noexcept { return isGyroActive_; }

private:
    static Vec3 rotateByGyro(const Vec3& vec, const Vec3& gyro, float dtSec) noexcept;
    static float computeAdaptiveTau(float gyroMag, float accelMag, float angleErrRad) noexcept;
    float computeDeltaSeconds(int64_t timestampNs) noexcept;
    void updateSampleRate(float dtSec) noexcept;

    Vec3 gravityEst_{0.0f, 0.0f, 1.0f};
    int64_t lastTimestampNs_ = 0;
    float sampleRateHz_ = 0.0f;
    bool isInitialized_ = false;
    bool isGyroActive_ = false;
};

} // namespace apex
