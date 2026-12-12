package com.example.entropy

import com.example.entropy.ble.EspTelemetryPacket
import com.example.entropy.ble.EspTelemetryParser
import com.example.entropy.ble.JsonStreamFramer
import com.example.entropy.ble.TelemetryEvaluator
import com.example.entropy.data.RealCsvBaselineData
import com.example.entropy.data.SupabaseConfig
import com.example.entropy.model.AiGrade
import com.example.entropy.model.EntropyUiState
import com.example.entropy.model.FusionChipSeverity
import com.example.entropy.model.SelfTestStatus
import com.example.entropy.model.SensorCardData
import com.example.entropy.model.SystemStatus
import com.example.entropy.model.TelemetrySeverity
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test

class EspTelemetryFramerTest {

    @Test
    fun framerReassemblesSplitJsonChunks() {
        val framer = JsonStreamFramer()

        val first = framer.appendChunk("""{"type":"status","temperature":45.5,"mse":0.00""")
        assertTrue(first.isEmpty())

        val second = framer.appendChunk("""32,"grade":"NORMAL","flags":31}""")
        assertEquals(1, second.size)
        assertEquals(
            """{"type":"status","temperature":45.5,"mse":0.0032,"grade":"NORMAL","flags":31}""",
            second.first()
        )
    }

    @Test
    fun framerExtractsPlainStringsAndMultipleNewlineFrames() {
        val framer = JsonStreamFramer()

        val frames = framer.appendChunk("ACK:CALIBRATE_STARTED\n{\"ts\":4321,\"temp_c\":45.5}\r\n")
        assertEquals(listOf("ACK:CALIBRATE_STARTED", "{\"ts\":4321,\"temp_c\":45.5}"), frames)

        val plain = EspTelemetryParser.parse(frames[0])
        assertTrue(plain is EspTelemetryPacket.PlainString)
        assertEquals("ACK:CALIBRATE_STARTED", (plain as EspTelemetryPacket.PlainString).text)
    }

    @Test
    fun parsesSelfTestVariantsAccurately() {
        val pass = EspTelemetryParser.parseSelfTestText("SELFTEST: PASS MSE=0.0029")
        assertEquals(SelfTestStatus.PASS, pass.status)
        assertTrue(pass.mseText.contains("0.0029"))

        val warn = EspTelemetryParser.parseSelfTestText("SELFTEST: WARNING MSE=0.0112 above ceiling")
        assertEquals(SelfTestStatus.WARNING, warn.status)
        assertTrue(warn.mseText.contains("0.0112"))

        val fail = EspTelemetryParser.parseSelfTestText("SELFTEST: FAIL")
        assertEquals(SelfTestStatus.FAIL, fail.status)
    }

    @Test
    fun parsesFusionTagsAndHealthyState() {
        val compound = EspTelemetryParser.parseFusionText("FUSION: THERMAL+VIBRATION SUSPENSION_SHOCK Active=YES")
        assertEquals(2, compound.tags.size)
        assertEquals(FusionChipSeverity.RED, compound.tags[0].severity)
        assertEquals(FusionChipSeverity.ORANGE, compound.tags[1].severity)

        val clear = EspTelemetryParser.parseFusionText("FUSION: Active=NO")
        assertEquals(1, clear.tags.size)
        assertEquals(FusionChipSeverity.GREEN, clear.tags[0].severity)
        assertTrue(clear.tags[0].label.contains("No compound faults"))
    }

    @Test
    fun parsesWatchdogHealthAndFaultCodes() {
        val healthy = EspTelemetryParser.parseWatchdogText("WATCHDOG: Healthy=YES Fault=OK ReInitCount=0 ConsecErrors=0")
        assertEquals(true, healthy.isHealthy)
        assertEquals("OK", healthy.faultCode)
        assertEquals(0, healthy.reInitCount)

        val fault = EspTelemetryParser.parseWatchdogText("WATCHDOG: Healthy=NO Fault=FROZEN_MSE ReInitCount=2 ConsecErrors=5")
        assertEquals(false, fault.isHealthy)
        assertEquals("FROZEN_MSE", fault.faultCode)
        assertEquals(2, fault.reInitCount)
        assertEquals(5, fault.consecErrors)
        assertTrue(fault.faultDescription.contains("frozen", ignoreCase = true))
    }

