package com.example.entropy.ble

import com.example.entropy.model.AiDiagnosticStep
import com.example.entropy.model.AiGrade
import com.example.entropy.model.EntropyUiState
import com.example.entropy.model.FusionChipSeverity
import com.example.entropy.model.SystemStatus
import com.example.entropy.model.TelemetrySeverity
import java.util.Locale
import kotlin.math.abs
import kotlin.math.max

internal data class EvaluatedTelemetry(
    val mse: Float,
    val threshold: Float,
    val mseRatio: Float,
    val grade: AiGrade,
    val status: SystemStatus,
    val severityScore: Float,
    val confidence: Float,
    val suppressedFalsePositive: Boolean
)

/**
 * Pure telemetry evaluation and sensor-consistency verification shared by [EntropyController]
 * and unit tests.
 */
internal object TelemetryEvaluator {
    const val DEFAULT_THRESHOLD = 0.008533f

    fun isValidThreshold(value: Float?): Boolean =
        value != null && value.isFinite() && value in 0.0005f..10.0f

    fun sanitizeThreshold(value: Float): Float =
        if (isValidThreshold(value)) value else DEFAULT_THRESHOLD

    fun gradeFromRatio(ratio: Float): AiGrade = when {
        ratio >= 4.5f -> AiGrade.CRITICAL
        ratio >= 2.5f -> AiGrade.HIGH
        ratio >= 1.4f -> AiGrade.MEDIUM
        ratio >= 1.0f -> AiGrade.LOW
        else -> AiGrade.NORMAL
    }

    fun inferFlagsFromStatus(p: EspTelemetryPacket.Status, fallback: Int): Int {
        var f = 0
        if (p.temperature != null) f = f or 1
        if (p.vibration != null) f = f or 2
        if (p.voltage != null) f = f or 4
        if (p.current != null) f = f or 8
        if (p.accelMag != null) f = f or 16
        return if (f == 0) fallback else f
    }

    fun areWiredSensorsNominal(
        temp: Float?,
        tempRate: Float,
        vib: Float?,
        volt: Float?,
        curr: Float?,
        accel: Float?,
        pwr: Float?,
        flags: Int
    ): Boolean {
        val tempWired = temp != null && (flags and 1) != 0
        val vibWired = vib != null && (flags and 2) != 0
        val voltWired = volt != null && (flags and 4) != 0
        val currWired = curr != null && (flags and 8) != 0
        val accelWired = accel != null && (flags and 16) != 0
        val hasAnyWired = tempWired || vibWired || voltWired || currWired || accelWired
        if (!hasAnyWired) return false

        val tempOk = !tempWired || (temp!! in 5.0f..85.0f && abs(tempRate) < 1.5f)
        val vibOk = !vibWired || (vib!! in -0.02f..0.149f)
        val voltOk = !voltWired || (volt!! in 7.3f..9.8f)
        val currOk = !currWired || (curr!! in -0.5f..14.9f)
        val accelOk = !accelWired || (accel!! in 0.80f..1.20f)
        val pwrOk = pwr == null || !(voltWired && currWired) || pwr < 200.0f
        return tempOk && vibOk && voltOk && currOk && accelOk && pwrOk
    }

