package com.example.entropy.ble

import com.example.entropy.model.AiGrade
import com.example.entropy.model.FusionChipSeverity
import com.example.entropy.model.FusionState
import com.example.entropy.model.FusionTag
import com.example.entropy.model.SelfTestState
import com.example.entropy.model.SelfTestStatus
import com.example.entropy.model.SystemStatus
import com.example.entropy.model.TrendDirection
import com.example.entropy.model.WatchdogState
import org.json.JSONObject
import java.text.SimpleDateFormat
import java.util.Date
import java.util.Locale
import kotlin.math.abs
import kotlin.math.sqrt

sealed interface EspTelemetryPacket {
    data class Status(
        val temperature: Float? = null,
        val vibration: Float? = null,
        val accelMag: Float? = null,
        val voltage: Float? = null,
        val current: Float? = null,
        val power: Float? = null,
        val mse: Float? = null,
        val threshold: Float? = null,
        val mseRatio: Float? = null,
        val confidence: Float? = null,
        val score: Float? = null,
        val grade: AiGrade? = null,
        val trend: TrendDirection? = null,
        val status: SystemStatus? = null,
        val flags: Int? = null,
        val rawJson: String
    ) : EspTelemetryPacket

    data class Alert(
        val mse: Float,
        val threshold: Float?,
        val mseRatio: Float,
        val grade: AiGrade,
        val score: Float,
        val primary: String,
        val status: SystemStatus,
        val uptimeMs: Long,
        val rawJson: String
    ) : EspTelemetryPacket

    data class Response(
        val id: Int,
        val answer: String,
        val valid: Boolean,
        val rawJson: String
    ) : EspTelemetryPacket

    data class RawSensorBle(
        val ts: Long,
        val tempC: Float?,
        val voltageV: Float?,
        val mpuPresent: Boolean,
        val ax: Float,
        val ay: Float,
        val az: Float,
        val gx: Float,
        val gy: Float,
        val gz: Float,
        val accelMag: Float,
        val vibrationEst: Float,
        val rawJson: String
    ) : EspTelemetryPacket

    data class Calibration(
        val isCalibrating: Boolean,
        val sampleCount: Int,
        val totalSamples: Int,
        val threshold: Float? = null,
        val rawJson: String
    ) : EspTelemetryPacket

    data class PlainString(
        val text: String
    ) : EspTelemetryPacket
}

class JsonStreamFramer {
    private val buffer = StringBuilder()

    fun appendChunk(chunk: String): List<String> {
        if (chunk.isEmpty()) return emptyList()
        buffer.append(chunk)

        val frames = mutableListOf<String>()

        while (true) {
            val newlineIdx = buffer.indexOf("\n")
            if (newlineIdx >= 0) {
                val line = buffer.substring(0, newlineIdx).trim('\r', ' ', '\t')
                buffer.delete(0, newlineIdx + 1)
                if (line.isNotEmpty()) {
                    frames.add(line)
                }
                continue
            }

            val firstBrace = buffer.indexOf("{")
            if (firstBrace >= 0) {
                val endBrace = findBalancedJsonEnd(buffer, firstBrace)
                if (endBrace >= 0) {
                    if (firstBrace > 0) {
                        val prefix = buffer.substring(0, firstBrace).trim()
                        if (prefix.isNotEmpty()) frames.add(prefix)
                    }
                    val jsonFrame = buffer.substring(firstBrace, endBrace + 1).trim()
                    buffer.delete(0, endBrace + 1)
                    if (jsonFrame.isNotEmpty()) frames.add(jsonFrame)
                    continue
                }
            }
            break
        }

        if (buffer.length > 8192) {
            val flushed = buffer.toString().trim()
            buffer.clear()
            if (flushed.isNotEmpty()) frames.add(flushed)
        }

        return frames
    }

    fun clear() {
        buffer.clear()
    }

    private fun findBalancedJsonEnd(sb: CharSequence, startIdx: Int): Int {
        var depth = 0
        var inString = false
        var escaped = false
        for (i in startIdx until sb.length) {
            val c = sb[i]
            if (escaped) {
                escaped = false
                continue
            }
            if (c == '\\' && inString) {
                escaped = true
                continue
            }
            if (c == '"') {
                inString = !inString
                continue
            }
            if (!inString) {
                if (c == '{') depth++
                else if (c == '}') {
                    depth--
                    if (depth == 0) return i
                }
            }
        }
        return -1
    }
}

