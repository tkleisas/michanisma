package com.tkleisas.michanisma

import android.Manifest
import android.content.Context
import android.content.pm.PackageManager
import android.graphics.Bitmap
import android.graphics.Paint
import android.graphics.Typeface
import android.net.Uri
import android.os.Build
import android.os.Bundle
import android.os.SystemClock
import android.provider.OpenableColumns
import android.view.HapticFeedbackConstants
import android.view.WindowManager
import android.widget.Toast
import androidx.activity.ComponentActivity
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.compose.setContent
import androidx.activity.result.contract.ActivityResultContracts
import androidx.activity.enableEdgeToEdge
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.gestures.awaitEachGesture
import androidx.compose.foundation.gestures.awaitFirstDown
import androidx.compose.foundation.gestures.detectTapGestures
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxWithConstraints
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.aspectRatio
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.OutlinedTextFieldDefaults
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.DisposableEffect
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.rememberUpdatedState
import androidx.compose.runtime.setValue
import androidx.compose.runtime.withFrameNanos
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.geometry.CornerRadius
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.FilterQuality
import androidx.compose.ui.graphics.Path
import androidx.compose.ui.graphics.asImageBitmap
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.graphics.drawscope.drawIntoCanvas
import androidx.compose.ui.graphics.nativeCanvas
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.platform.LocalDensity
import androidx.compose.ui.platform.LocalLifecycleOwner
import androidx.compose.ui.platform.LocalView
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.IntOffset
import androidx.compose.ui.unit.IntSize
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import androidx.core.view.WindowCompat
import androidx.core.view.WindowInsetsCompat
import androidx.core.view.WindowInsetsControllerCompat
import androidx.lifecycle.Lifecycle
import androidx.lifecycle.LifecycleEventObserver
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.delay
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext
import kotlin.math.floor
import kotlin.math.min
import java.io.File
import kotlin.math.roundToInt

private data class PanelPalette(
    val base: Color,
    val panel: Color,
    val padPanel: Color,
    val line: Color,
    val ink: Color,
    val dim: Color,
    val accent: Color,
    val knob: Color,
    val knobHub: Color,
    val knobEdge: Color,
    val knobLine: Color,
    val keyWhite: Color,
    val keyBlack: Color,
    val keyEdge: Color,
    val recRed: Color,
)

private val WhitePanel = PanelPalette(
    base = Color(0xFF0A0A0A), panel = Color(0xFF141414),
    padPanel = Color(0xFF101112), line = Color(0xFF2A2D31),
    ink = Color(0xFFEBEEF0), dim = Color(0xFF70757C),
    accent = Color(0xFFA8CED6), knob = Color(0xFF0D0F11),
    knobHub = Color(0xFF15181B), knobEdge = Color(0xFF1B1E22),
    knobLine = Color(0xFF3A3F45), keyWhite = Color(0xFFD8DADC),
    keyBlack = Color(0xFF0E0F10), keyEdge = Color(0xFF5A5E63),
    recRed = Color(0xFFC05A5A),
)

private val RedPanel = PanelPalette(
    base = Color(0xFF070202), panel = Color(0xFF160607),
    padPanel = Color(0xFF100405), line = Color(0xFF5A1414),
    ink = Color(0xFFFF2A2A), dim = Color(0xFFB01818),
    accent = Color(0xFFFF6060), knob = Color(0xFF140506),
    knobHub = Color(0xFF1E0809), knobEdge = Color(0xFF2A0C0C),
    knobLine = Color(0xFF6A1A1A), keyWhite = Color(0xFFE89090),
    keyBlack = Color(0xFF140405), keyEdge = Color(0xFFB03030),
    recRed = Color(0xFFFF4040),
)

private val GreenPanel = PanelPalette(
    base = Color(0xFF020A04), panel = Color(0xFF061408),
    padPanel = Color(0xFF041006), line = Color(0xFF1A5A24),
    ink = Color(0xFF55FF55), dim = Color(0xFF2FA83A),
    accent = Color(0xFF7CFF7C), knob = Color(0xFF061408),
    knobHub = Color(0xFF0A1C0E), knobEdge = Color(0xFF0E2812),
    knobLine = Color(0xFF287034), keyWhite = Color(0xFFA0F0A0),
    keyBlack = Color(0xFF041006), keyEdge = Color(0xFF2FA83A),
    recRed = Color(0xFFD05A5A),
)

private val ColorPanel = PanelPalette(
    base = Color(0xFF08070F), panel = Color(0xFF1D1B36),
    padPanel = Color(0xFF19102B), line = Color(0xFF36507A),
    ink = Color(0xFFFFF1E8), dim = Color(0xFFB8A8D8),
    accent = Color(0xFF40E0FF), knob = Color(0xFF1D1B36),
    knobHub = Color(0xFF2A2450), knobEdge = Color(0xFF3A2F66),
    knobLine = Color(0xFF5A4A9A), keyWhite = Color(0xFFE8E0F8),
    keyBlack = Color(0xFF1D1B36), keyEdge = Color(0xFF5A4A9A),
    recRed = Color(0xFFFF4040),
)

private var panelTheme by mutableIntStateOf(0)
private var panelScope by mutableIntStateOf(0)

private val TrackHues = listOf(
    Color(0xFFFF4D5A), Color(0xFFFFA64D), Color(0xFFFFE45A),
    Color(0xFF5DFF7A), Color(0xFF57E8FF), Color(0xFF5C8DFF),
    Color(0xFFB57BFF), Color(0xFFFF8FC0),
)
private val LockGold = Color(0xFFFFC94D)

private fun colourfulPanel(): Boolean = panelScope == 1 && panelTheme == 3
private fun trackHue(index: Int): Color = TrackHues[index.coerceIn(0, 7)]

private fun activePanel(): PanelPalette {
    if (panelScope == 0) return WhitePanel
    return when (panelTheme) {
        1 -> RedPanel
        2 -> GreenPanel
        3 -> ColorPanel
        else -> WhitePanel
    }
}

private fun applyPanelTheme(theme: Int, scope: Int) {
    panelTheme = theme.coerceIn(0, 3)
    panelScope = scope.coerceIn(0, 1)
}

