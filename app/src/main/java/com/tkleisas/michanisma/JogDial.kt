package com.tkleisas.michanisma

import android.os.SystemClock
import android.view.HapticFeedbackConstants
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.gestures.awaitEachGesture
import androidx.compose.foundation.gestures.awaitFirstDown
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableFloatStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberUpdatedState
import androidx.compose.runtime.setValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.StrokeCap
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.platform.LocalView
import androidx.compose.ui.unit.dp
import kotlin.math.PI
import kotlin.math.abs
import kotlin.math.atan2
import kotlin.math.cos
import kotlin.math.min
import kotlin.math.sin

private const val TICKS_PER_REV = 24
private const val ROW_COUNT = 8

/**
 * The data encoder. Rotation sets the selected parameter; tap steps to the
 * next parameter; hold resets it. Velocity is forwarded to the engine so
 * fast spins accelerate and slow turns resolve single display units.
 *
 * The six dots track the selected row within the current parameter page,
 * the same way the LED ring does on hardware.
 */
@Composable
fun JogDial(
    modifier: Modifier = Modifier,
    row: Int,
    fine: Boolean,
    onDetent: (detents: Int, speed: Float) -> Unit,
    onTap: () -> Unit,
    onHold: () -> Unit,
) {
    var rotation by remember { mutableFloatStateOf(0f) }
    var active by remember { mutableStateOf(false) }
    val view = LocalView.current
    val detent = (2.0 * PI / TICKS_PER_REV).toFloat()
    val detentCb by rememberUpdatedState(onDetent)
    val tapCb by rememberUpdatedState(onTap)
    val holdCb by rememberUpdatedState(onHold)

    Canvas(
        modifier.pointerInput(Unit) {
            awaitEachGesture {
                val down = awaitFirstDown(requireUnconsumed = false)
                val center = Offset(size.width / 2f, size.height / 2f)
                var last = atan2(
                    down.position.y - center.y,
                    down.position.x - center.x,
                )
                var accumulated = 0f
                var totalTurn = 0f
                var lastDetentAt = down.uptimeMillis

                active = true
                try {
                    while (true) {
                        val event = awaitPointerEvent()
                        val change = event.changes.firstOrNull { it.id == down.id } ?: break
                        if (!change.pressed) break

                        val angle = atan2(
                            change.position.y - center.y,
                            change.position.x - center.x,
                        )
                        var delta = angle - last
                        if (delta > PI.toFloat()) delta -= (2 * PI).toFloat()
                        if (delta < -PI.toFloat()) delta += (2 * PI).toFloat()
                        last = angle

                        accumulated += delta
                        totalTurn += abs(delta)
                        rotation += delta

                        val clicks = (accumulated / detent).toInt()
                        if (clicks != 0) {
                            accumulated -= clicks * detent
                            val now = change.uptimeMillis
                            val dt = (now - lastDetentAt).coerceAtLeast(1L)
                            lastDetentAt = now
                            val speed = 1000f / dt * abs(clicks)
                            detentCb(clicks, speed)
                            view.performHapticFeedback(HapticFeedbackConstants.CLOCK_TICK)
                        }
                        change.consume()
                    }
                } finally {
                    active = false
                    if (totalTurn < 0.03f) {
                        val held = SystemClock.uptimeMillis() - down.uptimeMillis
                        if (held > 500L) holdCb() else tapCb()
                    }
                }
            }
        }
    ) {
        val c = Offset(size.width / 2f, size.height / 2f)
        val r = min(size.width, size.height) / 2f - 2.dp.toPx()
        val hair = 1.dp.toPx()

        // Body: a machined disc, not a wireframe.
        drawCircle(Knob, r, c)
        drawCircle(KnobEdge, r * 0.995f, c, style = Stroke(3.dp.toPx()))
        drawCircle(
            if (active) Accent else Line,
            r,
            c,
            style = Stroke(1.5.dp.toPx()),
        )

        // 24 detent marks, longer every quarter turn.
        for (i in 0 until TICKS_PER_REV) {
            val a = (i.toFloat() / TICKS_PER_REV) * (2 * PI).toFloat() +
                rotation - (PI / 2).toFloat()
            val major = i % 6 == 0
            val inner = if (major) r * 0.80f else r * 0.87f
            drawLine(
                color = if (major) Accent.copy(alpha = 0.75f) else Line,
                start = Offset(c.x + cos(a) * inner, c.y + sin(a) * inner),
                end = Offset(c.x + cos(a) * r * 0.95f, c.y + sin(a) * r * 0.95f),
                strokeWidth = if (major) 2.dp.toPx() else hair,
                cap = StrokeCap.Butt,
            )
        }

        // Row indicator: six dots along the bottom arc.
        for (i in 0 until ROW_COUNT) {
            val a = (PI * (0.22 + 0.56 * i / (ROW_COUNT - 1))).toFloat()
            val lit = i == row
            drawCircle(
                color = if (lit) Accent else KnobLine,
                radius = if (lit) 2.5.dp.toPx() else 1.5.dp.toPx(),
                center = Offset(
                    c.x + cos(a) * r * 0.60f,
                    c.y + sin(a) * r * 0.60f,
                ),
            )
        }

        // Hub and notch.
        drawCircle(KnobHub, r * 0.48f, c)
        drawCircle(
            if (fine) Accent else Line,
            r * 0.48f,
            c,
            style = Stroke(if (fine) 2.dp.toPx() else hair),
        )
        val n = rotation - (PI / 2).toFloat()
        drawLine(
            color = Accent,
            start = Offset(c.x + cos(n) * r * 0.14f, c.y + sin(n) * r * 0.14f),
            end = Offset(c.x + cos(n) * r * 0.44f, c.y + sin(n) * r * 0.44f),
            strokeWidth = 2.dp.toPx(),
            cap = StrokeCap.Round,
        )
        drawCircle(if (active) Accent else Dim, 2.dp.toPx(), c)
    }
}
