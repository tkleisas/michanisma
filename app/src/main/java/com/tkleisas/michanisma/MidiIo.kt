package com.tkleisas.michanisma

import android.Manifest
import android.bluetooth.BluetoothDevice
import android.bluetooth.BluetoothManager
import android.bluetooth.le.ScanCallback
import android.bluetooth.le.ScanFilter
import android.bluetooth.le.ScanResult
import android.bluetooth.le.ScanSettings
import android.content.Context
import android.content.pm.PackageManager
import android.media.midi.MidiDevice
import android.media.midi.MidiDeviceInfo
import android.media.midi.MidiInputPort
import android.media.midi.MidiManager
import android.media.midi.MidiOutputPort
import android.media.midi.MidiReceiver
import android.os.Build
import android.os.Handler
import android.os.Looper
import android.os.ParcelUuid
import android.util.Log
import java.util.UUID
import java.util.concurrent.CopyOnWriteArrayList
import java.util.concurrent.atomic.AtomicBoolean
import java.util.concurrent.locks.LockSupport

/**
 * USB/Bluetooth MIDI ports (Android MidiManager). Selected devices are
 * opened for input and output; note input goes to the engine on channels
 * 1-8 and sequencer events go to every selected output port. Clock output
 * runs on a dedicated timing thread.
 *
 * Cable ports are discovered by the platform. BLE MIDI devices are found
 * by scanning and are connected with `openBluetoothDevice`. Both kinds are
 * selectable from the MIDI setup dialog and survive a restart.
 */
class MidiIo(private val context: Context, private val native: Native) : AutoCloseable {
    data class PortInfo(
        val key: String,
        val name: String,
        val kind: String,
        val connected: Boolean,
        val enabled: Boolean,
        val connecting: Boolean,
        val inputPorts: Int,
        val outputPorts: Int,
        val address: String = "",
    )

    private val tag = "Michanisma"
    private val prefs = context.getSharedPreferences("midi", Context.MODE_PRIVATE)
    private val bleMidiUuid =
        UUID.fromString("03B80E5A-EDE8-4B33-A751-6CE34EC4C700")
    private val manager = context.getSystemService(Context.MIDI_SERVICE) as? MidiManager
    private val handler = Handler(Looper.getMainLooper())

    private class OpenPort(
        val device: MidiDevice,
        val info: MidiDeviceInfo,
        val key: String,
        val name: String,
        val kind: String,
        val address: String,
        val ins: MutableList<MidiInputPort> = mutableListOf(),
        val outs: MutableList<MidiOutputPort> = mutableListOf(),
    )

    private data class BleCandidate(
        val address: String,
        val name: String,
        var connecting: Boolean = false,
    )

    private val openPorts = CopyOnWriteArrayList<OpenPort>()
    private val sendPorts = CopyOnWriteArrayList<MidiInputPort>()
    private val sendLock = Any()

    private val disabledKeys = CopyOnWriteArrayList<String>()
    private val savedBle = CopyOnWriteArrayList<Pair<String, String>>() // address/name
    private val bleCandidates = LinkedHashMap<String, BleCandidate>()
    private val bleConnecting = HashSet<String>()

    @Volatile private var tempo = 120.0f
    @Volatile private var playing = false
    @Volatile private var active = true
    @Volatile private var closed = false
    @Volatile private var bleScanning = false
    @Volatile private var bleManualScan = false
    @Volatile var onChanged: (() -> Unit)? = null
    private val clockRunning = AtomicBoolean(false)
    private var clockThread: Thread? = null
    private val drain = IntArray(128)
    private var bleRetry: Runnable? = null

    private fun loadSelection() {
        pref("disabled", emptySet()).forEach { disabledKeys += it }
        pref("ble", emptySet()).forEach { entry ->
            MidiSelection.decodeBle(entry)?.let { savedBle += it }
        }
    }

    private fun pref(key: String, fallback: Set<String>): Set<String> =
        prefs.getStringSet(key, fallback) ?: fallback

    private fun saveSelection() {
        prefs.edit()
            .putStringSet("disabled", disabledKeys.toSet())
            .putStringSet("ble",
                savedBle.map { MidiSelection.encodeBle(it.first, it.second) }.toSet())
            .apply()
    }