    @Test
    fun translatesPrimaryFaultsToHumanLabels() {
        assertTrue(EspTelemetryParser.translatePrimaryFault("temperature").contains("ENGINE OVERHEAT"))
        assertTrue(EspTelemetryParser.translatePrimaryFault("voltage").contains("BATTERY FAILURE"))
        assertTrue(EspTelemetryParser.translatePrimaryFault("current").contains("SHORT CIRCUIT"))
        assertEquals("Engine Temp", EspTelemetryParser.primaryFaultShortLabel("temperature"))
    }

    @Test
    fun realCsvBaselineProduces695QuantizedSamples() {
        val samples = RealCsvBaselineData.generate695Samples()
        assertEquals(695, samples.size)
        assertEquals("2026-12-10T14:11:35", samples.first().isoTimestamp)
        assertEquals("2026-12-10T14:23:09", samples.last().isoTimestamp)
        assertTrue(samples.first().temperatureC in 30.0f..31.5f)
        assertTrue(samples.last().temperatureC in 44.5f..46.5f)
        // Verify 0.25°C MAX6675 quantization
        assertTrue(samples.all { ((it.temperatureC * 4f) % 1f) == 0f })
        assertFalse(samples.isEmpty())
    }

    @Test
    fun supabaseConfigUsesHttpsAndPublishableKeyOnly() {
        assertTrue(SupabaseConfig.SUPABASE_URL.startsWith("https://"))
        assertTrue(SupabaseConfig.SUPABASE_URL.endsWith(".supabase.co"))
        assertTrue(SupabaseConfig.SUPABASE_PUBLISHABLE_KEY.startsWith("sb_publishable_"))
        assertFalse(SupabaseConfig.SUPABASE_PUBLISHABLE_KEY.contains("sb_secret_"))
    }

    @Test
    fun normalizesAccelerometerMagnitudeAcrossAllHardwareUnits() {
        assertEquals(1.0f, EspTelemetryParser.normalizeAccelMagnitude(16384f), 0.01f)
        assertEquals(1.0f, EspTelemetryParser.normalizeAccelMagnitude(8192f), 0.01f)
        assertEquals(1.0f, EspTelemetryParser.normalizeAccelMagnitude(4096f), 0.01f)
        assertEquals(1.0f, EspTelemetryParser.normalizeAccelMagnitude(2048f), 0.01f)
        assertEquals(0.98f, EspTelemetryParser.normalizeAccelMagnitude(980f), 0.01f)
        assertEquals(1.00f, EspTelemetryParser.normalizeAccelMagnitude(9.80665f), 0.01f)
        assertEquals(1.00f, EspTelemetryParser.normalizeAccelMagnitude(1.0f), 0.01f)
    }

    @Test
    fun normalRawSensorsRemainNormalEvenAtRoomOrWarmTemp() {
        val coldRatio = TelemetryEvaluator.computeSensorMseRatio(
            temp = 24.0f, tempRate = 0.0f, vib = 0.03f, volt = 8.2f, curr = 1.5f, accel = 1.01f, flags = 31
        )
        assertTrue(coldRatio < 1.0f)
        assertEquals(AiGrade.NORMAL, TelemetryEvaluator.gradeFromRatio(coldRatio))

        val warmRatio = TelemetryEvaluator.computeSensorMseRatio(
            temp = 82.0f, tempRate = 0.1f, vib = 0.10f, volt = 8.4f, curr = 8.0f, accel = 1.03f, flags = 31
        )
        assertTrue(warmRatio < 1.0f)
        assertEquals(AiGrade.NORMAL, TelemetryEvaluator.gradeFromRatio(warmRatio))
    }