val Base: Color get() = activePanel().base
val Panel: Color get() = activePanel().panel
val PadPanel: Color get() = activePanel().padPanel
val Line: Color get() = activePanel().line
val Ink: Color get() = activePanel().ink
val Dim: Color get() = activePanel().dim
val Accent: Color get() = activePanel().accent
val Knob: Color get() = activePanel().knob
val KnobHub: Color get() = activePanel().knobHub
val KnobEdge: Color get() = activePanel().knobEdge
val KnobLine: Color get() = activePanel().knobLine
val KeyWhite: Color get() = activePanel().keyWhite
val KeyBlack: Color get() = activePanel().keyBlack
val KeyEdge: Color get() = activePanel().keyEdge
val RecRed: Color get() = activePanel().recRed

private val whiteOffsets = intArrayOf(0, 2, 4, 5, 7, 9, 11, 12, 14, 16, 17, 19, 21, 23, 24)
private val whiteNotes = arrayOf("C", "D", "E", "F", "G", "A", "B",
    "C", "D", "E", "F", "G", "A", "B", "C")
private val blackAfterWhite = intArrayOf(0, 1, 3, 4, 5, 7, 8, 10, 11, 12)

private fun pageHasGrid(page: Int): Boolean =
    page == 0 || page == 1 || page == 2 || page == 3 || page == 4 ||
        page == 9 || page == 10 || page == 12 || page == 13 || page == 14 ||
        page == 15 || page == 17 || page == 18

private fun exportStem(name: String): String {
    val stem = name.trim().replace(Regex("[^A-Za-z0-9._-]+"), "-")
        .trim('-')
    return stem.ifEmpty { "michanisma" }
}

data class UiSnap(
    val playhead: Int = -1,
    val track: Int = 0,
    val mask: Int = 0,
    val playing: Boolean = false,
    val page: Int = 0,
    val row: Int = 0,
    val recording: Boolean = false,
    val machineMask: Int = 0,
    val lockedSteps: Int = 0,
    val stepPage: Int = 0,
    val patternLength: Int = 16,
    val gridView: Boolean = true,
    val masterVolume: Int = 85,
    val selectedStep: Int = 0,
    val tempo: Float = 120f,
    val theme: Int = 0,
    val themeScope: Int = 0,
    val projectIndex: Int = -1,
    val projectCount: Int = 0,
    val uiAction: Int = 0,
    val chordSteps: Int = 0,
)

class MainActivity : ComponentActivity() {
    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        enableEdgeToEdge()
        WindowCompat.setDecorFitsSystemWindows(window, false)
        WindowInsetsControllerCompat(window, window.decorView).apply {
            hide(WindowInsetsCompat.Type.systemBars())
            systemBarsBehavior =
                WindowInsetsControllerCompat.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE
        }
        window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
        setContent { MichanismaApp() }
    }
}