    fun setupPorts(): List<PortInfo> {
        val result = LinkedHashMap<String, PortInfo>()
        for (op in openPorts) {
            result[op.key] = PortInfo(
                key = op.key,
                name = op.name,
                kind = op.kind,
                connected = true,
                enabled = true,
                connecting = false,
                inputPorts = op.ins.size,
                outputPorts = op.outs.size,
                address = op.address,
            )
        }
        val m = manager
        if (m != null) {
            for (info in m.devices) {
                if (info.type == MidiDeviceInfo.TYPE_BLUETOOTH) continue
                val key = keyFor(info)
                if (result.containsKey(key)) continue
                if (openPorts.any { it.info.id == info.id }) continue
                val kind = kindFor(info.type)
                result[key] = PortInfo(
                    key = key,
                    name = nameFor(info),
                    kind = kind,
                    connected = false,
                    enabled = !disabledKeys.contains(key),
                    connecting = false,
                    inputPorts = info.inputPortCount,
                    outputPorts = info.outputPortCount,
                )
            }
        }
        for ((address, candidate) in bleCandidates) {
            val key = bleKey(address)
            if (openPorts.any { it.address == address }) continue
            if (result.containsKey(key)) continue
            result[key] = PortInfo(
                key = key,
                name = candidate.name,
                kind = "BLUETOOTH",
                connected = false,
                enabled = savedBle.any { it.first == address },
                connecting = bleConnecting.contains(address),
                inputPorts = 0,
                outputPorts = 0,
                address = address,
            )
        }
        for ((address, name) in savedBle) {
            val key = bleKey(address)
            if (result.containsKey(key)) continue
            result[key] = PortInfo(
                key = key,
                name = name,
                kind = "BLUETOOTH",
                connected = false,
                enabled = true,
                connecting = bleConnecting.contains(address),
                inputPorts = 0,
                outputPorts = 0,
                address = address,
            )
        }
        return result.values.sortedWith(
            compareBy<PortInfo>(
                { MidiSelection.kindOrder(it.kind) },
                { it.name.lowercase() },
            )
        )
    }

    fun bleAllowed(): Boolean = blePermissionGranted()

    fun bleAvailable(): Boolean {
        val adapter = (context.getSystemService(Context.BLUETOOTH_SERVICE)
            as? BluetoothManager)?.adapter ?: return false
        return try {
            adapter.isEnabled
        } catch (_: SecurityException) {
            false
        }
    }

    fun isScanning(): Boolean = bleScanning

    fun setPortEnabled(key: String, enabled: Boolean) {
        if (closed) return
        if (key.startsWith("ble|")) {
            val address = key.removePrefix("ble|")
            if (enabled) {
                val name = bleCandidates[address]?.name
                    ?: savedBle.firstOrNull { it.first == address }?.second
                    ?: "BLE MIDI"
                if (savedBle.none { it.first == address }) {
                    savedBle += address to name
                    saveSelection()
                }
                connectBle(address)
            } else {
                savedBle.removeAll { it.first == address }
                saveSelection()
                disconnectBle(address)
            }
            notifyChanged()
            return
        }
        val info = manager?.devices?.firstOrNull { keyFor(it) == key } ?: return
        if (enabled) {
            disabledKeys.remove(key)
            saveSelection()
            openDevice(info)
        } else {
            if (!disabledKeys.contains(key)) disabledKeys += key
            saveSelection()
            closeDevice(info)
        }
        notifyChanged()
    }

    fun connectBle(address: String) {
        val m = manager ?: return
        if (closed || bleConnecting.contains(address)) return
        if (openPorts.any { it.address == address }) return
        val adapter = (context.getSystemService(Context.BLUETOOTH_SERVICE)
            as? BluetoothManager)?.adapter ?: return
        val device = try {
            adapter.getRemoteDevice(address)
        } catch (_: Exception) {
            return
        }
        bleConnecting += address
        bleCandidates[address]?.connecting = true
        notifyChanged()
        try {
            m.openBluetoothDevice(device, { midi ->
                bleConnecting -= address
                bleCandidates[address]?.connecting = false
                if (midi == null || closed ||
                    savedBle.none { it.first == address }
                ) {
                    midi?.close()
                    notifyChanged()
                    return@openBluetoothDevice
                }
                val name = bleCandidates[address]?.name
                    ?: savedBle.firstOrNull { it.first == address }?.second
                    ?: "BLE MIDI"
                if (savedBle.none { it.first == address }) {
                    savedBle += address to name
                    saveSelection()
                }
                attachDevice(midi, address, name)
                notifyChanged()
            }, handler)
        } catch (e: Exception) {
            bleConnecting -= address
            bleCandidates[address]?.connecting = false
            Log.w(tag, "BLE open failed: ${e.message}")
            notifyChanged()
        }
    }

