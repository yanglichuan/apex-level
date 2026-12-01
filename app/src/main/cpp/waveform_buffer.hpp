#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

namespace apex {

/**
 * Fixed-capacity lock-free waveform history buffer for dual-axis tilt telemetry.
 * Computes rolling RMS micro-vibration and session peak inclination with zero allocations.
 */
class WaveformBuffer {
public:
    static constexpr size_t CAPACITY = 160;
    static constexpr size_t RMS_WINDOW = 48;

    void reset() noexcept {
        rollSamples_.fill(0.0f);
        pitchSamples_.fill(0.0f);
        writeIndex_ = 0;
        sampleCount_ = 0;
        peakTiltDeg_ = 0.0f;
    }

    void resetPeak() noexcept {
        peakTiltDeg_ = 0.0f;
    }

    void push(float rollDeg, float pitchDeg, float totalTiltDeg) noexcept {
        rollSamples_[writeIndex_] = rollDeg;
        pitchSamples_[writeIndex_] = pitchDeg;
        writeIndex_ = (writeIndex_ + 1) % CAPACITY;
        if (sampleCount_ < CAPACITY) {
            ++sampleCount_;
        }
        if (totalTiltDeg > peakTiltDeg_) {
            peakTiltDeg_ = totalTiltDeg;
        }
    }

    float computeRmsJitterDeg() const noexcept {
        const size_t count = std::min(sampleCount_, RMS_WINDOW);
        if (count < 2) {
            return 0.0f;
        }
        float sumRoll = 0.0f;
        float sumPitch = 0.0f;
        for (size_t i = 0; i < count; ++i) {
            const size_t idx = (writeIndex_ + CAPACITY - 1 - i) % CAPACITY;
            sumRoll += rollSamples_[idx];
            sumPitch += pitchSamples_[idx];
        }
        const float meanRoll = sumRoll / static_cast<float>(count);
        const float meanPitch = sumPitch / static_cast<float>(count);

        float varSum = 0.0f;
        for (size_t i = 0; i < count; ++i) {
            const size_t idx = (writeIndex_ + CAPACITY - 1 - i) % CAPACITY;
            const float dr = rollSamples_[idx] - meanRoll;
            const float dp = pitchSamples_[idx] - meanPitch;
            varSum += dr * dr + dp * dp;
        }
        return std::sqrt(varSum / static_cast<float>(count));
    }

    float peakTiltDeg() const noexcept {
        return peakTiltDeg_;
    }

    /** Copies chronological samples [oldest .. newest] into caller buffer for GPU upload. */
    void copyRecentOrdered(float* outInterleavedXY, size_t maxPairs) const noexcept {
        const size_t count = std::min(CAPACITY, maxPairs);
        const size_t start = (writeIndex_ + CAPACITY - count) % CAPACITY;
        for (size_t i = 0; i < count; ++i) {
            const size_t ringIdx = (start + i) % CAPACITY;
            outInterleavedXY[i * 2] = rollSamples_[ringIdx];
            outInterleavedXY[i * 2 + 1] = pitchSamples_[ringIdx];
        }
    }

private:
    std::array<float, CAPACITY> rollSamples_{};
    std::array<float, CAPACITY> pitchSamples_{};
    size_t writeIndex_ = 0;
    size_t sampleCount_ = 0;
    float peakTiltDeg_ = 0.0f;
};

} // namespace apex
