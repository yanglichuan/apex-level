#include "sensor_fusion.hpp"
#include <algorithm>

namespace apex {

namespace {

constexpr float MIN_DT_SEC = 0.0005f;
constexpr float MAX_DT_SEC = 0.0500f;
constexpr float STEADY_GYRO_RAD_S = 0.06f;
constexpr float STEP_ANGLE_THRESHOLD_RAD = 0.012f;
constexpr float ACCEL_SHOCK_DEV_MPS2 = 1.25f;

} // namespace

void SensorFusion::reset() noexcept {
    gravityEst_ = {0.0f, 0.0f, 1.0f};
    lastTimestampNs_ = 0;
    sampleRateHz_ = 0.0f;
    isInitialized_ = false;
    isGyroActive_ = false;
}

Vec3 SensorFusion::update(const SensorSample& sample) noexcept {
    if (!sample.accel.isFinite() || sample.accel.lengthSq() < 1.0f) {
        return gravityEst_;
    }

    const Vec3 accelNorm = sample.accel.normalized();
    if (!isInitialized_) {
        gravityEst_ = accelNorm;
        lastTimestampNs_ = sample.timestampNs;
        isInitialized_ = true;
        return gravityEst_;
    }

    const float dtSec = computeDeltaSeconds(sample.timestampNs);
    updateSampleRate(dtSec);

    Vec3 predicted = gravityEst_;
    float gyroMag = 0.0f;
    if (sample.hasGyro && sample.gyro.isFinite()) {
        gyroMag = sample.gyro.length();
        predicted = rotateByGyro(gravityEst_, sample.gyro, dtSec);
        isGyroActive_ = true;
    }

    const float dotVal = std::clamp(predicted.dot(accelNorm), -1.0f, 1.0f);
    const float angleErrRad = std::acos(dotVal);
    const float tauSec = sample.hasGyro
        ? computeAdaptiveTau(gyroMag, sample.accel.length(), angleErrRad)
        : (angleErrRad > STEP_ANGLE_THRESHOLD_RAD ? 0.045f : 0.14f);

    const float alpha = 1.0f - std::exp(-dtSec / tauSec);
    gravityEst_ = Vec3{
        predicted.x + alpha * (accelNorm.x - predicted.x),
        predicted.y + alpha * (accelNorm.y - predicted.y),
        predicted.z + alpha * (accelNorm.z - predicted.z)
    }.normalized();
    return gravityEst_;
}

Vec3 SensorFusion::rotateByGyro(const Vec3& vec, const Vec3& gyro, float dtSec) noexcept {
    // Body-frame vector change under angular velocity omega satisfies dv/dt = -omega x v.
    const Vec3 omegaDt{-gyro.x * dtSec, -gyro.y * dtSec, -gyro.z * dtSec};
    const float theta = omegaDt.length();
    if (theta < EPSILON_MAG) {
        return vec;
    }

    const Vec3 axis{omegaDt.x / theta, omegaDt.y / theta, omegaDt.z / theta};
    const float cosT = std::cos(theta);
    const float sinT = std::sin(theta);
    const Vec3 kCrossV = axis.cross(vec);
    const float kDotV = axis.dot(vec);

    return Vec3{
        vec.x * cosT + kCrossV.x * sinT + axis.x * kDotV * (1.0f - cosT),
        vec.y * cosT + kCrossV.y * sinT + axis.y * kDotV * (1.0f - cosT),
        vec.z * cosT + kCrossV.z * sinT + axis.z * kDotV * (1.0f - cosT)
    }.normalized();
}

float SensorFusion::computeAdaptiveTau(
    float gyroMag,
    float accelMag,
    float angleErrRad
) noexcept {
    const float accelDeviation = std::fabs(accelMag - GRAVITY_STANDARD_MPS2);
    if (accelDeviation > ACCEL_SHOCK_DEV_MPS2) {
        return 1.80f;
    }
    if (gyroMag < STEADY_GYRO_RAD_S && angleErrRad > STEP_ANGLE_THRESHOLD_RAD) {
        return 0.045f;
    }
    if (gyroMag < 0.03f && accelDeviation < 0.25f) {
        return 0.16f;
    }
    return 0.16f;
}

float SensorFusion::computeDeltaSeconds(int64_t timestampNs) noexcept {
    if (lastTimestampNs_ <= 0 || timestampNs <= lastTimestampNs_) {
        lastTimestampNs_ = timestampNs;
        return 0.005f;
    }
    const float rawDt = static_cast<float>(timestampNs - lastTimestampNs_) * 1e-9f;
    lastTimestampNs_ = timestampNs;
    return std::clamp(rawDt, MIN_DT_SEC, MAX_DT_SEC);
}

void SensorFusion::updateSampleRate(float dtSec) noexcept {
    const float instantHz = 1.0f / std::max(dtSec, MIN_DT_SEC);
    if (sampleRateHz_ <= 0.0f) {
        sampleRateHz_ = instantHz;
        return;
    }
    sampleRateHz_ = sampleRateHz_ * 0.92f + instantHz * 0.08f;
}

} // namespace apex
