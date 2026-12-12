package com.example.entropy.ble

import android.content.Context
import android.media.AudioManager
import android.media.ToneGenerator
import android.os.Build
import android.os.VibrationEffect
import android.os.Vibrator
import android.os.VibratorManager
import com.example.entropy.data.EntropyPreferences
import com.example.entropy.data.RealCsvBaselineData
import com.example.entropy.data.SupabaseSyncManager
import com.example.entropy.model.AiChatMessage
import com.example.entropy.model.AiGrade
import com.example.entropy.model.AlertBannerState
import com.example.entropy.model.BleLinkStatus
import com.example.entropy.model.BleNodeInfo
import com.example.entropy.model.BlePacketEntry
import com.example.entropy.model.ChartTimeWindow
import com.example.entropy.model.CloudSyncState
import com.example.entropy.model.EntropyUiState
import com.example.entropy.model.FaultEvent
import com.example.entropy.model.FusionChipSeverity
import com.example.entropy.model.SelfTestState
import com.example.entropy.model.SelfTestStatus
import com.example.entropy.model.SensorCardData
import com.example.entropy.model.SystemStatus
import com.example.entropy.model.TelemetrySamplePoint
import com.example.entropy.model.TelemetrySeverity
import com.example.entropy.model.TrendDirection
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.Job
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.cancel
import kotlinx.coroutines.delay
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asStateFlow
import kotlinx.coroutines.flow.update
import kotlinx.coroutines.isActive
import kotlinx.coroutines.launch
import java.text.SimpleDateFormat
import java.util.Date
import java.util.Locale
import kotlin.math.abs
import kotlin.math.sin
import kotlin.math.sqrt