@Composable
fun MichanismaApp() {
    val native = remember { Native() }
    val lifecycleOwner = LocalLifecycleOwner.current
    val context = LocalContext.current
    val midi = remember { MidiIo(context, native) }
    var midiVersion by remember { mutableIntStateOf(0) }
    var midiDialog by remember { mutableStateOf(false) }
    DisposableEffect(midi) {
        midi.onChanged = { midiVersion++ }
        onDispose { midi.onChanged = null }
    }
    val motion = remember { MotionIo(context, native) }
    val scope = rememberCoroutineScope()
    val projectDir = remember(context) {
        File(context.filesDir, "projects")
    }

    DisposableEffect(lifecycleOwner) {
        val observer = LifecycleEventObserver { _, event ->
            when (event) {
                Lifecycle.Event.ON_START -> {
                    midi.setActive(true)
                    midi.resumeBle()
                    motion.start()
                    native.start()
                }
                Lifecycle.Event.ON_STOP -> {
                    midi.stopBleScan()
                    midi.setActive(false)
                    motion.stop()
                    native.stop()
                    native.saveProject()
                }
                else -> Unit
            }
        }
        lifecycleOwner.lifecycle.addObserver(observer)
        onDispose {
            lifecycleOwner.lifecycle.removeObserver(observer)
            midi.close()
            motion.close()
            native.close()
        }
    }

    LaunchedEffect(midi) {
        while (true) {
            midi.poll()
            delay(8)
        }
    }

    val blePermissions = remember {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.S) {
            arrayOf(
                Manifest.permission.BLUETOOTH_SCAN,
                Manifest.permission.BLUETOOTH_CONNECT,
            )
        } else {
            arrayOf(Manifest.permission.ACCESS_FINE_LOCATION)
        }
    }
    val blePermissionLauncher = rememberLauncherForActivityResult(
        ActivityResultContracts.RequestMultiplePermissions()
    ) {
        if (midiDialog) midi.startBleScan() else midi.resumeBle()
    }
    LaunchedEffect(midi) {
        val granted = blePermissions.all {
            context.checkSelfPermission(it) == PackageManager.PERMISSION_GRANTED
        }
        if (granted) midi.resumeBle()
        else blePermissionLauncher.launch(blePermissions)
    }

    LaunchedEffect(native) {
        withContext(Dispatchers.IO) {
            projectDir.mkdirs()
            val old = File(context.filesDir, "project.json")
            val existing = projectDir.listFiles { f ->
                f.isFile && f.extension == "json"
            }
            if (old.exists() && existing.isNullOrEmpty()) {
                old.copyTo(File(projectDir, "project-01.json"),
                    overwrite = false)
                old.delete()
            }
            native.openProjectLibrary(projectDir.absolutePath)
        }
    }

    var snap by remember { mutableStateOf(UiSnap()) }
    LaunchedEffect(native) {
        val buf = IntArray(21)
        while (true) {
            native.snapshot(buf)
            val next = UiSnap(
                buf[0], buf[1], buf[2], buf[3] == 1, buf[4], buf[5],
                buf[6] == 1, buf[7], buf[8], buf[9], buf[10], buf[11] == 1,
                buf[12], buf[13], buf[14] / 10f, buf[15], buf[16],
                buf[17], buf[18], buf[19], buf[20],
            )
            if (next != snap) {
                snap = next
                applyPanelTheme(next.theme, next.themeScope)
                midi.onTransport(next.playing, next.tempo)
            }
            delay(33)
        }
    }

    val loadLauncher = rememberLauncherForActivityResult(
        ActivityResultContracts.OpenDocument()
    ) { uri ->
        if (uri != null) {
            scope.launch(Dispatchers.IO) {
                val result = importSample(context, native, uri)
                if (!result.startsWith("!")) {
                    native.saveProject()
                }
                withContext(Dispatchers.Main) {
                    if (result.startsWith("!")) {
                        Toast.makeText(context, result.substring(1), Toast.LENGTH_LONG).show()
                    } else {
                        native.showStatus(result)
                    }
                }
            }
        }
    }

    var pendingSongExport by remember { mutableStateOf(false) }

    fun runExport(uri: Uri?, songExport: Boolean, ogg: Boolean) {
        if (uri == null) return
        scope.launch(Dispatchers.IO) {
            val ext = if (ogg) "ogg" else "wav"
            val cache = File(context.cacheDir, "mich_export.$ext")
            val result = if (ogg)
                native.exportOgg(cache.absolutePath, songExport)
            else
                native.exportWav(cache.absolutePath, songExport)
            var message: String
            if (result.startsWith("!")) {
                message = result.substring(1)
            } else {
                try {
                    context.contentResolver.openOutputStream(uri)?.use { out ->
                        cache.inputStream().use { it.copyTo(out) }
                    } ?: error("cannot open destination")
                    message = (if (songExport) "SONG" else "PATTERN") +
                        " EXPORTED"
                } catch (e: Exception) {
                    message = e.message ?: "export failed"
                }
            }
            cache.delete()
            withContext(Dispatchers.Main) {
                Toast.makeText(context, message, Toast.LENGTH_LONG).show()
            }
        }
    }

    val exportWavLauncher = rememberLauncherForActivityResult(
        ActivityResultContracts.CreateDocument("audio/wav")
    ) { uri -> runExport(uri, pendingSongExport, false) }
    val exportOggLauncher = rememberLauncherForActivityResult(
        ActivityResultContracts.CreateDocument("audio/ogg")
    ) { uri -> runExport(uri, pendingSongExport, true) }

    var fine by remember { mutableStateOf(false) }
    var lockStep by remember { mutableIntStateOf(-1) }
    var projectDialog by remember { mutableIntStateOf(0) }
    var projectName by remember { mutableStateOf("") }

    LaunchedEffect(snap.uiAction) {
        when (snap.uiAction) {
            1 -> {
                projectName = "PROJECT " +
                    (snap.projectCount + 1).toString().padStart(2, '0')
                projectDialog = 1
            }
            2 -> {
                projectName = native.currentProjectName()
                projectDialog = 2
            }
            3 -> projectDialog = 3
            4, 5, 6, 7 -> {
                val song = snap.uiAction == 5 || snap.uiAction == 7
                val ogg = snap.uiAction == 6 || snap.uiAction == 7
                pendingSongExport = song
                val stem = exportStem(native.currentProjectName()) +
                    (if (song) "-song" else "-pattern")
                if (ogg) exportOggLauncher.launch(stem + ".ogg")
                else exportWavLauncher.launch(stem + ".wav")
            }
        }
    }

    Row(
        Modifier
            .fillMaxSize()
            .background(Base)
            .padding(start = 6.dp, end = 6.dp, top = 8.dp, bottom = 10.dp)
    ) {
        TrackColumn(
            native, snap,
            Modifier.width(44.dp).fillMaxHeight(),
            onLoad = { loadLauncher.launch(arrayOf("audio/*")) },
            onMidi = {
                midiDialog = true
                if (midi.bleAllowed()) midi.startBleScan()
                else blePermissionLauncher.launch(blePermissions)
            },
        )
        Spacer(Modifier.width(6.dp))

        Column(Modifier.weight(1f).fillMaxHeight()) {
            Row(
                Modifier.weight(1f).fillMaxWidth(),
                verticalAlignment = Alignment.CenterVertically,
            ) {
                DisplayBox(
                    native, fine, snap.gridView,
                    Modifier.weight(1f).fillMaxHeight(),
                )
                Spacer(Modifier.width(6.dp))
                VolumeSlider(
                    value = snap.masterVolume / 127f,
                    onChange = { native.setMasterVolume(it) },
                    modifier = Modifier.width(28.dp).fillMaxHeight(),
                )
                Spacer(Modifier.width(6.dp))
                JogColumn(
                    modifier = Modifier.fillMaxHeight().aspectRatio(0.82f),
                    snap = snap,
                    fine = fine,
                    onDetent = { d, s -> native.jog(d, s, fine) },
                    onTap = { native.cycleParam(1) },
                    onHold = { native.resetParam() },
                    onFine = { fine = !fine },
                    onView = { native.toggleView() },
                )
            }
            Spacer(Modifier.height(6.dp))
            StepRow(
                snap = snap,
                lockStep = lockStep,
                onToggleLock = { i ->
                    if (lockStep == i) {
                        lockStep = -1
                        native.setLockStep(-1)
                    } else {
                        lockStep = i
                        native.setLockStep(i)
                    }
                },
                onToggle = { i -> native.toggleStep(i) },
                onPage = { p -> native.setStepPage(p) },
                modifier = Modifier.fillMaxWidth().height(38.dp),
            )
            Spacer(Modifier.height(6.dp))
            KeyboardRow(native, snap, Modifier.fillMaxWidth().height(56.dp))
        }
    }

    if (midiDialog) {
        MidiSetupDialog(
            midi = midi,
            version = midiVersion,
            onToggleScan = {
                if (midi.isScanning()) {
                    midi.stopBleScan()
                } else if (midi.bleAllowed()) {
                    midi.startBleScan()
                } else {
                    blePermissionLauncher.launch(blePermissions)
                }
            },
            onDismiss = {
                midi.stopBleScan()
                midiDialog = false
            },
        )
    }

    if (projectDialog != 0) {
        val deleting = projectDialog == 3
        val title = when (projectDialog) {
            1 -> "NEW PROJECT"
            2 -> "RENAME PROJECT"
            else -> "DELETE PROJECT"
        }
        val confirm = when (projectDialog) {
            1 -> "CREATE"
            2 -> "RENAME"
            else -> "DELETE"
        }
        AlertDialog(
            onDismissRequest = { projectDialog = 0 },
            containerColor = Panel,
            titleContentColor = Ink,
            textContentColor = Ink,
            title = { Text(title, fontFamily = FontFamily.SansSerif) },
            text = {
                if (deleting) {
                    Text("Delete " + native.currentProjectName() + "?",
                        fontFamily = FontFamily.SansSerif)
                } else {
                    OutlinedTextField(
                        value = projectName,
                        onValueChange = { projectName = it.take(28) },
                        singleLine = true,
                        label = { Text("NAME") },
                        colors = OutlinedTextFieldDefaults.colors(
                            focusedTextColor = Ink,
                            unfocusedTextColor = Ink,
                            focusedBorderColor = Accent,
                            unfocusedBorderColor = Line,
                            cursorColor = Accent,
                            focusedLabelColor = Accent,
                            unfocusedLabelColor = Dim,
                        ),
                    )
                }
            },
            confirmButton = {
                TextButton(onClick = {
                    val result = when (projectDialog) {
                        1 -> native.newProject(projectName.trim())
                        2 -> native.renameProject(projectName.trim())
                        else -> native.deleteProject()
                    }
                    if (result.startsWith("!")) {
                        Toast.makeText(context, result.substring(1),
                            Toast.LENGTH_LONG).show()
                    }
                    projectDialog = 0
                }) {
                    Text(confirm, color = Accent,
                        fontFamily = FontFamily.SansSerif)
                }
            },
            dismissButton = {
                TextButton(onClick = { projectDialog = 0 }) {
                    Text("CANCEL", color = Dim,
                        fontFamily = FontFamily.SansSerif)
                }
            },
        )
    }
}

