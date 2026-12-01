package com.ko.apexlevel.domain

import java.util.Locale
import kotlin.math.abs
import kotlin.math.tan

/**
 * Pure tilt unit conversion and deterministic tabular formatting utilities.
 */
object TiltUnitConverter {
    private const val MAX_SLOPE_ANGLE_DEG = 89.5
    private const val DEG_TO_RAD = Math.PI / 180.0
    private const val PERCENT_SCALE = 100.0
    private const val MM_PER_M_SCALE = 1000.0
    private const val IN_PER_FT_SCALE = 12.0

    /** Converts signed or unsigned tilt angle in degrees to target unit value. */
    fun convert(angleDeg: Float, unit: TiltUnit): Double {
        if (!angleDeg.isFinite()) return 0.0
        if (unit == TiltUnit.DEGREES) return angleDeg.toDouble()

        val clampedDeg = angleDeg.toDouble().coerceIn(-MAX_SLOPE_ANGLE_DEG, MAX_SLOPE_ANGLE_DEG)
        val slope = tan(clampedDeg * DEG_TO_RAD)
        return when (unit) {
            TiltUnit.DEGREES -> angleDeg.toDouble()
            TiltUnit.PERCENT -> slope * PERCENT_SCALE
            TiltUnit.MM_PER_M -> slope * MM_PER_M_SCALE
            TiltUnit.IN_PER_FT -> slope * IN_PER_FT_SCALE
        }
    }

    /** Formats primary readout with fixed precision to prevent digit jitter. */
    fun formatPrimary(angleDeg: Float, unit: TiltUnit, isSigned: Boolean): String {
        val converted = convert(angleDeg, unit)
        val sanitized = if (abs(converted) < 0.005) 0.0 else converted
        val pattern = when (unit) {
            TiltUnit.DEGREES -> if (isSigned) "%+05.2f°" else "%04.2f°"
            TiltUnit.PERCENT -> if (isSigned) "%+05.1f%%" else "%04.1f%%"
            TiltUnit.MM_PER_M -> if (isSigned) "%+05.0f" else "%03.0f"
            TiltUnit.IN_PER_FT -> if (isSigned) "%+05.2f" else "%04.2f"
        }
        return String.format(Locale.US, pattern, sanitized)
    }

    /** Formats signed single-axis X/Y readout with compact precision. */
    fun formatAxis(axisDeg: Float, unit: TiltUnit): String {
        val converted = convert(axisDeg, unit)
        val sanitized = if (abs(converted) < 0.005) 0.0 else converted
        val pattern = when (unit) {
            TiltUnit.DEGREES -> "%+05.2f°"
            TiltUnit.PERCENT -> "%+05.1f%%"
            TiltUnit.MM_PER_M -> "%+04.0f"
            TiltUnit.IN_PER_FT -> "%+05.2f"
        }
        return String.format(Locale.US, pattern, sanitized)
    }

    /** Formats secondary micro-metric values such as RMS jitter or peak tilt. */
    fun formatDegreesCompact(angleDeg: Float): String {
        val safeVal = if (angleDeg.isFinite()) abs(angleDeg) else 0.0f
        return String.format(Locale.US, "%.2f°", safeVal)
    }
}