    private fun disconnectBle(address: String) {
        val op = openPorts.firstOrNull { it.address == address }
        if (op != null) closeOpenPort(op)
        bleCandidates[address]?.connecting = false
        bleConnecting -= address
        notifyChanged()
    }

    private val receiver = object : MidiReceiver() {
        override fun onSend(data: ByteArray, offset: Int, count: Int, timestamp: Long) {
            parser.feed(data, offset, count)
        }
    }

    private val parser = MidiInputParser(
        noteOn = { channel, note, velocity -> native.midiNoteOn(channel, note, velocity) },
        noteOff = { channel, note -> native.midiNoteOff(channel, note) },
        clock = { clockPulse() },
        start = {
            clockReset()
            native.setPlaying(true)
        },
        stop = { native.setPlaying(false) },
        continuePlay = { native.setPlaying(true) },
    )

    private val clock = object {
        var lastNs = 0L
        var accumulated = 0L
        var pulses = 0

        fun reset() {
            lastNs = 0L
            accumulated = 0L
            pulses = 0
        }

        fun pulse() {
            val now = System.nanoTime()
            if (lastNs != 0L) {
                val delta = now - lastNs
                if (delta in 1_000_000L..200_000_000L) accumulated += delta
            }
            lastNs = now
            pulses++
            if (pulses >= 24) {
                if (accumulated > 0L) {
                    val bpm = 60_000_000_000.0 / accumulated.toDouble()
                    if (bpm in 20.0..300.0) {
                        tempo = bpm.toFloat()
                        native.setTempo(tempo)
                    }
                }
                pulses = 0
                accumulated = 0L
            }
        }
    }

    private val callback = object : MidiManager.DeviceCallback() {
        override fun onDeviceAdded(device: MidiDeviceInfo) {
            if (device.type != MidiDeviceInfo.TYPE_BLUETOOTH &&
                shouldOpen(device)
            ) openDevice(device)
            notifyChanged()
        }

        override fun onDeviceRemoved(device: MidiDeviceInfo) {
            closeDevice(device)
            notifyChanged()
        }
    }

    init {
        loadSelection()
        val m = manager
        if (m == null) {
            Log.i(tag, "MIDI service unavailable")
        } else {
            m.registerDeviceCallback(callback, handler)
            for (info in m.devices) {
                if (info.type != MidiDeviceInfo.TYPE_BLUETOOTH &&
                    shouldOpen(info)
                ) openDevice(info)
            }
        }
        refreshBondedBle()
    }

    private fun clockReset() = clock.reset()

    private fun clockPulse() = clock.pulse()

    private fun shouldOpen(info: MidiDeviceInfo): Boolean =
        !disabledKeys.contains(keyFor(info))

    private fun openDevice(info: MidiDeviceInfo) {
        if (closed) return
        if (openPorts.any { it.info.id == info.id }) return
        val m = manager ?: return
        m.openDevice(info, { device ->
            if (device == null || closed) {
                device?.close()
                return@openDevice
            }
            attachDevice(device, "", "")
        }, handler)
    }

