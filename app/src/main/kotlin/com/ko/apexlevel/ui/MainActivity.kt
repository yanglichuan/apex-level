package com.ko.apexlevel.ui

import android.app.Activity
import android.content.Context
import android.graphics.Color
import android.os.Build
import android.os.Bundle
import android.view.Choreographer
import android.view.View
import android.view.WindowInsets
import android.view.WindowInsetsController
import android.view.WindowManager
import android.widget.TextView
import com.ko.apexlevel.R
import com.ko.apexlevel.display.RefreshRateController
import com.ko.apexlevel.domain.CalibrationStore
import com.ko.apexlevel.domain.InstrumentMode
import com.ko.apexlevel.domain.SharedPrefsStorage
import com.ko.apexlevel.domain.TiltUnit
import com.ko.apexlevel.feedback.TactileAudioFeedback
import com.ko.apexlevel.nativeengine.NativeBridge

/**
 * Main instrument activity hosting the native OpenGL ES 3.0 spirit level canvas,
 * peak-refresh Choreographer HUD loop, and zero-latency control deck.
 */
class MainActivity : Activity(), Choreographer.FrameCallback {
    private lateinit var nativeBridge: NativeBridge
    private lateinit var calibrationStore: CalibrationStore
    private lateinit var feedback: TactileAudioFeedback
    private lateinit var glSurfaceView: LevelGlSurfaceView
    private lateinit var hudController: HudOverlayController

    private lateinit var modeButtons: List<TextView>
    private lateinit var btnCalibrate: TextView
    private lateinit var btnClearCal: TextView
    private lateinit var btnHold: TextView
    private lateinit var btnUnit: TextView
    private lateinit var btnTone: TextView
    private lateinit var btnHaptics: TextView

    private var activeMode: InstrumentMode = InstrumentMode.BULLSEYE_2D
    private var activeUnit: TiltUnit = TiltUnit.DEGREES
    private var isHoldActive: Boolean = false
    private var isForeground: Boolean = false
    private var lastHudUpdateNs: Long = 0L

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        setContentView(R.layout.activity_main)
        configureImmersiveWindow()

        val rootView = findViewById<View>(R.id.rootContainer)
        applySystemBarInsets(rootView)

        val prefs = getSharedPreferences(PREFS_NAME, Context.MODE_PRIVATE)
        calibrationStore = CalibrationStore(SharedPrefsStorage(prefs))
        feedback = TactileAudioFeedback(this)
        nativeBridge = NativeBridge()

