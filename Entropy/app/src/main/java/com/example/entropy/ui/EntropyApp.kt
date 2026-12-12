package com.example.entropy.ui

import androidx.activity.compose.BackHandler
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.animation.AnimatedContent
import androidx.compose.animation.core.tween
import androidx.compose.animation.fadeIn
import androidx.compose.animation.fadeOut
import androidx.compose.animation.togetherWith
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.imePadding
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.systemBarsPadding
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.DisposableEffect
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateListOf
import androidx.compose.runtime.remember
import androidx.compose.ui.Alignment
import android.app.Application
import androidx.lifecycle.AndroidViewModel
import androidx.lifecycle.viewmodel.compose.viewModel
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.example.entropy.ble.BlePermissions
import com.example.entropy.ble.EntropyController
import com.example.entropy.ble.EspTelemetryParser
import com.example.entropy.model.EntropyUiState
import com.example.entropy.model.FaultEvent
import com.example.entropy.ui.components.AiBrainIcon
import com.example.entropy.ui.components.BluetoothSmallIcon
import com.example.entropy.ui.components.NavAlertIcon
import com.example.entropy.ui.components.NavChartIcon
import com.example.entropy.ui.components.NavPulseIcon
import com.example.entropy.ui.components.NavSettingsIcon
import com.example.entropy.ui.components.WarningTriangleIcon
import com.example.entropy.ui.screens.AiConsoleScreen
import com.example.entropy.ui.screens.BleManagerScreen
import com.example.entropy.ui.screens.ChartsScreen
import com.example.entropy.ui.screens.EntropyDashboardScreen
import com.example.entropy.ui.screens.FaultHistoryScreen
import com.example.entropy.ui.screens.SensorDetailScreen
import com.example.entropy.ui.screens.SettingsCalibrationScreen
import com.example.entropy.ui.screens.TelemetryDetailScreen
import com.example.entropy.ui.theme.EntropyAmber
import com.example.entropy.ui.theme.EntropyBackground
import com.example.entropy.ui.theme.EntropyBorder
import com.example.entropy.ui.theme.EntropyButtonTextDark
import com.example.entropy.ui.theme.EntropyCriticalRed
import com.example.entropy.ui.theme.EntropyCriticalRedBg
import com.example.entropy.ui.theme.EntropyOrange
import com.example.entropy.ui.theme.EntropySurface
import com.example.entropy.ui.theme.EntropySurfaceDark
import com.example.entropy.ui.theme.EntropySurfaceElevated
import com.example.entropy.ui.theme.EntropyTextMuted
import com.example.entropy.ui.theme.EntropyTextPrimary
import com.example.entropy.ui.theme.EntropyTextSecondary
import com.example.entropy.ui.theme.EntropyTypography
import java.util.Locale

sealed interface EntropyRoute {
    data object Dashboard : EntropyRoute
    data object BleManager : EntropyRoute
    data object Charts : EntropyRoute
    data object AiConsole : EntropyRoute
    data object FaultHistory : EntropyRoute
    data object SettingsCalibration : EntropyRoute
    data object TelemetryDetail : EntropyRoute
    data class SensorDetail(val sensorKey: String) : EntropyRoute
}

class EntropyViewModel(application: Application) : AndroidViewModel(application) {
    val controller = EntropyController(application)

    override fun onCleared() {
        super.onCleared()
        controller.destroy()
    }
}