    private fun attachDevice(device: MidiDevice, bleAddress: String, bleName: String) {
        val info = device.info
        if (closed) {
            device.close()
            return
        }
        if (openPorts.any { it.info.id == info.id }) {
            device.close()
            return
        }
        val address = bleAddress.ifEmpty {
            info.properties.getString(MidiDeviceInfo.PROPERTY_SERIAL_NUMBER)
                ?.takeIf { it.matches(Regex("(?i)([0-9A-F]{2}:){5}[0-9A-F]{2}")) }
                ?: ""
        }
        val key = if (address.isNotEmpty()) bleKey(address) else keyFor(info)
        val kind = if (address.isNotEmpty()) "BLUETOOTH" else kindFor(info.type)
        val name = bleName.ifEmpty { nameFor(info) }
        val op = OpenPort(device, info, key, name, kind, address)
        try {
            for (i in 0 until info.outputPortCount) {
                val port = device.openOutputPort(i) ?: continue
                port.connect(receiver)
                op.outs += port
            }
            for (i in 0 until info.inputPortCount) {
                val port = device.openInputPort(i) ?: continue
                op.ins += port
            }
        } catch (e: Exception) {
            Log.w(tag, "MIDI open failed: ${e.message}")
        }
        if (op.ins.isEmpty() && op.outs.isEmpty()) {
            device.close()
            notifyChanged()
            return
        }
        openPorts += op
        if (address.isNotEmpty() && savedBle.none { it.first == address }) {
            savedBle += address to name
            saveSelection()
        }
        rebuildSendPorts()
        Log.i(tag, "MIDI device: $name (${op.ins.size} in, ${op.outs.size} out)")
        notifyChanged()
    }

    private fun closeDevice(info: MidiDeviceInfo) {
        val op = openPorts.firstOrNull { it.info.id == info.id } ?: return
        closeOpenPort(op)
    }

    private fun closeOpenPort(op: OpenPort) {
        for (port in op.ins) {
            try { port.close() } catch (_: Exception) {}
        }
        for (port in op.outs) {
            try { port.close() } catch (_: Exception) {}
        }
        try { op.device.close() } catch (_: Exception) {}
        openPorts.remove(op)
        rebuildSendPorts()
    }

    private fun rebuildSendPorts() {
        synchronized(sendLock) {
            sendPorts.clear()
            for (op in openPorts) sendPorts.addAll(op.ins)
        }
        native.setMidiOut(sendPorts.isNotEmpty())
        updateClock()
    }

    private fun keyFor(info: MidiDeviceInfo): String =
        MidiSelection.portKey(kindFor(info.type), nameFor(info))

    private fun bleKey(address: String) = MidiSelection.bleKey(address)

    private fun kindFor(type: Int): String = when (type) {
        MidiDeviceInfo.TYPE_USB -> "CABLE"
        MidiDeviceInfo.TYPE_BLUETOOTH -> "BLUETOOTH"
        MidiDeviceInfo.TYPE_VIRTUAL -> "VIRTUAL"
        else -> "MIDI"
    }

    private fun nameFor(info: MidiDeviceInfo): String {
        val props = info.properties
        val product = props.getString(MidiDeviceInfo.PROPERTY_PRODUCT)
            ?: props.getString(MidiDeviceInfo.PROPERTY_NAME)
        val maker = props.getString(MidiDeviceInfo.PROPERTY_MANUFACTURER)
        return MidiSelection.displayName(product, maker, "MIDI device ${info.id}")
    }

