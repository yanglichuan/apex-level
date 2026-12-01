package com.ko.apexlevel

import com.ko.apexlevel.domain.TiltUnit
import com.ko.apexlevel.domain.TiltUnitConverter
import org.junit.Assert.assertEquals
import org.junit.Test

class TiltUnitConverterTest {

    @Test
    fun `converts 45 degrees to 100 percent and 1000 mm per m and 12 in per ft`() {
        assertEquals(45.0, TiltUnitConverter.convert(45f, TiltUnit.DEGREES), 1e-4)
        assertEquals(100.0, TiltUnitConverter.convert(45f, TiltUnit.PERCENT), 1e-2)
        assertEquals(1000.0, TiltUnitConverter.convert(45f, TiltUnit.MM_PER_M), 1e-1)
        assertEquals(12.0, TiltUnitConverter.convert(45f, TiltUnit.IN_PER_FT), 1e-2)
    }

    @Test
    fun `clamps near vertical 90 degrees without infinity and handles non finite`() {
        val nearVertical = TiltUnitConverter.convert(90f, TiltUnit.PERCENT)
        assert(nearVertical.isFinite())
        assertEquals(0.0, TiltUnitConverter.convert(Float.NaN, TiltUnit.PERCENT), 1e-6)
        assertEquals(0.0, TiltUnitConverter.convert(Float.POSITIVE_INFINITY, TiltUnit.MM_PER_M), 1e-6)
    }

    @Test
    fun `formats zero cleanly without negative zero sign`() {
        assertEquals("0.00°", TiltUnitConverter.formatPrimary(-0.001f, TiltUnit.DEGREES, isSigned = false))
        assertEquals("+0.00°", TiltUnitConverter.formatPrimary(-0.001f, TiltUnit.DEGREES, isSigned = true))
        assertEquals("+12.3%", TiltUnitConverter.formatAxis(7.012f, TiltUnit.PERCENT))
    }

    @Test
    fun `cycles through all tilt units cleanly`() {
        assertEquals(TiltUnit.PERCENT, TiltUnit.DEGREES.next())
        assertEquals(TiltUnit.MM_PER_M, TiltUnit.PERCENT.next())
        assertEquals(TiltUnit.IN_PER_FT, TiltUnit.MM_PER_M.next())
        assertEquals(TiltUnit.DEGREES, TiltUnit.IN_PER_FT.next())
    }
}