@Composable
fun EntropyApp(
    modifier: Modifier = Modifier
) {
    val context = LocalContext.current
    val viewModel: EntropyViewModel = viewModel()
    val controller = viewModel.controller

    val uiState by controller.uiState.collectAsState()
    val backStack = remember { mutableStateListOf<EntropyRoute>(EntropyRoute.Dashboard) }
    val currentRoute = backStack.lastOrNull() ?: EntropyRoute.Dashboard

    val permissionLauncher = rememberLauncherForActivityResult(
        contract = ActivityResultContracts.RequestMultiplePermissions()
    ) {
        controller.refreshPermissions()
        if (BlePermissions.hasScanPermission(context)) {
            controller.toggleScan()
        }
    }

    fun navigateTo(route: EntropyRoute) {
        if (backStack.lastOrNull() != route) {
            backStack.add(route)
        }
    }

    fun switchTopTab(route: EntropyRoute) {
        backStack.clear()
        backStack.add(route)
    }

    fun navigateBack() {
        if (backStack.size > 1) {
            backStack.removeAt(backStack.lastIndex)
        } else if (currentRoute != EntropyRoute.Dashboard) {
            switchTopTab(EntropyRoute.Dashboard)
        }
    }

    fun requestPermissionsOrScan() {
        if (BlePermissions.hasAllPermissions(context)) {
            controller.toggleScan()
        } else {
            permissionLauncher.launch(BlePermissions.requiredPermissions())
        }
    }

    BackHandler(enabled = (backStack.size > 1) || (currentRoute != EntropyRoute.Dashboard)) {
        navigateBack()
    }

    Box(
        modifier = modifier
            .fillMaxSize()
            .background(EntropyBackground)
            .systemBarsPadding()
            .imePadding()
    ) {
        Column(modifier = Modifier.fillMaxSize()) {
            // Persistent Simulation Mode Banner
            if (uiState.isDemoMode) {
                Row(
                    modifier = Modifier
                        .fillMaxWidth()
                        .background(EntropyAmber.copy(alpha = 0.14f))
                        .border(1.dp, EntropyAmber.copy(alpha = 0.55f))
                        .padding(horizontal = 14.dp, vertical = 6.dp),
                    horizontalArrangement = Arrangement.SpaceBetween,
                    verticalAlignment = Alignment.CenterVertically
                ) {
                    Text(
                        text = "● SIMULATION ACTIVE — ${uiState.demoPhaseLabel.ifEmpty { "Synthetic Telemetry" }}",
                        color = EntropyAmber,
                        style = EntropyTypography.CaptionMono.copy(fontWeight = FontWeight.Bold),
                        modifier = Modifier.weight(1f)
                    )
                    Text(
                        text = "EXIT",
                        color = EntropyAmber,
                        style = EntropyTypography.CaptionMono.copy(fontWeight = FontWeight.Bold),
                        modifier = Modifier
                            .clip(RoundedCornerShape(3.dp))
                            .background(EntropySurfaceDark)
                            .border(1.dp, EntropyAmber.copy(alpha = 0.8f), RoundedCornerShape(3.dp))
                            .clickable { controller.stopDemoMode() }
                            .padding(horizontal = 9.dp, vertical = 3.dp)
                    )
                }
            }

            Box(modifier = Modifier.weight(1f)) {
                AnimatedContent(
                    targetState = currentRoute,
                    transitionSpec = {
                        fadeIn(animationSpec = tween(160)) togetherWith fadeOut(animationSpec = tween(120))
                    },
                    label = "EntropyRouteTransition"
                ) { route ->
                    when (route) {
                        EntropyRoute.Dashboard -> {
                            EntropyDashboardScreen(
                                uiState = uiState,
                                onBleHeaderClick = { switchTopTab(EntropyRoute.BleManager) },
                                onMseCardClick = { navigateTo(EntropyRoute.TelemetryDetail) },
                                onSensorCardClick = { (key, _) -> navigateTo(EntropyRoute.SensorDetail(key)) },
                                onAiHeaderClick = { switchTopTab(EntropyRoute.AiConsole) },
                                onPromptChange = { controller.updatePromptDraft(it) },
                                onPromptSubmit = {
                                    if (uiState.aiPromptDraft.isNotBlank()) {
                                        controller.sendQuestionToEsp()
                                    }
                                    switchTopTab(EntropyRoute.AiConsole)
                                },
                                onVoiceInputClick = { switchTopTab(EntropyRoute.AiConsole) },
                                onAttachLogClick = { switchTopTab(EntropyRoute.BleManager) },
                                onDismissBanner = { controller.dismissAlertBanner() }
                            )
                        }

                        EntropyRoute.BleManager -> {
                            BleManagerScreen(
                                uiState = uiState,
                                onBackClick = { switchTopTab(EntropyRoute.Dashboard) },
                                onRequestPermissions = {
                                    permissionLauncher.launch(BlePermissions.requiredPermissions())
                                },
                                onToggleScan = { requestPermissionsOrScan() },
                                onConnectNode = { selected ->
                                    if (BlePermissions.hasConnectPermission(context)) {
                                        controller.connectToNode(selected)
                                    } else {
                                        permissionLauncher.launch(BlePermissions.requiredPermissions())
                                    }
                                },
                                onReconnectLastClick = {
                                    if (BlePermissions.hasConnectPermission(context)) {
                                        controller.reconnectRememberedDevice()
                                    } else {
                                        permissionLauncher.launch(BlePermissions.requiredPermissions())
                                    }
                                },
                                onDisconnectClick = { controller.disconnectBle() },
                                onToggleAutoReconnect = { controller.setAutoReconnect(it) },
                                onToggleDemoMode = { controller.toggleDemoMode() },
                                onSendRawCommand = { cmd -> controller.sendRawStringCommand(cmd) }
                            )
                        }

                        EntropyRoute.Charts -> {
                            ChartsScreen(
                                uiState = uiState,
                                onBackClick = { switchTopTab(EntropyRoute.Dashboard) },
                                onBleClick = { switchTopTab(EntropyRoute.BleManager) },
                                onSelectTimeWindow = { controller.setChartTimeWindow(it) },
                                onToggleDemoMode = { controller.toggleDemoMode() },
                                onExportCsvClick = { controller.exportTelemetryCsv() }
                            )
                        }

                        EntropyRoute.AiConsole -> {
                            AiConsoleScreen(
                                uiState = uiState,
                                onBackClick = { switchTopTab(EntropyRoute.Dashboard) },
                                onBleClick = { switchTopTab(EntropyRoute.BleManager) },
                                onPromptChange = { controller.updatePromptDraft(it) },
                                onPromptSubmit = { controller.sendQuestionToEsp() },
                                onQuickPromptClick = { quick -> controller.sendQuestionToEsp(quick) }
                            )
                        }

                        EntropyRoute.FaultHistory -> {
                            FaultHistoryScreen(
                                uiState = uiState,
                                onBackClick = { switchTopTab(EntropyRoute.Dashboard) },
                                onBleClick = { switchTopTab(EntropyRoute.BleManager) },
                                onExportFaultCsv = { controller.exportFaultHistoryCsv() }
                            )
                        }

                        EntropyRoute.SettingsCalibration -> {
                            SettingsCalibrationScreen(
                                uiState = uiState,
                                onBackClick = { switchTopTab(EntropyRoute.Dashboard) },
                                onBleClick = { switchTopTab(EntropyRoute.BleManager) },
                                onCalibrateStart = { controller.startCalibration() },
                                onCalibrateAbort = { controller.abortCalibration() },
                                onCheckCalibrationStatus = { controller.checkCalibrationStatus() },
                                onRunSelfTest = { controller.runAiSelfTest() },
                                onRunFusionCheck = { controller.runSensorFusionCheck() },
                                onCheckWatchdog = { controller.checkWatchdogStatus() },
                                onToggleSoundAlerts = { controller.setSoundAlertsEnabled(it) },
                                onToggleVibrationAlerts = { controller.setVibrationAlertsEnabled(it) },
                                onToggleBackgroundAlerts = { controller.setBackgroundAlertsEnabled(it) },
                                onToggleCloudSync = { controller.setCloudSyncEnabled(it) },
                                onSyncCloudNow = { controller.syncCloudNow() }
                            )
                        }

                        EntropyRoute.TelemetryDetail -> {
                            TelemetryDetailScreen(
                                uiState = uiState,
                                onBackClick = { navigateBack() },
                                onBleClick = { switchTopTab(EntropyRoute.BleManager) },
                                onToggleStream = { controller.toggleWaveformLive() },
                                onToggleJsonSimulator = { controller.toggleDemoMode() }
                            )
                        }

                        is EntropyRoute.SensorDetail -> {
                            val sensor = uiState.sensors.firstOrNull { it.key == route.sensorKey }
                                ?: uiState.sensors.first()
                            SensorDetailScreen(
                                uiState = uiState,
                                sensor = sensor,
                                onBackClick = { navigateBack() },
                                onBleClick = { switchTopTab(EntropyRoute.BleManager) },
                                onDispatchEspCommand = { cmd ->
                                    controller.sendQuestionToEsp(cmd)
                                    switchTopTab(EntropyRoute.AiConsole)
                                }
                            )
                        }
                    }
                }
            }

            // 6-Tab Industrial Bottom Navigation Bar
            EntropyBottomNavBar(
                currentRoute = currentRoute,
                uiState = uiState,
                onTabSelect = { switchTopTab(it) }
            )
        }

        // Transient Toast/Snackbar Pill (LOW alert, Recovery, CSV Saved)
        uiState.toastMessage?.let { toast ->
            Box(
                modifier = Modifier
                    .align(Alignment.BottomCenter)
                    .padding(horizontal = 16.dp, vertical = 62.dp)
                    .clip(RoundedCornerShape(6.dp))
                    .background(EntropySurfaceElevated)
                    .border(1.dp, EntropyOrange, RoundedCornerShape(6.dp))
                    .clickable { controller.dismissToast() }
                    .padding(horizontal = 14.dp, vertical = 10.dp)
            ) {
                Text(
                    text = toast,
                    color = EntropyTextPrimary,
                    style = EntropyTypography.CaptionMono.copy(fontWeight = FontWeight.Bold)
                )
            }
        }

        // Full-Screen Red CRITICAL Modal (⛔, STOP IMMEDIATELY, translated fault, DISMISS)
        if (uiState.showCriticalOverlay) {
            CriticalAlertFullOverlay(
                event = uiState.criticalAlertEvent,
                uiState = uiState,
                onInspectFaults = {
                    controller.dismissCriticalOverlay()
                    switchTopTab(EntropyRoute.FaultHistory)
                },
                onDismiss = { controller.dismissCriticalOverlay() }
            )
        }
    }
}