object EspTelemetryParser {

    fun buildQuestionJson(id: Int, message: String): String {
        val obj = JSONObject()
        obj.put("type", "question")
        obj.put("id", id)
        obj.put("message", message)
        return obj.toString()
    }

    fun parse(frame: String): EspTelemetryPacket {
        val trimmed = frame.trim()
        if (!trimmed.startsWith("{")) {
            return EspTelemetryPacket.PlainString(trimmed)
        }

        return try {
            val json = JSONObject(trimmed)
            val type = json.optStringOrNull("type")?.lowercase()

            when (type) {
                "status" -> parseStatusPacket(json, trimmed)
                "alert" -> parseAlertPacket(json, trimmed)
                "response" -> parseResponsePacket(json, trimmed)
                "calibration", "calib" -> parseCalibrationPacket(json, trimmed)
                null -> {
                    val hasStatusOrAiFields = json.has("mse") || json.has("mse_value") ||
                        json.has("mse_ratio") || json.has("grade") || json.has("status") ||
                        json.has("vibration") || json.has("vib") || json.has("current") ||
                        json.has("curr") || json.has("power") || json.has("accel_mag") ||
                        json.has("flags") || json.has("threshold") || json.has("mse_threshold")
                    if (!hasStatusOrAiFields && (json.has("temp_c") || json.has("voltage_v") || json.has("ts") || json.has("ax") || json.has("ay") || json.has("az"))) {
                        parseRawSensorBlePacket(json, trimmed)
                    } else {
                        parseStatusPacket(json, trimmed)
                    }
                }
                else -> parseStatusPacket(json, trimmed)
            }
        } catch (_: Exception) {
            EspTelemetryPacket.PlainString(trimmed)
        }
    }

    fun parseSelfTestText(text: String): SelfTestState {
        val mseMatch = Regex("""MSE\s*=\s*([0-9.]+)""", RegexOption.IGNORE_CASE).find(text)
        val mseStr = mseMatch?.groupValues?.getOrNull(1) ?: ""
        val timeNow = SimpleDateFormat("HH:mm:ss", Locale.US).format(Date())

        return when {
            text.contains("PASS", ignoreCase = true) -> SelfTestState(
                status = SelfTestStatus.PASS,
                mseText = if (mseStr.isNotEmpty()) "MSE = $mseStr (well below ceiling)" else "Model is functioning correctly.",
                detailText = "Model is functioning correctly.",
                lastRunSummary = "Last self-test: PASSED at $timeNow"
            )
            text.contains("WARNING", ignoreCase = true) || text.contains("above ceiling", ignoreCase = true) -> SelfTestState(
                status = SelfTestStatus.WARNING,
                mseText = if (mseStr.isNotEmpty()) "MSE = $mseStr (above ceiling)" else "MSE is above expected ceiling.",
                detailText = "Model may be miscalibrated — run calibration.",
                lastRunSummary = "Last self-test: WARNING at $timeNow"
            )
            else -> SelfTestState(
                status = SelfTestStatus.FAIL,
                mseText = if (mseStr.isNotEmpty()) "MSE = $mseStr" else "Inference pipeline error.",
                detailText = "Try power-cycling the device.",
                lastRunSummary = "Last self-test: FAILED at $timeNow"
            )
        }
    }

