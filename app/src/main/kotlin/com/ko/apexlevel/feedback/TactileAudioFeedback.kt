package com.ko.apexlevel.feedback

import android.content.Context
import android.media.AudioAttributes
import android.media.AudioFormat
import android.media.AudioTrack
import android.os.Build
import android.os.SystemClock
import android.os.VibrationEffect
import android.os.Vibrator
import android.os.VibratorManager
import android.util.Log
import kotlin.math.PI
import kotlin.math.exp
import kotlin.math.sin

/**
 * Provides sub-5ms haptic clicks and pre-synthesized crystal lock chimes
 * when the instrument enters exact 0° level or 45° miter lock.
 */
class TactileAudioFeedback(context: Context) {
    private val vibrator: Vibrator? = resolveVibrator(context)
    private var lockToneTrack: AudioTrack? = null
    private var lastFeedbackMs: Long = 0L
    private var wasLockedState: Boolean = false

    var isHapticsEnabled: Boolean = true
    var isToneEnabled: Boolean = false

    init {
        lockToneTrack = buildLockToneTrack()
    }

    fun onLockStateSample(isLocked: Boolean) {
        val nowMs = SystemClock.elapsedRealtime()
        if (isLocked && !wasLockedState && (nowMs - lastFeedbackMs) >= LOCK_COOLDOWN_MS) {
            lastFeedbackMs = nowMs
            triggerLockPulse()
        }
        wasLockedState = isLocked
    }

    fun triggerControlTick() {
        if (!isHapticsEnabled) return
        vibrateEffect(isStrong = false)
    }

    fun resetTransitionGate() {
        wasLockedState = false
    }

    fun release() {
        runCatching {
            lockToneTrack?.stop()
            lockToneTrack?.release()
        }.onFailure { err ->
            Log.w(TAG, "AudioTrack release warning: ${err.message}")
        }
        lockToneTrack = null
    }

    private fun triggerLockPulse() {
        if (isHapticsEnabled) {
            vibrateEffect(isStrong = true)
        }
        if (isToneEnabled) {
            playTone()
        }
    }

    private fun vibrateEffect(isStrong: Boolean) {
        val vib = vibrator ?: return
        if (!vib.hasVibrator()) return
        val effect = if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.Q) {
            val id = if (isStrong) VibrationEffect.EFFECT_CLICK else VibrationEffect.EFFECT_TICK
            VibrationEffect.createPredefined(id)
        } else {
            val ms = if (isStrong) 18L else 10L
            val amp = if (isStrong) 200 else 110
            VibrationEffect.createOneShot(ms, amp)
        }
        vib.vibrate(effect)
    }

    private fun playTone() {
        val track = lockToneTrack ?: return
        try {
            if (track.playState == AudioTrack.PLAYSTATE_PLAYING) {
                track.stop()
            }
            track.reloadStaticData()
            track.play()
        } catch (err: IllegalStateException) {
            Log.w(TAG, "Unable to replay lock tone: ${err.message}")
        }
    }

    @Suppress("DEPRECATION")
    private fun resolveVibrator(context: Context): Vibrator? =
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.S) {
            val mgr = context.getSystemService(Context.VIBRATOR_MANAGER_SERVICE) as? VibratorManager
            mgr?.defaultVibrator
        } else {
            context.getSystemService(Context.VIBRATOR_SERVICE) as? Vibrator
        }

    private fun synthesizeLockPcm(): ShortArray {
        val sampleCount = (SAMPLE_RATE_HZ * TONE_DURATION_SEC).toInt()
        val pcm = ShortArray(sampleCount)
        for (i in 0 until sampleCount) {
            val t = i.toDouble() / SAMPLE_RATE_HZ
            val env = exp(-t * 58.0) * (1.0 - exp(-t * 600.0))
            val wave = 0.72 * sin(2.0 * PI * 1480.0 * t) + 0.28 * sin(2.0 * PI * 2220.0 * t)
            pcm[i] = (wave * env * 18000.0).toInt().coerceIn(-32767, 32767).toShort()
        }
        return pcm
    }

    private fun buildLockToneTrack(): AudioTrack? {
        val pcm = synthesizeLockPcm()
        return try {
            val track = AudioTrack.Builder()
                .setAudioAttributes(
                    AudioAttributes.Builder()
                        .setUsage(AudioAttributes.USAGE_ASSISTANCE_SONIFICATION)
                        .setContentType(AudioAttributes.CONTENT_TYPE_SONIFICATION)
                        .build()
                )
                .setAudioFormat(
                    AudioFormat.Builder()
                        .setEncoding(AudioFormat.ENCODING_PCM_16BIT)
                        .setSampleRate(SAMPLE_RATE_HZ)
                        .setChannelMask(AudioFormat.CHANNEL_OUT_MONO)
                        .build()
                )
                .setBufferSizeInBytes(pcm.size * 2)
                .setTransferMode(AudioTrack.MODE_STATIC)
                .build()
            track.write(pcm, 0, pcm.size)
            track
        } catch (err: UnsupportedOperationException) {
            Log.w(TAG, "AudioTrack unavailable: ${err.message}")
            null
        }
    }

    companion object {
        private const val TAG = "TactileAudioFeedback"
        private const val LOCK_COOLDOWN_MS = 260L
        private const val SAMPLE_RATE_HZ = 44100
        private const val TONE_DURATION_SEC = 0.055
    }
}
