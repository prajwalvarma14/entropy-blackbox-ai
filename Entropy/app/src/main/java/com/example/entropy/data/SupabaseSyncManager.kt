package com.example.entropy.data

import com.example.entropy.model.AiGrade
import com.example.entropy.model.CloudSyncState
import com.example.entropy.model.FaultEvent
import com.example.entropy.model.SystemStatus
import com.example.entropy.model.TelemetrySamplePoint
import com.example.entropy.model.TrendDirection
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.cancel
import kotlinx.coroutines.delay
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asStateFlow
import kotlinx.coroutines.flow.update
import kotlinx.coroutines.isActive
import kotlinx.coroutines.launch
import kotlinx.coroutines.sync.Mutex
import kotlinx.coroutines.sync.withLock
import org.json.JSONArray
import org.json.JSONObject
import java.io.BufferedReader
import java.io.InputStreamReader
import java.io.OutputStreamWriter
import java.net.HttpURLConnection
import java.net.URL
import java.nio.charset.StandardCharsets
import java.text.SimpleDateFormat
import java.util.Date
import java.util.Locale
import java.util.TimeZone
import java.util.UUID

private data class SessionMetadata(
    val id: String,
    val deviceName: String,
    val deviceAddress: String,
    val firmwareVersion: String,
    val protocol: String,
    val bootCount: Int,
    val nvsThreshold: Float,
    val isDemoMode: Boolean
)

