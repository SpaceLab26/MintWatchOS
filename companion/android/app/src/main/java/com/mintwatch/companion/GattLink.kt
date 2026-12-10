package com.mintwatch.companion

import android.annotation.SuppressLint
import android.bluetooth.BluetoothDevice
import android.bluetooth.BluetoothGatt
import android.bluetooth.BluetoothGattCallback
import android.bluetooth.BluetoothGattCharacteristic
import android.bluetooth.BluetoothProfile
import android.content.Context
import android.os.Build
import kotlinx.coroutines.channels.Channel
import kotlinx.coroutines.withTimeoutOrNull
import java.io.IOException
import java.util.UUID

/** Turns Android's callback-based GATT API into simple suspend calls. */
@SuppressLint("MissingPermission")
class GattLink(private val ctx: Context, private val device: BluetoothDevice) {

    sealed class Ev {
        data class Conn(val status: Int, val state: Int) : Ev()
        data class Mtu(val mtu: Int, val status: Int) : Ev()
        data class Discovered(val status: Int) : Ev()
        data class Wrote(val status: Int) : Ev()
        class Read(val value: ByteArray, val status: Int) : Ev()
    }

    private val events = Channel<Ev>(Channel.UNLIMITED)
    private var gatt: BluetoothGatt? = null

    private val callback = object : BluetoothGattCallback() {
        override fun onConnectionStateChange(g: BluetoothGatt, status: Int, newState: Int) {
            events.trySend(Ev.Conn(status, newState))
        }
        override fun onMtuChanged(g: BluetoothGatt, mtu: Int, status: Int) {
            events.trySend(Ev.Mtu(mtu, status))
        }
        override fun onServicesDiscovered(g: BluetoothGatt, status: Int) {
            events.trySend(Ev.Discovered(status))
        }
        override fun onCharacteristicWrite(g: BluetoothGatt, c: BluetoothGattCharacteristic, status: Int) {
            events.trySend(Ev.Wrote(status))
        }
        // Android 13+
        override fun onCharacteristicRead(g: BluetoothGatt, c: BluetoothGattCharacteristic, value: ByteArray, status: Int) {
            events.trySend(Ev.Read(value, status))
        }
        // Android 12 and older
        @Deprecated("Deprecated in Java")
        @Suppress("DEPRECATION")
        override fun onCharacteristicRead(g: BluetoothGatt, c: BluetoothGattCharacteristic, status: Int) {
            if (Build.VERSION.SDK_INT < 33) events.trySend(Ev.Read(c.value ?: ByteArray(0), status))
        }
    }

    private suspend inline fun <reified T : Ev> await(): T {
        while (true) {
            val e = events.receive()
            if (e is Ev.Conn && e.state == BluetoothProfile.STATE_DISCONNECTED) throw IOException("watch disconnected")
            if (e is T) return e
        }
    }

    suspend fun connect() {
        gatt = device.connectGatt(ctx, false, callback, BluetoothDevice.TRANSPORT_LE)
            ?: throw IOException("connectGatt failed")
        await<Ev.Conn>()
    }

    /** Ask for a big MTU so each JSON command fits in one packet. Not fatal if refused. */
    suspend fun requestMtu(mtu: Int) {
        val g = gatt ?: return
        if (g.requestMtu(mtu)) withTimeoutOrNull(3000) { await<Ev.Mtu>() }
    }

    suspend fun discover() {
        val g = gatt ?: throw IOException("not connected")
        if (!g.discoverServices()) throw IOException("discoverServices failed")
        if (await<Ev.Discovered>().status != BluetoothGatt.GATT_SUCCESS) throw IOException("service discovery failed")
    }

    fun has(service: UUID, chr: UUID): Boolean = gatt?.getService(service)?.getCharacteristic(chr) != null

    @Suppress("DEPRECATION")
    suspend fun write(service: UUID, chr: UUID, data: ByteArray) {
        val g = gatt ?: throw IOException("not connected")
        val c = g.getService(service)?.getCharacteristic(chr) ?: throw IOException("watch service not found")
        val type = BluetoothGattCharacteristic.WRITE_TYPE_DEFAULT  // with response; long writes handled by Android
        val started = if (Build.VERSION.SDK_INT >= 33) {
            g.writeCharacteristic(c, data, type) == BluetoothGatt.GATT_SUCCESS
        } else {
            c.writeType = type
            c.value = data
            g.writeCharacteristic(c)
        }
        if (!started) throw IOException("write could not start")
        if (await<Ev.Wrote>().status != BluetoothGatt.GATT_SUCCESS) throw IOException("write rejected")
    }

    suspend fun read(service: UUID, chr: UUID): ByteArray? {
        val g = gatt ?: return null
        val c = g.getService(service)?.getCharacteristic(chr) ?: return null
        if (!g.readCharacteristic(c)) return null
        val r = await<Ev.Read>()
        return if (r.status == BluetoothGatt.GATT_SUCCESS) r.value else null
    }

    fun close() {
        gatt?.let {
            it.disconnect()
            it.close()
        }
        gatt = null
        events.close()
    }
}
