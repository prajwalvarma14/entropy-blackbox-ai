package com.example.entropy.model

import androidx.compose.runtime.Immutable

enum class BleLinkStatus {
    CONNECTED,
    SCANNING,
    RECONNECTING,
    OFFLINE
}

enum class TelemetrySeverity {
    CRITICAL,
    WARNING,
    NOMINAL,
    COLD,
    HIGH_BLUE,
    UNWIRED
}

enum class AiGrade {
    NORMAL,
    LOW,
    MEDIUM,
    HIGH,
    CRITICAL
}

enum class TrendDirection {
    STABLE,
    RISING,
    FALLING,
    UNSTABLE
}

enum class SystemStatus {
    NORMAL,
    ANOMALY,
    PENDING,
    SENSOR_FAULT,
    AI_FAULT
}

enum class ChartTimeWindow(val label: String, val maxPoints: Int) {
    ONE_MIN("1 min", 60),
    FIVE_MIN("5 min", 300),
    FULL_SESSION("Full session", 3600)
}

@Immutable
data class BleNodeInfo(
    val id: String,
    val name: String,
    val nodeLabel: String,
    val macAddress: String,
    val rssiPercent: Int,
    val rssiDbm: Int = -62,
    val frequencyLabel: String,
    val firmwareVersion: String,
    val isConnected: Boolean,
    val isBlackBoxTarget: Boolean = false,
    val serviceUuid: String = "6E400001-B5A3-F393-E0A9-E50E24DCCA9E",
    val rxCharacteristicUuid: String = "6E400003-B5A3-F393-E0A9-E50E24DCCA9E",
    val txCharacteristicUuid: String = "6E400002-B5A3-F393-E0A9-E50E24DCCA9E"
)

@Immutable
data class SensorCardData(
    val key: String,
    val label: String,
    val valueText: String,
    val statusLine1: String,
    val statusLine2: String,
    val severity: TelemetrySeverity,
    val isWired: Boolean,
    val numericValue: Float? = null,
    val sparkline: List<Float> = emptyList(),
    val rateText: String = "",
    val minThreshold: String,
    val maxThreshold: String,
    val unit: String,
    val espCommandHint: String
)

@Immutable
data class TelemetrySamplePoint(
    val deviceTimestamp: String,
    val phoneTime: String,
    val tempC: Float? = null,
    val vibG: Float? = null,
    val accelG: Float? = null,
    val voltV: Float? = null,
    val currA: Float? = null,
    val powerW: Float? = null,
    val mse: Float? = null,
    val mseRatio: Float? = null,
    val grade: AiGrade = AiGrade.NORMAL,
    val isAnomaly: Boolean = false
)

@Immutable
data class FaultEvent(
    val id: String,
    val timestamp: String,
    val grade: AiGrade,
    val mse: Float,
    val threshold: Float,
    val mseRatio: Float,
    val confidence: Float,
    val primarySensor: String,
    val primaryLabel: String,
    val severityScore: Float,
    val trend: TrendDirection,
    val uptimeMs: Long,
    val bootCount: Int,
    val tempSnapshot: String,
    val vibSnapshot: String,
    val voltSnapshot: String,
    val currSnapshot: String,
    val accelSnapshot: String,
    val aiExplanation: String = ""
)

@Immutable
data class AiDiagnosticStep(
    val indexLabel: String,
    val instruction: String
)

@Immutable
data class AiChatMessage(
    val id: String,
    val questionId: Int? = null,
    val isUser: Boolean,
    val senderLabel: String = if (isUser) "OPERATOR" else "BLACKBOX AI",
    val text: String,
    val timestamp: String,
    val isValid: Boolean = true,
    val isPendingTyping: Boolean = false,
    val isTimeout: Boolean = false
)

@Immutable
data class BlePacketEntry(
    val timestamp: String,
    val direction: String, // "RX", "TX", or "SYS"
    val payload: String
)

@Immutable
data class AlertBannerState(
    val title: String,
    val message: String,
    val grade: AiGrade,
    val autoDismissMs: Long? = null
)

enum class SelfTestStatus { IDLE, RUNNING, PASS, WARNING, FAIL, TIMEOUT }

@Immutable
data class SelfTestState(
    val status: SelfTestStatus = SelfTestStatus.IDLE,
    val mseText: String = "",
    val detailText: String = "Tap to verify ESP32 AI inference pipeline.",
    val lastRunSummary: String = ""
)