    fun computeSensorMseRatio(
        temp: Float?,
        tempRate: Float,
        vib: Float?,
        volt: Float?,
        curr: Float?,
        accel: Float?,
        flags: Int
    ): Float {
        val tempRatio = if (temp != null && (flags and 1) != 0) {
            val levelRatio = when {
                temp > 100.0f -> 2.0f + ((temp - 100.0f) / 4.0f) * 2.8f
                temp >= 85.0f -> 0.30f + ((temp - 85.0f) / 15.0f) * 1.40f
                temp < 5.0f -> 0.30f + ((5.0f - temp) / 10.0f) * 1.50f
                else -> 0.14f + (abs(temp - 45.0f) / 75.0f) * 0.12f
            }
            val rateRatio = if (abs(tempRate) >= 1.5f) (abs(tempRate) - 1.0f) * 0.8f else 0f
            max(levelRatio, rateRatio)
        } else 0.15f

        val vibRatio = if (vib != null && (flags and 2) != 0) {
            val v = vib.coerceAtLeast(0f)
            when {
                v > 0.35f -> 2.15f + ((v - 0.35f) / 0.15f) * 2.60f
                v >= 0.15f -> 0.35f + ((v - 0.15f) / 0.20f) * 1.80f
                else -> (v / 0.15f) * 0.26f
            }
        } else 0f

        val voltRatio = if (volt != null && (flags and 4) != 0) {
            when {
                volt < 7.0f -> 2.8f + (7.0f - volt) * 2.2f
                volt > 10.0f -> 2.8f + (volt - 10.0f) * 2.2f
                volt < 7.3f -> 1.1f + ((7.3f - volt) / 0.3f) * 1.2f
                volt > 9.8f -> 1.1f + ((volt - 9.8f) / 0.2f) * 1.2f
                else -> 0f
            }
        } else 0f

        val currRatio = if (curr != null && (flags and 8) != 0) {
            when {
                curr > 22.0f -> 2.8f + (curr - 22.0f) * 0.6f
                curr >= 15.0f -> 1.0f + ((curr - 15.0f) / 7.0f) * 1.5f
                else -> (curr.coerceAtLeast(0f) / 15.0f) * 0.10f
            }
        } else 0f

        val accelRatio = if (accel != null && (flags and 16) != 0) {
            val dev = abs(accel - 1.0f)
            when {
                accel > 1.35f || accel < 0.70f -> 2.6f + (dev - 0.30f).coerceAtLeast(0f) * 5.0f
                accel > 1.20f || accel < 0.80f -> 1.0f + ((dev - 0.20f) / 0.15f) * 1.2f
                else -> 0f
            }
        } else 0f

        return (tempRatio + vibRatio + voltRatio + currRatio + accelRatio).coerceIn(0.18f, 10.0f)
    }

    fun evaluateStatusPacket(
        packet: EspTelemetryPacket.Status,
        validTemp: Float?,
        tempRate: Float,
        flags: Int,
        currentThreshold: Float,
        previousMse: Float,
        previousRatio: Float,
        previousConfidence: Float
    ): EvaluatedTelemetry {
        val threshold = packet.threshold?.takeIf { isValidThreshold(it) } ?: currentThreshold
        val nominalSensors = areWiredSensorsNominal(
            temp = validTemp,
            tempRate = tempRate,
            vib = packet.vibration,
            volt = packet.voltage,
            curr = packet.current,
            accel = packet.accelMag,
            pwr = packet.power,
            flags = flags
        )
        val sensorRatio = computeSensorMseRatio(
            temp = validTemp,
            tempRate = tempRate,
            vib = packet.vibration,
            volt = packet.voltage,
            curr = packet.current,
            accel = packet.accelMag,
            flags = flags
        )

        if (packet.mse == null && packet.mseRatio == null && packet.grade == null) {
            val nextMse = (sensorRatio * threshold).coerceAtLeast(0.0005f)
            val nextGrade = gradeFromRatio(sensorRatio)
            val nextStatus = when {
                packet.status == SystemStatus.SENSOR_FAULT || packet.status == SystemStatus.AI_FAULT -> packet.status
                nextGrade == AiGrade.NORMAL || nextGrade == AiGrade.LOW -> SystemStatus.NORMAL
                else -> packet.status ?: SystemStatus.ANOMALY
            }
            return EvaluatedTelemetry(
                mse = nextMse,
                threshold = threshold,
                mseRatio = sensorRatio,
                grade = nextGrade,
                status = nextStatus,
                severityScore = (0.4f + sensorRatio * 1.5f).coerceIn(0.4f, 10.0f),
                confidence = packet.confidence ?: (1.0f - sensorRatio * 0.18f).coerceIn(0.65f, 0.96f),
                suppressedFalsePositive = false
            )
        }

        val rawMse = packet.mse ?: previousMse
        val rawRatio = packet.mseRatio ?: if (threshold > 0f) rawMse / threshold else previousRatio
        val rawGrade = packet.grade ?: gradeFromRatio(rawRatio)
        val rawStatus = when {
            packet.status == SystemStatus.SENSOR_FAULT || packet.status == SystemStatus.AI_FAULT -> packet.status
            rawGrade == AiGrade.NORMAL || rawGrade == AiGrade.LOW -> SystemStatus.NORMAL
            else -> packet.status ?: SystemStatus.ANOMALY
        }

        // Prevent uncalibrated model MSE / stale thresholds from raising CRITICAL ANOMALY when all wired sensors are normal.
        val isFalsePositiveHighMse = nominalSensors && (
            rawGrade == AiGrade.HIGH ||
                rawGrade == AiGrade.CRITICAL ||
                rawStatus == SystemStatus.ANOMALY ||
                rawRatio >= 2.0f ||
                rawMse >= threshold * 2.0f
            )

        if (isFalsePositiveHighMse) {
            return EvaluatedTelemetry(
                mse = (sensorRatio * threshold).coerceAtLeast(0.0005f),
                threshold = threshold,
                mseRatio = sensorRatio,
                grade = AiGrade.NORMAL,
                status = SystemStatus.NORMAL,
                severityScore = (0.4f + sensorRatio * 1.2f).coerceIn(0.4f, 1.5f),
                confidence = (1.0f - sensorRatio * 0.35f).coerceIn(0.75f, 0.96f),
                suppressedFalsePositive = true
            )
        }

        return EvaluatedTelemetry(
            mse = rawMse,
            threshold = threshold,
            mseRatio = rawRatio,
            grade = rawGrade,
            status = rawStatus,
            severityScore = packet.score ?: (0.4f + rawRatio * 1.5f).coerceIn(0.4f, 10.0f),
            confidence = packet.confidence ?: previousConfidence,
            suppressedFalsePositive = false
        )
    }

