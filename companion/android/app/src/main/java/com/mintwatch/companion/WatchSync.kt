package com.mintwatch.companion

import android.Manifest
import android.bluetooth.BluetoothManager
import android.content.Context
import android.content.pm.PackageManager
import android.os.Build
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.withContext
import kotlinx.coroutines.withTimeout
import java.util.TimeZone
import java.util.UUID

/** One sync session: connect, send time (+ weather / find), read battery, disconnect. */
object WatchSync {
    val SERVICE: UUID = UUID.fromString("4d494e54-0001-4a8b-9c3e-574154434831")
    val RX: UUID = UUID.fromString("4d494e54-0002-4a8b-9c3e-574154434831")
    private val BATTERY_SERVICE: UUID = UUID.fromString("0000180f-0000-1000-8000-00805f9b34fb")
    private val BATTERY_LEVEL: UUID = UUID.fromString("00002a19-0000-1000-8000-00805f9b34fb")

    data class SyncResult(val ok: Boolean, val message: String)

    fun hasBluetoothPermission(ctx: Context): Boolean =
        Build.VERSION.SDK_INT < 31 ||
            ctx.checkSelfPermission(Manifest.permission.BLUETOOTH_CONNECT) == PackageManager.PERMISSION_GRANTED

    suspend fun sync(ctx: Context, find: Boolean = false): SyncResult = withContext(Dispatchers.IO) {
        val prefs = Prefs(ctx)
        val address = prefs.address ?: return@withContext SyncResult(false, "No watch paired yet")
        if (!hasBluetoothPermission(ctx)) return@withContext SyncResult(false, "Bluetooth permission needed")
        val adapter = ctx.getSystemService(BluetoothManager::class.java)?.adapter
            ?: return@withContext SyncResult(false, "This phone has no Bluetooth")
        if (!adapter.isEnabled) return@withContext SyncResult(false, "Bluetooth is off")

        // Fetch weather before connecting so the radio link stays short
        val now = System.currentTimeMillis()
        val tz = TimeZone.getDefault().getOffset(now) / 1000
        val commands = mutableListOf("""{"t":${now / 1000},"tz":$tz}""")
        var weatherNote = ""
        if (prefs.hasLocation) {
            try {
                val (payload, s) = Weather.fetch(prefs.lat, prefs.lon, prefs.city ?: "Here", prefs.useFahrenheit)
                commands += payload
                prefs.weatherLine = "${s.city}  ${s.temp}°${s.unit}   H ${s.high}°  L ${s.low}°"
            } catch (e: Exception) {
                weatherNote = " (weather unavailable: ${e.message})"
            }
        } else {
            weatherNote = " (set a weather location)"
        }
        if (find) commands += """{"find":1}"""

        val link = GattLink(ctx, adapter.getRemoteDevice(address))
        val result = try {
            withTimeout(30_000) {
                link.connect()
                link.requestMtu(517)
                link.discover()
                for (c in commands) link.write(SERVICE, RX, c.toByteArray(Charsets.UTF_8))
                link.read(BATTERY_SERVICE, BATTERY_LEVEL)?.firstOrNull()?.let { prefs.battery = it.toInt() and 0xFF }
            }
            prefs.lastSync = System.currentTimeMillis()
            SyncResult(true, (if (find) "Beeped the watch" else "Synced") + weatherNote)
        } catch (e: Exception) {
            SyncResult(false, "Watch not reachable (${e.message ?: "timeout"})")
        } finally {
            link.close()
        }
        prefs.lastResult = result.message
        result
    }
}
