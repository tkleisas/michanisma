package com.tkleisas.michanisma

import android.content.Context
import android.hardware.Sensor
import android.hardware.SensorEvent
import android.hardware.SensorEventListener
import android.hardware.SensorManager

/**
 * Accelerometer and gyroscope become engine modulation sources. Values are
 * normalised to -1..1 and lightly smoothed; no permissions are needed.
 */
class MotionIo(context: Context, private val native: Native) :
    SensorEventListener, AutoCloseable {

    private val manager = context.getSystemService(Context.SENSOR_SERVICE)
        as? SensorManager
    private val accelerometer =
        manager?.getDefaultSensor(Sensor.TYPE_ACCELEROMETER)
    private val gyroscope =
        manager?.getDefaultSensor(Sensor.TYPE_GYROSCOPE)
    private val acc = FloatArray(3)
    private val gyr = FloatArray(3)
    private var running = false

    fun start() {
        if (running) return
        val m = manager ?: return
        accelerometer?.let {
            m.registerListener(this, it, SensorManager.SENSOR_DELAY_GAME)
        }
        gyroscope?.let {
            m.registerListener(this, it, SensorManager.SENSOR_DELAY_GAME)
        }
        running = true
    }

    fun stop() {
        if (!running) return
        manager?.unregisterListener(this)
        running = false
    }

    override fun onSensorChanged(event: SensorEvent) {
        when (event.sensor.type) {
            Sensor.TYPE_ACCELEROMETER -> {
                for (i in 0 until 3) {
                    val target = (event.values[i] / 9.80665f)
                        .coerceIn(-1f, 1f)
                    acc[i] += (target - acc[i]) * 0.20f
                    native.setMotion(1 + i, acc[i])
                }
            }
            Sensor.TYPE_GYROSCOPE -> {
                for (i in 0 until 3) {
                    val target = (event.values[i] / 4.0f)
                        .coerceIn(-1f, 1f)
                    gyr[i] += (target - gyr[i]) * 0.30f
                    native.setMotion(4 + i, gyr[i])
                }
            }
        }
    }

    override fun onAccuracyChanged(sensor: Sensor?, accuracy: Int) = Unit

    override fun close() = stop()
}
