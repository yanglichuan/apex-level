package com.ko.apexlevel.domain

/** Snapshot of real-time tilt measurements, stability metrics, and engine flags. */
data class TelemetrySnapshot(
    val rollDeg: Float = 0f,
    val pitchDeg: Float = 0f,
    val totalTiltDeg: Float = 0f,
    val edgeAngleDeg: Float = 0f,
    val edgeDeviationDeg: Float = 0f,
    val rmsJitterDeg: Float = 0f,
    val peakTiltDeg: Float = 0f,
    val renderFps: Float = 0f,
    val sensorHz: Float = 0f,
    val isUprightEdge: Boolean = false,
    val isLevelLocked: Boolean = false,
    val isFortyFiveLocked: Boolean = false,
    val hasCalibration: Boolean = false,
    val isHoldActive: Boolean = false,
    val isGyroActive: Boolean = false,
    val hasAccelerometer: Boolean = false
) {
    /** Selects the primary display angle depending on upright vs planar orientation. */
    fun primaryAngleDeg(mode: InstrumentMode): Float = when {
        mode == InstrumentMode.EDGE_VIAL_1D && isUprightEdge -> edgeDeviationDeg
        mode == InstrumentMode.EDGE_VIAL_1D -> rollDeg
        else -> totalTiltDeg
    }

    /** Returns true if primary readout should show explicit +/- sign. */
    fun isPrimarySigned(mode: InstrumentMode): Boolean =
        mode == InstrumentMode.EDGE_VIAL_1D
}