@Composable
private fun EntropyBottomNavBar(
    currentRoute: EntropyRoute,
    uiState: EntropyUiState,
    onTabSelect: (EntropyRoute) -> Unit
) {
    val tabs = listOf(
        "LIVE" to EntropyRoute.Dashboard,
        "CONNECT" to EntropyRoute.BleManager,
        "CHARTS" to EntropyRoute.Charts,
        "AI" to EntropyRoute.AiConsole,
        "FAULTS" to EntropyRoute.FaultHistory,
        "SETUP" to EntropyRoute.SettingsCalibration
    )

    Column(
        modifier = Modifier
            .fillMaxWidth()
            .background(EntropySurfaceDark)
    ) {
        Box(
            modifier = Modifier
                .fillMaxWidth()
                .height(1.dp)
                .background(EntropyBorder)
        )
        Row(
            modifier = Modifier
                .fillMaxWidth()
                .padding(horizontal = 4.dp, vertical = 4.dp),
            horizontalArrangement = Arrangement.spacedBy(2.dp)
        ) {
            tabs.forEach { (label, route) ->
                val isSelected = currentRoute == route ||
                    (route == EntropyRoute.Dashboard && (currentRoute is EntropyRoute.SensorDetail || currentRoute == EntropyRoute.TelemetryDetail))
                val iconColor = if (isSelected) EntropyOrange else EntropyTextSecondary

                Column(
                    modifier = Modifier
                        .weight(1f)
                        .clip(RoundedCornerShape(4.dp))
                        .background(if (isSelected) EntropyOrange.copy(alpha = 0.12f) else EntropySurfaceDark)
                        .clickable { onTabSelect(route) }
                        .padding(bottom = 5.dp),
                    horizontalAlignment = Alignment.CenterHorizontally,
                    verticalArrangement = Arrangement.spacedBy(3.dp)
                ) {
                    Box(
                        modifier = Modifier
                            .width(24.dp)
                            .height(2.dp)
                            .background(if (isSelected) EntropyOrange else EntropySurfaceDark)
                    )
                    Box(contentAlignment = Alignment.TopEnd) {
                        Box(
                            modifier = Modifier.padding(horizontal = 6.dp, vertical = 1.dp),
                            contentAlignment = Alignment.Center
                        ) {
                            when (route) {
                                EntropyRoute.Dashboard -> NavPulseIcon(color = iconColor, modifier = Modifier.size(16.dp))
                                EntropyRoute.BleManager -> BluetoothSmallIcon(color = iconColor, modifier = Modifier.size(16.dp))
                                EntropyRoute.Charts -> NavChartIcon(color = iconColor, modifier = Modifier.size(16.dp))
                                EntropyRoute.AiConsole -> AiBrainIcon(color = iconColor, modifier = Modifier.size(16.dp))
                                EntropyRoute.FaultHistory -> NavAlertIcon(color = iconColor, modifier = Modifier.size(16.dp))
                                else -> NavSettingsIcon(color = iconColor, modifier = Modifier.size(16.dp))
                            }
                        }
                        if (route == EntropyRoute.FaultHistory && uiState.anomalyCount > 0) {
                            Box(
                                modifier = Modifier
                                    .size(7.dp)
                                    .clip(CircleShape)
                                    .background(EntropyCriticalRed)
                            )
                        }
                    }
                    Text(
                        text = label,
                        color = if (isSelected) EntropyOrange else EntropyTextMuted,
                        style = EntropyTypography.CaptionMono.copy(
                            fontSize = 8.sp,
                            fontWeight = if (isSelected) FontWeight.Bold else FontWeight.Medium,
                            letterSpacing = 0.4.sp
                        ),
                        maxLines = 1
                    )
                }
            }
        }
    }
}

