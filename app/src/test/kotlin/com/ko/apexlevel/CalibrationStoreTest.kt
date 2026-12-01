package com.ko.apexlevel

import com.ko.apexlevel.domain.CalibrationStore
import com.ko.apexlevel.domain.InstrumentMode
import com.ko.apexlevel.domain.PreferencesStorage
import com.ko.apexlevel.domain.TiltUnit
import org.junit.Assert.assertArrayEquals
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test

private class InMemoryPrefsStorage : PreferencesStorage {
    private val booleans = mutableMapOf<String, Boolean>()
    private val strings = mutableMapOf<String, String?>()
    private val ints = mutableMapOf<String, Int>()

    override fun getBoolean(key: String, defaultValue: Boolean): Boolean = booleans[key] ?: defaultValue
    override fun getString(key: String, defaultValue: String?): String? = strings[key] ?: defaultValue
    override fun getInt(key: String, defaultValue: Int): Int = ints[key] ?: defaultValue

    override fun putCalibration(serializedMatrix: String, isActive: Boolean) {
        strings["cal_matrix_9"] = serializedMatrix
        booleans["cal_active"] = isActive
    }

    override fun putBoolean(key: String, value: Boolean) {
        booleans[key] = value
    }

    override fun putInt(key: String, value: Int) {
        ints[key] = value
    }
}

class CalibrationStoreTest {

    @Test
    fun `persists and restores valid calibration matrix`() {
        val store = CalibrationStore(InMemoryPrefsStorage())
        val mat = floatArrayOf(1f, 0f, 0f, 0f, 0.98f, -0.19f, 0f, 0.19f, 0.98f)

        store.saveCalibrationMatrix(mat, isActive = true)
        val (loaded, isActive) = store.loadCalibrationMatrix()
        assertTrue(isActive)
        assertArrayEquals(mat, loaded, 1e-5f)

        store.clearCalibration()
        val (cleared, clearedActive) = store.loadCalibrationMatrix()
        assertFalse(clearedActive)
        assertArrayEquals(CalibrationStore.identityMatrix(), cleared, 1e-5f)
    }

    @Test(expected = IllegalArgumentException::class)
    fun `rejects invalid matrix size or non finite entries`() {
        val store = CalibrationStore(InMemoryPrefsStorage())
        store.saveCalibrationMatrix(floatArrayOf(1f, Float.NaN, 0f), isActive = true)
    }

    @Test
    fun `falls back to identity when stored string is corrupted`() {
        val storage = InMemoryPrefsStorage()
        storage.putCalibration("bad,1,2", true)
        val store = CalibrationStore(storage)
        val (loaded, active) = store.loadCalibrationMatrix()
        assertFalse(active)
        assertArrayEquals(CalibrationStore.identityMatrix(), loaded, 1e-5f)
    }

    @Test
    fun `persists mode unit haptics and tone preferences`() {
        val store = CalibrationStore(InMemoryPrefsStorage())
        store.saveMode(InstrumentMode.WAVEFORM_SCOPE)
        store.saveUnit(TiltUnit.MM_PER_M)
        store.setHapticsEnabled(false)
        store.setToneEnabled(true)

        assertEquals(InstrumentMode.WAVEFORM_SCOPE, store.loadMode())
        assertEquals(TiltUnit.MM_PER_M, store.loadUnit())
        assertFalse(store.isHapticsEnabled())
        assertTrue(store.isToneEnabled())
    }
}