@Composable
private fun MidiSetupDialog(
    midi: MidiIo,
    version: Int,
    onToggleScan: () -> Unit,
    onDismiss: () -> Unit,
) {
    val ports = remember(version) { midi.setupPorts() }
    val scanning = midi.isScanning()
    val allowed = midi.bleAllowed()
    val available = midi.bleAvailable()
    val cable = ports.filter { it.kind == "CABLE" }
    val virtual = ports.filter { it.kind == "VIRTUAL" || it.kind == "MIDI" }
    val bluetooth = ports.filter { it.kind == "BLUETOOTH" }

    AlertDialog(
        onDismissRequest = onDismiss,
        containerColor = Panel,
        titleContentColor = Ink,
        textContentColor = Ink,
        title = {
            Text("MIDI SETUP", fontFamily = FontFamily.SansSerif)
        },
        text = {
            Column(
                Modifier
                    .heightIn(max = 330.dp)
                    .verticalScroll(rememberScrollState())
            ) {
                Text(
                    "Selected ports receive notes and clock. " +
                        "Sequencer notes and clock go to selected outputs.",
                    color = Dim,
                    fontSize = 9.sp,
                    fontFamily = FontFamily.SansSerif,
                )
                Spacer(Modifier.height(10.dp))
                MidiSection("CABLE / USB")
                if (cable.isEmpty()) {
                    MidiEmpty("NO CABLE PORTS DETECTED")
                } else {
                    cable.forEach { port ->
                        MidiPortRow(port) { on ->
                            midi.setPortEnabled(port.key, on)
                        }
                    }
                }
                if (virtual.isNotEmpty()) {
                    Spacer(Modifier.height(8.dp))
                    MidiSection("OTHER PORTS")
                    virtual.forEach { port ->
                        MidiPortRow(port) { on ->
                            midi.setPortEnabled(port.key, on)
                        }
                    }
                }
                Spacer(Modifier.height(10.dp))
                MidiSection("BLUETOOTH LE")
                when {
                    !allowed -> MidiEmpty("BLUETOOTH PERMISSION REQUIRED")
                    !available -> MidiEmpty("BLUETOOTH IS OFF")
                    else -> {
                        Row(
                            Modifier.fillMaxWidth(),
                            verticalAlignment = Alignment.CenterVertically,
                        ) {
                            Text(
                                if (scanning) "SCANNING..." else "NEARBY DEVICES",
                                color = if (scanning) Accent else Dim,
                                fontSize = 8.sp,
                                fontFamily = FontFamily.SansSerif,
                                modifier = Modifier.weight(1f),
                            )
                            TextButton(
                                onClick = onToggleScan,
                                modifier = Modifier.height(30.dp),
                            ) {
                                Text(
                                    if (scanning) "STOP" else "SCAN",
                                    color = Accent,
                                    fontSize = 9.sp,
                                    fontFamily = FontFamily.SansSerif,
                                )
                            }
                        }
                        if (bluetooth.isEmpty()) {
                            MidiEmpty(
                                if (scanning) "LOOKING FOR BLE MIDI..."
                                else "NO BLE MIDI DEVICES"
                            )
                        } else {
                            bluetooth.forEach { port ->
                                MidiPortRow(port) { on ->
                                    midi.setPortEnabled(port.key, on)
                                }
                            }
                        }
                        Text(
                            "Tap ON to connect a discovered or saved device. " +
                                "Selection survives restarts.",
                            color = Dim,
                            fontSize = 8.sp,
                            fontFamily = FontFamily.SansSerif,
                        )
                    }
                }
            }
        },
        confirmButton = {
            TextButton(onClick = onDismiss) {
                Text(
                    "CLOSE",
                    color = Accent,
                    fontFamily = FontFamily.SansSerif,
                )
            }
        },
    )
}

