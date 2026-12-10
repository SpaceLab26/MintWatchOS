package com.mintwatch.companion

import android.Manifest
import android.annotation.SuppressLint
import android.app.Activity
import android.bluetooth.BluetoothManager
import android.bluetooth.le.ScanCallback
import android.bluetooth.le.ScanFilter
import android.bluetooth.le.ScanResult
import android.bluetooth.le.ScanSettings
import android.content.pm.PackageManager
import android.graphics.Color
import android.graphics.Typeface
import android.graphics.drawable.GradientDrawable
import android.location.Geocoder
import android.location.Location
import android.location.LocationManager
import android.os.Build
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.os.ParcelUuid
import android.text.format.DateUtils
import android.util.TypedValue
import android.view.Gravity
import android.view.View
import android.view.inputmethod.EditorInfo
import android.widget.Button
import android.widget.EditText
import android.widget.LinearLayout
import android.widget.ScrollView
import android.widget.Switch
import android.widget.TextView
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.cancel
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext
import java.util.Locale

@SuppressLint("MissingPermission", "SetTextI18n", "UseSwitchCompatOrMaterialCode")
class MainActivity : Activity() {
    private val MINT = Color.parseColor("#5FF5B4")
    private val MINT_LIGHT = Color.parseColor("#D2FCEA")
    private val MINT_DIM = Color.parseColor("#5E9C84")
    private val MINT_DARK = Color.parseColor("#123A2C")
    private val SURFACE = Color.parseColor("#0A1F18")

    private val scope = CoroutineScope(SupervisorJob() + Dispatchers.Main)
    private val handler = Handler(Looper.getMainLooper())
    private lateinit var prefs: Prefs

    private lateinit var statusText: TextView
    private lateinit var detailText: TextView
    private lateinit var pairBtn: Button
    private lateinit var syncBtn: Button
    private lateinit var findBtn: Button
    private lateinit var weatherText: TextView
    private lateinit var cityInput: EditText
    private lateinit var unitSwitch: Switch

    private var busy = false
    private var scanning = false
    private var pendingAction: (() -> Unit)? = null