    fun parseFusionText(text: String): FusionState {
        val tags = mutableListOf<FusionTag>()
        if (text.contains("THERMAL+VIBRATION", ignoreCase = true)) {
            tags.add(FusionTag("🌡️📳 Engine Overheat + Vibration", FusionChipSeverity.RED))
        }
        if (text.contains("BATTERY+HIGH_LOAD", ignoreCase = true)) {
            tags.add(FusionTag("🔋⚡ Battery Failure + High Current", FusionChipSeverity.RED))
        }
        if (text.contains("THERMAL+ELECTRICAL", ignoreCase = true)) {
            tags.add(FusionTag("🌡️⚡ Overheat + Electrical Load", FusionChipSeverity.RED))
        }
        if (text.contains("SUSPENSION_SHOCK", ignoreCase = true)) {
            tags.add(FusionTag("💥 Suspension Impact Detected", FusionChipSeverity.ORANGE))
        }
        if (text.contains("POWER_ANOMALY", ignoreCase = true)) {
            tags.add(FusionTag("💡 Power Consumption Anomaly", FusionChipSeverity.ORANGE))
        }
        if (tags.isEmpty() || text.contains("Active=NO", ignoreCase = true)) {
            tags.clear()
            tags.add(FusionTag("✅ No compound faults", FusionChipSeverity.GREEN))
        }

        val hasRed = tags.any { it.severity == FusionChipSeverity.RED }
        val hasOrange = tags.any { it.severity == FusionChipSeverity.ORANGE }
        val explanation = when {
            hasRed -> "Compound faults are more dangerous than single-sensor faults. Multiple systems are failing simultaneously. Stop driving."
            hasOrange -> "Minor compound activity detected. Monitor closely."
            else -> "All sensors are operating independently within normal ranges."
        }

        return FusionState(
            isChecking = false,
            tags = tags,
            explanation = explanation,
            timedOut = false
        )
    }

    fun parseWatchdogText(text: String): WatchdogState {
        val healthy = when {
            text.contains("Healthy=YES", ignoreCase = true) -> true
            text.contains("Healthy=NO", ignoreCase = true) -> false
            else -> null
        }

        val faultMatch = Regex("""Fault=([A-Z_]+)""", RegexOption.IGNORE_CASE).find(text)
        val faultCode = faultMatch?.groupValues?.getOrNull(1)?.uppercase(Locale.US) ?: "OK"
        val faultDesc = when (faultCode) {
            "OK" -> "No fault"
            "STUCK" -> "⚠ AI is stuck — no inference for 5+ seconds"
            "FROZEN_MSE" -> "⚠ MSE output is frozen — model may be locked"
            "INSANE_MSE" -> "⚠ MSE value is physically impossible"
            "CONSECUTIVE_ERR" -> "⚠ Too many consecutive errors"
            "NEVER_INIT" -> "✗ AI model failed to initialize"
            else -> faultCode
        }

        val reInit = Regex("""ReInitCount=(\d+)""", RegexOption.IGNORE_CASE)
            .find(text)?.groupValues?.getOrNull(1)?.toIntOrNull() ?: 0
        val consec = Regex("""ConsecErrors=(\d+)""", RegexOption.IGNORE_CASE)
            .find(text)?.groupValues?.getOrNull(1)?.toIntOrNull() ?: 0

        return WatchdogState(
            isChecking = false,
            isHealthy = healthy,
            faultCode = faultCode,
            faultDescription = faultDesc,
            reInitCount = reInit,
            consecErrors = consec,
            timedOut = false,
            rawText = text
        )
    }

    fun translatePrimaryFault(primary: String): String = when (primary.lowercase(Locale.US)) {
        "temperature", "temp" -> "🌡️ ENGINE OVERHEAT"
        "voltage", "volt", "battery" -> "🔋 BATTERY FAILURE"
        "vibration", "vib" -> "📳 SEVERE VIBRATION"
        "current", "curr" -> "⚡ ELECTRICAL SHORT CIRCUIT"
        "accel_mag", "accel" -> "💥 SUSPENSION IMPACT / TYRE BLOWOUT"
        else -> "⚠ ${primary.uppercase(Locale.US)} ANOMALY"
    }

    fun primaryFaultShortLabel(primary: String): String = when (primary.lowercase(Locale.US)) {
        "temperature", "temp" -> "Engine Temp"
        "voltage", "volt", "battery" -> "Battery Voltage"
        "vibration", "vib" -> "Vibration"
        "current", "curr" -> "Electrical Current"
        "accel_mag", "accel" -> "Suspension / Accel"
        else -> primary.replaceFirstChar { it.uppercase() }
    }

