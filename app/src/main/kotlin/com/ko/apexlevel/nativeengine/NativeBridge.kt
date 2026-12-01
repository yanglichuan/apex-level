package com.ko.apexlevel.nativeengine

import com.ko.apexlevel.domain.InstrumentMode
import com.ko.apexlevel.domain.TelemetrySnapshot

/**
 * JNI bridge to the native C++ ASensorManager fusion loop and OpenGL ES 3.0 renderer.
 * Reuses preallocated telemetry arrays so HUD polling performs zero heap allocations.
 */
class NativeBridge {
    private var nativeHandle: Long = nativeCreateEngine()
    private val telemetryFloats = FloatArray(FLOAT_COUNT)
    private val telemetryFlags = IntArray(FLAG_COUNT)

    fun startSensors() {
        if (nativeHandle != 0L) nativeStartSensors(nativeHandle)
    }

    fun stopSensors() {
        if (nativeHandle != 0L) nativeStopSensors(nativeHandle)
    }

    fun onSurfaceCreated() {
        if (nativeHandle != 0L) nativeOnSurfaceCreated(nativeHandle)
    }

    fun onSurfaceChanged(width: Int, height: Int) {
        if (nativeHandle != 0L) nativeOnSurfaceChanged(nativeHandle, width, height)
    }

    fun onDrawFrame() {
        if (nativeHandle != 0L) nativeOnDrawFrame(nativeHandle)
    }

    fun setMode(mode: InstrumentMode) {
        if (nativeHandle != 0L) nativeSetMode(nativeHandle, mode.ordinalId)
    }

    fun setHold(isHold: Boolean) {
        if (nativeHandle != 0L) nativeSetHold(nativeHandle, isHold)
    }

    fun calibrate(): FloatArray {
        if (nativeHandle == 0L) return FloatArray(9)
        nativeCalibrate(nativeHandle)
        return nativeGetCalibrationMatrix(nativeHandle) ?: FloatArray(9)
    }

    fun clearCalibration() {
        if (nativeHandle != 0L) nativeClearCalibration(nativeHandle)
    }

    fun setCalibrationMatrix(matrix: FloatArray, isActive: Boolean) {
        if (nativeHandle != 0L && matrix.size == 9) {
            nativeSetCalibrationMatrix(nativeHandle, matrix, isActive)
        }
    }

    fun resetPeak() {
        if (nativeHandle != 0L) nativeResetPeak(nativeHandle)
    }

    fun readTelemetry(): TelemetrySnapshot {
        if (nativeHandle == 0L) return TelemetrySnapshot()
        nativeReadTelemetry(nativeHandle, telemetryFloats, telemetryFlags)
        return TelemetrySnapshot(
            rollDeg = telemetryFloats[0],
            pitchDeg = telemetryFloats[1],
            totalTiltDeg = telemetryFloats[2],
            edgeAngleDeg = telemetryFloats[3],
            edgeDeviationDeg = telemetryFloats[4],
            rmsJitterDeg = telemetryFloats[5],
            peakTiltDeg = telemetryFloats[6],
            renderFps = telemetryFloats[7],
            sensorHz = telemetryFloats[8],
            isUprightEdge = telemetryFlags[0] == 1,
            isLevelLocked = telemetryFlags[1] == 1,
            isFortyFiveLocked = telemetryFlags[2] == 1,
            hasCalibration = telemetryFlags[3] == 1,
            isHoldActive = telemetryFlags[4] == 1,
            isGyroActive = telemetryFlags[5] == 1,
            hasAccelerometer = telemetryFlags[6] == 1
        )
    }

    fun destroy() {
        if (nativeHandle != 0L) {
            nativeDestroyEngine(nativeHandle)
            nativeHandle = 0L
        }
    }

    private external fun nativeCreateEngine(): Long
    private external fun nativeDestroyEngine(handle: Long)
    private external fun nativeStartSensors(handle: Long)
    private external fun nativeStopSensors(handle: Long)
    private external fun nativeOnSurfaceCreated(handle: Long)
    private external fun nativeOnSurfaceChanged(handle: Long, width: Int, height: Int)
    private external fun nativeOnDrawFrame(handle: Long)
    private external fun nativeSetMode(handle: Long, modeOrdinal: Int)
    private external fun nativeSetHold(handle: Long, isHold: Boolean)
    private external fun nativeCalibrate(handle: Long)
    private external fun nativeClearCalibration(handle: Long)
    private external fun nativeResetPeak(handle: Long)
    private external fun nativeSetCalibrationMatrix(handle: Long, matrix9: FloatArray, isActive: Boolean)
    private external fun nativeGetCalibrationMatrix(handle: Long): FloatArray?
    private external fun nativeReadTelemetry(handle: Long, outFloats: FloatArray, outFlags: IntArray)

    companion object {
        private const val FLOAT_COUNT = 9
        private const val FLAG_COUNT = 7

        init {
            System.loadLibrary("apexlevel")
        }
    }
}
