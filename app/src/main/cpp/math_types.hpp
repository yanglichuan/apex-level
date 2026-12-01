#pragma once

#include <cmath>
#include <cstdint>

namespace apex {

inline constexpr float GRAVITY_STANDARD_MPS2 = 9.80665f;
inline constexpr float RAD_TO_DEG = 57.29577951308232f;
inline constexpr float DEG_TO_RAD = 0.017453292519943295f;
inline constexpr float EPSILON_MAG = 1e-6f;

/** 3D vector value type for gravity, acceleration, and angular velocity. */
struct Vec3 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 1.0f;

    float lengthSq() const noexcept {
        return x * x + y * y + z * z;
    }

    float length() const noexcept {
        return std::sqrt(lengthSq());
    }

    float dot(const Vec3& other) const noexcept {
        return x * other.x + y * other.y + z * other.z;
    }

    Vec3 cross(const Vec3& other) const noexcept {
        return {
            y * other.z - z * other.y,
            z * other.x - x * other.z,
            x * other.y - y * other.x
        };
    }

    Vec3 normalized() const noexcept {
        const float mag = length();
        if (mag < EPSILON_MAG || !std::isfinite(mag)) {
            return {0.0f, 0.0f, 1.0f};
        }
        const float inv = 1.0f / mag;
        return {x * inv, y * inv, z * inv};
    }

    bool isFinite() const noexcept {
        return std::isfinite(x) && std::isfinite(y) && std::isfinite(z);
    }
};

/** Row-major 3x3 rotation matrix used for 3D Rodrigues surface calibration. */
struct Mat3 {
    float m[9] = {
        1.0f, 0.0f, 0.0f,
        0.0f, 1.0f, 0.0f,
        0.0f, 0.0f, 1.0f
    };

    static Mat3 identity() noexcept {
        return Mat3{};
    }

    Vec3 multiply(const Vec3& v) const noexcept {
        return {
            m[0] * v.x + m[1] * v.y + m[2] * v.z,
            m[3] * v.x + m[4] * v.y + m[5] * v.z,
            m[6] * v.x + m[7] * v.y + m[8] * v.z
        };
    }
};

/** Input IMU measurement in Android device coordinate frame. */
struct SensorSample {
    int64_t timestampNs = 0;
    Vec3 accel{0.0f, 0.0f, GRAVITY_STANDARD_MPS2};
    Vec3 gyro{0.0f, 0.0f, 0.0f};
    bool hasGyro = false;
};

/** Resolved tilt angles, lock status, and orientation mode. */
struct TiltMeasurement {
    float rollDeg = 0.0f;
    float pitchDeg = 0.0f;
    float totalTiltDeg = 0.0f;
    float edgeAngleDeg = 0.0f;
    float edgeDeviationDeg = 0.0f;
    float azimuthRad = 0.0f;
    float rmsJitterDeg = 0.0f;
    float peakTiltDeg = 0.0f;
    bool isUprightEdge = false;
    bool isLevelLocked = false;
    bool isFortyFiveLocked = false;
};

/** Critically damped fluid bubble state in normalized [-1, 1] dial space. */
struct BubbleState {
    float posX = 0.0f;
    float posY = 0.0f;
    float velX = 0.0f;
    float velY = 0.0f;
    float squashAngleRad = 0.0f;
    float squashAmount = 0.0f;
    float lockPulse = 0.0f;
};

/** Instrument display modes rendered directly on GPU. */
enum class InstrumentMode : int32_t {
    BULLSEYE_2D = 0,
    EDGE_VIAL_1D = 1,
    WAVEFORM_SCOPE = 2
};

} // namespace apex
