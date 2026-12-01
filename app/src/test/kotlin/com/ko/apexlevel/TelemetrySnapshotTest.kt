package com.ko.apexlevel

import com.ko.apexlevel.domain.InstrumentMode
import com.ko.apexlevel.domain.TelemetrySnapshot
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test

class TelemetrySnapshotTest {

    @Test
    fun `selects edge deviation when upright in edge mode`() {
        val snap = TelemetrySnapshot(
            rollDeg = 3.5f,
            totalTiltDeg = 12.0f,
            edgeDeviationDeg = -1.25f,
            isUprightEdge = true
        )
        assertEquals(-1.25f, snap.primaryAngleDeg(InstrumentMode.EDGE_VIAL_1D), 1e-5f)
        assertEquals(12.0f, snap.primaryAngleDeg(InstrumentMode.BULLSEYE_2D), 1e-5f)
        assertTrue(snap.isPrimarySigned(InstrumentMode.EDGE_VIAL_1D))
        assertFalse(snap.isPrimarySigned(InstrumentMode.BULLSEYE_2D))
    }

    @Test
    fun `selects roll when flat in edge mode and handles invalid ordinal fallback`() {
        val snap = TelemetrySnapshot(rollDeg = 4.2f, totalTiltDeg = 6.0f, isUprightEdge = false)
        assertEquals(4.2f, snap.primaryAngleDeg(InstrumentMode.EDGE_VIAL_1D), 1e-5f)
        assertEquals(InstrumentMode.BULLSEYE_2D, InstrumentMode.fromOrdinalId(99))
    }
}