class EntropyController(
    private val context: Context
) {
    private val appContext = context.applicationContext
    private val scope = CoroutineScope(SupervisorJob() + Dispatchers.Main.immediate)
    private val prefs = EntropyPreferences(appContext)
    private val bleManager = EspBleManager(appContext)
    private val streamFramer = JsonStreamFramer()
    private val supabaseSync = SupabaseSyncManager(prefs.cloudSyncEnabled)

    private val timeFormatter = SimpleDateFormat("HH:mm:ss.SSS", Locale.US)
    private val shortTimeFormatter = SimpleDateFormat("HH:mm:ss", Locale.US)

    private val _uiState = MutableStateFlow(
        EntropyUiState(
            hasBlePermissions = BlePermissions.hasAllPermissions(appContext),
            rememberedDeviceAddress = prefs.lastDeviceAddress,
            rememberedDeviceName = prefs.lastDeviceName,
            autoReconnect = prefs.autoReconnect,
            soundAlertsEnabled = prefs.soundAlertsEnabled,
            vibrationAlertsEnabled = prefs.vibrationAlertsEnabled,
            backgroundAlertsEnabled = prefs.backgroundAlertsEnabled,
            bootCount = prefs.incrementAndGetBootCount(),
            selfTest = SelfTestState(
                lastRunSummary = prefs.lastSelfTestSummary
            ),
            cloudSync = CloudSyncState(
                isEnabled = prefs.cloudSyncEnabled
            )
        )
    )
    val uiState: StateFlow<EntropyUiState> = _uiState.asStateFlow()

    private var demoJob: Job? = null
    private var reconnectJob: Job? = null
    private var bannerDismissJob: Job? = null
    private var toastDismissJob: Job? = null
    private var selfTestTimeoutJob: Job? = null
    private var fusionTimeoutJob: Job? = null
    private var watchdogTimeoutJob: Job? = null
    private var calibrationPollJob: Job? = null
    private val questionTimeoutJobs = mutableMapOf<Int, Job>()

    private val sensorSparklines = mutableMapOf<String, MutableList<Float>>()
    private var lastTempValue: Float? = null
    private var lastTempTimestampMs: Long = 0L
    private var rawAccelBaseline: Float? = null
    private var lowMagStreak: Int = 0
    private var consecutiveRising = 0
    private var manualDisconnect = false
    private val pendingQuestions = mutableMapOf<Int, String>()

    private val csvBaseline by lazy { RealCsvBaselineData.generate695Samples() }

    init {
        val safeThreshold = TelemetryEvaluator.sanitizeThreshold(prefs.nvsThreshold)
        if (safeThreshold != prefs.nvsThreshold) {
            prefs.nvsThreshold = safeThreshold
        }
        _uiState.update { state ->
            state.copy(
                calibration = state.calibration.copy(
                    nvsThreshold = safeThreshold,
                    isCalibratedSaved = prefs.isCalibratedSaved
                ),
                mseThresholdNumeric = safeThreshold,
                mseThreshold = String.format(Locale.US, "%.4f", safeThreshold)
            )
        }
        scope.launch {
            supabaseSync.syncState.collect { sync ->
                _uiState.update { it.copy(cloudSync = sync) }
            }
        }
        observeBleManager()
        seedInitialCsvPreview()
        attemptInitialRememberedAutoConnect()
    }

    private fun attemptInitialRememberedAutoConnect() {
        val addr = prefs.lastDeviceAddress
        if (addr.isNotEmpty() && prefs.autoReconnect &&
            BlePermissions.hasConnectPermission(appContext) &&
            bleManager.isBluetoothAvailableAndEnabled()
        ) {
            scope.launch {
                delay(400L)
                if (_uiState.value.activeNodeId.isEmpty() && !_uiState.value.isDemoMode) {
                    appendPacketLog("SYS", "Auto-connecting remembered device $addr...")
                    _uiState.update {
                        it.copy(
                            bleStatus = BleLinkStatus.RECONNECTING,
                            bleStatusMessage = "RECONNECTING ${prefs.lastDeviceName.ifEmpty { addr }}..."
                        )
                    }
                    bleManager.connect(addr)
                }
            }
        }
    }

    private fun seedInitialCsvPreview() {
        val initialWindow = csvBaseline.take(60)
        val historyPoints = initialWindow.map { s ->
            TelemetrySamplePoint(
                deviceTimestamp = s.isoTimestamp,
                phoneTime = s.shortTime,
                tempC = s.temperatureC,
                mse = s.mse,
                mseRatio = s.mseRatio,
                grade = AiGrade.NORMAL,
                isAnomaly = false
            )
        }
        val spark = initialWindow.takeLast(10).map { it.temperatureC }.toMutableList()
        sensorSparklines["TEMP"] = spark

        val last = initialWindow.last()
        lastTempValue = last.temperatureC
        _uiState.update { state ->
            state.copy(
                telemetryHistory = historyPoints,
                fullSessionLog = historyPoints,
                waveformSamples = historyPoints.mapNotNull { it.mse },
                mseNumeric = last.mse,
                mseValue = String.format(Locale.US, "%.4f", last.mse),
                mseRatio = last.mseRatio,
                confidence = last.confidence,
                severityScore = last.score,
                systemStatus = SystemStatus.NORMAL,
                sensors = buildSixSensors(
                    temp = last.temperatureC,
                    rate = 0.0f,
                    vib = null,
                    accel = null,
                    volt = null,
                    curr = null,
                    pwr = null,
                    flags = 1
                )
            )
        }
    }

    fun refreshPermissions() {
        val granted = BlePermissions.hasAllPermissions(appContext)
        _uiState.update { it.copy(hasBlePermissions = granted) }
    }

    private fun observeBleManager() {
        scope.launch {
            bleManager.isScanning.collect { scanning ->
                _uiState.update { state ->
                    val nextStatus = when {
                        state.activeNodeId.isNotEmpty() || state.isDemoMode -> BleLinkStatus.CONNECTED
                        scanning -> BleLinkStatus.SCANNING
                        state.reconnectAttempt in 1..3 && !state.reconnectExhausted -> BleLinkStatus.RECONNECTING
                        else -> BleLinkStatus.OFFLINE
                    }
                    state.copy(
                        bleStatus = nextStatus,
                        bleStatusMessage = if (scanning) "SCANNING FOR BLACKBOX_ESP32..." else state.bleStatusMessage
                    )
                }
            }
        }

        scope.launch {
            bleManager.discoveredDevices.collect { devices ->
                _uiState.update { state ->
                    val mapped = devices.map { dev ->
                        val isActive = dev.address == state.activeNodeId && state.bleStatus == BleLinkStatus.CONNECTED
                        val isTarget = dev.name.equals("BLACKBOX_ESP32", ignoreCase = true) ||
                            dev.name.contains("BLACKBOX", ignoreCase = true) ||
                            dev.name.contains("ENTROPY", ignoreCase = true)
                        BleNodeInfo(
                            id = dev.address,
                            name = dev.name,
                            nodeLabel = "// ${dev.name.take(15)}",
                            macAddress = dev.address,
                            rssiPercent = dev.signalPercent,
                            rssiDbm = dev.rssi,
                            frequencyLabel = "NUS BLE",
                            firmwareVersion = if (isActive) state.firmwareVersion else "ESP32-WROOM-32",
                            isConnected = isActive,
                            isBlackBoxTarget = isTarget
                        )
                    }
                    state.copy(availableNodes = mapped)
                }
            }
        }

        scope.launch {
            bleManager.connectionEvent.collect { event ->
                when (event) {
                    BleConnectionEvent.Disconnected -> {
                        streamFramer.clear()
                        rawAccelBaseline = null
                        lowMagStreak = 0
                        lastTempValue = null
                        lastTempTimestampMs = 0L
                        val hadDevice = _uiState.value.activeNodeId.isNotEmpty()
                        _uiState.update { state ->
                            state.copy(
                                bleStatus = if (state.isDemoMode) BleLinkStatus.CONNECTED else BleLinkStatus.OFFLINE,
                                activeNodeId = "",
                                connectedDeviceName = "",
                                bleStatusMessage = if (state.isDemoMode) "DEMO MODE" else "OFFLINE",
                                hasLiveEspData = state.isDemoMode,
                                availableNodes = state.availableNodes.map { it.copy(isConnected = false) }
                            )
                        }
                        appendPacketLog("SYS", "BLE link disconnected")
                        if (hadDevice && !manualDisconnect && _uiState.value.autoReconnect && prefs.lastDeviceAddress.isNotEmpty()) {
                            startThreeAttemptReconnect(prefs.lastDeviceAddress)
                        } else if (hadDevice) {
                            showAlertBanner(
                                AlertBannerState(
                                    title = "DEVICE OFFLINE",
                                    message = "BLACKBOX_ESP32 disconnected.",
                                    grade = AiGrade.LOW,
                                    autoDismissMs = 5000L
                                )
                            )
                        }
                    }

                    is BleConnectionEvent.Connecting -> {
                        _uiState.update {
                            it.copy(
                                bleStatus = BleLinkStatus.RECONNECTING,
                                bleStatusMessage = "CONNECTING ${event.address}..."
                            )
                        }
                        appendPacketLog("SYS", "Connecting GATT -> ${event.address}")
                    }

                    is BleConnectionEvent.Connected -> {
                        reconnectJob?.cancel()
                        manualDisconnect = false
                        streamFramer.clear()
                        rawAccelBaseline = null
                        lowMagStreak = 0
                        lastTempValue = null
                        lastTempTimestampMs = 0L
                        stopDemoMode()

                        prefs.lastDeviceAddress = event.address
                        prefs.lastDeviceName = event.name

                        _uiState.update { state ->
                            state.copy(
                                bleStatus = BleLinkStatus.CONNECTED,
                                reconnectAttempt = 0,
                                reconnectExhausted = false,
                                activeNodeId = event.address,
                                connectedDeviceName = event.name,
                                rememberedDeviceAddress = event.address,
                                rememberedDeviceName = event.name,
                                nodeLabel = "// ${event.name.take(15).uppercase()}",
                                connectedMtu = event.mtu,
                                bleStatusMessage = "CONNECTED • MTU ${event.mtu}",
                                activeAlertBanner = null,
                                availableNodes = state.availableNodes.map { node ->
                                    node.copy(
                                        isConnected = node.macAddress == event.address,
                                        serviceUuid = event.serviceUuid,
                                        rxCharacteristicUuid = event.rxCharUuid,
                                        txCharacteristicUuid = event.txCharUuid
                                    )
                                }
                            )
                        }
                        appendPacketLog(
                            "SYS",
                            "CONNECTED ${event.name} (MTU ${event.mtu}) | RX=${event.rxCharUuid.take(8)} TX=${event.txCharUuid.take(8)}"
                        )
                        showToast("● Connected to ${event.name}")
                        val cur = _uiState.value
                        supabaseSync.startNewSession(
                            deviceName = event.name,
                            deviceAddress = event.address,
                            firmwareVersion = cur.firmwareVersion,
                            protocol = "BLACKBOX AI",
                            bootCount = cur.bootCount,
                            nvsThreshold = cur.calibration.nvsThreshold,
                            isDemoMode = false
                        )
                    }

                    is BleConnectionEvent.Error -> {
                        val wasAttempting = _uiState.value.reconnectAttempt in 1..3
                        _uiState.update {
                            it.copy(
                                bleStatus = when {
                                    it.activeNodeId.isNotEmpty() || it.isDemoMode -> BleLinkStatus.CONNECTED
                                    wasAttempting -> BleLinkStatus.RECONNECTING
                                    else -> BleLinkStatus.OFFLINE
                                },
                                bleStatusMessage = event.message
                            )
                        }
                        appendPacketLog("SYS", "ERR: ${event.message}")
                    }
                }
            }
        }

        scope.launch {
            bleManager.incomingChunks.collect { chunk ->
                handleIncomingChunk(chunk)
            }
        }
    }

    /**
     * Section 1 Auto-Reconnect:
     * Wait 2 seconds then auto-reconnect up to 3 attempts; stop after 3 failed attempts
     * and show "Tap to reconnect".
     */
    private fun startThreeAttemptReconnect(address: String) {
        reconnectJob?.cancel()
        reconnectJob = scope.launch {
            for (attempt in 1..3) {
                if (manualDisconnect || _uiState.value.activeNodeId.isNotEmpty() || _uiState.value.isDemoMode) {
                    return@launch
                }
                _uiState.update {
                    it.copy(
                        bleStatus = BleLinkStatus.RECONNECTING,
                        reconnectAttempt = attempt,
                        reconnectExhausted = false,
                        bleStatusMessage = "Reconnecting ($attempt/3)..."
                    )
                }
                delay(2_000L)
                if (manualDisconnect || _uiState.value.activeNodeId.isNotEmpty() || _uiState.value.isDemoMode) {
                    return@launch
                }
                if (BlePermissions.hasConnectPermission(appContext) && bleManager.isBluetoothAvailableAndEnabled()) {
                    appendPacketLog("SYS", "Auto-reconnect attempt $attempt/3 -> $address")
                    bleManager.connect(address)
                    delay(4_500L)
                    if (_uiState.value.activeNodeId.isNotEmpty()) return@launch
                } else {
                    break
                }
            }
            if (_uiState.value.activeNodeId.isEmpty() && !_uiState.value.isDemoMode) {
                _uiState.update {
                    it.copy(
                        bleStatus = BleLinkStatus.OFFLINE,
                        reconnectAttempt = 0,
                        reconnectExhausted = true,
                        bleStatusMessage = "Tap to reconnect"
                    )
                }
                appendPacketLog("SYS", "Auto-reconnect stopped after 3 failed attempts")
            }
        }
    }

    fun toggleScan() {
        refreshPermissions()
        if (bleManager.isScanning.value) {
            bleManager.stopScan()
            return
        }
        bleManager.startScan(10_000L).onFailure { err ->
            _uiState.update { it.copy(bleStatusMessage = err.message ?: "Scan failed") }
            appendPacketLog("SYS", "SCAN ERR: ${err.message}")
        }
    }

    fun connectToNode(node: BleNodeInfo) {
        refreshPermissions()
        stopDemoMode()
        if (node.isConnected) {
            disconnectBle()
            return
        }
        manualDisconnect = false
        reconnectJob?.cancel()
        _uiState.update { it.copy(reconnectAttempt = 0, reconnectExhausted = false) }
        bleManager.connect(
            macAddress = node.macAddress,
            serviceUuid = node.serviceUuid,
            notifyUuid = node.rxCharacteristicUuid,
            writeUuid = node.txCharacteristicUuid
        ).onFailure { err ->
            _uiState.update { it.copy(bleStatusMessage = err.message ?: "Connect failed") }
            appendPacketLog("SYS", "CONNECT ERR: ${err.message}")
        }
    }

    fun reconnectRememberedDevice() {
        val addr = _uiState.value.rememberedDeviceAddress
        if (addr.isEmpty()) return
        stopDemoMode()
        manualDisconnect = false
        reconnectJob?.cancel()
        _uiState.update {
            it.copy(
                reconnectAttempt = 1,
                reconnectExhausted = false,
                bleStatus = BleLinkStatus.RECONNECTING,
                bleStatusMessage = "Reconnecting..."
            )
        }
        bleManager.connect(addr).onFailure { err ->
            _uiState.update {
                it.copy(
                    bleStatus = BleLinkStatus.OFFLINE,
                    reconnectAttempt = 0,
                    reconnectExhausted = true,
                    bleStatusMessage = err.message ?: "Tap to reconnect"
                )
            }
        }
    }

    fun disconnectBle() {
        manualDisconnect = true
        reconnectJob?.cancel()
        calibrationPollJob?.cancel()
        bleManager.disconnect()
    }

    fun setAutoReconnect(enabled: Boolean) {
        prefs.autoReconnect = enabled
        _uiState.update { it.copy(autoReconnect = enabled) }
    }

    fun setSoundAlertsEnabled(enabled: Boolean) {
        prefs.soundAlertsEnabled = enabled
        _uiState.update { it.copy(soundAlertsEnabled = enabled) }
    }

    fun setVibrationAlertsEnabled(enabled: Boolean) {
        prefs.vibrationAlertsEnabled = enabled
        _uiState.update { it.copy(vibrationAlertsEnabled = enabled) }
    }

    fun setBackgroundAlertsEnabled(enabled: Boolean) {
        prefs.backgroundAlertsEnabled = enabled
        _uiState.update { it.copy(backgroundAlertsEnabled = enabled) }
    }

    fun setCloudSyncEnabled(enabled: Boolean) {
        prefs.cloudSyncEnabled = enabled
        supabaseSync.setEnabled(enabled)
        _uiState.update { it.copy(cloudSync = it.cloudSync.copy(isEnabled = enabled)) }
    }

    fun syncCloudNow() {
        val state = _uiState.value
        if (state.cloudSync.activeSessionId.isEmpty()) {
            supabaseSync.startNewSession(
                deviceName = state.connectedDeviceName.ifEmpty { if (state.isDemoMode) "DEMO_BLACKBOX" else "ENTROPY_LOCAL" },
                deviceAddress = state.activeNodeId.ifEmpty { if (state.isDemoMode) "DEMO" else "LOCAL" },
                firmwareVersion = state.firmwareVersion,
                protocol = state.detectedProtocol,
                bootCount = state.bootCount,
                nvsThreshold = state.calibration.nvsThreshold,
                isDemoMode = state.isDemoMode
            )
        }
        supabaseSync.syncNowAndTest()
    }

    fun setChartTimeWindow(window: ChartTimeWindow) {
        _uiState.update { it.copy(chartTimeWindow = window) }
    }

    fun dismissAlertBanner() {
        bannerDismissJob?.cancel()
        _uiState.update { it.copy(activeAlertBanner = null) }
    }

    fun dismissCriticalOverlay() {
        _uiState.update { it.copy(showCriticalOverlay = false) }
    }

    fun dismissToast() {
        toastDismissJob?.cancel()
        _uiState.update { it.copy(toastMessage = null) }
    }

    fun updatePromptDraft(value: String) {
        _uiState.update { it.copy(aiPromptDraft = value) }
    }

    private fun showToast(message: String, durationMs: Long = 3000L) {
        toastDismissJob?.cancel()
        _uiState.update { it.copy(toastMessage = message) }
        toastDismissJob = scope.launch {
            delay(durationMs)
            _uiState.update { it.copy(toastMessage = null) }
        }
    }

    private fun showAlertBanner(banner: AlertBannerState) {
        bannerDismissJob?.cancel()
        _uiState.update { it.copy(activeAlertBanner = banner) }
        val autoMs = banner.autoDismissMs
        if (autoMs != null) {
            bannerDismissJob = scope.launch {
                delay(autoMs)
                _uiState.update { it.copy(activeAlertBanner = null) }
            }
        }
    }

    /**
     * Section 5: Car Assistant Q&A
     * Sends {"type":"question","id":N,"message":"..."}\n over BLE,
     * shows typing indicator, and enforces a 10-second timeout.
     */
    fun sendQuestionToEsp(rawQuestion: String = _uiState.value.aiPromptDraft): Boolean {
        val clean = rawQuestion.trim()
        if (clean.isEmpty()) return false

        val qId = _uiState.value.nextQuestionId
        val jsonPayload = EspTelemetryParser.buildQuestionJson(qId, clean)
        val nowShort = shortTimeFormatter.format(Date())
        pendingQuestions[qId] = clean

        _uiState.update { state ->
            val userMsg = AiChatMessage(
                id = "q-$qId-${System.nanoTime()}",
                questionId = qId,
                isUser = true,
                senderLabel = "OPERATOR #$qId",
                text = clean,
                timestamp = nowShort
            )
            val typingMsg = AiChatMessage(
                id = "typing-$qId",
                questionId = qId,
                isUser = false,
                senderLabel = "BLACKBOX AI",
                text = "...",
                timestamp = nowShort,
                isPendingTyping = true
            )
            val combined = state.aiMessages + userMsg + typingMsg
            val trimmed = combined.takeLast(40) // max 20 Q&A pairs
            state.copy(
                aiPromptDraft = "",
                nextQuestionId = qId + 1,
                aiMessages = trimmed,
                chatClearedBanner = state.chatClearedBanner || combined.size > 40
            )
        }

        // Start response timeout (uses live telemetry fallback if device is streaming raw sensors or busy)
        val timeoutMs = if (_uiState.value.hasLiveEspData) {
            4_000L
        } else {
            10_000L
        }
        questionTimeoutJobs[qId]?.cancel()
        questionTimeoutJobs[qId] = scope.launch {
            delay(timeoutMs)
            val asked = pendingQuestions.remove(qId) ?: clean
            var resolvedText = "⏱ No response — device may be busy."
            var resolvedValid = false
            var resolvedTimeout = true

            _uiState.update { state ->
                val useLiveFallback = state.hasLiveEspData || state.isDemoMode
                if (useLiveFallback) {
                    resolvedText = TelemetryEvaluator.buildLiveTelemetryAnswer(asked, state)
                    resolvedValid = true
                    resolvedTimeout = false
                }
                val updated = state.aiMessages.map { msg ->
                    if (msg.id == "typing-$qId") {
                        msg.copy(
                            text = resolvedText,
                            isPendingTyping = false,
                            isTimeout = resolvedTimeout,
                            isValid = resolvedValid
                        )
                    } else msg
                }
                state.copy(
                    lastEspString = if (useLiveFallback) resolvedText else state.lastEspString,
                    aiMessages = updated
                )
            }
            supabaseSync.uploadQaLog(
                questionId = qId,
                questionText = asked,
                answerText = resolvedText,
                isValid = resolvedValid,
                isTimeout = resolvedTimeout
            )
            questionTimeoutJobs.remove(qId)
        }

        if (_uiState.value.activeNodeId.isNotEmpty()) {
            val res = bleManager.sendString(jsonPayload, appendNewline = true)
            res.onSuccess { appendPacketLog("TX", jsonPayload) }
                .onFailure { err -> appendPacketLog("SYS", "TX ERR: ${err.message}") }
            return res.isSuccess
        }

        appendPacketLog("TX", jsonPayload)
        if (_uiState.value.isDemoMode) {
            scope.launch {
                delay(320L)
                val reply = TelemetryEvaluator.buildLiveTelemetryAnswer(clean, _uiState.value)
                val simReplyJson = """{"type":"response","id":$qId,"answer":"${reply.replace("\"", "'")}","valid":true}"""
                handleIncomingChunk("$simReplyJson\n")
            }
            return true
        }

        // Offline fallback (cancel timer and inform immediately)
        questionTimeoutJobs.remove(qId)?.cancel()
        pendingQuestions.remove(qId)
        _uiState.update { state ->
            val updated = state.aiMessages.map { msg ->
                if (msg.id == "typing-$qId") {
                    msg.copy(
                        text = "⚠ Device offline. Connect BLACKBOX_ESP32 or tap Demo Mode on Connect screen.",
                        isPendingTyping = false,
                        isValid = false
                    )
                } else msg
            }
            state.copy(aiMessages = updated)
        }
        return false
    }

    // ─────────────────────────────────────────────────────────────────────────────
    // Section 8: AI Self-Test ("ai selftest\n", 15s timeout)
    // ─────────────────────────────────────────────────────────────────────────────
    fun runAiSelfTest() {
        selfTestTimeoutJob?.cancel()
        _uiState.update {
            it.copy(
                selfTest = it.selfTest.copy(
                    status = SelfTestStatus.RUNNING,
                    mseText = "Running inference self-test...",
                    detailText = "Sending ai selftest to ESP32..."
                )
            )
        }
        selfTestTimeoutJob = scope.launch {
            delay(15_000L)
            _uiState.update {
                it.copy(
                    selfTest = it.selfTest.copy(
                        status = SelfTestStatus.TIMEOUT,
                        mseText = "Timeout",
                        detailText = "⏱ Self-test timed out. Check connection."
                    )
                )
            }
        }

        if (_uiState.value.activeNodeId.isNotEmpty()) {
            bleManager.sendString("ai selftest", appendNewline = true)
            appendPacketLog("TX", "ai selftest")
        } else if (_uiState.value.isDemoMode) {
            appendPacketLog("TX", "ai selftest")
            scope.launch {
                delay(700L)
                handleIncomingChunk("SELFTEST: PASS MSE=0.0029\n")
            }
        } else {
            selfTestTimeoutJob?.cancel()
            _uiState.update {
                it.copy(
                    selfTest = it.selfTest.copy(
                        status = SelfTestStatus.TIMEOUT,
                        mseText = "Offline",
                        detailText = "Connect BLACKBOX_ESP32 or start Demo Mode first."
                    )
                )
            }
        }
    }

    // ─────────────────────────────────────────────────────────────────────────────
    // Section 9: Sensor Fusion ("fusion\n", 10s timeout)
    // ─────────────────────────────────────────────────────────────────────────────
    fun runSensorFusionCheck() {
        fusionTimeoutJob?.cancel()
        _uiState.update {
            it.copy(
                fusion = it.fusion.copy(
                    isChecking = true,
                    timedOut = false,
                    explanation = "Querying ESP32 sensor fusion engine..."
                )
            )
        }
        fusionTimeoutJob = scope.launch {
            delay(10_000L)
            _uiState.update {
                it.copy(
                    fusion = it.fusion.copy(
                        isChecking = false,
                        timedOut = true,
                        explanation = "⏱ Sensor fusion check timed out."
                    )
                )
            }
        }

        if (_uiState.value.activeNodeId.isNotEmpty()) {
            bleManager.sendString("fusion", appendNewline = true)
            appendPacketLog("TX", "fusion")
        } else if (_uiState.value.isDemoMode) {
            appendPacketLog("TX", "fusion")
            scope.launch {
                delay(450L)
                val line = if (_uiState.value.aiGrade == AiGrade.HIGH || _uiState.value.aiGrade == AiGrade.CRITICAL) {
                    "FUSION: THERMAL+VIBRATION Active=YES"
                } else {
                    "FUSION: Active=NO"
                }
                handleIncomingChunk("$line\n")
            }
        } else {
            fusionTimeoutJob?.cancel()
            _uiState.update {
                it.copy(
                    fusion = it.fusion.copy(
                        isChecking = false,
                        timedOut = true,
                        explanation = "Offline — connect BLACKBOX_ESP32 or enable Demo Mode."
                    )
                )
            }
        }
    }

    // ─────────────────────────────────────────────────────────────────────────────
    // Section 10: Calibration ("calibrate start\n", 3s poll "calibrate status\n")
    // ─────────────────────────────────────────────────────────────────────────────
    fun startCalibration() {
        calibrationPollJob?.cancel()
        _uiState.update {
            it.copy(
                calibration = it.calibration.copy(
                    isCalibrating = true,
                    sampleCount = 0,
                    totalSamples = 60,
                    statusMessage = "Collecting baseline samples (0/60)..."
                )
            )
        }

        if (_uiState.value.activeNodeId.isNotEmpty()) {
            bleManager.sendString("calibrate start", appendNewline = true)
            appendPacketLog("TX", "calibrate start")
            calibrationPollJob = scope.launch {
                while (isActive && _uiState.value.calibration.isCalibrating) {
                    delay(3_000L)
                    if (!_uiState.value.calibration.isCalibrating) break
                    bleManager.sendString("calibrate status", appendNewline = true)
                    appendPacketLog("TX", "calibrate status")
                }
            }
        } else {
            appendPacketLog("TX", "calibrate start")
            calibrationPollJob = scope.launch {
                for (step in 1..60) {
                    if (!isActive || !_uiState.value.calibration.isCalibrating) break
                    delay(120L)
                    if (step % 5 == 0 || step == 60) {
                        handleIncomingChunk("CALIBRATE: $step/60 samples\n")
                    }
                }
                if (_uiState.value.calibration.isCalibrating) {
                    handleIncomingChunk("CALIBRATE: Threshold updated to 0.008500 (saved to NVS)\n")
                }
            }
        }
    }

    fun abortCalibration() {
        calibrationPollJob?.cancel()
        _uiState.update {
            it.copy(
                calibration = it.calibration.copy(
                    isCalibrating = false,
                    sampleCount = 0,
                    statusMessage = "Calibration aborted."
                )
            )
        }
        if (_uiState.value.activeNodeId.isNotEmpty()) {
            bleManager.sendString("calibrate abort", appendNewline = true)
            appendPacketLog("TX", "calibrate abort")
        } else {
            appendPacketLog("TX", "calibrate abort")
        }
    }

    fun checkCalibrationStatus() {
        if (_uiState.value.activeNodeId.isNotEmpty()) {
            bleManager.sendString("calibration status", appendNewline = true)
            appendPacketLog("TX", "calibration status")
        } else {
            val thr = _uiState.value.calibration.nvsThreshold
            val def = _uiState.value.calibration.defaultThreshold
            _uiState.update {
                it.copy(
                    calibration = it.calibration.copy(
                        statusMessage = String.format(
                            Locale.US,
                            "Threshold: %.6f (%s)",
                            thr,
                            if (it.calibration.isCalibratedSaved) "Saved to NVS" else "Default %.6f".format(Locale.US, def)
                        )
                    )
                )
            }
        }
    }

    // ─────────────────────────────────────────────────────────────────────────────
    // Section 11: Watchdog Status ("watchdog status\n", 10s timeout)
    // ─────────────────────────────────────────────────────────────────────────────
    fun checkWatchdogStatus() {
        watchdogTimeoutJob?.cancel()
        _uiState.update {
            it.copy(watchdog = it.watchdog.copy(isChecking = true, timedOut = false))
        }
        watchdogTimeoutJob = scope.launch {
            delay(10_000L)
            _uiState.update {
                it.copy(watchdog = it.watchdog.copy(isChecking = false, timedOut = true))
            }
        }

        if (_uiState.value.activeNodeId.isNotEmpty()) {
            bleManager.sendString("watchdog status", appendNewline = true)
            appendPacketLog("TX", "watchdog status")
        } else if (_uiState.value.isDemoMode) {
            appendPacketLog("TX", "watchdog status")
            scope.launch {
                delay(400L)
                handleIncomingChunk("WATCHDOG: Healthy=YES Fault=OK ReInitCount=0 ConsecErrors=0\n")
            }
        } else {
            watchdogTimeoutJob?.cancel()
            _uiState.update {
                it.copy(
                    watchdog = it.watchdog.copy(
                        isChecking = false,
                        timedOut = true,
                        faultDescription = "Device offline"
                    )
                )
            }
        }
    }

    fun sendRawStringCommand(command: String): Boolean {
        val clean = command.trim()
        if (clean.isEmpty()) return false
        if (_uiState.value.activeNodeId.isNotEmpty()) {
            val res = bleManager.sendString(clean, appendNewline = true)
            res.onSuccess { appendPacketLog("TX", clean) }
                .onFailure { err -> appendPacketLog("SYS", "TX ERR: ${err.message}") }
            return res.isSuccess
        }
        appendPacketLog("TX", clean)
        return false
    }

    fun toggleWaveformLive() {
        _uiState.update { it.copy(isWaveformLive = !it.isWaveformLive) }
    }

    fun injectTestAlert(critical: Boolean) {
        val gradeStr = if (critical) "CRITICAL" else "HIGH"
        val score = if (critical) 9.4f else 7.8f
        val mse = if (critical) 0.0524f else 0.0280f
        val json = String.format(
            Locale.US,
            """{"type":"alert","mse":%.4f,"threshold":0.0085,"mse_ratio":%.2f,"grade":"%s","score":%.1f,"primary":"temperature","status":"ANOMALY","uptime_ms":34210}""",
            mse,
            mse / 0.0085f,
            gradeStr,
            score
        )
        handleIncomingChunk("$json\n")
    }

    // ─────────────────────────────────────────────────────────────────────────────
    // Section 12: 3-Phase Demo Mode
    // Phase 1 (1–30s): Cold Start (30.5 -> 45.5°C, 13.9V±0.3V, 0.08g±0.02g, 6.5A±1.2A)
    // Phase 2 (31–45s): Anomaly Injection (102°C, MSE 0.028, HIGH 7.8/10, THERMAL+VIBRATION)
    // Phase 3 (46–60s): Recovery (85°C, NORMAL, "✅ System recovered" toast)
    // ─────────────────────────────────────────────────────────────────────────────
    fun toggleDemoMode() {
        if (_uiState.value.isDemoMode) {
            stopDemoMode()
        } else {
            startDemoMode()
        }
    }

    fun startDemoMode() {
        if (demoJob != null) return
        manualDisconnect = true
        reconnectJob?.cancel()
        bleManager.disconnect()

        _uiState.update {
            it.copy(
                isDemoMode = true,
                isSimulatingStream = true,
                bleStatus = BleLinkStatus.CONNECTED,
                detectedProtocol = "DEMO MODE (3-PHASE)",
                bleStatusMessage = "DEMO MODE • 6-CH ECU STREAM",
                nodeLabel = "// DEMO BLACKBOX",
                demoPhaseLabel = "PHASE 1: COLD START",
                demoProgressIndex = 0,
                demoTotalSamples = 60
            )
        }
        val demoState = _uiState.value
        supabaseSync.startNewSession(
            deviceName = "DEMO_BLACKBOX",
            deviceAddress = "DEMO",
            firmwareVersion = demoState.firmwareVersion,
            protocol = "DEMO MODE (3-PHASE)",
            bootCount = demoState.bootCount,
            nvsThreshold = demoState.calibration.nvsThreshold,
            isDemoMode = true
        )
        appendPacketLog("SYS", "Started 3-Phase Demo Mode (Cold Start -> Anomaly -> Recovery)")

        demoJob = scope.launch {
            var tick = 0
            while (isActive) {
                val cycleSec = (tick % 60) + 1 // 1..60
                when {
                    cycleSec <= 30 -> {
                        // Phase 1: Cold Start 30.5°C -> 45.5°C mapped across 30 ticks
                        val csvTemp = 30.5f + ((cycleSec - 1) / 29f) * 15.0f
                        val volt = 8.2f + 0.3f * sin(cycleSec * 0.45f)
                        val vib = (0.08f + 0.02f * sin(cycleSec * 0.7f)).coerceAtLeast(0.01f)
                        val curr = 6.5f + 1.2f * sin(cycleSec * 0.35f)
                        val accel = 1.00f + 0.02f * sin(cycleSec * 0.6f)
                        val power = volt * curr
                        val mse = (0.0022f + 0.0014f * abs(sin(cycleSec * 0.25f))).coerceIn(0.0020f, 0.0040f)
                        val ratio = mse / 0.0085f

                        _uiState.update {
                            it.copy(
                                demoPhaseLabel = "PHASE 1: COLD START (${cycleSec}/30s)",
                                demoProgressIndex = cycleSec
                            )
                        }
                        emitDemoStatus(
                            temp = ((csvTemp * 4f).toInt() / 4f), // 0.25°C steps
                            vib = vib,
                            accel = accel,
                            volt = volt,
                            curr = curr,
                            power = power,
                            mse = mse,
                            ratio = ratio,
                            conf = 0.86f,
                            score = 0.7f,
                            grade = "NORMAL",
                            trend = if (cycleSec < 22) "RISING" else "STABLE",
                            status = "NORMAL",
                            flags = 31
                        )
                    }
                    cycleSec <= 45 -> {
                        // Phase 2: Anomaly Injection (102°C, MSE 0.028, HIGH 7.8/10)
                        val temp = 102.0f + 0.8f * sin(cycleSec * 0.5f)
                        val vib = 0.42f + 0.05f * abs(sin(cycleSec * 0.9f))
                        val accel = 1.24f + 0.06f * abs(sin(cycleSec * 0.8f))
                        val volt = 7.6f
                        val curr = 14.8f
                        val power = volt * curr
                        val mse = 0.0280f
                        val ratio = mse / 0.0085f

                        _uiState.update {
                            it.copy(
                                demoPhaseLabel = "PHASE 2: ANOMALY (${cycleSec - 30}/15s)",
                                demoProgressIndex = cycleSec
                            )
                        }
                        emitDemoStatus(
                            temp = temp,
                            vib = vib,
                            accel = accel,
                            volt = volt,
                            curr = curr,
                            power = power,
                            mse = mse,
                            ratio = ratio,
                            conf = 0.94f,
                            score = 7.8f,
                            grade = "HIGH",
                            trend = "RISING",
                            status = "ANOMALY",
                            flags = 31
                        )
                        if (cycleSec == 32) {
                            val alertJson = String.format(
                                Locale.US,
                                """{"type":"alert","mse":0.0280,"threshold":0.0085,"mse_ratio":%.2f,"grade":"HIGH","score":7.8,"primary":"temperature","status":"ANOMALY","uptime_ms":%d}""",
                                ratio,
                                tick * 1000L
                            )
                            handleIncomingChunk("$alertJson\n")
                            handleIncomingChunk("FUSION: THERMAL+VIBRATION Active=YES\n")
                        }
                    }
                    else -> {
                        // Phase 3: Recovery (85°C -> 65°C, NORMAL)
                        val prog = (cycleSec - 45) / 15f
                        val temp = 85.0f - prog * 20.0f
                        val volt = 8.2f
                        val vib = 0.08f
                        val curr = 6.5f
                        val accel = 1.00f
                        val power = volt * curr
                        val mse = 0.0030f
                        val ratio = mse / 0.0085f

                        _uiState.update {
                            it.copy(
                                demoPhaseLabel = "PHASE 3: RECOVERY (${cycleSec - 45}/15s)",
                                demoProgressIndex = cycleSec
                            )
                        }
                        emitDemoStatus(
                            temp = temp,
                            vib = vib,
                            accel = accel,
                            volt = volt,
                            curr = curr,
                            power = power,
                            mse = mse,
                            ratio = ratio,
                            conf = 0.91f,
                            score = 0.8f,
                            grade = "NORMAL",
                            trend = "FALLING",
                            status = "NORMAL",
                            flags = 31
                        )
                        if (cycleSec == 46) {
                            showToast("✅ System recovered")
                            handleIncomingChunk("FUSION: Active=NO\n")
                        }
                    }
                }
                tick++
                delay(1_000L)
            }
        }
    }

    private fun emitDemoStatus(
        temp: Float,
        vib: Float,
        accel: Float,
        volt: Float,
        curr: Float,
        power: Float,
        mse: Float,
        ratio: Float,
        conf: Float,
        score: Float,
        grade: String,
        trend: String,
        status: String,
        flags: Int
    ) {
        val statusJson = String.format(
            Locale.US,
            """{"type":"status","temperature":%.2f,"vibration":%.3f,"accel_mag":%.3f,"voltage":%.2f,"current":%.2f,"power":%.1f,"mse":%.4f,"mse_ratio":%.2f,"confidence":%.2f,"score":%.1f,"grade":"%s","trend":"%s","status":"%s","flags":%d}""",
            temp, vib, accel, volt, curr, power, mse, ratio, conf, score, grade, trend, status, flags
        )
        handleIncomingChunk("$statusJson\n")
    }

    fun stopDemoMode() {
        demoJob?.cancel()
        demoJob = null
        _uiState.update { state ->
            state.copy(
                isDemoMode = false,
                isSimulatingStream = false,
                demoPhaseLabel = "",
                bleStatus = if (state.activeNodeId.isNotEmpty()) BleLinkStatus.CONNECTED else BleLinkStatus.OFFLINE,
                bleStatusMessage = if (state.activeNodeId.isNotEmpty()) "CONNECTED" else "OFFLINE"
            )
        }
    }

    fun handleIncomingChunk(chunk: String) {
        val frames = streamFramer.appendChunk(chunk)
        for (frame in frames) {
            appendPacketLog("RX", frame)
            when (val packet = EspTelemetryParser.parse(frame)) {
                is EspTelemetryPacket.Status -> applyStatusPacket(packet)
                is EspTelemetryPacket.Alert -> applyAlertPacket(packet)
                is EspTelemetryPacket.Response -> applyResponsePacket(packet)
                is EspTelemetryPacket.RawSensorBle -> applyRawSensorPacket(packet)
                is EspTelemetryPacket.Calibration -> applyCalibrationPacket(packet)
                is EspTelemetryPacket.PlainString -> applyPlainString(packet.text)
            }
        }
    }

    private fun applyStatusPacket(p: EspTelemetryPacket.Status) {
        val nowMs = System.currentTimeMillis()
        val nowShort = shortTimeFormatter.format(Date(nowMs))

        val validTemp = p.temperature?.takeIf { it.isFinite() && it in -40.0f..300.0f }
        val tempRate = computeTempRateAndRecord(validTemp, nowMs)
        val effectiveFlags = p.flags ?: TelemetryEvaluator.inferFlagsFromStatus(p, _uiState.value.validFlags)

        // Update 10-point sparklines per wired sensor
        pushSparkline("TEMP", if ((effectiveFlags and 1) != 0) validTemp else null)
        pushSparkline("VOLT", if ((effectiveFlags and 4) != 0) p.voltage else null)
        pushSparkline("VIB", if ((effectiveFlags and 2) != 0) p.vibration else null)
        pushSparkline("CURR", if ((effectiveFlags and 8) != 0) p.current else null)
        pushSparkline("POWER", if ((effectiveFlags and 4) != 0 && (effectiveFlags and 8) != 0) p.power else null)
        pushSparkline("ACCEL", if ((effectiveFlags and 16) != 0) p.accelMag else null)

        var syncSample: TelemetrySamplePoint? = null
        var syncConfidence = 0f
        var syncScore = 0f
        var syncTrend = TrendDirection.STABLE
        var syncStatus = SystemStatus.NORMAL
        var syncFlags = 0
        var evaluatedBanner: AlertBannerState? = null
        var shouldClearBanner = false

        _uiState.update { state ->
            val flags = p.flags ?: TelemetryEvaluator.inferFlagsFromStatus(p, state.validFlags)
            val incomingThr = p.threshold?.takeIf { TelemetryEvaluator.isValidThreshold(it) }
            val evaluated = TelemetryEvaluator.evaluateStatusPacket(
                packet = p,
                validTemp = validTemp,
                tempRate = tempRate,
                flags = flags,
                currentThreshold = state.mseThresholdNumeric,
                previousMse = state.mseNumeric,
                previousRatio = state.mseRatio,
                previousConfidence = state.confidence
            )
            val threshold = evaluated.threshold
            val nextMse = evaluated.mse
            val nextRatio = evaluated.mseRatio
            val nextGrade = evaluated.grade
            val nextStatus = evaluated.status
            val nextScore = evaluated.severityScore
            val nextConfidence = evaluated.confidence

            val nextTrend = p.trend ?: state.trend

            if (nextTrend == TrendDirection.RISING && nextStatus == SystemStatus.ANOMALY) {
                consecutiveRising++
            } else {
                consecutiveRising = 0
            }

            val isAnomalyNow = nextStatus == SystemStatus.ANOMALY || nextGrade == AiGrade.HIGH || nextGrade == AiGrade.CRITICAL
            val newSample = TelemetrySamplePoint(
                deviceTimestamp = nowShort,
                phoneTime = nowShort,
                tempC = validTemp,
                vibG = p.vibration,
                accelG = p.accelMag,
                voltV = p.voltage,
                currA = p.current,
                powerW = p.power,
                mse = nextMse,
                mseRatio = nextRatio,
                grade = nextGrade,
                isAnomaly = isAnomalyNow
            )
            syncSample = newSample
            syncConfidence = nextConfidence
            syncScore = nextScore
            syncTrend = nextTrend
            syncStatus = nextStatus
            syncFlags = flags

            val updatedHistory = (state.telemetryHistory + newSample).takeLast(60)
            val updatedFullLog = (state.fullSessionLog + newSample).takeLast(3600)
            val updatedWaveform = if (state.isWaveformLive) {
                (state.waveformSamples + nextMse).takeLast(60)
            } else {
                state.waveformSamples
            }

            val updatedSensors = buildSixSensors(
                temp = validTemp,
                rate = tempRate,
                vib = p.vibration,
                accel = p.accelMag,
                volt = p.voltage,
                curr = p.current,
                pwr = p.power,
                flags = flags
            )

            val sensorFaultIncrement = TelemetryEvaluator.countHardwareFaults(
                temp = validTemp,
                volt = p.voltage,
                curr = p.current,
                flags = flags
            )
            evaluatedBanner = evaluateTelemetryBanner(
                temp = validTemp,
                volt = p.voltage,
                curr = p.current,
                grade = nextGrade,
                risingStreak = consecutiveRising,
                flags = flags
            )
            if (evaluatedBanner == null) {
                shouldClearBanner = true
            }

            val shouldClearCritical = nextGrade != AiGrade.CRITICAL

            state.copy(
                detectedProtocol = if (state.isDemoMode) state.detectedProtocol else "BLACKBOX AI",
                systemStatus = nextStatus,
                aiGrade = nextGrade,
                activeAlertBanner = if (shouldClearBanner) null else (evaluatedBanner ?: state.activeAlertBanner),
                showCriticalOverlay = if (shouldClearCritical) false else state.showCriticalOverlay,
                mseNumeric = nextMse,
                mseValue = String.format(Locale.US, "%.4f", nextMse),
                mseThresholdNumeric = threshold,
                mseThreshold = String.format(Locale.US, "%.4f", threshold),
                mseRatio = nextRatio,
                confidence = nextConfidence,
                severityScore = nextScore,
                trend = nextTrend,
                validFlags = flags,
                isCriticalFault = nextGrade == AiGrade.CRITICAL || nextGrade == AiGrade.HIGH,
                sensors = updatedSensors,
                telemetryHistory = updatedHistory,
                fullSessionLog = updatedFullLog,
                waveformSamples = updatedWaveform,
                hasLiveEspData = true,
                sensorFaultCount = state.sensorFaultCount + sensorFaultIncrement,
                aiFixSteps = TelemetryEvaluator.buildContextualFixes(
                    temp = validTemp,
                    volt = p.voltage,
                    vib = p.vibration,
                    curr = p.current,
                    accel = p.accelMag,
                    flags = flags,
                    grade = nextGrade
                ),
                calibration = if (incomingThr != null) state.calibration.copy(nvsThreshold = incomingThr) else state.calibration
            )
        }

        if (shouldClearBanner) {
            bannerDismissJob?.cancel()
        } else if (evaluatedBanner != null) {
            bannerDismissJob?.cancel()
            val autoMs = evaluatedBanner.autoDismissMs
            if (autoMs != null) {
                bannerDismissJob = scope.launch {
                    delay(autoMs)
                    _uiState.update { it.copy(activeAlertBanner = null) }
                }
            }
        }

        syncSample?.let { sample ->
            supabaseSync.queueTelemetrySample(
                sample = sample,
                confidence = syncConfidence,
                severityScore = syncScore,
                trend = syncTrend,
                systemStatus = syncStatus,
                validFlags = syncFlags,
                rawJson = p.rawJson
            )
        }
    }

    private fun applyAlertPacket(alert: EspTelemetryPacket.Alert) {
        val nowShort = shortTimeFormatter.format(Date())
        val currentSensors = _uiState.value.sensors
        fun snap(key: String) = currentSensors.firstOrNull { it.key == key }?.valueText ?: "—"
        val translatedPrimary = EspTelemetryParser.translatePrimaryFault(alert.primary)
        val shortPrimary = EspTelemetryParser.primaryFaultShortLabel(alert.primary)

        val effectiveThreshold = alert.threshold?.takeIf { TelemetryEvaluator.isValidThreshold(it) }
            ?: _uiState.value.mseThresholdNumeric

        val event = FaultEvent(
            id = "flt-${System.nanoTime()}",
            timestamp = nowShort,
            grade = alert.grade,
            mse = alert.mse,
            threshold = effectiveThreshold,
            mseRatio = alert.mseRatio,
            confidence = _uiState.value.confidence,
            primarySensor = alert.primary.uppercase(Locale.US),
            primaryLabel = shortPrimary,
            severityScore = alert.score,
            trend = _uiState.value.trend,
            uptimeMs = alert.uptimeMs,
            bootCount = _uiState.value.bootCount,
            tempSnapshot = snap("TEMP"),
            vibSnapshot = snap("VIB"),
            voltSnapshot = snap("VOLT"),
            currSnapshot = snap("CURR"),
            accelSnapshot = snap("ACCEL"),
            aiExplanation = "$translatedPrimary — MSE ${String.format(Locale.US, "%.4f", alert.mse)} (${String.format(Locale.US, "%.2f×", alert.mseRatio)} threshold)"
        )

        when (alert.grade) {
            AiGrade.CRITICAL -> {
                triggerAlertHapticsAndTone(isCritical = true)
            }
            AiGrade.HIGH -> {
                triggerAlertHapticsAndTone(isCritical = false)
                showAlertBanner(
                    AlertBannerState(
                        title = "HIGH ANOMALY // $translatedPrimary",
                        message = "MSE ${String.format(Locale.US, "%.4f", alert.mse)} (${String.format(Locale.US, "%.2f×", alert.mseRatio)} threshold)",
                        grade = AiGrade.HIGH,
                        autoDismissMs = null
                    )
                )
            }
            AiGrade.MEDIUM -> {
                showAlertBanner(
                    AlertBannerState(
                        title = "MEDIUM ANOMALY // $translatedPrimary",
                        message = "Severity ${String.format(Locale.US, "%.1f/10", alert.score)} — monitor closely.",
                        grade = AiGrade.MEDIUM,
                        autoDismissMs = 8_000L
                    )
                )
            }
            AiGrade.LOW -> {
                showToast("ℹ Low anomaly: $shortPrimary (${String.format(Locale.US, "%.2f×", alert.mseRatio)})")
            }
            AiGrade.NORMAL -> Unit
        }

        _uiState.update { state ->
            val updatedThreshold = alert.threshold?.takeIf { TelemetryEvaluator.isValidThreshold(it) }
            state.copy(
                systemStatus = alert.status,
                aiGrade = alert.grade,
                mseNumeric = alert.mse,
                mseValue = String.format(Locale.US, "%.4f", alert.mse),
                mseThresholdNumeric = updatedThreshold ?: state.mseThresholdNumeric,
                mseThreshold = String.format(Locale.US, "%.4f", updatedThreshold ?: state.mseThresholdNumeric),
                mseRatio = alert.mseRatio,
                severityScore = alert.score,
                isCriticalFault = alert.grade == AiGrade.CRITICAL || alert.grade == AiGrade.HIGH,
                faultHistory = (listOf(event) + state.faultHistory).take(200),
                anomalyCount = state.anomalyCount + 1,
                showCriticalOverlay = (alert.grade == AiGrade.CRITICAL) || state.showCriticalOverlay,
                criticalAlertEvent = if (alert.grade == AiGrade.CRITICAL) event else state.criticalAlertEvent,
                calibration = if (updatedThreshold != null) state.calibration.copy(nvsThreshold = updatedThreshold) else state.calibration
            )
        }
        supabaseSync.uploadFaultEvent(event)
    }

    private fun applyResponsePacket(resp: EspTelemetryPacket.Response) {
        questionTimeoutJobs.remove(resp.id)?.cancel()
        val nowShort = shortTimeFormatter.format(Date())
        val questionText = pendingQuestions.remove(resp.id) ?: ""
        var loggedAnswer = resp.answer
        var loggedValid = resp.valid

        _uiState.update { state ->
            val typingId = "typing-${resp.id}"
            val hasTyping = state.aiMessages.any { it.id == typingId }
            val alreadyAnswered = state.aiMessages.any { it.questionId == resp.id && !it.isUser && !it.isPendingTyping }
            if (!hasTyping && alreadyAnswered) {
                return@update state
            }

            val useLiveOverride = (state.hasLiveEspData || state.isDemoMode) &&
                TelemetryEvaluator.shouldReplaceStaleAiResponse(
                    question = questionText,
                    espAnswer = resp.answer,
                    valid = resp.valid,
                    state = state
                )
            val resolvedAnswer = if (useLiveOverride) {
                TelemetryEvaluator.buildLiveTelemetryAnswer(questionText, state)
            } else {
                resp.answer
            }
            val resolvedValid = if (useLiveOverride) true else resp.valid
            loggedAnswer = resolvedAnswer
            loggedValid = resolvedValid

            val replyMsg = AiChatMessage(
                id = "resp-${resp.id}-${System.nanoTime()}",
                questionId = resp.id,
                isUser = false,
                senderLabel = if (resolvedValid) "BLACKBOX AI #${resp.id}" else "BLACKBOX AI",
                text = resolvedAnswer,
                timestamp = nowShort,
                isValid = resolvedValid,
                isPendingTyping = false
            )
            val updated = if (hasTyping) {
                state.aiMessages.map { if (it.id == typingId) replyMsg else it }
            } else {
                (state.aiMessages + replyMsg).takeLast(40)
            }
            state.copy(
                lastEspString = resolvedAnswer,
                aiMessages = updated
            )
        }
        supabaseSync.uploadQaLog(
            questionId = resp.id,
            questionText = questionText,
            answerText = loggedAnswer,
            isValid = loggedValid,
            isTimeout = false
        )
    }

    private fun applyRawSensorPacket(raw: EspTelemetryPacket.RawSensorBle) {
        val nowMs = System.currentTimeMillis()
        val nowShort = shortTimeFormatter.format(Date(nowMs))
        val temp = raw.tempC?.takeIf { it.isFinite() && it in -40.0f..300.0f }
        val tempRate = computeTempRateAndRecord(temp, nowMs)
        val volt = raw.voltageV?.takeIf { it.isFinite() && it in 0.0f..100.0f }

        var vib: Float? = null
        var accel: Float? = null
        if (raw.mpuPresent) {
            val mag = raw.accelMag
            val gyroMag = sqrt(raw.gx * raw.gx + raw.gy * raw.gy + raw.gz * raw.gz)
            val isGravitySubtracted = mag < 0.35f &&
                ((rawAccelBaseline == null && gyroMag < 30.0f) || lowMagStreak >= 1)
            if (isGravitySubtracted) {
                lowMagStreak++
                vib = mag
                accel = null
            } else {
                lowMagStreak = 0
                val baseline = rawAccelBaseline ?: mag.coerceIn(0.80f, 1.20f)
                if (mag in 0.75f..1.25f && abs(mag - baseline) < 0.20f) {
                    rawAccelBaseline = baseline * 0.92f + mag * 0.08f
                } else if (rawAccelBaseline == null) {
                    rawAccelBaseline = baseline
                }
                val activeBaseline = rawAccelBaseline ?: 1.0f
                vib = abs(mag - activeBaseline)
                accel = mag
            }
        }

        // Section 3 bitmask: bit 0=temp, 1=vib, 2=volt, 3=curr, 4=accel
        var flags = 0
        if (temp != null) flags = flags or 1
        if (vib != null) flags = flags or 2
        if (volt != null) flags = flags or 4
        if (accel != null) flags = flags or 16

        pushSparkline("TEMP", temp)
        pushSparkline("VOLT", volt)
        pushSparkline("VIB", vib)
        pushSparkline("ACCEL", accel)

        val threshold = _uiState.value.mseThresholdNumeric
        val ratio = TelemetryEvaluator.computeSensorMseRatio(
            temp = temp,
            tempRate = tempRate,
            vib = vib,
            volt = volt,
            curr = null,
            accel = accel,
            flags = flags
        )
        val mseEst = (ratio * threshold).coerceIn(0.0005f, 0.50f)
        val grade = TelemetryEvaluator.gradeFromRatio(ratio)
        val status = if (grade == AiGrade.NORMAL || grade == AiGrade.LOW) SystemStatus.NORMAL else SystemStatus.ANOMALY
        val scoreEst = (0.4f + ratio * 1.5f).coerceIn(0.4f, 10.0f)
        val confEst = (1.0f - ratio * 0.16f).coerceIn(0.68f, 0.96f)
        val nextTrend = when {
            tempRate >= 0.8f -> TrendDirection.RISING
            tempRate <= -0.8f -> TrendDirection.FALLING
            (vib ?: 0f) >= 0.25f -> TrendDirection.UNSTABLE
            else -> TrendDirection.STABLE
        }
        if (nextTrend == TrendDirection.RISING && status == SystemStatus.ANOMALY) {
            consecutiveRising++
        } else {
            consecutiveRising = 0
        }

        val point = TelemetrySamplePoint(
            deviceTimestamp = if (raw.ts > 0) "ts:${raw.ts}" else nowShort,
            phoneTime = nowShort,
            tempC = temp,
            vibG = vib,
            accelG = accel,
            voltV = volt,
            mse = mseEst,
            mseRatio = ratio,
            grade = grade,
            isAnomaly = grade == AiGrade.HIGH || grade == AiGrade.CRITICAL
        )
        var evaluatedBanner: AlertBannerState? = null
        var shouldClearBanner = false

        _uiState.update { state ->
            val shouldClearCritical = grade != AiGrade.CRITICAL
            val sensorFaultIncrement = TelemetryEvaluator.countHardwareFaults(
                temp = temp,
                volt = volt,
                curr = null,
                flags = flags
            )
            evaluatedBanner = evaluateTelemetryBanner(
                temp = temp,
                volt = volt,
                curr = null,
                grade = grade,
                risingStreak = consecutiveRising,
                flags = flags
            )
            if (evaluatedBanner == null) {
                shouldClearBanner = true
            }
            state.copy(
                detectedProtocol = "SENSOR_BLE",
                systemStatus = status,
                aiGrade = grade,
                isCriticalFault = grade == AiGrade.CRITICAL || grade == AiGrade.HIGH,
                activeAlertBanner = if (shouldClearBanner) null else (evaluatedBanner ?: state.activeAlertBanner),
                showCriticalOverlay = if (shouldClearCritical) false else state.showCriticalOverlay,
                mseNumeric = mseEst,
                mseValue = String.format(Locale.US, "%.4f", mseEst),
                mseRatio = ratio,
                severityScore = scoreEst,
                confidence = confEst,
                trend = nextTrend,
                validFlags = flags,
                sensors = buildSixSensors(
                    temp = temp,
                    rate = tempRate,
                    vib = vib,
                    accel = accel,
                    volt = volt,
                    curr = null,
                    pwr = null,
                    flags = flags
                ),
                telemetryHistory = (state.telemetryHistory + point).takeLast(60),
                fullSessionLog = (state.fullSessionLog + point).takeLast(3600),
                waveformSamples = if (state.isWaveformLive) {
                    (state.waveformSamples + mseEst).takeLast(60)
                } else {
                    state.waveformSamples
                },
                hasLiveEspData = true,
                sensorFaultCount = state.sensorFaultCount + sensorFaultIncrement,
                aiFixSteps = TelemetryEvaluator.buildContextualFixes(
                    temp = temp,
                    volt = volt,
                    vib = vib,
                    curr = null,
                    accel = accel,
                    flags = flags,
                    grade = grade
                )
            )
        }
        if (shouldClearBanner) {
            bannerDismissJob?.cancel()
        } else if (evaluatedBanner != null) {
            bannerDismissJob?.cancel()
            evaluatedBanner?.autoDismissMs?.let { autoMs ->
                bannerDismissJob = scope.launch {
                    delay(autoMs)
                    _uiState.update { it.copy(activeAlertBanner = null) }
                }
            }
        }
        supabaseSync.queueTelemetrySample(
            sample = point,
            confidence = confEst,
            severityScore = scoreEst,
            trend = nextTrend,
            systemStatus = status,
            validFlags = flags,
            rawJson = raw.rawJson
        )
    }

    private fun applyCalibrationPacket(cal: EspTelemetryPacket.Calibration) {
        val validThr = cal.threshold?.takeIf { TelemetryEvaluator.isValidThreshold(it) }
        if (!cal.isCalibrating) {
            calibrationPollJob?.cancel()
            validThr?.let {
                prefs.nvsThreshold = it
                prefs.isCalibratedSaved = true
            }
        }
        _uiState.update { state ->
            val thr = validThr ?: state.calibration.nvsThreshold
            state.copy(
                mseThresholdNumeric = thr,
                mseThreshold = String.format(Locale.US, "%.4f", thr),
                calibration = state.calibration.copy(
                    isCalibrating = cal.isCalibrating,
                    sampleCount = cal.sampleCount,
                    totalSamples = cal.totalSamples,
                    nvsThreshold = thr,
                    isCalibratedSaved = if (!cal.isCalibrating && validThr != null) true else state.calibration.isCalibratedSaved
                )
            )
        }
    }

    private fun applyPlainString(text: String) {
        val nowShort = shortTimeFormatter.format(Date())
        when {
            text.contains("SELFTEST", ignoreCase = true) ||
                ((text.contains("PASS", ignoreCase = true) || text.contains("FAIL", ignoreCase = true)) && text.contains("MSE=", ignoreCase = true)) -> {
                selfTestTimeoutJob?.cancel()
                val parsed = EspTelemetryParser.parseSelfTestText(text)
                prefs.lastSelfTestSummary = parsed.lastRunSummary
                _uiState.update { it.copy(selfTest = parsed, lastEspString = text) }
                supabaseSync.uploadDiagnosticReport(
                    checkType = "SELF_TEST",
                    statusOrCode = parsed.status.name,
                    isHealthy = parsed.status == SelfTestStatus.PASS,
                    mseValue = null,
                    thresholdValue = null,
                    summary = parsed.detailText,
                    rawPayload = text
                )
            }
            text.contains("FUSION", ignoreCase = true) ||
                text.contains("THERMAL+VIBRATION", ignoreCase = true) ||
                text.contains("BATTERY+HIGH_LOAD", ignoreCase = true) ||
                text.contains("THERMAL+ELECTRICAL", ignoreCase = true) ||
                text.contains("SUSPENSION_SHOCK", ignoreCase = true) ||
                text.contains("POWER_ANOMALY", ignoreCase = true) -> {
                fusionTimeoutJob?.cancel()
                val parsed = EspTelemetryParser.parseFusionText(text)
                _uiState.update { it.copy(fusion = parsed, lastEspString = text) }
                val isClear = parsed.tags.all { it.severity == FusionChipSeverity.GREEN }
                supabaseSync.uploadDiagnosticReport(
                    checkType = "FUSION",
                    statusOrCode = if (isClear) "CLEAR" else "COMPOUND_FAULT",
                    isHealthy = isClear,
                    mseValue = null,
                    thresholdValue = null,
                    summary = parsed.explanation,
                    rawPayload = text
                )
            }
            text.contains("WATCHDOG", ignoreCase = true) || text.contains("Healthy=", ignoreCase = true) -> {
                watchdogTimeoutJob?.cancel()
                val parsed = EspTelemetryParser.parseWatchdogText(text)
                _uiState.update { it.copy(watchdog = parsed, lastEspString = text) }
                supabaseSync.uploadDiagnosticReport(
                    checkType = "WATCHDOG",
                    statusOrCode = parsed.faultCode,
                    isHealthy = parsed.isHealthy,
                    mseValue = null,
                    thresholdValue = null,
                    summary = parsed.faultDescription,
                    rawPayload = text
                )
            }
            text.contains("CALIBRATE", ignoreCase = true) ||
                text.contains("/60 samples", ignoreCase = true) ||
                text.contains("Threshold updated", ignoreCase = true) -> {
                handleCalibrationTextLine(text)
            }
            else -> {
                _uiState.update { state ->
                    state.copy(
                        lastEspString = text,
                        aiMessages = (state.aiMessages + AiChatMessage(
                            id = "rx-${System.nanoTime()}",
                            isUser = false,
                            senderLabel = "ESP32 RX",
                            text = text,
                            timestamp = nowShort
                        )).takeLast(40)
                    )
                }
            }
        }
    }

    private fun handleCalibrationTextLine(text: String) {
        val sampleMatch = Regex("""(\d+)\s*/\s*(\d+)""").find(text)
        val thrMatch = Regex("""(?:Threshold updated(?:\s*to)?|threshold[=:\s]+)\s*([0-9.]+)""", RegexOption.IGNORE_CASE).find(text)
        val thrVal = thrMatch?.groupValues?.getOrNull(1)?.toFloatOrNull()

        if (sampleMatch != null) {
            val count = sampleMatch.groupValues[1].toIntOrNull() ?: 0
            val total = sampleMatch.groupValues[2].toIntOrNull() ?: 60
            _uiState.update { state ->
                state.copy(
                    calibration = state.calibration.copy(
                        isCalibrating = count < total,
                        sampleCount = count,
                        totalSamples = total,
                        statusMessage = "Collecting baseline samples ($count/$total)..."
                    )
                )
            }
        }

        if (text.contains("Threshold updated", ignoreCase = true) || text.contains("saved to NVS", ignoreCase = true)) {
            calibrationPollJob?.cancel()
            val finalThr = thrVal?.takeIf { TelemetryEvaluator.isValidThreshold(it) } ?: _uiState.value.calibration.nvsThreshold
            prefs.nvsThreshold = finalThr
            prefs.isCalibratedSaved = true
            _uiState.update { state ->
                state.copy(
                    mseThresholdNumeric = finalThr,
                    mseThreshold = String.format(Locale.US, "%.4f", finalThr),
                    calibration = state.calibration.copy(
                        isCalibrating = false,
                        sampleCount = 60,
                        nvsThreshold = finalThr,
                        isCalibratedSaved = true,
                        statusMessage = String.format(Locale.US, "Calibration complete — saved to NVS (%.6f)", finalThr)
                    )
                )
            }
            showToast("✅ Calibration saved to NVS")
            supabaseSync.uploadDiagnosticReport(
                checkType = "CALIBRATION",
                statusOrCode = "SAVED_NVS",
                isHealthy = true,
                mseValue = null,
                thresholdValue = finalThr,
                summary = String.format(Locale.US, "Calibration complete — saved to NVS (%.6f)", finalThr),
                rawPayload = text
            )
        }
    }

    private fun pushSparkline(key: String, value: Float?) {
        if (value == null) return
        val list = sensorSparklines.getOrPut(key) { mutableListOf() }
        list.add(value)
        if (list.size > 10) list.removeAt(0)
    }

    /**
     * Section 3 bitmask: bit 0=temp, 1=vib, 2=volt, 3=curr, 4=accel
     */
    private fun buildSixSensors(
        temp: Float?,
        rate: Float,
        vib: Float?,
        accel: Float?,
        volt: Float?,
        curr: Float?,
        pwr: Float?,
        flags: Int
    ): List<SensorCardData> {
        val tempWired = temp != null && (flags and 1) != 0
        val vibWired = vib != null && (flags and 2) != 0
        val voltWired = volt != null && (flags and 4) != 0
        val currWired = curr != null && (flags and 8) != 0
        val accelWired = accel != null && (flags and 16) != 0
        val powerVal = pwr ?: if (voltWired && currWired) volt!! * curr!! else null

        val tempCard = if (tempWired) {
            val t = temp!!
            val sev = when {
                t > 100f -> TelemetrySeverity.CRITICAL
                t >= 85f -> TelemetrySeverity.WARNING
                t < 35f -> TelemetrySeverity.COLD
                else -> TelemetrySeverity.NOMINAL
            }
            val stateText = when {
                t > 100f -> "OVERHEAT"
                t >= 85f -> "WARM"
                t < 35f -> "COLD"
                else -> "NORMAL"
            }
            val rateStr = String.format(Locale.US, "%+.1f°C/s", rate)
            SensorCardData(
                key = "TEMP",
                label = "ENGINE TEMP",
                valueText = String.format(Locale.US, "%.1f°C", t),
                statusLine1 = stateText,
                statusLine2 = rateStr,
                severity = sev,
                isWired = true,
                numericValue = t,
                sparkline = sensorSparklines["TEMP"]?.toList().orEmpty(),
                rateText = rateStr,
                minThreshold = "35.0°C",
                maxThreshold = "100.0°C",
                unit = "°C",
                espCommandHint = "Engine temperature"
            )
        } else {
            unwiredCard("TEMP", "ENGINE TEMP", "35.0°C", "100.0°C", "°C", "Engine temperature")
        }

        val voltCard = if (voltWired) {
            val dc = volt!!
            val sev = when {
                dc < 7.0f || dc > 10.0f -> TelemetrySeverity.CRITICAL
                dc < 7.5f -> TelemetrySeverity.WARNING
                else -> TelemetrySeverity.NOMINAL
            }
            SensorCardData(
                key = "VOLT",
                label = "BATTERY",
                valueText = String.format(Locale.US, "%.2fV", dc),
                statusLine1 = when {
                    dc < 7.0f -> "LOW BATTERY"
                    dc > 10.0f -> "OVERVOLTAGE"
                    dc < 7.5f -> "MARGINAL"
                    else -> "HEALTHY"
                },
                statusLine2 = "7.5–9.5V",
                severity = sev,
                isWired = true,
                numericValue = dc,
                sparkline = sensorSparklines["VOLT"]?.toList().orEmpty(),
                minThreshold = "7.0V",
                maxThreshold = "10.0V",
                unit = "V",
                espCommandHint = "Battery status"
            )
        } else {
             unwiredCard("VOLT", "BATTERY", "7.0V", "10.0V", "V", "Battery status")
        }

        val vibCard = if (vibWired) {
            val v = vib!!
            val sev = when {
                v > 0.35f -> TelemetrySeverity.CRITICAL
                v >= 0.15f -> TelemetrySeverity.WARNING
                else -> TelemetrySeverity.NOMINAL
            }
            SensorCardData(
                key = "VIB",
                label = "VIBRATION",
                valueText = String.format(Locale.US, "%.3fg", v),
                statusLine1 = when {
                    v > 0.35f -> "SEVERE"
                    v >= 0.15f -> "ELEVATED"
                    else -> "SMOOTH"
                },
                statusLine2 = "NORM <0.15g",
                severity = sev,
                isWired = true,
                numericValue = v,
                sparkline = sensorSparklines["VIB"]?.toList().orEmpty(),
                minThreshold = "0.000g",
                maxThreshold = "0.350g",
                unit = "g",
                espCommandHint = "Sensor fusion"
            )
        } else {
            unwiredCard("VIB", "VIBRATION", "0.000g", "0.350g", "g", "Sensor fusion")
        }

        val currCard = if (currWired) {
            val c = curr!!
            val sev = when {
                c > 22.0f -> TelemetrySeverity.CRITICAL
                c >= 15.0f -> TelemetrySeverity.WARNING
                else -> TelemetrySeverity.NOMINAL
            }
            SensorCardData(
                key = "CURR",
                label = "CURRENT",
                valueText = String.format(Locale.US, "%.2fA", c),
                statusLine1 = when {
                    c > 22.0f -> "OVERCURRENT"
                    c >= 15.0f -> "HIGH LOAD"
                    else -> "NORMAL DRAW"
                },
                statusLine2 = "0.5–22.0A",
                severity = sev,
                isWired = true,
                numericValue = c,
                sparkline = sensorSparklines["CURR"]?.toList().orEmpty(),
                minThreshold = "0.50A",
                maxThreshold = "22.00A",
                unit = "A",
                espCommandHint = "Electrical problem"
            )
        } else {
            unwiredCard("CURR", "CURRENT", "0.50A", "22.00A", "A", "Electrical problem")
        }

        val powerCard = if (powerVal != null) {
            val w = powerVal
            val sev = if (w >= 200f) TelemetrySeverity.WARNING else TelemetrySeverity.NOMINAL
            SensorCardData(
                key = "POWER",
                label = "POWER",
                valueText = String.format(Locale.US, "%.1fW", w),
                statusLine1 = if (w >= 200f) "HIGH LOAD" else "V × I COMPUTED",
                statusLine2 = "<200W NORM",
                severity = sev,
                isWired = true,
                numericValue = w,
                sparkline = sensorSparklines["POWER"]?.toList().orEmpty(),
                minThreshold = "0.0W",
                maxThreshold = "200.0W",
                unit = "W",
                espCommandHint = "Give me a full car report"
            )
        } else {
            unwiredCard("POWER", "POWER", "0.0W", "200.0W", "W", "Give me a full car report")
        }

        val accelCard = if (accelWired) {
            val a = accel!!
            val sev = when {
                a > 1.35f || a < 0.70f -> TelemetrySeverity.CRITICAL
                a > 1.20f || a < 0.80f -> TelemetrySeverity.WARNING
                else -> TelemetrySeverity.NOMINAL
            }
            SensorCardData(
                key = "ACCEL",
                label = "ACCEL MAG",
                valueText = String.format(Locale.US, "%.3fg", a),
                statusLine1 = if (a > 1.20f || a < 0.80f) "SHOCK / IMPACT" else "NORMAL 1G",
                statusLine2 = "0.80–1.20g",
                severity = sev,
                isWired = true,
                numericValue = a,
                sparkline = sensorSparklines["ACCEL"]?.toList().orEmpty(),
                minThreshold = "0.800g",
                maxThreshold = "1.200g",
                unit = "g",
                espCommandHint = "Sensor fusion"
            )
        } else {
            unwiredCard("ACCEL", "ACCEL MAG", "0.800g", "1.200g", "g", "Sensor fusion")
        }

        // Order for 2 cols x 3 rows: Temp+Battery, Vibration+Current, Power+Accel
        return listOf(tempCard, voltCard, vibCard, currCard, powerCard, accelCard)
    }

    private fun unwiredCard(
        key: String,
        label: String,
        min: String,
        max: String,
        unit: String,
        hint: String
    ): SensorCardData = SensorCardData(
        key = key,
        label = label,
        valueText = "—",
        statusLine1 = "NO SENSOR",
        statusLine2 = "UNWIRED",
        severity = TelemetrySeverity.UNWIRED,
        isWired = false,
        minThreshold = min,
        maxThreshold = max,
        unit = unit,
        espCommandHint = hint
    )

    private fun computeTempRateAndRecord(temp: Float?, nowMs: Long): Float {
        val rate = if (temp != null && lastTempValue != null && lastTempTimestampMs > 0L) {
            val dtSec = ((nowMs - lastTempTimestampMs) / 1000f).coerceAtLeast(0.5f)
            (temp - lastTempValue!!) / dtSec
        } else {
            0f
        }
        if (temp != null) {
            lastTempValue = temp
            lastTempTimestampMs = nowMs
        }
        return rate
    }

    private fun evaluateTelemetryBanner(
        temp: Float?,
        volt: Float?,
        curr: Float?,
        grade: AiGrade,
        risingStreak: Int,
        flags: Int
    ): AlertBannerState? {
        val tempWired = temp != null && (flags and 1) != 0
        val voltWired = volt != null && (flags and 4) != 0
        val currWired = curr != null && (flags and 8) != 0
        return when {
            currWired && curr!! > 22.0f -> AlertBannerState(
                title = "OVERCURRENT (>22A) — POSSIBLE SHORT",
                message = "Bus draw ${String.format(Locale.US, "%.2fA", curr)} exceeds 22.0A safety threshold.",
                grade = AiGrade.CRITICAL
            )
            tempWired && temp!! > 110.0f -> AlertBannerState(
                title = "CRITICAL ENGINE OVERHEAT (>110°C)",
                message = "Engine temp ${String.format(Locale.US, "%.1f°C", temp)} — STOP ENGINE IMMEDIATELY.",
                grade = AiGrade.CRITICAL
            )
            tempWired && temp!! > 100.0f -> AlertBannerState(
                title = "HIGH ENGINE TEMP (>100°C)",
                message = "Engine temp ${String.format(Locale.US, "%.1f°C", temp)} exceeds 100.0°C.",
                grade = AiGrade.HIGH
            )
            voltWired && volt!! < 7.0f -> AlertBannerState(
                title = "LOW BATTERY (<7.0V)",
                message = "Battery voltage ${String.format(Locale.US, "%.2fV", volt)}. Check charging system.",
                grade = AiGrade.HIGH
            )
            voltWired && volt!! > 10.0f -> AlertBannerState(
                title = "BATTERY OVERVOLTAGE (>10.0V)",
                message = "Alternator regulator fault suspected (${String.format(Locale.US, "%.2fV", volt)}).",
                grade = AiGrade.HIGH
            )
            risingStreak >= 3 -> AlertBannerState(
                title = "FAULT IS WORSENING",
                message = "Trend RISING for $risingStreak consecutive readings.",
                grade = grade,
                autoDismissMs = 8_000L
            )
            else -> null
        }
    }

    private fun triggerAlertHapticsAndTone(isCritical: Boolean) {
        if (_uiState.value.vibrationAlertsEnabled) {
            runCatching {
                val vibrator = if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.S) {
                    val vm = appContext.getSystemService(Context.VIBRATOR_MANAGER_SERVICE) as? VibratorManager
                    vm?.defaultVibrator
                } else {
                    @Suppress("DEPRECATION")
                    appContext.getSystemService(Context.VIBRATOR_SERVICE) as? Vibrator
                }
                if (isCritical) {
                    // Long-short-short-long pattern
                    val pattern = longArrayOf(0L, 450L, 150L, 150L, 150L, 150L, 150L, 450L)
                    if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O) {
                        vibrator?.vibrate(VibrationEffect.createWaveform(pattern, -1))
                    } else {
                        @Suppress("DEPRECATION")
                        vibrator?.vibrate(pattern, -1)
                    }
                } else {
                    if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O) {
                        vibrator?.vibrate(VibrationEffect.createOneShot(250L, VibrationEffect.DEFAULT_AMPLITUDE))
                    } else {
                        @Suppress("DEPRECATION")
                        vibrator?.vibrate(250L)
                    }
                }
            }
        }
        if (_uiState.value.soundAlertsEnabled && isCritical) {
            runCatching {
                val tg = ToneGenerator(AudioManager.STREAM_ALARM, 90)
                tg.startTone(ToneGenerator.TONE_CDMA_EMERGENCY_RINGBACK, 600)
            }
        }
    }

    fun exportTelemetryCsv(): String {
        val points = _uiState.value.fullSessionLog.ifEmpty { _uiState.value.telemetryHistory }
        val csv = RealCsvBaselineData.buildTelemetryCsv(points)
        val filename = RealCsvBaselineData.buildTelemetryFilename()
        val result = RealCsvBaselineData.saveCsvToDownloads(appContext, filename, csv)
        val msg = result.getOrElse {
            RealCsvBaselineData.shareCsvText(appContext, filename, csv)
            "Opened share sheet for $filename"
        }
        showToast(msg)
        return msg
    }

    fun exportFaultHistoryCsv(): String {
        val csv = RealCsvBaselineData.buildFaultHistoryCsv(_uiState.value.faultHistory)
        val filename = RealCsvBaselineData.buildFaultsFilename()
        val result = RealCsvBaselineData.saveCsvToDownloads(appContext, filename, csv)
        val msg = result.getOrElse {
            RealCsvBaselineData.shareCsvText(appContext, filename, csv)
            "Opened share sheet for $filename"
        }
        showToast(msg)
        return msg
    }

    private fun appendPacketLog(direction: String, payload: String) {
        val stamp = timeFormatter.format(Date())
        _uiState.update { state ->
            val updated = listOf(BlePacketEntry(stamp, direction, payload)) + state.packetLog
            state.copy(packetLog = updated.take(60))
        }
    }

    fun destroy() {
        stopDemoMode()
        reconnectJob?.cancel()
        calibrationPollJob?.cancel()
        selfTestTimeoutJob?.cancel()
        fusionTimeoutJob?.cancel()
        watchdogTimeoutJob?.cancel()
        questionTimeoutJobs.values.forEach { it.cancel() }
        questionTimeoutJobs.clear()
        bleManager.disconnect()
        supabaseSync.destroy()
        scope.cancel()
    }
}