class SupabaseSyncManager(
    initialEnabled: Boolean
) {
    private val scope = CoroutineScope(SupervisorJob() + Dispatchers.IO)
    private val syncMutex = Mutex()

    private val _syncState = MutableStateFlow(CloudSyncState(isEnabled = initialEnabled))
    val syncState: StateFlow<CloudSyncState> = _syncState.asStateFlow()

    private val pendingTelemetry = mutableListOf<JSONObject>()
    private var currentSession: SessionMetadata? = null
    private var sessionCreatedInDb = false

    private val isoUtcFormat = SimpleDateFormat("yyyy-MM-dd'T'HH:mm:ss.SSS'Z'", Locale.US).apply {
        timeZone = TimeZone.getTimeZone("UTC")
    }
    private val localTimeFormat = SimpleDateFormat("HH:mm:ss", Locale.US)

    init {
        scope.launch {
            while (isActive) {
                delay(5_000L)
                if (_syncState.value.isEnabled && pendingTelemetry.isNotEmpty()) {
                    flushTelemetryBatch()
                }
            }
        }
    }

    fun setEnabled(enabled: Boolean) {
        _syncState.update { it.copy(isEnabled = enabled, lastError = if (enabled) it.lastError else "") }
        if (enabled) {
            scope.launch { flushTelemetryBatch() }
        }
    }

    fun startNewSession(
        deviceName: String,
        deviceAddress: String,
        firmwareVersion: String,
        protocol: String,
        bootCount: Int,
        nvsThreshold: Float,
        isDemoMode: Boolean
    ) {
        val previousId = currentSession?.id
        val previousCreated = sessionCreatedInDb

        val newId = UUID.randomUUID().toString()
        val meta = SessionMetadata(
            id = newId,
            deviceName = deviceName.ifBlank { "BLACKBOX_ESP32" },
            deviceAddress = deviceAddress,
            firmwareVersion = firmwareVersion,
            protocol = protocol,
            bootCount = bootCount,
            nvsThreshold = nvsThreshold,
            isDemoMode = isDemoMode
        )
        currentSession = meta
        sessionCreatedInDb = false
        _syncState.update { it.copy(activeSessionId = newId) }

        if (!_syncState.value.isEnabled) return

        scope.launch {
            syncMutex.withLock {
                if (previousId != null && previousCreated) {
                    closeSessionLocked(previousId)
                }
                flushTelemetryLocked()
                ensureSessionLocked()
            }
        }
    }

    fun queueTelemetrySample(
        sample: TelemetrySamplePoint,
        confidence: Float,
        severityScore: Float,
        trend: TrendDirection,
        systemStatus: SystemStatus,
        validFlags: Int,
        rawJson: String
    ) {
        if (!_syncState.value.isEnabled) return
        val sessionId = currentSession?.id ?: return

        val row = JSONObject().apply {
            put("session_id", sessionId)
            put("device_timestamp", sample.deviceTimestamp)
            put("phone_time", sample.phoneTime)
            putNullableDouble("temperature_c", sample.tempC)
            putNullableDouble("voltage_v", sample.voltV)
            putNullableDouble("vibration_g", sample.vibG)
            putNullableDouble("accel_mag_g", sample.accelG)
            putNullableDouble("current_a", sample.currA)
            putNullableDouble("power_w", sample.powerW)
            putNullableDouble("mse", sample.mse)
            putNullableDouble("mse_ratio", sample.mseRatio)
            putNullableDouble("confidence", confidence)
            putNullableDouble("severity_score", severityScore)
            put("grade", sample.grade.name)
            put("trend", trend.name)
            put("system_status", systemStatus.name)
            put("valid_flags", validFlags)
            put("is_anomaly", sample.isAnomaly || sample.grade != AiGrade.NORMAL)
            val jsonBody = runCatching { JSONObject(rawJson) }
                .getOrElse { JSONObject().put("raw", rawJson) }
            put("raw_json", jsonBody)
        }

        val shouldFlushNow: Boolean
        synchronized(pendingTelemetry) {
            pendingTelemetry.add(row)
            if (pendingTelemetry.size > 500) {
                pendingTelemetry.removeAt(0)
            }
            shouldFlushNow = pendingTelemetry.size >= 5
            _syncState.update { it.copy(pendingSamplesCount = pendingTelemetry.size) }
        }

        if (shouldFlushNow) {
            scope.launch { flushTelemetryBatch() }
        }
    }

    fun uploadFaultEvent(event: FaultEvent) {
        if (!_syncState.value.isEnabled) return
        val sessionId = currentSession?.id ?: return

        val row = JSONObject().apply {
            put("id", UUID.randomUUID().toString())
            put("session_id", sessionId)
            put("event_time", event.timestamp)
            put("grade", event.grade.name)
            putNullableDouble("mse", event.mse)
            putNullableDouble("threshold", event.threshold)
            putNullableDouble("mse_ratio", event.mseRatio)
            putNullableDouble("confidence", event.confidence)
            put("primary_sensor", event.primarySensor)
            put("primary_label", event.primaryLabel)
            putNullableDouble("severity_score", event.severityScore)
            put("trend", event.trend.name)
            put("uptime_ms", event.uptimeMs)
            put("boot_count", event.bootCount)
            put("temp_snapshot", event.tempSnapshot)
            put("vib_snapshot", event.vibSnapshot)
            put("volt_snapshot", event.voltSnapshot)
            put("curr_snapshot", event.currSnapshot)
            put("accel_snapshot", event.accelSnapshot)
            put("ai_explanation", event.aiExplanation)
        }

        scope.launch {
            syncMutex.withLock {
                if (ensureSessionLocked()) {
                    val res = postJson("fault_events", row.toString())
                    handleEventPostResult(res)
                }
            }
        }
    }

    fun uploadQaLog(
        questionId: Int?,
        questionText: String,
        answerText: String?,
        isValid: Boolean,
        isTimeout: Boolean
    ) {
        if (!_syncState.value.isEnabled) return
        val sessionId = currentSession?.id ?: return

        val row = JSONObject().apply {
            put("session_id", sessionId)
            if (questionId != null) put("question_id", questionId) else put("question_id", JSONObject.NULL)
            put("question_text", questionText)
            if (answerText != null) put("answer_text", answerText) else put("answer_text", JSONObject.NULL)
            put("is_valid", isValid)
            put("is_timeout", isTimeout)
        }

        scope.launch {
            syncMutex.withLock {
                if (ensureSessionLocked()) {
                    val res = postJson("ai_qa_logs", row.toString())
                    handleEventPostResult(res)
                }
            }
        }
    }

    fun uploadDiagnosticReport(
        checkType: String,
        statusOrCode: String,
        isHealthy: Boolean?,
        mseValue: Float?,
        thresholdValue: Float?,
        summary: String,
        rawPayload: String
    ) {
        if (!_syncState.value.isEnabled) return
        val sessionId = currentSession?.id ?: return

        val row = JSONObject().apply {
            put("session_id", sessionId)
            put("check_type", checkType)
            put("status_or_code", statusOrCode)
            if (isHealthy != null) put("is_healthy", isHealthy) else put("is_healthy", JSONObject.NULL)
            putNullableDouble("mse_value", mseValue)
            putNullableDouble("threshold_value", thresholdValue)
            put("summary", summary)
            put("raw_payload", rawPayload)
        }

        scope.launch {
            syncMutex.withLock {
                if (ensureSessionLocked()) {
                    val res = postJson("diagnostic_reports", row.toString())
                    handleEventPostResult(res)
                }
            }
        }
    }

    fun syncNowAndTest() {
        scope.launch {
            syncMutex.withLock {
                _syncState.update { it.copy(isSyncing = true, lastError = "") }
                val sessionOk = ensureSessionLocked()
                if (sessionOk) {
                    flushTelemetryLocked()
                }
                _syncState.update { it.copy(isSyncing = false) }
            }
        }
    }

    private suspend fun flushTelemetryBatch() {
        syncMutex.withLock {
            flushTelemetryLocked()
        }
    }

    private fun flushTelemetryLocked() {
        val batch: List<JSONObject>
        synchronized(pendingTelemetry) {
            if (pendingTelemetry.isEmpty()) return
            batch = pendingTelemetry.toList()
        }

        if (!ensureSessionLocked()) return

        val arr = JSONArray()
        batch.forEach { arr.put(it) }

        _syncState.update { it.copy(isSyncing = true) }
        val result = postJson("telemetry_samples", arr.toString())
        if (result.isSuccess) {
            synchronized(pendingTelemetry) {
                val removeCount = batch.size.coerceAtMost(pendingTelemetry.size)
                repeat(removeCount) { pendingTelemetry.removeAt(0) }
                _syncState.update {
                    it.copy(
                        isSyncing = false,
                        isConnected = true,
                        syncedSamplesCount = it.syncedSamplesCount + batch.size,
                        pendingSamplesCount = pendingTelemetry.size,
                        lastSyncTime = localTimeFormat.format(Date()),
                        lastError = ""
                    )
                }
            }
        } else {
            val err = result.exceptionOrNull()?.message ?: "Telemetry sync failed"
            _syncState.update {
                it.copy(
                    isSyncing = false,
                    isConnected = false,
                    lastError = err
                )
            }
        }
    }

    private fun ensureSessionLocked(): Boolean {
        val meta = currentSession ?: return false
        if (sessionCreatedInDb) return true

        val row = JSONObject().apply {
            put("id", meta.id)
            put("device_name", meta.deviceName)
            put("device_address", meta.deviceAddress)
            put("firmware_version", meta.firmwareVersion)
            put("protocol", meta.protocol)
            put("boot_count", meta.bootCount)
            putNullableDouble("nvs_threshold", meta.nvsThreshold)
            put("is_demo_mode", meta.isDemoMode)
        }

        val res = postJson("ecu_sessions", row.toString())
        return if (res.isSuccess) {
            sessionCreatedInDb = true
            _syncState.update {
                it.copy(
                    isConnected = true,
                    lastSyncTime = localTimeFormat.format(Date()),
                    lastError = ""
                )
            }
            true
        } else {
            val err = res.exceptionOrNull()?.message ?: "Session sync failed"
            _syncState.update { it.copy(isConnected = false, lastError = err) }
            false
        }
    }

    private fun closeSessionLocked(sessionId: String) {
        val patchBody = JSONObject().apply {
            put("ended_at", isoUtcFormat.format(Date()))
        }.toString()
        request("PATCH", "ecu_sessions?id=eq.$sessionId", patchBody)
    }

    private fun handleEventPostResult(res: Result<Unit>) {
        if (res.isSuccess) {
            _syncState.update {
                it.copy(
                    isConnected = true,
                    syncedEventsCount = it.syncedEventsCount + 1,
                    lastSyncTime = localTimeFormat.format(Date()),
                    lastError = ""
                )
            }
        } else {
            _syncState.update {
                it.copy(
                    isConnected = false,
                    lastError = res.exceptionOrNull()?.message ?: "Sync error"
                )
            }
        }
    }

    private fun postJson(table: String, body: String): Result<Unit> =
        request("POST", table, body)

    private fun request(method: String, pathAndQuery: String, jsonBody: String): Result<Unit> {
        var conn: HttpURLConnection? = null
        return try {
            val url = URL("${SupabaseConfig.SUPABASE_URL}/rest/v1/$pathAndQuery")
            conn = (url.openConnection() as HttpURLConnection).apply {
                requestMethod = method
                connectTimeout = 8_000
                readTimeout = 8_000
                doOutput = true
                setRequestProperty("apikey", SupabaseConfig.SUPABASE_PUBLISHABLE_KEY)
                if (SupabaseConfig.SUPABASE_PUBLISHABLE_KEY.startsWith("eyJ")) {
                    setRequestProperty("Authorization", "Bearer ${SupabaseConfig.SUPABASE_PUBLISHABLE_KEY}")
                }
                setRequestProperty("Content-Type", "application/json")
                setRequestProperty("Prefer", "return=minimal")
            }

            OutputStreamWriter(conn.outputStream, StandardCharsets.UTF_8).use { writer ->
                writer.write(jsonBody)
                writer.flush()
            }

            val code = conn.responseCode
            if (code in 200..299) {
                Result.success(Unit)
            } else {
                val errBody = runCatching {
                    val stream = conn.errorStream ?: conn.inputStream
                    BufferedReader(InputStreamReader(stream)).use { it.readText() }
                }.getOrDefault("")
                val friendly = when {
                    errBody.contains("42501") || errBody.contains("permission denied", ignoreCase = true) ->
                        "Run GRANT SQL in Supabase SQL Editor (42501)"
                    else -> "HTTP $code: ${errBody.take(120)}"
                }
                Result.failure(IllegalStateException(friendly))
            }
        } catch (t: Throwable) {
            Result.failure(t)
        } finally {
            conn?.disconnect()
        }
    }

    private fun JSONObject.putNullableDouble(key: String, value: Float?) {
        if (value != null && value.isFinite()) {
            put(key, value.toDouble())
        } else {
            put(key, JSONObject.NULL)
        }
    }

    fun destroy() {
        val sid = currentSession?.id
        val created = sessionCreatedInDb
        if (sid != null && created) {
            // Fire best-effort flush & close before scope cancels
            runCatching {
                scope.launch {
                    syncMutex.withLock {
                        flushTelemetryLocked()
                        closeSessionLocked(sid)
                    }
                    scope.cancel()
                }
            }
        } else {
            scope.cancel()
        }
    }
}