    private fun parseStatusPacket(json: JSONObject, raw: String): EspTelemetryPacket.Status {
        val temp = json.optFloatOrNull("temperature", "temp_c", "temp")
        val accelMetrics = if (json.has("ax") || json.has("ay") || json.has("az")) {
            parseAccelMetrics(json)
        } else {
            null
        }
        val vib = json.optFloatOrNull("vibration", "vib")
            ?: accelMetrics?.takeIf { it.hasValidReading }?.vibrationEstG
        val rawAccel = json.optFloatOrNull("accel_mag", "accel")
            ?.let { normalizeAccelMagnitude(it) }
            ?: accelMetrics?.takeIf { it.hasValidReading && it.accelMagG >= 0.35f }?.accelMagG
        val volt = json.optFloatOrNull("voltage", "voltage_v", "volt")
        val curr = json.optFloatOrNull("current", "curr")
        val pwr = json.optFloatOrNull("power") ?: if (volt != null && curr != null) volt * curr else null

        val rawRatio = json.optFloatOrNull("mse_ratio")
        val (mseVal, thrVal) = parseScaledMseAndThreshold(
            json = json,
            mseRatio = rawRatio
        )

        return EspTelemetryPacket.Status(
            temperature = temp,
            vibration = vib,
            accelMag = rawAccel,
            voltage = volt,
            current = curr,
            power = pwr,
            mse = mseVal,
            threshold = thrVal,
            mseRatio = rawRatio,
            confidence = json.optFloatOrNull("confidence"),
            score = json.optFloatOrNull("score"),
            grade = parseGrade(json.optStringOrNull("grade")),
            trend = parseTrend(json.optStringOrNull("trend")),
            status = parseSystemStatus(json.optStringOrNull("status")),
            flags = json.optIntOrNull("flags"),
            rawJson = raw
        )
    }

    private fun parseAlertPacket(json: JSONObject, raw: String): EspTelemetryPacket.Alert {
        val rawRatio = json.optFloatOrNull("mse_ratio")
        val (parsedMse, parsedThr) = parseScaledMseAndThreshold(json = json, mseRatio = rawRatio)
        val mse = parsedMse ?: 0.0f
        val effectiveThr = parsedThr ?: 0.0085f
        val ratio = rawRatio
            ?: if (effectiveThr > 0f) mse / effectiveThr else 1f
        return EspTelemetryPacket.Alert(
            mse = mse,
            threshold = parsedThr,
            mseRatio = ratio,
            grade = parseGrade(json.optStringOrNull("grade")) ?: AiGrade.HIGH,
            score = json.optFloatOrNull("score") ?: 7.0f,
            primary = json.optStringOrNull("primary") ?: "temperature",
            status = parseSystemStatus(json.optStringOrNull("status")) ?: SystemStatus.ANOMALY,
            uptimeMs = json.optLongOrNull("uptime_ms") ?: 0L,
            rawJson = raw
        )
    }

    private fun parseResponsePacket(json: JSONObject, raw: String): EspTelemetryPacket.Response {
        return EspTelemetryPacket.Response(
            id = json.optIntOrNull("id") ?: 0,
            answer = json.optStringOrNull("answer", "message", "msg") ?: "",
            valid = json.optBooleanOrNull("valid") ?: true,
            rawJson = raw
        )
    }

    private fun parseCalibrationPacket(json: JSONObject, raw: String): EspTelemetryPacket.Calibration {
        val thr = optScaledThreshold(json)
        return EspTelemetryPacket.Calibration(
            isCalibrating = json.optBooleanOrNull("active", "calibrating") ?: true,
            sampleCount = json.optIntOrNull("sample", "count", "progress") ?: 0,
            totalSamples = json.optIntOrNull("total", "max") ?: 60,
            threshold = thr,
            rawJson = raw
        )
    }

    private fun parseRawSensorBlePacket(json: JSONObject, raw: String): EspTelemetryPacket.RawSensorBle {
        val accelMetrics = parseAccelMetrics(json)

        return EspTelemetryPacket.RawSensorBle(
            ts = json.optLongOrNull("ts") ?: 0L,
            tempC = json.optFloatOrNull("temp_c", "temperature", "temp"),
            voltageV = json.optFloatOrNull("voltage_v", "voltage", "volt"),
            mpuPresent = accelMetrics.hasValidReading,
            ax = accelMetrics.ax,
            ay = accelMetrics.ay,
            az = accelMetrics.az,
            gx = accelMetrics.gx,
            gy = accelMetrics.gy,
            gz = accelMetrics.gz,
            accelMag = accelMetrics.accelMagG,
            vibrationEst = accelMetrics.vibrationEstG,
            rawJson = raw
        )
    }