    fun countHardwareFaults(
        temp: Float?,
        volt: Float?,
        curr: Float?,
        flags: Int
    ): Int {
        var count = 0
        if (temp != null && (flags and 1) != 0 && temp > 100f) count++
        if (volt != null && (flags and 4) != 0 && (volt < 7.0f || volt > 10.0f)) count++
        if (curr != null && (flags and 8) != 0 && curr > 22.0f) count++
        return count
    }

    fun buildContextualFixes(
        temp: Float?,
        volt: Float?,
        vib: Float?,
        curr: Float?,
        accel: Float?,
        flags: Int,
        grade: AiGrade
    ): List<AiDiagnosticStep> {
        val tempWired = temp != null && (flags and 1) != 0
        val vibWired = vib != null && (flags and 2) != 0
        val voltWired = volt != null && (flags and 4) != 0
        val currWired = curr != null && (flags and 8) != 0
        val accelWired = accel != null && (flags and 16) != 0
        return when {
            currWired && curr!! > 22.0f -> listOf(
                AiDiagnosticStep("01.", "OVERCURRENT (${String.format(Locale.US, "%.2fA", curr)}) — ISOLATE HIGH-DRAW LOADS"),
                AiDiagnosticStep("02.", "INSPECT WIRING HARNESS FOR SHORT CIRCUIT"),
                AiDiagnosticStep("03.", "VERIFY BUS DRAW DROPS BELOW 15.0A")
            )
            tempWired && temp!! > 100f -> listOf(
                AiDiagnosticStep("01.", "REDUCE ENGINE LOAD & INSPECT COOLING FAN RELAY"),
                AiDiagnosticStep("02.", "VERIFY COOLANT CIRCULATION & THERMOSTAT VALVE"),
                AiDiagnosticStep("03.", "MONITOR MAX6675 DROP BELOW 95.0°C")
            )
            voltWired && volt!! < 7.0f -> listOf(
                AiDiagnosticStep("01.", "CHECK BATTERY CHARGE & REGULATOR OUTPUT (${String.format(Locale.US, "%.2fV", volt)})"),
                AiDiagnosticStep("02.", "INSPECT BATTERY TERMINALS & GROUND STRAP"),
                AiDiagnosticStep("03.", "REDUCE LOAD UNTIL RAIL RECOVERS > 7.5V")
            )
            voltWired && volt!! > 10.0f -> listOf(
                AiDiagnosticStep("01.", "OVERVOLTAGE (${String.format(Locale.US, "%.2fV", volt)}) — CHECK REGULATOR"),
                AiDiagnosticStep("02.", "INSPECT CHARGING CIRCUIT FOR OVERCHARGE"),
                AiDiagnosticStep("03.", "VERIFY RAIL STABILIZES BELOW 9.8V")
            )
            vibWired && vib!! > 0.35f -> listOf(
                AiDiagnosticStep("01.", "HIGH VIBRATION (${String.format(Locale.US, "%.3fg", vib)}) — CHECK MOUNTS"),
                AiDiagnosticStep("02.", "INSPECT BELTS, BEARINGS & ROTATING ASSEMBLY"),
                AiDiagnosticStep("03.", "VERIFY VIBRATION RETURNS BELOW 0.15g")
            )
            accelWired && (accel!! > 1.35f || accel < 0.70f) -> listOf(
                AiDiagnosticStep("01.", "SHOCK / IMPACT (${String.format(Locale.US, "%.3fg", accel)}) — CHECK CHASSIS"),
                AiDiagnosticStep("02.", "INSPECT SUSPENSION & MPU6050 MOUNTING"),
                AiDiagnosticStep("03.", "VERIFY 1G BASELINE (0.80–1.20g)")
            )
            grade == AiGrade.NORMAL || grade == AiGrade.LOW -> listOf(
                AiDiagnosticStep("01.", "ALL ACTIVE ECU CHANNELS WITHIN CALIBRATED BAND"),
                AiDiagnosticStep("02.", "MSE RECONSTRUCTION ERROR BELOW ANOMALY LIMIT"),
                AiDiagnosticStep("03.", "ASK CAR ASSISTANT FOR LIVE TELEMETRY DETAILS")
            )
            else -> listOf(
                AiDiagnosticStep("01.", "ANOMALY DETECTED — INSPECT PRIMARY SENSOR CHANNEL"),
                AiDiagnosticStep("02.", "RUN SENSOR FUSION CHECK IN SETTINGS"),
                AiDiagnosticStep("03.", "QUERY CAR ASSISTANT: \"WHAT'S WRONG?\"")
            )
        }
    }