enum class FusionChipSeverity { RED, ORANGE, GREEN }

@Immutable
data class FusionTag(
    val label: String,
    val severity: FusionChipSeverity
)

@Immutable
data class FusionState(
    val isChecking: Boolean = false,
    val tags: List<FusionTag> = emptyList(),
    val explanation: String = "Tap Check Compound Faults to query ESP32 sensor coupling.",
    val timedOut: Boolean = false
)

@Immutable
data class WatchdogState(
    val isChecking: Boolean = false,
    val isHealthy: Boolean? = null,
    val faultCode: String = "OK",
    val faultDescription: String = "No fault",
    val reInitCount: Int = 0,
    val consecErrors: Int = 0,
    val timedOut: Boolean = false,
    val rawText: String = ""
)

@Immutable
data class CalibrationState(
    val isCalibrating: Boolean = false,
    val sampleCount: Int = 0,
    val totalSamples: Int = 60,
    val nvsThreshold: Float = 0.008533f,
    val defaultThreshold: Float = 0.008533f,
    val isCalibratedSaved: Boolean = false,
    val statusMessage: String = ""
)

@Immutable
data class CloudSyncState(
    val isEnabled: Boolean = true,
    val isSyncing: Boolean = false,
    val isConnected: Boolean = false,
    val activeSessionId: String = "",
    val syncedSamplesCount: Int = 0,
    val syncedEventsCount: Int = 0,
    val pendingSamplesCount: Int = 0,
    val lastSyncTime: String = "",
    val lastError: String = ""
)

@Immutable
data class EntropyUiState(
    val appTitle: String = "ENTROPY",
    val nodeLabel: String = "// BLACKBOX_ESP32",
    val bleStatus: BleLinkStatus = BleLinkStatus.OFFLINE,
    val bleStatusMessage: String = "OFFLINE",
    val reconnectAttempt: Int = 0,
    val reconnectExhausted: Boolean = false,
    val hasBlePermissions: Boolean = false,
    val connectedDeviceName: String = "",
    val activeNodeId: String = "",
    val rememberedDeviceAddress: String = "",
    val rememberedDeviceName: String = "",
    val autoReconnect: Boolean = true,
    val connectedMtu: Int = 23,
    val detectedProtocol: String = "AUTO-DETECT",
    val signalPercent: Int = 0,
    val linkBand: String = "NUS BLE",
    val firmwareVersion: String = "FW v2.1",
    val systemStatus: SystemStatus = SystemStatus.NORMAL,
    val aiGrade: AiGrade = AiGrade.NORMAL,
    val mseValue: String = "0.0032",
    val mseNumeric: Float = 0.0032f,
    val mseThreshold: String = "0.0085",
    val mseThresholdNumeric: Float = 0.0085f,
    val mseRatio: Float = 0.37f,
    val confidence: Float = 0.63f,
    val severityScore: Float = 0.7f,
    val trend: TrendDirection = TrendDirection.STABLE,
    val validFlags: Int = 1, // bit 0=temp, 1=vib, 2=volt, 3=curr, 4=accel
    val isCriticalFault: Boolean = false,
    val waveformSamples: List<Float> = emptyList(),
    val telemetryHistory: List<TelemetrySamplePoint> = emptyList(),
    val fullSessionLog: List<TelemetrySamplePoint> = emptyList(),
    val chartTimeWindow: ChartTimeWindow = ChartTimeWindow.ONE_MIN,
    val hasLiveEspData: Boolean = false,
    val isDemoMode: Boolean = false,
    val demoPhaseLabel: String = "",
    val demoProgressIndex: Int = 0,
    val demoTotalSamples: Int = 695,
    val isSimulatingStream: Boolean = false,
    val lastEspString: String = "",
    val sensors: List<SensorCardData> = defaultSensors(),
    val aiFixSteps: List<AiDiagnosticStep> = defaultAiSteps(),
    val aiPromptDraft: String = "",
    val nextQuestionId: Int = 1,
    val availableNodes: List<BleNodeInfo> = emptyList(),
    val packetLog: List<BlePacketEntry> = defaultPacketLog(),
    val aiMessages: List<AiChatMessage> = defaultAiChat(),
    val chatClearedBanner: Boolean = false,
    val faultHistory: List<FaultEvent> = emptyList(),
    val anomalyCount: Int = 0,
    val sensorFaultCount: Int = 0,
    val bootCount: Int = 1,
    val sessionStartMs: Long = System.currentTimeMillis(),
    val activeAlertBanner: AlertBannerState? = null,
    val toastMessage: String? = null,
    val showCriticalOverlay: Boolean = false,
    val criticalAlertEvent: FaultEvent? = null,
    val selfTest: SelfTestState = SelfTestState(),
    val fusion: FusionState = FusionState(),
    val watchdog: WatchdogState = WatchdogState(),
    val calibration: CalibrationState = CalibrationState(),
    val cloudSync: CloudSyncState = CloudSyncState(),
    val soundAlertsEnabled: Boolean = true,
    val vibrationAlertsEnabled: Boolean = true,
    val backgroundAlertsEnabled: Boolean = true,
    val isWaveformLive: Boolean = true
)

