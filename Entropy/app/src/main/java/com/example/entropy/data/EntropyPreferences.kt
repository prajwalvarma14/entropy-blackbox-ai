package com.example.entropy.data

import android.content.Context
import androidx.core.content.edit

class EntropyPreferences(context: Context) {
    private val prefs = context.getSharedPreferences("entropy_ecu_prefs", Context.MODE_PRIVATE)

    var lastDeviceAddress: String
        get() = prefs.getString("last_device_address", "") ?: ""
        set(value) = prefs.edit { putString("last_device_address", value) }

    var lastDeviceName: String
        get() = prefs.getString("last_device_name", "") ?: ""
        set(value) = prefs.edit { putString("last_device_name", value) }

    var autoReconnect: Boolean
        get() = prefs.getBoolean("auto_reconnect", true)
        set(value) = prefs.edit { putBoolean("auto_reconnect", value) }

    var soundAlertsEnabled: Boolean
        get() = prefs.getBoolean("sound_alerts", true)
        set(value) = prefs.edit { putBoolean("sound_alerts", value) }

    var vibrationAlertsEnabled: Boolean
        get() = prefs.getBoolean("vibration_alerts", true)
        set(value) = prefs.edit { putBoolean("vibration_alerts", value) }

    var backgroundAlertsEnabled: Boolean
        get() = prefs.getBoolean("background_alerts", true)
        set(value) = prefs.edit { putBoolean("background_alerts", value) }

    var lastSelfTestSummary: String
        get() = prefs.getString("last_selftest_summary", "") ?: ""
        set(value) = prefs.edit { putString("last_selftest_summary", value) }

    var nvsThreshold: Float
        get() = prefs.getFloat("nvs_threshold", 0.008533f)
        set(value) = prefs.edit { putFloat("nvs_threshold", value) }

    var isCalibratedSaved: Boolean
        get() = prefs.getBoolean("is_calibrated_saved", false)
        set(value) = prefs.edit { putBoolean("is_calibrated_saved", value) }

    var cloudSyncEnabled: Boolean
        get() = prefs.getBoolean("cloud_sync_enabled", true)
        set(value) = prefs.edit { putBoolean("cloud_sync_enabled", value) }

    fun incrementAndGetBootCount(): Int {
        val next = prefs.getInt("boot_count", 0) + 1
        prefs.edit { putInt("boot_count", next) }
        return next
    }
}
