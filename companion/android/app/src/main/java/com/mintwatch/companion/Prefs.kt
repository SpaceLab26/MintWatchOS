package com.mintwatch.companion

import android.content.Context
import java.util.Locale

/** Small wrapper around SharedPreferences for everything the app remembers. */
class Prefs(ctx: Context) {
    private val sp = ctx.getSharedPreferences("mint", Context.MODE_PRIVATE)

    var address: String?
        get() = sp.getString("address", null)
        set(v) = sp.edit().putString("address", v).apply()

    var watchName: String?
        get() = sp.getString("name", null)
        set(v) = sp.edit().putString("name", v).apply()

    var city: String?
        get() = sp.getString("city", null)
        set(v) = sp.edit().putString("city", v).apply()

    var lat: Double
        get() = java.lang.Double.longBitsToDouble(sp.getLong("lat", java.lang.Double.doubleToRawLongBits(Double.NaN)))
        set(v) = sp.edit().putLong("lat", java.lang.Double.doubleToRawLongBits(v)).apply()

    var lon: Double
        get() = java.lang.Double.longBitsToDouble(sp.getLong("lon", java.lang.Double.doubleToRawLongBits(Double.NaN)))
        set(v) = sp.edit().putLong("lon", java.lang.Double.doubleToRawLongBits(v)).apply()

    val hasLocation: Boolean get() = !lat.isNaN() && !lon.isNaN()

    var useFahrenheit: Boolean
        get() = sp.getBoolean("unitF", Locale.getDefault().country in setOf("US", "LR", "MM", "BS", "KY", "PW"))
        set(v) = sp.edit().putBoolean("unitF", v).apply()

    var lastSync: Long
        get() = sp.getLong("lastSync", 0L)
        set(v) = sp.edit().putLong("lastSync", v).apply()

    var lastResult: String?
        get() = sp.getString("lastResult", null)
        set(v) = sp.edit().putString("lastResult", v).apply()

    var battery: Int
        get() = sp.getInt("battery", -1)
        set(v) = sp.edit().putInt("battery", v).apply()

    var weatherLine: String?
        get() = sp.getString("weatherLine", null)
        set(v) = sp.edit().putString("weatherLine", v).apply()
}