    private data class AccelMetrics(
        val hasValidReading: Boolean,
        val ax: Float,
        val ay: Float,
        val az: Float,
        val gx: Float,
        val gy: Float,
        val gz: Float,
        val accelMagG: Float,
        val vibrationEstG: Float
    )

    private fun parseAccelMetrics(json: JSONObject): AccelMetrics {
        val mpuFlag = json.optBooleanOrNull("mpu")
        val hasAxes = json.has("ax") || json.has("ay") || json.has("az")
        val mpuExplicitlyEnabled = mpuFlag ?: hasAxes
        val ax = json.optFloatOrNull("ax") ?: 0f
        val ay = json.optFloatOrNull("ay") ?: 0f
        val az = json.optFloatOrNull("az") ?: if (mpuExplicitlyEnabled) 0f else 1f
        val gx = json.optFloatOrNull("gx") ?: 0f
        val gy = json.optFloatOrNull("gy") ?: 0f
        val gz = json.optFloatOrNull("gz") ?: 0f

        val allZero = ax == 0f && ay == 0f && az == 0f
        if (!mpuExplicitlyEnabled || (allZero && gx == 0f && gy == 0f && gz == 0f)) {
            return AccelMetrics(
                hasValidReading = false,
                ax = ax, ay = ay, az = az,
                gx = gx, gy = gy, gz = gz,
                accelMagG = 0f,
                vibrationEstG = 0f
            )
        }

        val rawMag = sqrt(ax * ax + ay * ay + az * az)
        val vecMagG = normalizeAccelMagnitude(rawMag)
        // If gravity was already removed in firmware (< 0.35g), vector magnitude itself is dynamic vibration.
        val vibEst = if (vecMagG < 0.35f) vecMagG else abs(vecMagG - 1.0f)

        return AccelMetrics(
            hasValidReading = true,
            ax = ax, ay = ay, az = az,
            gx = gx, gy = gy, gz = gz,
            accelMagG = vecMagG,
            vibrationEstG = vibEst
        )
    }

    /**
     * Auto-detects unit scale for accelerometer vector magnitude (LSB ±2g/±4g/±8g/±16g, mg, m/s², or g)
     * so resting gravity (~1g) never appears as a multi-g shock or extreme vibration.
     */
    internal fun normalizeAccelMagnitude(rawMag: Float): Float {
        if (!rawMag.isFinite() || rawMag < 0f) return 0f
        return when {
            rawMag >= 11500f -> rawMag / 16384.0f // ±2g LSB
            rawMag >= 5800f -> rawMag / 8192.0f   // ±4g LSB
            rawMag >= 2900f -> rawMag / 4096.0f   // ±8g LSB
            rawMag >= 1450f -> rawMag / 2048.0f   // ±16g LSB
            rawMag >= 600f -> rawMag / 1000.0f    // milli-g (mg)
            rawMag >= 5.5f -> rawMag / 9.80665f   // m/s^2
            else -> rawMag
        }
    }

    private fun parseScaledMseAndThreshold(
        json: JSONObject,
        mseRatio: Float?
    ): Pair<Float?, Float?> {
        val rawMseObj = findRawJsonValue(json, "mse", "mse_value")
        val rawThrObj = findRawJsonValue(json, "threshold", "mse_threshold")
        var mseVal = rawMseObj?.let { extractFiniteFloat(it) }
        var thrVal = rawThrObj?.let { extractFiniteFloat(it) }

        val mseIsInt = rawMseObj is Int || rawMseObj is Long
        val thrIsInt = rawThrObj is Int || rawThrObj is Long

        val shouldScaleBy10k = when {
            thrVal != null && thrVal >= 10.0f && (mseVal == null || mseVal >= 10.0f || mseIsInt) -> true
            mseVal != null && mseIsInt && mseVal > 1.0f && (thrVal == null || thrIsInt || thrVal >= 10.0f) -> true
            mseVal != null && mseVal >= 10.0f && mseRatio != null && mseRatio in 0.001f..5.0f && thrVal == null -> true
            else -> false
        }

        if (shouldScaleBy10k) {
            if (mseVal != null) mseVal /= 10000.0f
            if (thrVal != null) thrVal /= 10000.0f
        }
        return mseVal to thrVal
    }