@Composable
private fun MidiSection(title: String) {
    Row(
        Modifier.fillMaxWidth().padding(bottom = 4.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        Text(
            title,
            color = Accent,
            fontSize = 9.sp,
            fontFamily = FontFamily.SansSerif,
            fontWeight = FontWeight.Bold,
            letterSpacing = 0.8.sp,
        )
        Spacer(Modifier.width(8.dp))
        Box(Modifier.weight(1f).height(1.dp).background(Line))
    }
}

@Composable
private fun MidiEmpty(text: String) {
    Text(
        text,
        color = Dim,
        fontSize = 9.sp,
        fontFamily = FontFamily.SansSerif,
        modifier = Modifier.padding(vertical = 4.dp),
    )
}

@Composable
private fun MidiPortRow(port: MidiIo.PortInfo, onToggle: (Boolean) -> Unit) {
    val selected = port.enabled || port.connected
    val state = when {
        port.connecting -> "..."
        selected -> "ON"
        else -> "OFF"
    }
    Row(
        Modifier.fillMaxWidth().padding(vertical = 3.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        Column(Modifier.weight(1f)) {
            Text(
                port.name,
                color = if (selected) Ink else Dim,
                fontSize = 11.sp,
                fontFamily = FontFamily.SansSerif,
                maxLines = 1,
                overflow = TextOverflow.Ellipsis,
            )
            val detail = buildString {
                append(port.kind)
                if (port.address.isNotEmpty()) {
                    append("  ")
                    append(port.address)
                }
                if (port.inputPorts > 0 || port.outputPorts > 0) {
                    append("  ")
                    append(port.inputPorts)
                    append(" IN / ")
                    append(port.outputPorts)
                    append(" OUT")
                }
            }
            Text(
                detail,
                color = Dim,
                fontSize = 8.sp,
                fontFamily = FontFamily.SansSerif,
                maxLines = 1,
                overflow = TextOverflow.Ellipsis,
            )
        }
        Spacer(Modifier.width(8.dp))
        Box(
            Modifier
                .width(48.dp)
                .height(26.dp)
                .background(if (selected) Accent else PadPanel)
                .border(1.dp, if (selected) Accent else Line)
                .clickable(enabled = !port.connecting) {
                    onToggle(!selected)
                },
            contentAlignment = Alignment.Center,
        ) {
            Text(
                state,
                color = if (selected) Base else Dim,
                fontSize = 8.sp,
                fontFamily = FontFamily.SansSerif,
                fontWeight = FontWeight.Bold,
            )
        }
    }
}

@Composable
private fun TrackColumn(
    native: Native,
    snap: UiSnap,
    modifier: Modifier,
    onLoad: () -> Unit,
    onMidi: () -> Unit,
) {
    Column(modifier, verticalArrangement = Arrangement.spacedBy(2.dp)) {
        for (i in 0 until 8) {
            TrackButton(
                index = i,
                active = snap.track == i,
                machine = (snap.machineMask shr (i * 3)) and 7,
                modifier = Modifier.weight(1f).fillMaxWidth(),
            ) { native.setTrack(i) }
        }
        Spacer(Modifier.height(4.dp))
        PlayButton(snap.playing, Modifier.fillMaxWidth().height(30.dp)) {
            native.setPlaying(!snap.playing)
        }
        Spacer(Modifier.height(4.dp))
        RecButton(snap.recording, Modifier.fillMaxWidth().height(30.dp)) {
            native.setRecording(!snap.recording)
        }
        Spacer(Modifier.height(4.dp))
        Row(
            Modifier.fillMaxWidth().height(30.dp),
            horizontalArrangement = Arrangement.spacedBy(2.dp),
        ) {
            LoadButton(Modifier.weight(1f).fillMaxHeight()) { onLoad() }
            MidiButton(Modifier.weight(1f).fillMaxHeight()) { onMidi() }
        }
    }
}

@Composable
private fun LoadButton(modifier: Modifier, onClick: () -> Unit) {
    Box(
        modifier
            .background(PadPanel)
            .border(1.dp, Line)
            .clickable { onClick() },
        contentAlignment = Alignment.Center,
    ) {
        Text(
            text = "LOAD",
            color = Dim,
            fontSize = 7.sp,
            fontFamily = FontFamily.SansSerif,
            letterSpacing = 0.4.sp,
        )
    }
}

@Composable
private fun MidiButton(modifier: Modifier, onClick: () -> Unit) {
    Box(
        modifier
            .background(PadPanel)
            .border(1.dp, Accent)
            .clickable { onClick() },
        contentAlignment = Alignment.Center,
    ) {
        Text(
            text = "MIDI",
            color = Accent,
            fontSize = 7.sp,
            fontFamily = FontFamily.SansSerif,
            letterSpacing = 0.4.sp,
        )
    }
}

@Composable
private fun TrackButton(
    index: Int,
    active: Boolean,
    machine: Int,
    modifier: Modifier,
    onClick: () -> Unit,
) {
    val accent = if (colourfulPanel()) trackHue(index) else Ink
    Box(
        modifier
            .background(if (active) accent else PadPanel)
            .border(1.dp, if (active) accent else Line)
            .clickable { onClick() }
    ) {
        Text(
            text = "T${index + 1}",
            color = if (active) Base else Dim,
            fontSize = 10.sp,
            fontFamily = FontFamily.SansSerif,
            fontWeight = FontWeight.Bold,
            modifier = Modifier.align(Alignment.CenterStart).padding(start = 5.dp),
        )
        val badge = when (machine) {
            1 -> "S"
            2 -> "D"
            3 -> "G"
            4 -> "P"
            5 -> "F"
            else -> "B"
        }
        Text(
            text = badge,
            color = when {
                active -> Base
                colourfulPanel() -> trackHue(index)
                machine == 0 -> Dim
                else -> Accent
            },
            fontSize = 7.sp,
            fontFamily = FontFamily.SansSerif,
            modifier = Modifier.align(Alignment.TopEnd).padding(top = 2.dp, end = 3.dp),
        )
    }
}

@Composable
private fun PlayButton(playing: Boolean, modifier: Modifier, onClick: () -> Unit) {
    Box(
        modifier
            .background(if (playing) Ink else PadPanel)
            .border(1.dp, if (playing) Ink else Line)
            .clickable { onClick() },
        contentAlignment = Alignment.Center,
    ) {
        Canvas(Modifier.width(14.dp).height(16.dp)) {
            val path = Path().apply {
                moveTo(0f, 0f)
                lineTo(size.width, size.height / 2f)
                lineTo(0f, size.height)
                close()
            }
            drawPath(path, if (playing) Base else Ink)
        }
    }
}

@Composable
private fun RecButton(recording: Boolean, modifier: Modifier, onClick: () -> Unit) {
    Box(
        modifier
            .background(if (recording) RecRed else PadPanel)
            .border(1.dp, if (recording) RecRed else Line)
            .clickable { onClick() },
        contentAlignment = Alignment.Center,
    ) {
        Canvas(Modifier.width(11.dp).height(11.dp)) {
            drawCircle(if (recording) Base else RecRed)
        }
    }
}

@Composable
private fun JogColumn(
    modifier: Modifier,
    snap: UiSnap,
    fine: Boolean,
    onDetent: (Int, Float) -> Unit,
    onTap: () -> Unit,
    onHold: () -> Unit,
    onFine: () -> Unit,
    onView: () -> Unit,
) {
    Column(modifier, horizontalAlignment = Alignment.CenterHorizontally) {
        JogDial(
            modifier = Modifier.fillMaxWidth().weight(1f),
            row = snap.row,
            fine = fine,
            onDetent = onDetent,
            onTap = onTap,
            onHold = onHold,
        )
        Spacer(Modifier.height(4.dp))
        Row(
            Modifier.fillMaxWidth(),
            horizontalArrangement = Arrangement.spacedBy(4.dp),
        ) {
            PanelButton(
                "FINE",
                active = fine,
                modifier = Modifier.weight(1f).height(28.dp),
            ) { onFine() }
            PanelButton(
                "VIEW",
                active = snap.gridView && pageHasGrid(snap.page),
                modifier = Modifier.weight(1f).height(28.dp),
            ) { if (pageHasGrid(snap.page)) onView() }
        }
    }
}

@Composable
private fun DisplayBox(
    native: Native,
    fine: Boolean,
    gridView: Boolean,
    modifier: Modifier,
) {
    BoxWithConstraints(modifier, contentAlignment = Alignment.Center) {
        val density = LocalDensity.current
        val pad = 5.dp
        val padPx = with(density) { pad.toPx() }
        val maxW = with(density) { maxWidth.toPx() } - padPx * 2
        val maxH = with(density) { maxHeight.toPx() } - padPx * 2
        val scale = floor(min(maxW / 128f, maxH / 64f)).toInt().coerceAtLeast(1)
        val w = with(density) { (128 * scale).toDp() }
        val h = with(density) { (64 * scale).toDp() }

        Box(
            Modifier
                .background(Panel)
                .border(1.dp, Line)
                .padding(pad)
        ) {
            DeviceScreen(native, fine, gridView, Modifier.width(w).height(h))
        }
    }
}

@Composable
private fun DeviceScreen(
    native: Native,
    fine: Boolean,
    gridView: Boolean,
    modifier: Modifier,
) {
    val bitmap = remember { Bitmap.createBitmap(128, 64, Bitmap.Config.ARGB_8888) }
    val image = remember(bitmap) { bitmap.asImageBitmap() }
    var frame by remember { mutableIntStateOf(0) }

    LaunchedEffect(native) {
        while (true) {
            withFrameNanos { }
            native.draw(bitmap)
            frame++
        }
    }

    Canvas(
        modifier
            .border(1.dp, Line)
            .pointerInput(native, fine, gridView) {
                val threshold = 4.dp.toPx()
                awaitEachGesture {
                    val down = awaitFirstDown(requireUnconsumed = false)
                    val lx = (down.position.x / size.width * 128f)
                        .toInt().coerceIn(0, 127)
                    val ly = (down.position.y / size.height * 64f)
                        .toInt().coerceIn(0, 63)
                    val rel = lx - 1
                    val slot = if (gridView && rel in 0 until 124 &&
                                   rel % 31 < 30) {
                        when (ly) {
                            in 29..37 -> rel / 31
                            in 38..55 -> 4 + rel / 31
                            else -> -1
                        }
                    } else {
                        -1
                    }
                    var dragged = false
                    var sent = 0
                    var lastTime = down.uptimeMillis
                    while (true) {
                        val event = awaitPointerEvent()
                        val change = event.changes.firstOrNull { it.id == down.id }
                            ?: break
                        if (!change.pressed) break
                        if (slot >= 0) {
                            val dy = change.position.y - down.position.y
                            if (dragged || kotlin.math.abs(dy) > threshold) {
                                dragged = true
                                val clicks = (dy / threshold).toInt()
                                val delta = clicks - sent
                                if (delta != 0) {
                                    sent = clicks
                                    val now = change.uptimeMillis
                                    val dt = (now - lastTime).coerceAtLeast(1L)
                                    lastTime = now
                                    val speed = 1000f / dt *
                                        kotlin.math.abs(delta)
                                    native.jogCell(slot, -delta, speed, fine)
                                }
                                change.consume()
                            }
                        }
                    }
                    if (!dragged && slot >= 0 &&
                        SystemClock.uptimeMillis() - down.uptimeMillis > 500L
                    ) {
                        native.resetCell(slot)
                    } else if (!dragged) {
                        native.touch(lx, ly)
                    }
                }
            }
    ) {
        if (frame >= 0) {
            drawImage(
                image = image,
                dstOffset = IntOffset.Zero,
                dstSize = IntSize(size.width.roundToInt(), size.height.roundToInt()),
                filterQuality = FilterQuality.None,
            )
        }
    }
}

@Composable
private fun StepRow(
    snap: UiSnap,
    lockStep: Int,
    onToggleLock: (Int) -> Unit,
    onToggle: (Int) -> Unit,
    onPage: (Int) -> Unit,
    modifier: Modifier,
) {
    val view = LocalView.current
    val toggleLock by rememberUpdatedState(onToggleLock)
    val toggle by rememberUpdatedState(onToggle)
    val page by rememberUpdatedState(snap.stepPage)
    val led = if (colourfulPanel()) trackHue(snap.track) else Ink
    val playheadColor = if (colourfulPanel()) led else Accent

    Row(modifier, horizontalArrangement = Arrangement.spacedBy(3.dp)) {
        StepPageButton(forward = false, Modifier.width(20.dp).fillMaxHeight()) {
            onPage(page - 1)
        }
        for (i in 0 until 16) {
            val absolute = snap.stepPage * 16 + i
            val on = (snap.mask shr i) and 1 == 1
            val head = snap.playhead == absolute
            val locked = (snap.lockedSteps shr i) and 1 == 1
            val held = lockStep == absolute
            val selected = snap.selectedStep == absolute

            Box(
                Modifier
                    .weight(1f)
                    .fillMaxHeight()
                    .background(PadPanel)
                    .border(
                        if (held || head || selected) 2.dp else 1.dp,
                        if (held) Ink
                        else if (head) playheadColor
                        else if (selected) Accent
                        else Line,
                    )
                    // The page is part of the key so a tap after paging
                    // cannot reuse the previous page's absolute step.
                    .pointerInput(i, absolute) {
                        detectTapGestures(
                            onLongPress = {
                                view.performHapticFeedback(
                                    HapticFeedbackConstants.LONG_PRESS
                                )
                                toggleLock(absolute)
                            },
                            onTap = { toggle(absolute) },
                        )
                    }
            ) {
                if (on) {
                    Box(
                        Modifier
                            .align(Alignment.BottomCenter)
                            .padding(horizontal = 4.dp, vertical = 4.dp)
                            .fillMaxWidth()
                            .height(3.dp)
                            .background(led)
                    )
                }
                if ((snap.chordSteps shr i) and 1 == 1) {
                    Box(
                        Modifier
                            .align(Alignment.BottomCenter)
                            .padding(horizontal = 9.dp, vertical = 9.dp)
                            .fillMaxWidth()
                            .height(2.dp)
                            .background(led)
                    )
                }
                if (locked) {
                    Box(
                        Modifier
                            .align(Alignment.TopEnd)
                            .padding(top = 4.dp, end = 4.dp)
                            .width(4.dp)
                            .height(4.dp)
                            .background(LockGold)
                    )
                }
                if (i % 4 == 0) {
                    Text(
                        text = "${absolute + 1}",
                        color = if (on) Ink else Dim,
                        fontSize = 8.sp,
                        fontFamily = FontFamily.SansSerif,
                        modifier = Modifier
                            .align(Alignment.TopStart)
                            .padding(start = 4.dp, top = 3.dp),
                    )
                }
            }
        }
        StepPageButton(forward = true, Modifier.width(20.dp).fillMaxHeight()) {
            onPage(page + 1)
        }
    }
}

@Composable
private fun StepPageButton(forward: Boolean, modifier: Modifier, onClick: () -> Unit) {
    Box(
        modifier
            .background(PadPanel)
            .border(1.dp, Line)
            .clickable { onClick() },
        contentAlignment = Alignment.Center,
    ) {
        Canvas(Modifier.width(6.dp).height(9.dp)) {
            val path = Path().apply {
                if (forward) {
                    moveTo(0f, 0f)
                    lineTo(size.width, size.height / 2f)
                    lineTo(0f, size.height)
                } else {
                    moveTo(size.width, 0f)
                    lineTo(0f, size.height / 2f)
                    lineTo(size.width, size.height)
                }
                close()
            }
            drawPath(path, Ink)
        }
    }
}

@Composable
private fun KeyboardRow(native: Native, snap: UiSnap, modifier: Modifier) {
    var octave by remember { mutableIntStateOf(3) }
    var pressedNotes by remember { mutableStateOf(emptySet<Int>()) }
    val heldTracks = remember { mutableMapOf<Int, Int>() }

    fun noteOn(track: Int, note: Int, velocity: Int) {
        heldTracks[note] = track
        pressedNotes = pressedNotes + note
        native.noteOn(track, note, velocity)
    }

    fun noteOff(track: Int, note: Int) {
        heldTracks.remove(note)
        pressedNotes = pressedNotes - note
        native.noteOff(track, note)
    }

    fun releaseHeld() {
        for ((note, track) in heldTracks) native.noteOff(track, note)
        heldTracks.clear()
        pressedNotes = emptySet()
    }

    Row(modifier, horizontalArrangement = Arrangement.spacedBy(4.dp)) {
        OctaveButton("\u2212", Modifier.width(48.dp).fillMaxHeight()) {
            if (octave > 0) {
                releaseHeld()
                octave--
            }
        }
        OctaveButton("+", Modifier.width(48.dp).fillMaxHeight()) {
            if (octave < 7) {
                releaseHeld()
                octave++
            }
        }
        Keyboard(
            modifier = Modifier.weight(1f).fillMaxHeight(),
            octave = octave,
            track = snap.track,
            pressedNotes = pressedNotes,
            onNoteOn = ::noteOn,
            onNoteOff = ::noteOff,
        )
    }
}

@Composable
private fun VolumeSlider(
    value: Float,
    onChange: (Float) -> Unit,
    modifier: Modifier,
) {
    Box(
        modifier
            .background(PadPanel)
            .border(1.dp, Line)
            .pointerInput(Unit) {
                awaitEachGesture {
                    val down = awaitFirstDown(requireUnconsumed = false)
                    fun set(y: Float) {
                        onChange((1f - y / size.height).coerceIn(0f, 1f))
                    }
                    set(down.position.y)
                    while (true) {
                        val event = awaitPointerEvent()
                        val change = event.changes.firstOrNull { it.id == down.id }
                            ?: break
                        if (!change.pressed) break
                        set(change.position.y)
                        change.consume()
                    }
                }
            },
        contentAlignment = Alignment.TopCenter,
    ) {
        Text(
            text = "VOL",
            color = Dim,
            fontSize = 6.sp,
            fontFamily = FontFamily.SansSerif,
            letterSpacing = 0.4.sp,
            modifier = Modifier.padding(top = 2.dp),
        )
        Canvas(Modifier.fillMaxSize().padding(top = 14.dp, bottom = 5.dp)) {
            val cx = size.width / 2f
            val top = 2.dp.toPx()
            val bottom = size.height - 2.dp.toPx()
            val h = (bottom - top).coerceAtLeast(1f)
            drawLine(Line, Offset(cx, top), Offset(cx, bottom), 3.dp.toPx())
            drawLine(
                Ink,
                Offset(cx, top),
                Offset(cx, top + (1f - value) * h),
                3.dp.toPx(),
            )
            for (i in 0..4) {
                val ty = top + h * (1f - i / 4f)
                drawLine(
                    Dim,
                    Offset(cx - 6.dp.toPx(), ty),
                    Offset(cx - 3.dp.toPx(), ty),
                    1.dp.toPx(),
                )
                drawLine(
                    Dim,
                    Offset(cx + 3.dp.toPx(), ty),
                    Offset(cx + 6.dp.toPx(), ty),
                    1.dp.toPx(),
                )
            }
            val thumbY = top + (1f - value) * h
            drawRoundRect(
                color = Ink,
                topLeft = Offset(cx - 6.dp.toPx(), thumbY - 3.dp.toPx()),
                size = Size(12.dp.toPx(), 6.dp.toPx()),
                cornerRadius = CornerRadius(1.dp.toPx()),
            )
        }
    }
}

@Composable
private fun OctaveButton(symbol: String, modifier: Modifier, onClick: () -> Unit) {
    Box(
        modifier
            .background(PadPanel)
            .border(1.dp, Line)
            .clickable { onClick() },
        contentAlignment = Alignment.Center,
    ) {
        Column(horizontalAlignment = Alignment.CenterHorizontally) {
            Text(
                text = "OCT",
                color = Dim,
                fontSize = 7.sp,
                fontFamily = FontFamily.SansSerif,
                letterSpacing = 0.6.sp,
            )
            Text(
                text = symbol,
                color = Ink,
                fontSize = 18.sp,
                fontFamily = FontFamily.SansSerif,
                fontWeight = FontWeight.Light,
            )
        }
    }
}

@Composable
private fun Keyboard(
    modifier: Modifier,
    octave: Int,
    track: Int,
    pressedNotes: Set<Int>,
    onNoteOn: (Int, Int, Int) -> Unit,
    onNoteOff: (Int, Int) -> Unit,
) {
    val base = 12 * (octave + 1)
    val labelPaint = remember {
        Paint().apply {
            isAntiAlias = true
            textAlign = Paint.Align.CENTER
            typeface = Typeface.create("sans-serif-condensed", Typeface.NORMAL)
        }
    }
    val noteOn by rememberUpdatedState(onNoteOn)
    val noteOff by rememberUpdatedState(onNoteOff)

    Canvas(
        modifier
            .border(1.dp, Line)
            .pointerInput(octave, track) {
                awaitEachGesture {
                    val notes = mutableMapOf<androidx.compose.ui.input.pointer.PointerId, Int>()
                    try {
                        while (true) {
                            val event = awaitPointerEvent()
                            var any = false
                            for (change in event.changes) {
                                any = any || change.pressed
                                val old = notes[change.id]
                                if (change.pressed) {
                                    val next = noteAt(
                                        change.position.x, change.position.y,
                                        size.width.toFloat(), size.height.toFloat(),
                                        base,
                                    )
                                    if (next != old) {
                                        if (old != null) noteOff(track, old)
                                        if (next >= 0) {
                                            notes[change.id] = next
                                            noteOn(track, next, velocityAt(
                                                change.position.y,
                                                size.height.toFloat(),
                                            ))
                                        } else {
                                            notes.remove(change.id)
                                        }
                                    }
                                    change.consume()
                                } else if (old != null) {
                                    notes.remove(change.id)
                                    noteOff(track, old)
                                    change.consume()
                                }
                            }
                            if (!any) break
                        }
                    } finally {
                        for (note in notes.values) noteOff(track, note)
                    }
                }
            }
    ) {
        val whites = whiteOffsets.size
        val ww = size.width / whites
        val gap = 1.dp.toPx()

        for (i in 0 until whites) {
            val x = i * ww
            val note = base + whiteOffsets[i]
            val fill = if (note in pressedNotes) Accent else KeyWhite
            drawRect(
                color = fill,
                topLeft = Offset(x + gap / 2f, 0f),
                size = Size(ww - gap, size.height),
            )
        }

        for (i in blackAfterWhite) {
            val bw = ww * 0.62f
            val bh = size.height * 0.62f
            val bx = (i + 1) * ww - bw / 2f
            val note = base + whiteOffsets[i] + 1
            val fill = if (note in pressedNotes) Accent else KeyBlack
            drawRect(fill, Offset(bx, 0f), Size(bw, bh))
            drawRect(
                color = KeyEdge,
                topLeft = Offset(bx, 0f),
                size = Size(bw, bh),
                style = Stroke(1.dp.toPx()),
            )
        }

        labelPaint.textSize = 8.sp.toPx()
        labelPaint.color = 0xFF4A4A4A.toInt()
        drawIntoCanvas { canvas ->
            for (i in 0 until whites step 7) {
                val label = whiteNotes[i] + (octave + i / 7)
                val cx = i * ww + ww / 2f
                canvas.nativeCanvas.drawText(
                    label, cx, size.height - 5.dp.toPx(), labelPaint,
                )
            }
        }
    }
}

private fun noteAt(x: Float, y: Float, w: Float, h: Float, base: Int): Int {
    if (w <= 0f || h <= 0f) return -1
    val whites = whiteOffsets.size
    val ww = w / whites
    val blackH = h * 0.62f

    if (y < blackH) {
        for (i in blackAfterWhite) {
            val bw = ww * 0.62f
            val bx = (i + 1) * ww - bw / 2f
            if (x >= bx && x < bx + bw) return base + whiteOffsets[i] + 1
        }
    }

    val index = (x / ww).toInt().coerceIn(0, whites - 1)
    return base + whiteOffsets[index]
}

private fun velocityAt(y: Float, h: Float): Int {
    if (h <= 0f) return 100
    val v = 0.35f + 0.65f * (y / h).coerceIn(0f, 1f)
    return (v * 127f).roundToInt().coerceIn(1, 127)
}

@Composable
private fun PanelButton(
    label: String,
    active: Boolean,
    modifier: Modifier,
    onClick: () -> Unit,
) {
    Box(
        modifier
            .background(if (active) Ink else PadPanel)
            .border(1.dp, if (active) Accent else Line)
            .clickable { onClick() },
        contentAlignment = Alignment.Center,
    ) {
        Text(
            text = label,
            color = if (active) Base else Dim,
            fontSize = 9.sp,
            fontFamily = FontFamily.SansSerif,
            fontWeight = FontWeight.Medium,
            letterSpacing = 1.2.sp,
        )
    }
}


private fun importSample(
    context: Context,
    native: Native,
    uri: Uri,
): String {
    val resolver = context.contentResolver
    var display = "sample.wav"
    try {
        resolver.query(uri, arrayOf(OpenableColumns.DISPLAY_NAME), null, null, null)?.use { c ->
            if (c.moveToFirst()) c.getString(0)?.let { display = it }
        }
    } catch (_: Exception) {
    }

    val safe = display.replace(Regex("[^A-Za-z0-9._-]"), "_").take(64)
        .ifBlank { "sample.wav" }
    val dir = File(context.filesDir, "samples").apply { mkdirs() }
    val out = File(dir, safe)

    try {
        resolver.openInputStream(uri)?.use { input ->
            out.outputStream().use { output -> input.copyTo(output) }
        } ?: return "!cannot open file"
    } catch (e: Exception) {
        return "!" + (e.message ?: "copy failed")
    }

    val result = native.loadSample(out.absolutePath)
    if (result.startsWith("!")) {
        out.delete()
        return result
    }
    return result
}
