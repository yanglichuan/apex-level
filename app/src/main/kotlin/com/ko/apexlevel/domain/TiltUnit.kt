package com.ko.apexlevel.domain

/** Measurement units supported for angle and slope display. */
enum class TiltUnit(val symbol: String, val label: String) {
    DEGREES("°", "角度 °"),
    PERCENT("%", "坡度 %"),
    MM_PER_M("mm/m", "mm/m"),
    IN_PER_FT("in/ft", "in/ft");

    fun next(): TiltUnit {
        val list = entries
        return list[(ordinal + 1) % list.size]
    }
}