private fun defaultSensors(): List<SensorCardData> = listOf(
    SensorCardData(
        key = "TEMP",
        label = "ENGINE TEMP",
        valueText = "30.5°C",
        statusLine1 = "COLD",
        statusLine2 = "+0.0°C/s",
        severity = TelemetrySeverity.COLD,
        isWired = true,
        numericValue = 30.5f,
        minThreshold = "40.0°C",
        maxThreshold = "105.0°C",
        unit = "°C",
        espCommandHint = "Engine temperature"
    ),
    SensorCardData(
        key = "VOLT",
        label = "BATTERY",
        valueText = "—",
        statusLine1 = "NO SENSOR",
        statusLine2 = "UNWIRED",
        severity = TelemetrySeverity.UNWIRED,
        isWired = false,
        minThreshold = "7.0V",
        maxThreshold = "10.0V",
        unit = "V",
        espCommandHint = "Battery status"
    ),
    SensorCardData(
        key = "VIB",
        label = "VIBRATION",
        valueText = "—",
        statusLine1 = "NO SENSOR",
        statusLine2 = "UNWIRED",
        severity = TelemetrySeverity.UNWIRED,
        isWired = false,
        minThreshold = "0.000g",
        maxThreshold = "0.350g",
        unit = "g",
        espCommandHint = "Sensor fusion"
    ),
    SensorCardData(
        key = "CURR",
        label = "CURRENT",
        valueText = "—",
        statusLine1 = "NO SENSOR",
        statusLine2 = "UNWIRED",
        severity = TelemetrySeverity.UNWIRED,
        isWired = false,
        minThreshold = "0.50A",
        maxThreshold = "22.00A",
        unit = "A",
        espCommandHint = "Electrical problem"
    ),
    SensorCardData(
        key = "POWER",
        label = "POWER",
        valueText = "—",
        statusLine1 = "NO SENSOR",
        statusLine2 = "UNWIRED",
        severity = TelemetrySeverity.UNWIRED,
        isWired = false,
        minThreshold = "0.0W",
        maxThreshold = "200.0W",
        unit = "W",
        espCommandHint = "Give me a full car report"
    ),
    SensorCardData(
        key = "ACCEL",
        label = "ACCEL MAG",
        valueText = "—",
        statusLine1 = "NO SENSOR",
        statusLine2 = "UNWIRED",
        severity = TelemetrySeverity.UNWIRED,
        isWired = false,
        minThreshold = "0.900g",
        maxThreshold = "1.250g",
        unit = "g",
        espCommandHint = "Sensor fusion"
    )
)

private fun defaultAiSteps(): List<AiDiagnosticStep> = listOf(
    AiDiagnosticStep("01.", "CONNECT BLACKBOX_ESP32 VIA BLE OR START DEMO MODE"),
    AiDiagnosticStep("02.", "MONITORING MAX6675 ENGINE TEMP @ 1 Hz"),
    AiDiagnosticStep("03.", "TAP CHIPS TO QUERY ECU OVER BLE JSON")
)

private fun defaultPacketLog(): List<BlePacketEntry> = listOf(
    BlePacketEntry("STANDBY", "SYS", "Ready for BLACKBOX_ESP32 NUS BLE or Demo Mode")
)

private fun defaultAiChat(): List<AiChatMessage> = listOf(
    AiChatMessage(
        id = "msg-init",
        isUser = false,
        senderLabel = "BLACKBOX AI",
        text = "ECU Companion ready. Tap a quick chip below to send {\"type\":\"question\",...} to BLACKBOX_ESP32 or start Demo Mode.",
        timestamp = "READY"
    )
)