    // ------------------------------------------------------------------ lifecycle

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        prefs = Prefs(this)
        setContentView(buildUi())
        if (prefs.address != null) SyncWorker.schedule(this)
        refresh()
    }

    override fun onResume() {
        super.onResume()
        refresh()
    }

    override fun onDestroy() {
        stopScan()
        scope.cancel()
        super.onDestroy()
    }

    // ------------------------------------------------------------------ permissions

    private fun blePermissions(): Array<String> =
        if (Build.VERSION.SDK_INT >= 31) arrayOf(Manifest.permission.BLUETOOTH_SCAN, Manifest.permission.BLUETOOTH_CONNECT)
        else arrayOf(Manifest.permission.ACCESS_FINE_LOCATION)

    private fun withPermissions(perms: Array<String>, action: () -> Unit) {
        val missing = perms.filter { checkSelfPermission(it) != PackageManager.PERMISSION_GRANTED }
        if (missing.isEmpty()) action() else {
            pendingAction = action
            requestPermissions(missing.toTypedArray(), 1)
        }
    }

    override fun onRequestPermissionsResult(code: Int, perms: Array<out String>, results: IntArray) {
        super.onRequestPermissionsResult(code, perms, results)
        val action = pendingAction
        pendingAction = null
        if (results.isNotEmpty() && results.all { it == PackageManager.PERMISSION_GRANTED }) action?.invoke()
        else setStatus("Permission denied", "MintWatch needs this permission for that action.")
    }

    // ------------------------------------------------------------------ pairing (scan)

    private val scanCallback = object : ScanCallback() {
        override fun onScanResult(callbackType: Int, result: ScanResult) {
            if (!scanning) return
            stopScan()
            val dev = result.device
            prefs.address = dev.address
            prefs.watchName = result.scanRecord?.deviceName ?: dev.name ?: "MintWatch"
            SyncWorker.schedule(this@MainActivity)
            setStatus("Found ${prefs.watchName}", "Syncing…")
            runSync(find = false)
        }

        override fun onScanFailed(errorCode: Int) {
            scanning = false
            setStatus("Scan failed ($errorCode)", "Turn Bluetooth off and on, then try again.")
            refresh()
        }
    }

    private fun startScan() = withPermissions(blePermissions()) {
        val adapter = getSystemService(BluetoothManager::class.java)?.adapter
        if (adapter == null || !adapter.isEnabled) {
            setStatus("Bluetooth is off", "Turn on Bluetooth and try again.")
            return@withPermissions
        }
        val scanner = adapter.bluetoothLeScanner ?: return@withPermissions
        val filter = ScanFilter.Builder().setServiceUuid(ParcelUuid(WatchSync.SERVICE)).build()
        val settings = ScanSettings.Builder().setScanMode(ScanSettings.SCAN_MODE_LOW_LATENCY).build()
        scanning = true
        scanner.startScan(listOf(filter), settings, scanCallback)
        setStatus("Looking for your watch…", "Keep the watch nearby with its screen on.")
        refresh()
        handler.postDelayed({
            if (scanning) {
                stopScan()
                setStatus("No watch found", "Make sure MintOS is running and close to the phone.")
                refresh()
            }
        }, 20_000)
    }

    private fun stopScan() {
        if (!scanning) return
        scanning = false
        try {
            getSystemService(BluetoothManager::class.java)?.adapter?.bluetoothLeScanner?.stopScan(scanCallback)
        } catch (_: Exception) {
        }
    }

    private fun forget() {
        stopScan()
        SyncWorker.cancel(this)
        prefs.address = null
        prefs.watchName = null
        prefs.battery = -1
        prefs.lastSync = 0
        prefs.lastResult = null
        refresh()
    }

    // ------------------------------------------------------------------ sync

    private fun runSync(find: Boolean) = withPermissions(blePermissions()) {
        if (busy) return@withPermissions
        busy = true
        refresh()
        setStatus(if (find) "Beeping watch…" else "Syncing…", "")
        scope.launch {
            val r = WatchSync.sync(applicationContext, find)
            busy = false
            refresh()
            if (!r.ok) setStatus("Sync failed", r.message)
        }
    }

    // ------------------------------------------------------------------ weather location

    private fun setCity() {
        val name = cityInput.text.toString().trim()
        if (name.isEmpty()) return
        weatherText.text = "Looking up $name…"
        scope.launch {
            val place = try {
                withContext(Dispatchers.IO) { Weather.geocode(name) }
            } catch (e: Exception) {
                null
            }
            if (place == null) {
                weatherText.text = "Couldn't find \"$name\""
                return@launch
            }
            saveLocation(place.name, place.lat, place.lon)
        }
    }

    private fun useMyLocation() = withPermissions(arrayOf(Manifest.permission.ACCESS_COARSE_LOCATION)) {
        val lm = getSystemService(LocationManager::class.java)
        val last = listOf(LocationManager.NETWORK_PROVIDER, LocationManager.GPS_PROVIDER, LocationManager.PASSIVE_PROVIDER)
            .mapNotNull { p -> try { lm.getLastKnownLocation(p) } catch (_: Exception) { null } }
            .maxByOrNull { it.time }
        if (last != null) {
            gotLocation(last)
        } else if (Build.VERSION.SDK_INT >= 30) {
            weatherText.text = "Getting location…"
            lm.getCurrentLocation(LocationManager.NETWORK_PROVIDER, null, mainExecutor) { loc ->
                if (loc != null) gotLocation(loc) else weatherText.text = "Location unavailable - type a city instead"
            }
        } else {
            weatherText.text = "Location unavailable - type a city instead"
        }
    }

    @Suppress("DEPRECATION")
    private fun gotLocation(loc: Location) {
        scope.launch {
            val name = withContext(Dispatchers.IO) {
                try {
                    Geocoder(this@MainActivity, Locale.getDefault())
                        .getFromLocation(loc.latitude, loc.longitude, 1)?.firstOrNull()
                        ?.let { it.locality ?: it.subAdminArea ?: it.adminArea }
                } catch (_: Exception) {
                    null
                }
            } ?: "Here"
            saveLocation(name, loc.latitude, loc.longitude)
        }
    }

    private fun saveLocation(name: String, lat: Double, lon: Double) {
        prefs.city = name
        prefs.lat = lat
        prefs.lon = lon
        prefs.weatherLine = null
        cityInput.setText(name)
        refresh()
        if (prefs.address != null) runSync(find = false)
    }

    // ------------------------------------------------------------------ UI

    private fun setStatus(title: String, detail: String) {
        statusText.text = title
        detailText.text = detail
    }

    private fun refresh() {
        if (!::statusText.isInitialized) return
        val paired = prefs.address != null
        if (!busy && !scanning) {
            if (!paired) {
                setStatus("No watch paired", "Tap \"Pair watch\" with your watch nearby.")
            } else {
                val bat = if (prefs.battery >= 0) "  ·  ${prefs.battery}%" else ""
                val last = if (prefs.lastSync > 0)
                    "Last sync " + DateUtils.getRelativeTimeSpanString(prefs.lastSync, System.currentTimeMillis(), DateUtils.MINUTE_IN_MILLIS)
                else "Not synced yet"
                setStatus((prefs.watchName ?: "MintWatch") + bat, last + (prefs.lastResult?.let { "\n$it" } ?: ""))
            }
        }
        pairBtn.text = if (paired) "Forget watch" else if (scanning) "Searching…" else "Pair watch"
        pairBtn.isEnabled = !scanning && !busy
        for (b in listOf(syncBtn, findBtn)) {
            b.isEnabled = paired && !busy && !scanning
            b.alpha = if (b.isEnabled) 1f else 0.4f
        }
        weatherText.text = prefs.weatherLine
            ?: if (prefs.hasLocation) "${prefs.city} - weather appears after the next sync"
            else "Set a city or use your location"
    }

    private fun dp(v: Int) = TypedValue.applyDimension(TypedValue.COMPLEX_UNIT_DIP, v.toFloat(), resources.displayMetrics).toInt()

    private fun text(size: Float, color: Int, light: Boolean = false) = TextView(this).apply {
        textSize = size
        setTextColor(color)
        if (light) typeface = Typeface.create("sans-serif-light", Typeface.NORMAL)
    }

    private fun card() = LinearLayout(this).apply {
        orientation = LinearLayout.VERTICAL
        setPadding(dp(20), dp(18), dp(20), dp(18))
        background = GradientDrawable().apply { setColor(SURFACE); cornerRadius = dp(22).toFloat() }
        layoutParams = LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT)
            .apply { bottomMargin = dp(14) }
    }

    private fun button(label: String, primary: Boolean, onClick: () -> Unit) = Button(this).apply {
        text = label
        isAllCaps = false
        textSize = 16f
        stateListAnimator = null
        setTextColor(if (primary) Color.BLACK else MINT)
        background = GradientDrawable().apply {
            cornerRadius = dp(28).toFloat()
            if (primary) setColor(MINT) else { setColor(Color.TRANSPARENT); setStroke(dp(2), MINT_DARK) }
        }
        setOnClickListener { onClick() }
        layoutParams = LinearLayout.LayoutParams(0, dp(52), 1f).apply { marginEnd = dp(5); marginStart = dp(5) }
    }

    private fun row(vararg views: View) = LinearLayout(this).apply {
        orientation = LinearLayout.HORIZONTAL
        setPadding(0, dp(12), 0, 0)
        views.forEach { addView(it) }
    }

    private fun buildUi(): View {
        val root = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setPadding(dp(20), dp(36), dp(20), dp(24))
        }
        root.addView(text(36f, MINT, light = true).apply { text = "MintWatch" })
        root.addView(text(15f, MINT_DIM).apply {
            text = "Time & weather sync"
            setPadding(0, 0, 0, dp(20))
        })

        // Watch card
        val watch = card()
        statusText = text(19f, MINT_LIGHT)
        detailText = text(14f, MINT_DIM).apply { setPadding(0, dp(4), 0, 0) }
        syncBtn = button("Sync now", true) { runSync(find = false) }
        findBtn = button("Find watch", false) { runSync(find = true) }
        pairBtn = button("Pair watch", false) { if (prefs.address != null) forget() else startScan() }
        watch.addView(statusText)
        watch.addView(detailText)
        watch.addView(row(syncBtn, findBtn))
        watch.addView(row(pairBtn))
        root.addView(watch)

        // Weather card
        val wx = card()
        wx.addView(text(14f, MINT_DIM).apply { text = "Weather location" })
        weatherText = text(17f, MINT_LIGHT).apply { setPadding(0, dp(6), 0, dp(10)) }
        wx.addView(weatherText)
        cityInput = EditText(this).apply {
            hint = "City name"
            setText(prefs.city ?: "")
            setSingleLine()
            imeOptions = EditorInfo.IME_ACTION_DONE
            setTextColor(MINT_LIGHT)
            setHintTextColor(MINT_DIM)
            background = GradientDrawable().apply {
                setColor(Color.BLACK); cornerRadius = dp(14).toFloat(); setStroke(dp(2), MINT_DARK)
            }
            setPadding(dp(14), dp(12), dp(14), dp(12))
            setOnEditorActionListener { _, _, _ -> setCity(); false }
        }
        wx.addView(cityInput)
        wx.addView(row(button("Set city", true) { setCity() }, button("Use my location", false) { useMyLocation() }))
        unitSwitch = Switch(this).apply {
            text = "Fahrenheit"
            setTextColor(MINT_LIGHT)
            textSize = 16f
            isChecked = prefs.useFahrenheit
            setPadding(0, dp(14), 0, 0)
            setOnCheckedChangeListener { _, on ->
                prefs.useFahrenheit = on
                prefs.weatherLine = null
                refresh()
                if (prefs.address != null && prefs.hasLocation) runSync(find = false)
            }
        }
        wx.addView(unitSwitch)
        root.addView(wx)

        root.addView(text(13f, MINT_DIM).apply {
            text = "The watch syncs automatically about every 30 minutes, even when this app is closed. " +
                "Weather data by Open-Meteo.com"
            gravity = Gravity.CENTER
            setPadding(dp(8), dp(6), dp(8), 0)
        })

        return ScrollView(this).apply {
            setBackgroundColor(Color.BLACK)
            isFillViewport = true
            addView(root)
        }
    }
}
