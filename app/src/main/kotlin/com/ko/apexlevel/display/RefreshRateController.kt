package com.ko.apexlevel.display

import android.app.Activity
import android.os.Build
import android.view.Display
import android.view.Surface

/**
 * Selects the highest hardware display refresh mode (e.g., 120Hz or 144Hz)
 * matching the current physical resolution and configures surface frame pacing.
 */
object RefreshRateController {

    /** Requests the fastest matching display mode on the Activity window and returns its Hz. */
    @Suppress("DEPRECATION")
    fun requestPeakRefreshRate(activity: Activity): Float {
        val display: Display = if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            activity.display
        } else {
            activity.windowManager.defaultDisplay
        } ?: return DEFAULT_REFRESH_HZ

        val current = display.mode ?: return DEFAULT_REFRESH_HZ
        val bestMode = display.supportedModes
            .filter {
                it.physicalWidth == current.physicalWidth &&
                    it.physicalHeight == current.physicalHeight
            }
            .maxByOrNull { it.refreshRate } ?: current

        if (bestMode.modeId != current.modeId) {
            val params = activity.window.attributes
            params.preferredDisplayModeId = bestMode.modeId
            activity.window.attributes = params
        }
        return bestMode.refreshRate
    }

    /** Pins a render surface to the target hardware frame rate on API 30+. */
    fun applySurfaceFrameRate(surface: Surface, targetHz: Float) {
        if (targetHz <= 0f || !surface.isValid) return
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.S) {
            surface.setFrameRate(
                targetHz,
                Surface.FRAME_RATE_COMPATIBILITY_FIXED_SOURCE,
                Surface.CHANGE_FRAME_RATE_ONLY_IF_SEAMLESS
            )
        } else if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            surface.setFrameRate(
                targetHz,
                Surface.FRAME_RATE_COMPATIBILITY_FIXED_SOURCE
            )
        }
    }

    private const val DEFAULT_REFRESH_HZ = 60.0f
}