    private fun blePermissionGranted(): Boolean {
        return if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.S) {
            context.checkSelfPermission(Manifest.permission.BLUETOOTH_SCAN) ==
                PackageManager.PERMISSION_GRANTED &&
                context.checkSelfPermission(Manifest.permission.BLUETOOTH_CONNECT) ==
                PackageManager.PERMISSION_GRANTED
        } else {
            context.checkSelfPermission(Manifest.permission.ACCESS_FINE_LOCATION) ==
                PackageManager.PERMISSION_GRANTED
        }
    }

    private fun refreshBondedBle() {
        if (!blePermissionGranted()) return
        val adapter = (context.getSystemService(Context.BLUETOOTH_SERVICE)
            as? BluetoothManager)?.adapter ?: return
        val bonded = try { adapter.bondedDevices } catch (_: SecurityException) {
            null
        } ?: return
        for (device in bonded) {
            val uuids = try { device.uuids } catch (_: SecurityException) {
                null
            } ?: continue
            if (uuids.none { it.uuid == bleMidiUuid }) continue
            val address = device.address ?: continue
            if (bleCandidates.containsKey(address)) continue
            val name = try { device.name } catch (_: SecurityException) {
                null
            } ?: "BLE MIDI"
            bleCandidates[address] = BleCandidate(address, name)
        }
    }

    private val bleCallback = object : ScanCallback() {
        override fun onScanResult(callbackType: Int, result: ScanResult) {
            if (closed) return
            val device = result.device ?: return
            val address = device.address ?: return
            val name = result.scanRecord?.deviceName
                ?: try { device.name } catch (_: SecurityException) { null }
                ?: "BLE MIDI"
            val candidate = bleCandidates.getOrPut(address) {
                BleCandidate(address, name)
            }
            if (candidate.name == "BLE MIDI" && name != "BLE MIDI") {
                bleCandidates[address] = candidate.copy(name = name)
            }
            if (savedBle.any { it.first == address } &&
                openPorts.none { it.address == address } &&
                !bleConnecting.contains(address)
            ) {
                connectBle(address)
            }
            notifyChanged()
        }

        override fun onScanFailed(errorCode: Int) {
            Log.w(tag, "BLE MIDI scan failed: $errorCode")
            bleScanning = false
            notifyChanged()
        }
    }

    /** Manual scan from the setup dialog. Lists nearby BLE MIDI devices. */
    fun startBleScan() {
        refreshBondedBle()
        scanBle(manual = true)
    }

    /** Reconnect only ports the user already selected. */
    fun resumeBle() {
        if (savedBle.isNotEmpty()) scanBle(manual = false)
    }

    private fun scanBle(manual: Boolean) {
        if (closed || bleScanning || !blePermissionGranted()) return
        val adapter = (context.getSystemService(Context.BLUETOOTH_SERVICE)
            as? BluetoothManager)?.adapter ?: return
        if (!adapter.isEnabled) return
        val scanner = adapter.bluetoothLeScanner ?: return
        val filters = mutableListOf<ScanFilter>()
        if (manual) {
            filters += ScanFilter.Builder()
                .setServiceUuid(ParcelUuid(bleMidiUuid))
                .build()
        } else {
            for ((address, _) in savedBle) {
                filters += ScanFilter.Builder().setDeviceAddress(address).build()
            }
            if (filters.isEmpty()) return
        }
        val settings = ScanSettings.Builder()
            .setScanMode(ScanSettings.SCAN_MODE_LOW_LATENCY)
            .build()
        bleScanning = true
        bleManualScan = manual
        try {
            scanner.startScan(filters, settings, bleCallback)
            Log.i(tag, "BLE MIDI scan started")
            bleRetry = Runnable {
                if (bleScanning) {
                    stopBleScan()
                    if (bleManualScan) scanBle(manual = true)
                }
            }
            handler.postDelayed(bleRetry!!, 12000)
        } catch (e: SecurityException) {
            bleScanning = false
        }
        notifyChanged()
    }

    fun stopBleScan() {
        bleRetry?.let { handler.removeCallbacks(it) }
        bleRetry = null
        if (!bleScanning) return
        bleScanning = false
        try {
            val bt = context.getSystemService(Context.BLUETOOTH_SERVICE)
                as? BluetoothManager
            bt?.adapter?.bluetoothLeScanner?.stopScan(bleCallback)
        } catch (_: Exception) {
        }
        notifyChanged()
    }

    fun onTransport(isPlaying: Boolean, bpm: Float) {
        tempo = bpm.coerceIn(20f, 300f)
        playing = isPlaying
        updateClock()
    }

    /** Stop clock output while the app is in the background. */
    fun setActive(on: Boolean) {
        active = on
        updateClock()
    }

    private fun updateClock() {
        val should = playing && active && !closed && sendPorts.isNotEmpty()
        if (should == clockRunning.get()) return
        if (should) {
            clockRunning.set(true)
            sendRealtime(0xFA)
            val t = Thread({
                var next = System.nanoTime()
                while (clockRunning.get() && !closed) {
                    val period = 60_000_000_000.0 / (tempo * 24.0)
                    sendRealtime(0xF8)
                    next += period.toLong()
                    val wait = next - System.nanoTime()
                    if (wait > 0L) LockSupport.parkNanos(wait)
                    else next = System.nanoTime()
                }
            }, "MichMidiClock")
            t.isDaemon = true
            clockThread = t
            t.start()
        } else {
            clockRunning.set(false)
            sendRealtime(0xFC)
            clockThread?.join(100)
            clockThread = null
        }
    }

    /** Drain sequencer note events. Called from the UI/background loop. */
    fun poll() {
        if (closed) return
        var n: Int
        do {
            n = native.midiDrain(drain)
            for (i in 0 until n) {
                val packed = drain[i]
                send(
                    ((packed shr 16) and 0xFF).toByte(),
                    ((packed shr 8) and 0xFF).toByte(),
                    (packed and 0xFF).toByte(),
                )
            }
        } while (n == drain.size)
    }

    private fun send(status: Byte, data1: Byte, data2: Byte) {
        if (sendPorts.isEmpty()) return
        val bytes = byteArrayOf(status, data1, data2)
        synchronized(sendLock) {
            for (port in sendPorts) {
                try {
                    port.send(bytes, 0, bytes.size)
                } catch (_: Exception) {
                }
            }
        }
    }

    private fun sendRealtime(status: Int) {
        if (sendPorts.isEmpty()) return
        val bytes = byteArrayOf(status.toByte())
        synchronized(sendLock) {
            for (port in sendPorts) {
                try {
                    port.send(bytes, 0, 1)
                } catch (_: Exception) {
                }
            }
        }
    }

    private fun panic() {
        for (ch in 0 until 16) {
            send((0xB0 or ch).toByte(), 123.toByte(), 0)
            send((0xB0 or ch).toByte(), 120.toByte(), 0)
        }
    }

    private fun notifyChanged() {
        if (closed) return
        val callback = onChanged ?: return
        if (Looper.myLooper() == Looper.getMainLooper()) callback()
        else handler.post { if (!closed) callback() }
    }

    override fun close() {
        closed = true
        stopBleScan()
        updateClock()
        panic()
        try {
            manager?.unregisterDeviceCallback(callback)
        } catch (_: Exception) {
        }
        synchronized(sendLock) {
            for (op in openPorts) {
                for (port in op.ins) {
                    try { port.close() } catch (_: Exception) {}
                }
                for (port in op.outs) {
                    try { port.close() } catch (_: Exception) {}
                }
                try { op.device.close() } catch (_: Exception) {}
            }
            openPorts.clear()
            sendPorts.clear()
        }
        native.setMidiOut(false)
    }
}