        bindViews()
        restorePersistedState()
        setupSurfaceAndRefreshRate()
        wireModeButtons()
        wireActionButtons()
    }

    override fun onResume() {
        super.onResume()
        isForeground = true
        val targetHz = RefreshRateController.requestPeakRefreshRate(this)
        glSurfaceView.updateTargetRefreshRate(targetHz)
        nativeBridge.startSensors()
        glSurfaceView.onResume()
        feedback.resetTransitionGate()
        Choreographer.getInstance().postFrameCallback(this)
    }

    override fun onPause() {
        isForeground = false
        Choreographer.getInstance().removeFrameCallback(this)
        glSurfaceView.onPause()
        nativeBridge.stopSensors()
        super.onPause()
    }

    override fun onDestroy() {
        feedback.release()
        nativeBridge.destroy()
        super.onDestroy()
    }

    override fun doFrame(frameTimeNanos: Long) {
        if (!isForeground) return
        if ((frameTimeNanos - lastHudUpdateNs) >= HUD_POLL_INTERVAL_NS) {
            lastHudUpdateNs = frameTimeNanos
            val snapshot = nativeBridge.readTelemetry()
            hudController.render(snapshot, activeMode, activeUnit)
            if (!snapshot.isHoldActive) {
                feedback.onLockStateSample(snapshot.isLevelLocked || snapshot.isFortyFiveLocked)
            }
        }
        Choreographer.getInstance().postFrameCallback(this)
    }

    private fun bindViews() {
        glSurfaceView = findViewById(R.id.glSurfaceView)
        hudController = HudOverlayController(
            primaryReadout = findViewById(R.id.txtPrimaryAngle),
            rollReadout = findViewById(R.id.txtRollAxis),
            pitchReadout = findViewById(R.id.txtPitchAxis),
            rmsReadout = findViewById(R.id.txtRmsJitter),
            peakReadout = findViewById(R.id.txtPeakTilt),
            perfPill = findViewById(R.id.txtPerfTelemetry),
            lockBadge = findViewById(R.id.txtLockStatus),
            calBadge = findViewById(R.id.txtCalibrationBadge),
            edgeBadge = findViewById(R.id.txtOrientationBadge)
        )
        modeButtons = listOf(
            findViewById(R.id.btnModeBullseye),
            findViewById(R.id.btnModeEdge),
            findViewById(R.id.btnModeScope)
        )
        btnCalibrate = findViewById(R.id.btnCalibrate)
        btnClearCal = findViewById(R.id.btnClearCal)
        btnHold = findViewById(R.id.btnHold)
        btnUnit = findViewById(R.id.btnUnit)
        btnTone = findViewById(R.id.btnToneToggle)
        btnHaptics = findViewById(R.id.btnHapticToggle)
    }

    private fun restorePersistedState() {
        activeMode = calibrationStore.loadMode()
        activeUnit = calibrationStore.loadUnit()
        feedback.isHapticsEnabled = calibrationStore.isHapticsEnabled()
        feedback.isToneEnabled = calibrationStore.isToneEnabled()

        val (matrix, isCalActive) = calibrationStore.loadCalibrationMatrix()
        nativeBridge.setCalibrationMatrix(matrix, isCalActive)
        nativeBridge.setMode(activeMode)

        updateModeTabStyles()
        updateActionButtonStyles(hasCalibration = isCalActive)
    }

    private fun setupSurfaceAndRefreshRate() {
        val targetHz = RefreshRateController.requestPeakRefreshRate(this)
        glSurfaceView.attachBridge(nativeBridge, targetHz)
    }

    private fun wireModeButtons() {
        modeButtons.forEachIndexed { index, button ->
            button.setOnClickListener {
                activeMode = InstrumentMode.fromOrdinalId(index)
                nativeBridge.setMode(activeMode)
                calibrationStore.saveMode(activeMode)
                feedback.triggerControlTick()
                updateModeTabStyles()
            }
        }
    }

    private fun wireActionButtons() {
        btnCalibrate.setOnClickListener {
            val matrix = nativeBridge.calibrate()
            calibrationStore.saveCalibrationMatrix(matrix, true)
            feedback.triggerControlTick()
            updateActionButtonStyles(hasCalibration = true)
        }
        btnClearCal.setOnClickListener {
            nativeBridge.clearCalibration()
            calibrationStore.clearCalibration()
            feedback.triggerControlTick()
            updateActionButtonStyles(hasCalibration = false)
        }
        btnHold.setOnClickListener {
            isHoldActive = !isHoldActive
            nativeBridge.setHold(isHoldActive)
            feedback.triggerControlTick()
            updateActionButtonStyles(hasCalibration = calibrationStore.loadCalibrationMatrix().second)
        }
        btnUnit.setOnClickListener {
            activeUnit = activeUnit.next()
            calibrationStore.saveUnit(activeUnit)
            feedback.triggerControlTick()
            updateActionButtonStyles(hasCalibration = calibrationStore.loadCalibrationMatrix().second)
        }
        wireFeedbackButtons()
    }

    private fun wireFeedbackButtons() {
        btnTone.setOnClickListener {
            feedback.isToneEnabled = !feedback.isToneEnabled
            calibrationStore.setToneEnabled(feedback.isToneEnabled)
            feedback.triggerControlTick()
            updateFeedbackToggles()
        }
        btnHaptics.setOnClickListener {
            feedback.isHapticsEnabled = !feedback.isHapticsEnabled
            calibrationStore.setHapticsEnabled(feedback.isHapticsEnabled)
            feedback.triggerControlTick()
            updateFeedbackToggles()
        }
        findViewById<TextView>(R.id.txtPeakTilt).setOnClickListener {
            nativeBridge.resetPeak()
            feedback.triggerControlTick()
        }
    }

    private fun updateModeTabStyles() {
        modeButtons.forEachIndexed { index, tab ->
            val isSelected = (index == activeMode.ordinalId)
            tab.setBackgroundResource(
                if (isSelected) R.drawable.bg_mode_pill_active else android.R.color.transparent
            )
            tab.setTextColor(if (isSelected) COLOR_DARK_TEXT else COLOR_MUTED_TEXT)
        }
    }

    private fun updateActionButtonStyles(hasCalibration: Boolean) {
        btnHold.setBackgroundResource(
            if (isHoldActive) R.drawable.bg_btn_amber else R.drawable.bg_btn_surface
        )
        btnHold.setTextColor(if (isHoldActive) COLOR_DARK_TEXT else COLOR_PRIMARY_TEXT)
        btnHold.text = if (isHoldActive) "已冻结" else "冻结"

        btnClearCal.visibility = if (hasCalibration) View.VISIBLE else View.GONE
        btnUnit.text = "单位 ${activeUnit.symbol}"
        updateFeedbackToggles()
    }

    private fun updateFeedbackToggles() {
        btnTone.setTextColor(if (feedback.isToneEnabled) COLOR_CYAN else COLOR_MUTED_TEXT)
        btnTone.text = if (feedback.isToneEnabled) "提示音 开" else "提示音 关"
        btnHaptics.setTextColor(if (feedback.isHapticsEnabled) COLOR_CYAN else COLOR_MUTED_TEXT)
        btnHaptics.text = if (feedback.isHapticsEnabled) "震动 开" else "震动 关"
    }

    @Suppress("DEPRECATION")
    private fun configureImmersiveWindow() {
        window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
        window.statusBarColor = COLOR_OBSIDIAN
        window.navigationBarColor = COLOR_OBSIDIAN

        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            window.setDecorFitsSystemWindows(false)
            window.insetsController?.setSystemBarsAppearance(
                0,
                WindowInsetsController.APPEARANCE_LIGHT_STATUS_BARS or
                    WindowInsetsController.APPEARANCE_LIGHT_NAVIGATION_BARS
            )
        } else {
            window.decorView.systemUiVisibility =
                View.SYSTEM_UI_FLAG_LAYOUT_STABLE or View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN
        }
    }

    @Suppress("DEPRECATION")
    private fun applySystemBarInsets(rootView: View) {
        val baseHorizontalPx = (16 * resources.displayMetrics.density).toInt()
        val baseVerticalPx = (12 * resources.displayMetrics.density).toInt()
        rootView.setOnApplyWindowInsetsListener { view, insets ->
            val (topInset, bottomInset, leftInset, rightInset) =
                if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
                    val bars = insets.getInsets(
                        WindowInsets.Type.systemBars() or WindowInsets.Type.displayCutout()
                    )
                    intArrayOf(bars.top, bars.bottom, bars.left, bars.right)
                } else {
                    intArrayOf(
                        insets.systemWindowInsetTop,
                        insets.systemWindowInsetBottom,
                        insets.systemWindowInsetLeft,
                        insets.systemWindowInsetRight
                    )
                }
            view.setPadding(
                baseHorizontalPx + leftInset,
                baseVerticalPx + topInset,
                baseHorizontalPx + rightInset,
                baseVerticalPx + bottomInset
            )
            insets
        }
    }

    companion object {
        private const val PREFS_NAME = "apex_level_prefs"
        private const val HUD_POLL_INTERVAL_NS = 16_000_000L // ~62.5 Hz crisp numeric HUD refresh
        private val COLOR_OBSIDIAN = Color.parseColor("#080B10")
        private val COLOR_PRIMARY_TEXT = Color.parseColor("#F1F5F9")
        private val COLOR_MUTED_TEXT = Color.parseColor("#8B9BB4")
        private val COLOR_DARK_TEXT = Color.parseColor("#061018")
        private val COLOR_CYAN = Color.parseColor("#38BDF8")
    }
}