@Composable
private fun CriticalAlertFullOverlay(
    event: FaultEvent?,
    uiState: EntropyUiState,
    onInspectFaults: () -> Unit,
    onDismiss: () -> Unit
) {
    val faultHeadline = event?.let { EspTelemetryParser.translatePrimaryFault(it.primarySensor) }
        ?: "CRITICAL ECU FAULT"

    Box(
        modifier = Modifier
            .fillMaxSize()
            .background(EntropyCriticalRedBg.copy(alpha = 0.97f))
            .border(3.dp, EntropyCriticalRed)
            .padding(24.dp),
        contentAlignment = Alignment.Center
    ) {
        Column(
            modifier = Modifier
                .fillMaxWidth()
                .clip(RoundedCornerShape(6.dp))
                .background(EntropySurfaceDark)
                .border(2.dp, EntropyCriticalRed, RoundedCornerShape(6.dp))
                .padding(22.dp),
            horizontalAlignment = Alignment.CenterHorizontally,
            verticalArrangement = Arrangement.spacedBy(12.dp)
        ) {
            Box(
                modifier = Modifier
                    .size(56.dp)
                    .clip(CircleShape)
                    .background(EntropyCriticalRed.copy(alpha = 0.18f))
                    .border(1.5.dp, EntropyCriticalRed, CircleShape),
                contentAlignment = Alignment.Center
            ) {
                WarningTriangleIcon(
                    color = EntropyCriticalRed,
                    modifier = Modifier.size(28.dp)
                )
            }
            Text(
                text = "STOP IMMEDIATELY",
                color = EntropyCriticalRed,
                style = EntropyTypography.AppTitle
            )
            Text(
                text = faultHeadline,
                color = EntropyTextPrimary,
                style = EntropyTypography.SectionHeader
            )
            Text(
                text = "MSE ${event?.let { String.format(Locale.US, "%.4f", it.mse) } ?: uiState.mseValue} • SEVERITY ${String.format(Locale.US, "%.1f/10", event?.severityScore ?: uiState.severityScore)}",
                color = EntropyOrange,
                style = EntropyTypography.ActionStep
            )
            Text(
                text = "Pull over safely and shut down engine if overheating or electrical fault persists.",
                color = EntropyTextSecondary,
                style = EntropyTypography.CaptionMono
            )

            Spacer(modifier = Modifier.height(6.dp))

            Box(
                modifier = Modifier
                    .fillMaxWidth()
                    .height(44.dp)
                    .clip(RoundedCornerShape(4.dp))
                    .background(EntropyCriticalRed)
                    .clickable(onClick = onInspectFaults),
                contentAlignment = Alignment.Center
            ) {
                Text(
                    text = "INSPECT FAULT HISTORY",
                    color = EntropyButtonTextDark,
                    style = EntropyTypography.ButtonMono
                )
            }

            Box(
                modifier = Modifier
                    .fillMaxWidth()
                    .height(42.dp)
                    .clip(RoundedCornerShape(4.dp))
                    .background(EntropySurface)
                    .border(1.dp, EntropyBorder, RoundedCornerShape(4.dp))
                    .clickable(onClick = onDismiss),
                contentAlignment = Alignment.Center
            ) {
                Text(
                    text = "DISMISS",
                    color = EntropyTextMuted,
                    style = EntropyTypography.ButtonMono
                )
            }
        }
    }
}
