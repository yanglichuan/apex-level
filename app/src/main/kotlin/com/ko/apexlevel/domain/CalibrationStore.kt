package com.ko.apexlevel.domain

import android.content.SharedPreferences
import kotlin.math.abs

/**
 * Abstraction for persisting user calibration and instrument preferences.
 */
interface PreferencesStorage {
    fun getBoolean(key: String, defaultValue: Boolean): Boolean
    fun getString(key: String, defaultValue: String?): String?
    fun getInt(key: String, defaultValue: Int): Int
    fun putCalibration(serializedMatrix: String, isActive: Boolean)
    fun putBoolean(key: String, value: Boolean)
    fun putInt(key: String, value: Int)
}

/** SharedPreferences-backed implementation of PreferencesStorage. */
class SharedPrefsStorage(private val prefs: SharedPreferences) : PreferencesStorage {
    override fun getBoolean(key: String, defaultValue: Boolean): Boolean =
        prefs.getBoolean(key, defaultValue)

    override fun getString(key: String, defaultValue: String?): String? =
        prefs.getString(key, defaultValue)

    override fun getInt(key: String, defaultValue: Int): Int =
        prefs.getInt(key, defaultValue)

    override fun putCalibration(serializedMatrix: String, isActive: Boolean) {
        prefs.edit()
            .putString(KEY_CALIBRATION_MATRIX, serializedMatrix)
            .putBoolean(KEY_CALIBRATION_ACTIVE, isActive)
            .apply()
    }

    override fun putBoolean(key: String, value: Boolean) {
        prefs.edit().putBoolean(key, value).apply()
    }

    override fun putInt(key: String, value: Int) {
        prefs.edit().putInt(key, value).apply()
    }

    companion object {
        const val KEY_CALIBRATION_MATRIX = "cal_matrix_9"
        const val KEY_CALIBRATION_ACTIVE = "cal_active"
    }
}

/**
 * Manages persistence and validation of the 3x3 Rodrigues calibration matrix
 * and user instrument preferences.
 */
class CalibrationStore(private val storage: PreferencesStorage) {

    fun loadCalibrationMatrix(): Pair<FloatArray, Boolean> {
        val isActive = storage.getBoolean(SharedPrefsStorage.KEY_CALIBRATION_ACTIVE, false)
        val raw = storage.getString(SharedPrefsStorage.KEY_CALIBRATION_MATRIX, null)
        val parsed = parseMatrix(raw)
        if (!isActive || parsed == null) {
            return identityMatrix() to false
        }
        return parsed to true
    }

    fun saveCalibrationMatrix(matrix: FloatArray, isActive: Boolean) {
        if (!isValidMatrix(matrix)) {
            throw IllegalArgumentException("Calibration matrix must contain 9 finite values.")
        }
        val serialized = matrix.joinToString(",")
        storage.putCalibration(serialized, isActive)
    }

    fun clearCalibration() {
        storage.putCalibration(identityMatrix().joinToString(","), false)
    }

    fun loadUnit(): TiltUnit {
        val ordinal = storage.getInt(KEY_UNIT_ORDINAL, 0)
        return TiltUnit.entries.getOrElse(ordinal) { TiltUnit.DEGREES }
    }

    fun saveUnit(unit: TiltUnit) {
        storage.putInt(KEY_UNIT_ORDINAL, unit.ordinal)
    }

    fun loadMode(): InstrumentMode {
        val ordinal = storage.getInt(KEY_MODE_ORDINAL, 0)
        return InstrumentMode.fromOrdinalId(ordinal)
    }

    fun saveMode(mode: InstrumentMode) {
        storage.putInt(KEY_MODE_ORDINAL, mode.ordinalId)
    }

    fun isHapticsEnabled(): Boolean = storage.getBoolean(KEY_HAPTICS_ENABLED, true)

    fun setHapticsEnabled(enabled: Boolean) = storage.putBoolean(KEY_HAPTICS_ENABLED, enabled)

    fun isToneEnabled(): Boolean = storage.getBoolean(KEY_TONE_ENABLED, false)

    fun setToneEnabled(enabled: Boolean) = storage.putBoolean(KEY_TONE_ENABLED, enabled)

    companion object {
        private const val KEY_UNIT_ORDINAL = "pref_unit_ordinal"
        private const val KEY_MODE_ORDINAL = "pref_mode_ordinal"
        private const val KEY_HAPTICS_ENABLED = "pref_haptics_enabled"
        private const val KEY_TONE_ENABLED = "pref_tone_enabled"
        private const val MATRIX_SIZE = 9

        fun identityMatrix(): FloatArray = floatArrayOf(
            1f, 0f, 0f,
            0f, 1f, 0f,
            0f, 0f, 1f
        )

        fun parseMatrix(raw: String?): FloatArray? {
            if (raw.isNullOrBlank()) return null
            val parts = raw.split(",")
            if (parts.size != MATRIX_SIZE) return null

            val values = FloatArray(MATRIX_SIZE)
            for (i in 0 until MATRIX_SIZE) {
                val parsed = parts[i].trim().toFloatOrNull() ?: return null
                if (!parsed.isFinite() || abs(parsed) > 1.05f) return null
                values[i] = parsed
            }
            return values
        }

        fun isValidMatrix(matrix: FloatArray): Boolean {
            if (matrix.size != MATRIX_SIZE) return false
            return matrix.all { it.isFinite() && abs(it) <= 1.05f }
        }
    }
}
