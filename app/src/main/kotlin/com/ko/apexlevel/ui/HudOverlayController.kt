package com.ko.apexlevel.ui

import android.graphics.Color
import android.widget.TextView
import com.ko.apexlevel.domain.InstrumentMode
import com.ko.apexlevel.domain.TelemetrySnapshot
import com.ko.apexlevel.domain.TiltUnit
import com.ko.apexlevel.domain.TiltUnitConverter
import java.util.Locale
import kotlin.math.roundToInt

/**
 * Updates HUD TextViews and status badges strictly on value change
 * to prevent redundant Android view invalidation during 144Hz rendering.
 */
class HudOverlayController(
    private val primaryReadout: TextView,
    private val rollReadout: TextView,
    private val pitchReadout: TextView,
    private val rmsReadout: TextView,
    private val peakReadout: TextView,
    private val perfPill: TextView,
    private val lockBadge: TextView,
    private val calBadge: TextView,
    private val edgeBadge: TextView
) {
    private var lastPrimaryText: String = ""
    private var lastRollText: String = ""
    private var lastPitchText: String = ""
    private var lastRmsText: String = ""
    private var lastPeakText: String = ""
    private var lastPerfText: String = ""
    private var lastColorState: Int = -1
    private var lastLockText: String = ""
    private var lastCalVisible: Boolean? = null
    private var lastEdgeText: String = ""

    fun render(snapshot: TelemetrySnapshot, mode: InstrumentMode, unit: TiltUnit) {
        val primaryVal = snapshot.primaryAngleDeg(mode)
        val primaryText = TiltUnitConverter.formatPrimary(
            primaryVal,
            unit,
            snapshot.isPrimarySigned(mode)
        )
        setTextIfChanged(primaryReadout, primaryText, lastPrimaryText) { lastPrimaryText = it }

        val rollText = if (snapshot.isUprightEdge) {
            "斜角 ${TiltUnitConverter.formatDegreesCompact(kotlin.math.abs(snapshot.edgeAngleDeg))}"
        } else {
            "X ${TiltUnitConverter.formatAxis(snapshot.rollDeg, unit)}"
        }
        setTextIfChanged(rollReadout, rollText, lastRollText) { lastRollText = it }

        val pitchText = if (snapshot.isUprightEdge) {
            "前倾 ${TiltUnitConverter.formatAxis(90f - snapshot.totalTiltDeg, TiltUnit.DEGREES)}"
        } else {
            "Y ${TiltUnitConverter.formatAxis(snapshot.pitchDeg, unit)}"
        }
        setTextIfChanged(pitchReadout, pitchText, lastPitchText) { lastPitchText = it }

        val rmsText = "抖动 ${TiltUnitConverter.formatDegreesCompact(snapshot.rmsJitterDeg)}"
        setTextIfChanged(rmsReadout, rmsText, lastRmsText) { lastRmsText = it }

        val peakText = "峰值 ${TiltUnitConverter.formatDegreesCompact(snapshot.peakTiltDeg)}"
        setTextIfChanged(peakReadout, peakText, lastPeakText) { lastPeakText = it }

        updatePerfBadge(snapshot)
        updateStatusBadges(snapshot)
        updateReadoutColor(snapshot)
    }

    private fun updatePerfBadge(snapshot: TelemetrySnapshot) {
        val fpsInt = snapshot.renderFps.roundToInt().coerceIn(0, 240)
        val hzInt = snapshot.sensorHz.roundToInt().coerceIn(0, 1000)
        val imuTag = if (snapshot.isGyroActive) "IMU" else "ACC"
        val text = String.format(Locale.US, "%d FPS · %d Hz %s", fpsInt, hzInt, imuTag)
        setTextIfChanged(perfPill, text, lastPerfText) { lastPerfText = it }
    }

    private fun updateStatusBadges(snapshot: TelemetrySnapshot) {
        val lockText = when {
            snapshot.isHoldActive -> "已锁定读数"
            snapshot.isFortyFiveLocked -> "45° 精确对齐"
            snapshot.isLevelLocked -> "水平归零锁定"
            else -> "实时测量中"
        }
        setTextIfChanged(lockBadge, lockText, lastLockText) { lastLockText = it }

        if (lastCalVisible != snapshot.hasCalibration) {
            lastCalVisible = snapshot.hasCalibration
            calBadge.text = if (snapshot.hasCalibration) "相对基准 CAL" else "绝对重力 ABS"
            calBadge.setTextColor(
                if (snapshot.hasCalibration) COLOR_AMBER else COLOR_TEXT_MUTED
            )
        }

        val edgeText = if (snapshot.isUprightEdge) "侧边靠尺模式" else "平面测量模式"
        setTextIfChanged(edgeBadge, edgeText, lastEdgeText) { lastEdgeText = it }
    }

    private fun updateReadoutColor(snapshot: TelemetrySnapshot) {
        val colorState = when {
            snapshot.isHoldActive -> 1
            snapshot.isLevelLocked || snapshot.isFortyFiveLocked -> 2
            else -> 0
        }
        if (colorState == lastColorState) return
        lastColorState = colorState

        val primaryColor = when (colorState) {
            1 -> COLOR_AMBER
            2 -> COLOR_EMERALD
            else -> COLOR_TITANIUM_WHITE
        }
        primaryReadout.setTextColor(primaryColor)
        lockBadge.setTextColor(
            when (colorState) {
                1 -> COLOR_AMBER
                2 -> COLOR_EMERALD
                else -> COLOR_CYAN
            }
        )
    }

    private inline fun setTextIfChanged(
        view: TextView,
        next: String,
        prev: String,
        commit: (String) -> Unit
    ) {
        if (next != prev) {
            commit(next)
            view.text = next
        }
    }

    companion object {
        private val COLOR_TITANIUM_WHITE = Color.parseColor("#F1F5F9")
        private val COLOR_CYAN = Color.parseColor("#38BDF8")
        private val COLOR_EMERALD = Color.parseColor("#00FF9D")
        private val COLOR_AMBER = Color.parseColor("#FBBF24")
        private val COLOR_TEXT_MUTED = Color.parseColor("#8B9BB4")
    }
}