    /**
     * Detects canned/predefined ESP32 answers that contradict live telemetry (for example,
     * reporting "CRITICAL BATTERY" when the live battery sensor is healthy or unwired).
     */
    fun shouldReplaceStaleAiResponse(
        question: String,
        espAnswer: String,
        valid: Boolean,
        state: EntropyUiState
    ): Boolean {
        if (!valid || espAnswer.isBlank()) return true

        val lower = espAnswer.lowercase(Locale.US)
        val voltSensor = state.sensors.firstOrNull { it.key == "VOLT" }
        val batteryIsFaulty = voltSensor != null &&
            voltSensor.isWired &&
            (voltSensor.severity == TelemetrySeverity.CRITICAL || voltSensor.severity == TelemetrySeverity.WARNING)

        val mentionsBattery = lower.contains("battery") ||
            lower.contains("volt") ||
            lower.contains("undervolt") ||
            lower.contains("overvolt")
        val batteryUnwiredMentioned = lower.contains("unwired") ||
            lower.contains("not wired") ||
            lower.contains("not connected")
        if (mentionsBattery && (voltSensor == null || !voltSensor.isWired) && !batteryUnwiredMentioned) {
            return true
        }

        val batteryAlarmPattern = Regex(
            """\b(critical|fail(?:ed|ure)?|fault|low|weak|dead|bad|warn(?:ing)?|caution|overvolt(?:age)?|undervolt(?:age)?|replace|check|problem|issue)\b"""
        )
        val legacy12vPattern = Regex("""\b(11\.\d|12\.?\d*v|13\.\d|14\.\d)\b""")
        val mentionsBatteryFault = batteryAlarmPattern.containsMatchIn(lower) || legacy12vPattern.containsMatchIn(lower)

        if (mentionsBattery && mentionsBatteryFault && !batteryIsFaulty) {
            return true
        }

        val hasAnyAbnormalSensor = state.sensors.any {
            it.isWired && (it.severity == TelemetrySeverity.CRITICAL || it.severity == TelemetrySeverity.WARNING)
        }
        val isLiveNormal = state.systemStatus == SystemStatus.NORMAL &&
            (state.aiGrade == AiGrade.NORMAL || state.aiGrade == AiGrade.LOW) &&
            !hasAnyAbnormalSensor

        val sanitized = lower
            .replace("no active faults", "")
            .replace("no compound faults", "")
            .replace("no faults", "")
            .replace("0 faults", "")
            .replace("0 anomalies", "")
            .replace("below anomaly limit", "")
        val claimsFault = sanitized.contains("critical") ||
            sanitized.contains("stop immediately") ||
            sanitized.contains("pull over") ||
            sanitized.contains("overheat") ||
            sanitized.contains("short circuit") ||
            sanitized.contains("severe") ||
            sanitized.contains("thermal+vibration") ||
            sanitized.contains("caution") ||
            sanitized.contains("warning") ||
            sanitized.contains("anomaly") ||
            sanitized.contains("fault")

        if (isLiveNormal && claimsFault) return true

        val isLiveFaultActive = state.aiGrade == AiGrade.HIGH || state.aiGrade == AiGrade.CRITICAL || hasAnyAbnormalSensor
        val claimsHealthy = lower.contains("safe to drive") ||
            lower.contains("no active faults") ||
            lower.contains("no repair action needed") ||
            (lower.startsWith("normal") && !lower.contains("abnormal"))

        if (isLiveFaultActive && claimsHealthy) return true

        // If user specifically asks about battery and ESP32 gave an uninformative or mismatched answer, keep live.
        if (question.contains("battery", ignoreCase = true) && !batteryIsFaulty && lower.contains("fault")) {
            return true
        }

        return false
    }