    @Test
    fun realSensorFaultsStillTriggerHighAndCriticalAnomalies() {
        val overheatRatio = TelemetryEvaluator.computeSensorMseRatio(
            temp = 105.0f, tempRate = 0.2f, vib = 0.45f, volt = 8.0f, curr = 10.0f, accel = 1.1f, flags = 31
        )
        assertEquals(AiGrade.CRITICAL, TelemetryEvaluator.gradeFromRatio(overheatRatio))

        val shockRatio = TelemetryEvaluator.computeSensorMseRatio(
            temp = 45.0f, tempRate = 0.0f, vib = 0.40f, volt = 8.2f, curr = 6.0f, accel = 1.60f, flags = 31
        )
        assertEquals(AiGrade.CRITICAL, TelemetryEvaluator.gradeFromRatio(shockRatio))
    }

    @Test
    fun falsePositiveHighMseStatusWithNominalSensorsNormalizesCleanly() {
        val statusPacket = EspTelemetryPacket.Status(
            temperature = 31.5f,
            vibration = 0.02f,
            accelMag = 1.00f,
            voltage = 8.20f,
            current = 1.20f,
            power = 9.84f,
            mse = 0.4500f,
            mseRatio = 52.7f,
            grade = AiGrade.CRITICAL,
            status = SystemStatus.ANOMALY,
            flags = 31,
            rawJson = "{}"
        )
        val evaluated = TelemetryEvaluator.evaluateStatusPacket(
            packet = statusPacket,
            validTemp = 31.5f,
            tempRate = 0.0f,
            flags = 31,
            currentThreshold = 0.008533f,
            previousMse = 0.0032f,
            previousRatio = 0.37f,
            previousConfidence = 0.85f
        )
        assertTrue(evaluated.suppressedFalsePositive)
        assertEquals(AiGrade.NORMAL, evaluated.grade)
        assertEquals(SystemStatus.NORMAL, evaluated.status)
        assertTrue(evaluated.mse < 0.008533f)
        assertTrue(evaluated.mseRatio < 1.0f)
    }

    @Test
    fun genuineAnomalyStatusWithAbnormalSensorsIsPreserved() {
        val anomalyPacket = EspTelemetryPacket.Status(
            temperature = 102.0f,
            vibration = 0.42f,
            accelMag = 1.24f,
            voltage = 7.60f,
            current = 14.8f,
            power = 112.48f,
            mse = 0.0280f,
            mseRatio = 3.29f,
            grade = AiGrade.HIGH,
            status = SystemStatus.ANOMALY,
            flags = 31,
            rawJson = "{}"
        )
        val evaluated = TelemetryEvaluator.evaluateStatusPacket(
            packet = anomalyPacket,
            validTemp = 102.0f,
            tempRate = 0.5f,
            flags = 31,
            currentThreshold = 0.008533f,
            previousMse = 0.0032f,
            previousRatio = 0.37f,
            previousConfidence = 0.85f
        )
        assertFalse(evaluated.suppressedFalsePositive)
        assertEquals(AiGrade.HIGH, evaluated.grade)
        assertEquals(SystemStatus.ANOMALY, evaluated.status)
        assertEquals(0.0280f, evaluated.mse, 0.0001f)
    }

    @Test
    fun unwiredZeroVoltageDoesNotCountAsHardwareFault() {
        assertEquals(0, TelemetryEvaluator.countHardwareFaults(temp = 32.0f, volt = 0.0f, curr = 0.0f, flags = 1))
        assertEquals(1, TelemetryEvaluator.countHardwareFaults(temp = 32.0f, volt = 6.2f, curr = 0.0f, flags = 5))
    }