private class MidiInputParser(
    private val noteOn: (channel: Int, note: Int, velocity: Int) -> Unit,
    private val noteOff: (channel: Int, note: Int) -> Unit,
    private val clock: () -> Unit,
    private val start: () -> Unit,
    private val stop: () -> Unit,
    private val continuePlay: () -> Unit,
) {
    private var status = 0
    private var data1 = 0
    private var data2 = 0
    private var needed = 0
    private var dataCount = 0
    private var sysex = false

    fun feed(data: ByteArray, offset: Int, byteCount: Int) {
        for (i in offset until offset + byteCount) {
            val b = data[i].toInt() and 0xFF
            if (b >= 0xF8) {
                when (b) {
                    0xF8 -> clock()
                    0xFA -> start()
                    0xFB -> continuePlay()
                    0xFC -> stop()
                }
                continue
            }
            if (b == 0xF0) {
                sysex = true
                status = 0
                needed = 0
                continue
            }
            if (b == 0xF7) {
                sysex = false
                status = 0
                needed = 0
                continue
            }
            if (b and 0x80 != 0) {
                sysex = false
                status = b
                data1 = 0
                data2 = 0
                dataCount = 0
                needed = when (b and 0xF0) {
                    0xC0, 0xD0 -> 1
                    else -> 2
                }
                continue
            }
            if (sysex || status == 0) continue
            if (dataCount == 0) data1 = b else if (dataCount == 1) data2 = b
            dataCount++
            if (dataCount < needed) continue
            handle(status, data1, data2)
            dataCount = 0
        }
    }

    private fun handle(status: Int, d1: Int, d2: Int) {
        val channel = status and 0x0F
        when (status and 0xF0) {
            0x80 -> noteOff(channel, d1)
            0x90 -> if (d2 == 0) noteOff(channel, d1)
            else noteOn(channel, d1, d2)
        }
    }
}
