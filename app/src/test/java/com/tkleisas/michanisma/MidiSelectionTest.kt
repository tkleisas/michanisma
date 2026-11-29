package com.tkleisas.michanisma

import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test

class MidiSelectionTest {
    @Test
    fun portKeysSeparateTransports() {
        assertEquals("CABLE|Keys", MidiSelection.portKey("CABLE", "Keys"))
        assertEquals("BLUETOOTH|Keys", MidiSelection.portKey("BLUETOOTH", "Keys"))
        assertTrue(
            MidiSelection.portKey("CABLE", "Keys") !=
                MidiSelection.portKey("BLUETOOTH", "Keys")
        )
    }

    @Test
    fun bleSelectionRoundTrips() {
        val encoded = MidiSelection.encodeBle("AA:BB:CC:DD:EE:FF", "KeyStep")
        val decoded = MidiSelection.decodeBle(encoded)
        assertEquals("AA:BB:CC:DD:EE:FF", decoded?.first)
        assertEquals("KeyStep", decoded?.second)
    }

    @Test
    fun bleSelectionWithoutNameGetsFallback() {
        val decoded = MidiSelection.decodeBle("AA:BB:CC:DD:EE:FF")
        assertEquals("AA:BB:CC:DD:EE:FF", decoded?.first)
        assertEquals("BLE MIDI", decoded?.second)
    }

    @Test
    fun malformedBleSelectionIsIgnored() {
        assertNull(MidiSelection.decodeBle(""))
        assertNull(MidiSelection.decodeBle("\tName"))
        assertNull(MidiSelection.decodeBle("  \tName"))
    }

    @Test
    fun displayNameUsesProductAndMaker() {
        assertEquals(
            "KeyStep (Arturia)",
            MidiSelection.displayName("KeyStep", "Arturia", "fallback")
        )
        assertEquals(
            "KeyStep",
            MidiSelection.displayName("KeyStep", null, "fallback")
        )
        assertEquals(
            "Arturia",
            MidiSelection.displayName("", "Arturia", "fallback")
        )
        assertEquals(
            "MIDI 4",
            MidiSelection.displayName(null, null, "MIDI 4")
        )
    }

    @Test
    fun cablePortsSortBeforeBluetooth() {
        assertTrue(
            MidiSelection.kindOrder("CABLE") <
                MidiSelection.kindOrder("BLUETOOTH")
        )
        assertTrue(
            MidiSelection.kindOrder("BLUETOOTH") <
                MidiSelection.kindOrder("VIRTUAL")
        )
    }
}