    @Test
    fun staleCriticalBatteryResponseIsReplacedWithLiveTelemetryAnswer() {
        val healthyState = EntropyUiState(
            systemStatus = SystemStatus.NORMAL,
            aiGrade = AiGrade.NORMAL,
            mseValue = "0.0024",
            mseNumeric = 0.0024f,
            mseThreshold = "0.0085",
            mseThresholdNumeric = 0.0085f,
            mseRatio = 0.28f,
            confidence = 0.90f,
            validFlags = 5,
            hasLiveEspData = true,
            sensors = listOf(
                SensorCardData(
                    key = "TEMP",
                    label = "ENGINE TEMP",
                    valueText = "32.0°C",
                    statusLine1 = "COLD",
                    statusLine2 = "+0.0°C/s",
                    severity = TelemetrySeverity.COLD,
                    isWired = true,
                    numericValue = 32.0f,
                    minThreshold = "35.0°C",
                    maxThreshold = "100.0°C",
                    unit = "°C",
                    espCommandHint = "Engine temperature"
                ),
                SensorCardData(
                    key = "VOLT",
                    label = "BATTERY",
                    valueText = "8.20V",
                    statusLine1 = "HEALTHY",
                    statusLine2 = "7.5–9.5V",
                    severity = TelemetrySeverity.NOMINAL,
                    isWired = true,
                    numericValue = 8.20f,
                    minThreshold = "7.0V",
                    maxThreshold = "10.0V",
                    unit = "V",
                    espCommandHint = "Battery status"
                )
            )
        )

        assertTrue(
            TelemetryEvaluator.shouldReplaceStaleAiResponse(
                question = "Battery status",
                espAnswer = "CRITICAL BATTERY: 8.20V below 11.5V!",
                valid = true,
                state = healthyState
            )
        )
        val liveBatteryReply = TelemetryEvaluator.buildLiveTelemetryAnswer("Battery status", healthyState)
        assertTrue(liveBatteryReply.contains("NORMAL"))
        assertTrue(liveBatteryReply.contains("8.20V"))
        assertFalse(liveBatteryReply.contains("CRITICAL", ignoreCase = true))

        val liveSafeReply = TelemetryEvaluator.buildLiveTelemetryAnswer("Is it safe to drive?", healthyState)
        assertTrue(liveSafeReply.contains("NORMAL"))
        assertTrue(liveSafeReply.contains("32.0°C"))
        assertTrue(liveSafeReply.contains("8.20V"))
    }

    @Test
    fun liveBatteryCriticalConditionIsReportedAccurately() {
        val lowBatteryState = EntropyUiState(
            systemStatus = SystemStatus.ANOMALY,
            aiGrade = AiGrade.CRITICAL,
            mseValue = "0.0410",
            mseNumeric = 0.0410f,
            mseThreshold = "0.0085",
            mseThresholdNumeric = 0.0085f,
            mseRatio = 4.82f,
            validFlags = 4,
            hasLiveEspData = true,
            sensors = listOf(
                SensorCardData(
                    key = "VOLT",
                    label = "BATTERY",
                    valueText = "6.20V",
                    statusLine1 = "LOW BATTERY",
                    statusLine2 = "7.5–9.5V",
                    severity = TelemetrySeverity.CRITICAL,
                    isWired = true,
                    numericValue = 6.20f,
                    minThreshold = "7.0V",
                    maxThreshold = "10.0V",
                    unit = "V",
                    espCommandHint = "Battery status"
                )
            )
        )

        assertFalse(
            TelemetryEvaluator.shouldReplaceStaleAiResponse(
                question = "Battery status",
                espAnswer = "CRITICAL BATTERY: 6.20V (LOW BATTERY)",
                valid = true,
                state = lowBatteryState
            )
        )
        val liveReply = TelemetryEvaluator.buildLiveTelemetryAnswer("Battery status", lowBatteryState)
        assertTrue(liveReply.contains("CRITICAL BATTERY"))
        assertTrue(liveReply.contains("6.20V"))
    }
}
