#pragma once

#include "math_types.hpp"
#include "sensor_fusion.hpp"
#include <atomic>
#include <thread>

struct ASensorManager;
struct ASensorEventQueue;
struct ASensor;
struct ALooper;

namespace apex {

/** Immutable snapshot published wait-free from sensor thread to render thread. */
struct SensorSnapshot {
    Vec3 rawGravity{0.0f, 0.0f, 1.0f};
    float sampleRateHz = 0.0f;
    uint64_t sampleCount = 0;
    bool isGyroActive = false;
    bool hasAccelerometer = false;
};

/**
 * Lock-free wait-free triple buffer for single-producer single-consumer telemetry.
 */
template <typename T>
class TripleBuffer {
public:
    void write(const T& value) noexcept {
        slots_[writeIdx_] = value;
        const uint8_t prev = shared_.exchange(
            static_cast<uint8_t>(writeIdx_ | DIRTY_BIT),
            std::memory_order_acq_rel
        );
        writeIdx_ = static_cast<uint8_t>(prev & INDEX_MASK);
    }

    bool readLatest(T& outValue) noexcept {
        const uint8_t cur = shared_.load(std::memory_order_acquire);
        if ((cur & DIRTY_BIT) != 0) {
            const uint8_t swapped = shared_.exchange(readIdx_, std::memory_order_acq_rel);
            readIdx_ = static_cast<uint8_t>(swapped & INDEX_MASK);
        }
        outValue = slots_[readIdx_];
        return (cur & DIRTY_BIT) != 0;
    }

private:
    static constexpr uint8_t INDEX_MASK = 0x03;
    static constexpr uint8_t DIRTY_BIT = 0x80;

    T slots_[3]{};
    std::atomic<uint8_t> shared_{1};
    uint8_t writeIdx_ = 0;
    uint8_t readIdx_ = 2;
};

/**
 * Dedicated native NDK ASensorManager loop polling accelerometer and gyroscope
 * at hardware maximum frequency on a separate thread.
 */
class NativeSensorLoop {
public:
    NativeSensorLoop() noexcept = default;
    ~NativeSensorLoop() noexcept;

    NativeSensorLoop(const NativeSensorLoop&) = delete;
    NativeSensorLoop& operator=(const NativeSensorLoop&) = delete;

    /** Starts native sensor thread if not already running. */
    bool start() noexcept;

    /** Stops native sensor thread and releases hardware sensor queues. */
    void stop() noexcept;

    /** Reads the latest fused gravity snapshot wait-free on any consumer thread. */
    SensorSnapshot readSnapshot() noexcept;

    bool isRunning() const noexcept { return isRunning_.load(std::memory_order_acquire); }

private:
    static int looperCallback(int fd, int events, void* userData) noexcept;
    void runThreadLoop() noexcept;
    void setupSensors(ASensorManager* manager, ASensorEventQueue* queue) noexcept;
    void enableSensorAtFastest(
        ASensorEventQueue* queue,
        const ASensor* sensor,
        int32_t minPeriodUs
    ) noexcept;
    void drainEvents(ASensorEventQueue* queue) noexcept;
    void handleAccelEvent(int64_t timestampNs, const float* values) noexcept;
    void handleGyroEvent(int64_t timestampNs, const float* values) noexcept;

    std::thread workerThread_{};
    std::atomic<bool> isRunning_{false};
    std::atomic<bool> shouldStop_{false};
    std::atomic<ALooper*> looper_{nullptr};

    ASensorEventQueue* eventQueue_ = nullptr;
    SensorFusion fusion_{};
    TripleBuffer<SensorSnapshot> snapshotBuffer_{};

    Vec3 latestGyro_{0.0f, 0.0f, 0.0f};
    Vec3 gyroAccum_{0.0f, 0.0f, 0.0f};
    uint32_t gyroAccumCount_ = 0;
    int64_t latestGyroTs_ = 0;
    uint64_t sampleCounter_ = 0;
    bool hasAccelerometer_ = false;
    bool hasGyroscope_ = false;
};

} // namespace apex