    private fun optScaledThreshold(json: JSONObject): Float? {
        val raw = findRawJsonValue(json, "threshold", "mse_threshold") ?: return null
        val value = extractFiniteFloat(raw) ?: return null
        val isInt = raw is Int || raw is Long
        return if ((isInt && value > 1.0f) || value >= 10.0f) value / 10000.0f else value
    }

    private fun findRawJsonValue(json: JSONObject, vararg keys: String): Any? {
        for (key in keys) {
            if (json.has(key) && !json.isNull(key)) {
                return json.opt(key)
            }
        }
        return null
    }

    private fun extractFiniteFloat(raw: Any?): Float? {
        val parsed = when (raw) {
            is Number -> raw.toFloat()
            is String -> raw.trim().toFloatOrNull()
            else -> null
        }
        return parsed?.takeIf { it.isFinite() }
    }

    private fun parseGrade(raw: String?): AiGrade? = when (raw?.uppercase()) {
        "NORMAL" -> AiGrade.NORMAL
        "LOW" -> AiGrade.LOW
        "MEDIUM" -> AiGrade.MEDIUM
        "HIGH" -> AiGrade.HIGH
        "CRITICAL" -> AiGrade.CRITICAL
        else -> null
    }

    private fun parseTrend(raw: String?): TrendDirection? = when (raw?.uppercase()) {
        "STABLE" -> TrendDirection.STABLE
        "RISING" -> TrendDirection.RISING
        "FALLING" -> TrendDirection.FALLING
        "UNSTABLE" -> TrendDirection.UNSTABLE
        else -> null
    }

    private fun parseSystemStatus(raw: String?): SystemStatus? = when (raw?.uppercase()?.replace("_", " ")) {
        "NORMAL" -> SystemStatus.NORMAL
        "ANOMALY" -> SystemStatus.ANOMALY
        "PENDING", "ANOMALY PENDING" -> SystemStatus.PENDING
        "SENSOR FAULT" -> SystemStatus.SENSOR_FAULT
        "AI FAULT" -> SystemStatus.AI_FAULT
        else -> null
    }

    private fun JSONObject.optStringOrNull(vararg keys: String): String? {
        for (key in keys) {
            if (has(key) && !isNull(key)) {
                val value = optString(key).trim()
                if (value.isNotEmpty() && !value.equals("null", ignoreCase = true)) {
                    return value
                }
            }
        }
        return null
    }

    private fun JSONObject.optIntOrNull(vararg keys: String): Int? {
        for (key in keys) {
            if (has(key) && !isNull(key)) {
                val raw = opt(key)
                if (raw is Number) return raw.toInt()
                if (raw is String) raw.toIntOrNull()?.let { return it }
            }
        }
        return null
    }

    private fun JSONObject.optLongOrNull(vararg keys: String): Long? {
        for (key in keys) {
            if (has(key) && !isNull(key)) {
                val raw = opt(key)
                if (raw is Number) return raw.toLong()
                if (raw is String) raw.toLongOrNull()?.let { return it }
            }
        }
        return null
    }

    private fun JSONObject.optFloatOrNull(vararg keys: String): Float? {
        for (key in keys) {
            if (has(key) && !isNull(key)) {
                extractFiniteFloat(opt(key))?.let { return it }
            }
        }
        return null
    }

    private fun JSONObject.optBooleanOrNull(vararg keys: String): Boolean? {
        for (key in keys) {
            if (has(key) && !isNull(key)) {
                val raw = opt(key)
                when (raw) {
                    is Boolean -> return raw
                    is Number -> return raw.toInt() != 0
                    is String -> {
                        if (raw.equals("true", ignoreCase = true) || raw == "1") return true
                        if (raw.equals("false", ignoreCase = true) || raw == "0") return false
                    }
                }
            }
        }
        return null
    }
}
