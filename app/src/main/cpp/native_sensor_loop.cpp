#include "native_sensor_loop.hpp"

#include <android/looper.h>
#include <android/sensor.h>
#include <android/log.h>
#include <algorithm>
#include <sys/resource.h>

namespace apex {

namespace {

constexpr char LOG_TAG[] = "ApexSensorLoop";
constexpr char APP_PACKAGE[] = "com.ko.apexlevel";
constexpr int LOOPER_ID_SENSORS = 1;
constexpr int32_t TARGET_MIN_PERIOD_US = 2500; // Cap at 400 Hz to balance speed and thermals.
constexpr int64_t GYRO_STALE_NS = 50000000LL;  // 50 ms

} // namespace

NativeSensorLoop::~NativeSensorLoop() noexcept {
    stop();
}

bool NativeSensorLoop::start() noexcept {
    if (isRunning_.exchange(true, std::memory_order_acq_rel)) {
        return true;
    }
    shouldStop_.store(false, std::memory_order_release);
    fusion_.reset();
    sampleCounter_ = 0;
    workerThread_ = std::thread(&NativeSensorLoop::runThreadLoop, this);
    return true;
}

void NativeSensorLoop::stop() noexcept {
    if (!isRunning_.load(std::memory_order_acquire)) {
        return;
    }
    shouldStop_.store(true, std::memory_order_release);
    ALooper* activeLooper = looper_.load(std::memory_order_acquire);
    if (activeLooper != nullptr) {
        ALooper_wake(activeLooper);
    }
    if (workerThread_.joinable()) {
        workerThread_.join();
    }
    isRunning_.store(false, std::memory_order_release);
}

SensorSnapshot NativeSensorLoop::readSnapshot() noexcept {
    SensorSnapshot snapshot{};
    snapshotBuffer_.readLatest(snapshot);
    return snapshot;
}

int NativeSensorLoop::looperCallback(int /*fd*/, int /*events*/, void* userData) noexcept {
    auto* self = static_cast<NativeSensorLoop*>(userData);
    if (self != nullptr && self->eventQueue_ != nullptr) {
        self->drainEvents(self->eventQueue_);
    }
    return 1;
}

void NativeSensorLoop::runThreadLoop() noexcept {
    setpriority(PRIO_PROCESS, 0, -8);
    ALooper* looper = ALooper_prepare(ALOOPER_PREPARE_ALLOW_NON_CALLBACKS);
    looper_.store(looper, std::memory_order_release);

    ASensorManager* manager = ASensorManager_getInstanceForPackage(APP_PACKAGE);
    if (manager == nullptr) {
        __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, "Failed to obtain ASensorManager");
        looper_.store(nullptr, std::memory_order_release);
        isRunning_.store(false, std::memory_order_release);
        return;
    }

    eventQueue_ = ASensorManager_createEventQueue(
        manager,
        looper,
        LOOPER_ID_SENSORS,
        &NativeSensorLoop::looperCallback,
        this
    );
    if (eventQueue_ == nullptr) {
        __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, "Failed to create ASensorEventQueue");
        looper_.store(nullptr, std::memory_order_release);
        isRunning_.store(false, std::memory_order_release);
        return;
    }

    setupSensors(manager, eventQueue_);
    while (!shouldStop_.load(std::memory_order_acquire)) {
        ALooper_pollOnce(100, nullptr, nullptr, nullptr);
    }

    ASensorManager_destroyEventQueue(manager, eventQueue_);
    eventQueue_ = nullptr;
    looper_.store(nullptr, std::memory_order_release);
}

void NativeSensorLoop::setupSensors(
    ASensorManager* manager,
    ASensorEventQueue* queue
) noexcept {
    const ASensor* accel = ASensorManager_getDefaultSensor(manager, ASENSOR_TYPE_ACCELEROMETER);
    const ASensor* gyro = ASensorManager_getDefaultSensor(manager, ASENSOR_TYPE_GYROSCOPE);

    hasAccelerometer_ = (accel != nullptr);
    hasGyroscope_ = (gyro != nullptr);

    if (accel != nullptr) {
        enableSensorAtFastest(queue, accel, TARGET_MIN_PERIOD_US);
    } else {
        __android_log_print(ANDROID_LOG_WARN, LOG_TAG, "No accelerometer detected");
    }
    if (gyro != nullptr) {
        enableSensorAtFastest(queue, gyro, TARGET_MIN_PERIOD_US);
    }
}

void NativeSensorLoop::enableSensorAtFastest(
    ASensorEventQueue* queue,
    const ASensor* sensor,
    int32_t minPeriodUs
) noexcept {
    const int hwMinDelay = ASensor_getMinDelay(sensor);
    const int32_t chosenDelayUs = hwMinDelay > 0
        ? std::max(hwMinDelay, minPeriodUs)
        : 5000;
    ASensorEventQueue_enableSensor(queue, sensor);
    ASensorEventQueue_setEventRate(queue, sensor, chosenDelayUs);
}

void NativeSensorLoop::drainEvents(ASensorEventQueue* queue) noexcept {
    ASensorEvent events[32];
    ssize_t count = 0;
    while ((count = ASensorEventQueue_getEvents(queue, events, 32)) > 0) {
        for (ssize_t i = 0; i < count; ++i) {
            const ASensorEvent& ev = events[i];
            if (ev.type == ASENSOR_TYPE_GYROSCOPE) {
                handleGyroEvent(ev.timestamp, ev.data);
            } else if (ev.type == ASENSOR_TYPE_ACCELEROMETER) {
                handleAccelEvent(ev.timestamp, ev.data);
            }
        }
    }
}

void NativeSensorLoop::handleGyroEvent(int64_t timestampNs, const float* values) noexcept {
    latestGyro_ = {values[0], values[1], values[2]};
    latestGyroTs_ = timestampNs;
    gyroAccum_.x += values[0];
    gyroAccum_.y += values[1];
    gyroAccum_.z += values[2];
    ++gyroAccumCount_;
}

void NativeSensorLoop::handleAccelEvent(int64_t timestampNs, const float* values) noexcept {
    const bool isGyroFresh = hasGyroscope_ &&
        latestGyroTs_ > 0 &&
        (timestampNs - latestGyroTs_) < GYRO_STALE_NS;

    Vec3 avgGyro = latestGyro_;
    if (gyroAccumCount_ > 0) {
        const float inv = 1.0f / static_cast<float>(gyroAccumCount_);
        avgGyro = {gyroAccum_.x * inv, gyroAccum_.y * inv, gyroAccum_.z * inv};
        gyroAccum_ = {0.0f, 0.0f, 0.0f};
        gyroAccumCount_ = 0;
    }

    const SensorSample sample{
        timestampNs,
        {values[0], values[1], values[2]},
        avgGyro,
        isGyroFresh
    };

    const Vec3 fused = fusion_.update(sample);
    ++sampleCounter_;
    snapshotBuffer_.write(SensorSnapshot{
        fused,
        fusion_.sampleRateHz(),
        sampleCounter_,
        fusion_.isGyroActive(),
        hasAccelerometer_
    });
}

} // namespace apex