    /**
     * Generates a live telemetry response from current sensor cards, AI grade, MSE, and diagnostics
     * without relying on static/predefined canned answers.
     */
    fun buildLiveTelemetryAnswer(question: String, state: EntropyUiState): String {
        val temp = state.sensors.firstOrNull { it.key == "TEMP" }
        val volt = state.sensors.firstOrNull { it.key == "VOLT" }
        val vib = state.sensors.firstOrNull { it.key == "VIB" }
        val curr = state.sensors.firstOrNull { it.key == "CURR" }
        val power = state.sensors.firstOrNull { it.key == "POWER" }
        val accel = state.sensors.firstOrNull { it.key == "ACCEL" }

        val wired = state.sensors.filter { it.isWired }
        val activeChannels = Integer.bitCount(state.validFlags and 0x1F)
        val abnormal = wired.filter {
            it.severity == TelemetrySeverity.CRITICAL || it.severity == TelemetrySeverity.WARNING
        }
        val isBad = state.aiGrade == AiGrade.HIGH ||
            state.aiGrade == AiGrade.CRITICAL ||
            state.systemStatus == SystemStatus.ANOMALY ||
            abnormal.isNotEmpty()

        val liveSummary = if (wired.isEmpty()) {
            "No wired sensors reporting"
        } else {
            wired.joinToString(", ") { "${it.label.lowercase(Locale.US).replaceFirstChar { c -> c.uppercase() }} ${it.valueText}" }
        }
        val abnormalSummary = abnormal.joinToString(", ") { "${it.label}: ${it.valueText} (${it.statusLine1})" }

        return when {
            question.contains("battery", ignoreCase = true) || question.contains("volt", ignoreCase = true) -> {
                when {
                    volt == null || !volt.isWired ->
                        "Battery sensor is currently UNWIRED (not connected). Live status: ${state.systemStatus.name}, MSE ${state.mseValue}."
                    volt.severity == TelemetrySeverity.CRITICAL ->
                        "CRITICAL BATTERY: ${volt.valueText} (${volt.statusLine1}). Safe operating range ${volt.minThreshold}–${volt.maxThreshold}."
                    volt.severity == TelemetrySeverity.WARNING ->
                        "WARNING BATTERY: ${volt.valueText} (${volt.statusLine1}). Nominal band 7.5–9.5V."
                    else ->
                        "NORMAL — Battery ${volt.valueText} (${volt.statusLine1}, normal band 7.5–9.5V)."
                }
            }
            question.contains("temp", ignoreCase = true) -> {
                if (temp == null || !temp.isWired) {
                    "Engine temperature sensor is currently UNWIRED."
                } else {
                    "Engine Temp ${temp.statusLine1} — ${temp.valueText} (${temp.statusLine2}). Limit ${temp.maxThreshold}."
                }
            }
            question.contains("electrical", ignoreCase = true) ||
                question.contains("current", ignoreCase = true) ||
                question.contains("power", ignoreCase = true) -> {
                val currWired = curr != null && curr.isWired
                val voltWired = volt != null && volt.isWired
                when {
                    !currWired && !voltWired ->
                        "Electrical sensors (Current & Voltage) are currently UNWIRED."
                    else -> {
                        val elecAbnormal = listOfNotNull(curr, volt, power)
                            .filter { it.isWired && (it.severity == TelemetrySeverity.CRITICAL || it.severity == TelemetrySeverity.WARNING) }
                        val readings = listOfNotNull(
                            volt?.takeIf { it.isWired }?.let { "Battery ${it.valueText} (${it.statusLine1})" },
                            curr?.takeIf { it.isWired }?.let { "Current ${it.valueText} (${it.statusLine1})" },
                            power?.takeIf { it.isWired }?.let { "Power ${it.valueText}" }
                        ).joinToString(", ")
                        if (elecAbnormal.isNotEmpty()) {
                            "ELECTRICAL WARNING: $readings — inspect load/charging rail."
                        } else {
                            "NORMAL electrical health — $readings."
                        }
                    }
                }
            }
            question.contains("safe", ignoreCase = true) -> {
                if (isBad) {
                    val reason = if (abnormalSummary.isNotEmpty()) abnormalSummary else "MSE ${state.mseValue} (${state.aiGrade.name})"
                    "CAUTION: ${state.aiGrade.name} anomaly active — $reason. Pull over safely and inspect."
                } else {
                    "NORMAL — Safe to operate. $liveSummary. MSE ${state.mseValue} (${(state.confidence * 100).toInt()}% confidence)."
                }
            }
            question.contains("wrong", ignoreCase = true) || question.contains("problem", ignoreCase = true) -> {
                when {
                    abnormal.isNotEmpty() ->
                        "FAULT DETECTED: $abnormalSummary. MSE ${state.mseValue} (${String.format(Locale.US, "%.2f×", state.mseRatio)} threshold)."
                    isBad ->
                        "ANOMALY (${state.aiGrade.name}): MSE ${state.mseValue} (${String.format(Locale.US, "%.2f×", state.mseRatio)} threshold), trend ${state.trend.name}."
                    else ->
                        "NORMAL — No active faults across $activeChannels active channel(s) ($liveSummary). MSE ${state.mseValue}."
                }
            }
            question.contains("severity", ignoreCase = true) ->
                "Severity ${String.format(Locale.US, "%.1f", state.severityScore)}/10 (${state.aiGrade.name}), MSE ${state.mseValue} (${String.format(Locale.US, "%.2f×", state.mseRatio)} of ${state.mseThreshold})."
            question.contains("fix", ignoreCase = true) -> {
                if (abnormal.isNotEmpty() || isBad) {
                    val steps = buildContextualFixes(
                        temp = temp?.takeIf { it.isWired }?.numericValue,
                        volt = volt?.takeIf { it.isWired }?.numericValue,
                        vib = vib?.takeIf { it.isWired }?.numericValue,
                        curr = curr?.takeIf { it.isWired }?.numericValue,
                        accel = accel?.takeIf { it.isWired }?.numericValue,
                        flags = state.validFlags,
                        grade = state.aiGrade
                    )
                    "ACTION: ${steps.joinToString(" | ") { it.instruction }}"
                } else {
                    "No repair action needed — all $activeChannels active channel(s) are NORMAL (MSE ${state.mseValue})."
                }
            }
            question.contains("trend", ignoreCase = true) ->
                "Trend is ${state.trend.name}. Live MSE ${state.mseValue} (${String.format(Locale.US, "%.2f×", state.mseRatio)} threshold)."
            question.contains("fusion", ignoreCase = true) -> {
                val activeFusion = state.fusion.tags.filter { it.severity != FusionChipSeverity.GREEN }
                when {
                    activeFusion.isNotEmpty() ->
                        "COMPOUND FUSION: ${activeFusion.joinToString(", ") { it.label }}."
                    abnormal.size >= 2 ->
                        "WARNING: Multi-channel anomaly across ${abnormal.joinToString(" + ") { it.label }}."
                    else ->
                        "NORMAL — No compound sensor faults active across live channels."
                }
            }
            question.contains("confidence", ignoreCase = true) ->
                "AI confidence ${(state.confidence * 100).toInt()}% across $activeChannels/5 active sensors (MSE ${state.mseValue})."
            question.contains("report", ignoreCase = true) ->
                "FULL CAR REPORT: $liveSummary | MSE ${state.mseValue} (${state.aiGrade.name}, ${String.format(Locale.US, "%.2f×", state.mseRatio)} thr)."
            question.contains("fault", ignoreCase = true) || question.contains("boot", ignoreCase = true) ->
                "Boot #${state.bootCount}: ${state.anomalyCount} anomalies, ${state.sensorFaultCount} sensor faults recorded."
            question.contains("diagnostic", ignoreCase = true) ->
                "SELF-DIAGNOSTIC: Watchdog ${if (state.watchdog.isHealthy == false) "FAULT (${state.watchdog.faultCode})" else "HEALTHY"}, threshold ${state.mseThreshold}, $activeChannels/5 sensors online, MSE ${state.mseValue}."
            else ->
                "LIVE ECU ${state.systemStatus.name}: Grade ${state.aiGrade.name}, $liveSummary, MSE ${state.mseValue}."
        }
    }
}
