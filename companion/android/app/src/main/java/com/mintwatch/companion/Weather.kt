package com.mintwatch.companion

import org.json.JSONArray
import org.json.JSONObject
import java.net.HttpURLConnection
import java.net.URL
import java.net.URLEncoder
import kotlin.math.roundToInt

/** Open-Meteo (free, no API key). All calls block: run them on Dispatchers.IO. */
object Weather {
    data class Place(val name: String, val lat: Double, val lon: Double)
    data class Summary(val city: String, val temp: Int, val high: Int, val low: Int, val unit: String)

    private fun get(url: String): JSONObject {
        val c = URL(url).openConnection() as HttpURLConnection
        c.connectTimeout = 10_000
        c.readTimeout = 10_000
        try {
            if (c.responseCode != 200) throw java.io.IOException("HTTP ${c.responseCode}")
            return JSONObject(c.inputStream.bufferedReader().use { it.readText() })
        } finally {
            c.disconnect()
        }
    }

    fun geocode(name: String): Place? {
        val q = URLEncoder.encode(name, "UTF-8")
        val r = get("https://geocoding-api.open-meteo.com/v1/search?count=1&name=$q").optJSONArray("results")
            ?: return null
        if (r.length() == 0) return null
        val p = r.getJSONObject(0)
        return Place(p.getString("name"), p.getDouble("latitude"), p.getDouble("longitude"))
    }

    /** Returns the watch command {"w":{...}} and a summary for the UI. */
    fun fetch(lat: Double, lon: Double, city: String, fahrenheit: Boolean): Pair<String, Summary> {
        val units = if (fahrenheit) "&temperature_unit=fahrenheit&wind_speed_unit=mph" else "&wind_speed_unit=kmh"
        val d = get(
            "https://api.open-meteo.com/v1/forecast?latitude=$lat&longitude=$lon" +
                "&current=temperature_2m,relative_humidity_2m,weather_code,wind_speed_10m,is_day" +
                "&daily=weather_code,temperature_2m_max,temperature_2m_min&forecast_days=5&timezone=auto$units"
        )
        val cur = d.getJSONObject("current")
        val day = d.getJSONObject("daily")
        val codes = day.getJSONArray("weather_code")
        val hi = day.getJSONArray("temperature_2m_max")
        val lo = day.getJSONArray("temperature_2m_min")
        val temp = cur.getDouble("temperature_2m").roundToInt()

        val outlook = JSONArray()
        for (i in 1 until minOf(5, codes.length())) {
            outlook.put(JSONArray().put(codes.getInt(i)).put(hi.getDouble(i).roundToInt()).put(lo.getDouble(i).roundToInt()))
        }
        val unit = if (fahrenheit) "F" else "C"
        val w = JSONObject()
            .put("c", city.take(30))
            .put("t", temp)
            .put("h", hi.getDouble(0).roundToInt())
            .put("l", lo.getDouble(0).roundToInt())
            .put("k", cur.getInt("weather_code"))
            .put("d", cur.getInt("is_day"))
            .put("hu", cur.getDouble("relative_humidity_2m").roundToInt())
            .put("ws", cur.getDouble("wind_speed_10m").roundToInt())
            .put("u", unit)
            .put("wu", if (fahrenheit) "mph" else "km/h")
            .put("f", outlook)
        val s = Summary(city, temp, w.getInt("h"), w.getInt("l"), unit)
        return JSONObject().put("w", w).toString() to s
    }
}
