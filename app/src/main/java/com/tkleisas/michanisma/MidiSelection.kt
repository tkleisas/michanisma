package com.tkleisas.michanisma

/**
 * Pure helpers for MIDI port identity and saved BLE selection. Kept free of
 * Android types so the rules can be unit tested on the JVM.
 */
internal object MidiSelection {
    fun portKey(kind: String, name: String): String = "$kind|$name"

    fun bleKey(address: String): String = "ble|$address"

    fun encodeBle(address: String, name: String): String = "$address\t$name"

    fun decodeBle(entry: String): Pair<String, String>? {
        val parts = entry.split('\t', limit = 2)
        if (parts.isEmpty() || parts[0].isBlank()) return null
        return parts[0] to parts.getOrElse(1) { "BLE MIDI" }
    }

    fun displayName(product: String?, manufacturer: String?, fallback: String): String {
        val p = product?.takeIf { it.isNotBlank() }
        val m = manufacturer?.takeIf { it.isNotBlank() }
        return when {
            p != null && m != null -> "$p ($m)"
            p != null -> p
            m != null -> m
            else -> fallback
        }
    }

    fun kindOrder(kind: String): Int = when (kind) {
        "CABLE" -> 0
        "BLUETOOTH" -> 1
        "VIRTUAL" -> 2
        else -> 3
    }
}
