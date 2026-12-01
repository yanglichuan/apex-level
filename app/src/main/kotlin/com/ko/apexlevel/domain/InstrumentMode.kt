package com.ko.apexlevel.domain

/** Supported GPU-accelerated spirit level visualization modes. */
enum class InstrumentMode(val ordinalId: Int, val label: String) {
    BULLSEYE_2D(0, "平面牛眼"),
    EDGE_VIAL_1D(1, "靠尺倾角"),
    WAVEFORM_SCOPE(2, "精密波形");

    companion object {
        fun fromOrdinalId(id: Int): InstrumentMode =
            entries.firstOrNull { it.ordinalId == id } ?: BULLSEYE_2D
    }
}
