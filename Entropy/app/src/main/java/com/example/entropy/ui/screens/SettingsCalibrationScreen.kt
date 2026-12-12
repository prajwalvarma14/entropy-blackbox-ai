package com.example.entropy.ui.screens

import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.ExperimentalLayoutApi
import androidx.compose.foundation.layout.FlowRow
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.CircularProgressIndicator
import androidx.compose.material3.Switch
import androidx.compose.material3.SwitchDefaults
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import com.example.entropy.model.EntropyUiState
import com.example.entropy.model.FusionChipSeverity
import com.example.entropy.model.SelfTestStatus
import com.example.entropy.ui.components.EntropyFramedPanel
import com.example.entropy.ui.components.SubScreenTopBar
import com.example.entropy.ui.theme.EntropyAmber
import com.example.entropy.ui.theme.EntropyBackground
import com.example.entropy.ui.theme.EntropyBorder
import com.example.entropy.ui.theme.EntropyButtonTextDark
import com.example.entropy.ui.theme.EntropyCriticalRed
import com.example.entropy.ui.theme.EntropyNominalGreen
import com.example.entropy.ui.theme.EntropyOrange
import com.example.entropy.ui.theme.EntropyOrangeDim
import com.example.entropy.ui.theme.EntropySurface
import com.example.entropy.ui.theme.EntropySurfaceDark
import com.example.entropy.ui.theme.EntropySurfaceElevated
import com.example.entropy.ui.theme.EntropyTextBody
import com.example.entropy.ui.theme.EntropyTextMuted
import com.example.entropy.ui.theme.EntropyTextPrimary
import com.example.entropy.ui.theme.EntropyTextSecondary
import com.example.entropy.ui.theme.EntropyTypography
import java.util.Locale

@OptIn(ExperimentalLayoutApi::class)
@Composable
fun SettingsCalibrationScreen(
    uiState: EntropyUiState,
    onBackClick: () -> Unit,
    onBleClick: () -> Unit,
    onCalibrateStart: () -> Unit,
    onCalibrateAbort: () -> Unit,
    onCheckCalibrationStatus: () -> Unit,
    onRunSelfTest: () -> Unit,
    onRunFusionCheck: () -> Unit,
    onCheckWatchdog: () -> Unit,
    onToggleSoundAlerts: (Boolean) -> Unit,
    onToggleVibrationAlerts: (Boolean) -> Unit,
    onToggleBackgroundAlerts: (Boolean) -> Unit,
    onToggleCloudSync: (Boolean) -> Unit,
    onSyncCloudNow: () -> Unit,
    modifier: Modifier = Modifier
) {
    var showCalibrateConfirm by remember { mutableStateOf(false) }

    val cal = uiState.calibration
    val progress = (cal.sampleCount.toFloat() / cal.totalSamples.coerceAtLeast(1)).coerceIn(0f, 1f)

    Column(
        modifier = modifier
            .fillMaxSize()
            .background(EntropyBackground)
            .verticalScroll(rememberScrollState())
            .padding(horizontal = 14.dp, vertical = 10.dp),
        verticalArrangement = Arrangement.spacedBy(12.dp)
    ) {
        SubScreenTopBar(
            title = "SETTINGS // DIAGNOSTICS",
            subtitle = "SELF-TEST, FUSION, CALIBRATION & WATCHDOG",
            bleStatus = uiState.bleStatus,
            isDemoMode = uiState.isDemoMode,
            onBackClick = onBackClick,
            onBleStatusClick = onBleClick
        )

        // Section 8: AI Self-Test
        EntropyFramedPanel(
            modifier = Modifier.fillMaxWidth(),
            backgroundColor = EntropySurface
        ) {
            Column(
                modifier = Modifier
                    .fillMaxWidth()
                    .padding(14.dp),
                verticalArrangement = Arrangement.spacedBy(10.dp)
            ) {
                Row(
                    modifier = Modifier.fillMaxWidth(),
                    horizontalArrangement = Arrangement.SpaceBetween,
                    verticalAlignment = Alignment.CenterVertically
                ) {
                    Text(
                        text = "AI SELF-TEST",
                        color = EntropyTextBody,
                        style = EntropyTypography.SectionHeader
                    )
                    Box(
                        modifier = Modifier
                            .clip(RoundedCornerShape(4.dp))
                            .background(EntropyOrange)
                            .clickable(enabled = uiState.selfTest.status != SelfTestStatus.RUNNING, onClick = onRunSelfTest)
                            .padding(horizontal = 10.dp, vertical = 7.dp)
                    ) {
                        if (uiState.selfTest.status == SelfTestStatus.RUNNING) {
                            CircularProgressIndicator(
                                modifier = Modifier.size(16.dp),
                                color = EntropyButtonTextDark,
                                strokeWidth = 2.dp
                            )
                        } else {
                            Text(
                                text = "RUN SELF-TEST",
                                color = EntropyButtonTextDark,
                                style = EntropyTypography.CaptionMono.copy(fontWeight = FontWeight.Bold)
                            )
                        }
                    }
                }

                val st = uiState.selfTest
                val stColor = when (st.status) {
                    SelfTestStatus.PASS -> EntropyNominalGreen
                    SelfTestStatus.WARNING, SelfTestStatus.TIMEOUT -> EntropyAmber
                    SelfTestStatus.FAIL -> EntropyCriticalRed
                    SelfTestStatus.RUNNING -> EntropyOrange
                    SelfTestStatus.IDLE -> EntropyTextSecondary
                }

                Column(
                    modifier = Modifier
                        .fillMaxWidth()
                        .clip(RoundedCornerShape(4.dp))
                        .background(EntropySurfaceDark)
                        .border(1.dp, stColor.copy(alpha = 0.55f), RoundedCornerShape(4.dp))
                        .padding(10.dp),
                    verticalArrangement = Arrangement.spacedBy(4.dp)
                ) {
                    val headline = when (st.status) {
                        SelfTestStatus.IDLE -> "○ READY"
                        SelfTestStatus.RUNNING -> "⟳ RUNNING..."
                        SelfTestStatus.PASS -> "● PASS"
                        SelfTestStatus.WARNING -> "▲ WARNING"
                        SelfTestStatus.FAIL -> "■ FAIL"
                        SelfTestStatus.TIMEOUT -> "▲ TIMED OUT"
                    }
                    Text(
                        text = headline,
                        color = stColor,
                        style = EntropyTypography.ActionStep.copy(fontWeight = FontWeight.Bold)
                    )
                    if (st.mseText.isNotEmpty()) {
                        Text(text = st.mseText, color = EntropyTextPrimary, style = EntropyTypography.CaptionMono)
                    }
                    Text(text = st.detailText, color = EntropyTextSecondary, style = EntropyTypography.CaptionMono)
                    if (st.lastRunSummary.isNotEmpty()) {
                        Text(text = st.lastRunSummary, color = EntropyTextMuted, style = EntropyTypography.CaptionMono)
                    }
                }
            }
        }

        // Section 9: Sensor Fusion Status
        EntropyFramedPanel(
            modifier = Modifier.fillMaxWidth(),
            backgroundColor = EntropySurface
        ) {
            Column(
                modifier = Modifier
                    .fillMaxWidth()
                    .padding(14.dp),
                verticalArrangement = Arrangement.spacedBy(10.dp)
            ) {
                Row(
                    modifier = Modifier.fillMaxWidth(),
                    horizontalArrangement = Arrangement.SpaceBetween,
                    verticalAlignment = Alignment.CenterVertically
                ) {
                    Text(
                        text = "SENSOR FUSION STATUS",
                        color = EntropyTextBody,
                        style = EntropyTypography.SectionHeader
                    )
                    Box(
                        modifier = Modifier
                            .clip(RoundedCornerShape(4.dp))
                            .background(EntropySurfaceElevated)
                            .border(1.dp, EntropyOrangeDim, RoundedCornerShape(4.dp))
                            .clickable(enabled = !uiState.fusion.isChecking, onClick = onRunFusionCheck)
                            .padding(horizontal = 10.dp, vertical = 7.dp)
                    ) {
                        Text(
                            text = if (uiState.fusion.isChecking) "CHECKING..." else "CHECK FUSION",
                            color = EntropyOrange,
                            style = EntropyTypography.CaptionMono.copy(fontWeight = FontWeight.Bold)
                        )
                    }
                }

                if (uiState.fusion.tags.isNotEmpty()) {
                    FlowRow(
                        horizontalArrangement = Arrangement.spacedBy(6.dp),
                        verticalArrangement = Arrangement.spacedBy(6.dp)
                    ) {
                        uiState.fusion.tags.forEach { tag ->
                            val chipColor = when (tag.severity) {
                                FusionChipSeverity.RED -> EntropyCriticalRed
                                FusionChipSeverity.ORANGE -> EntropyAmber
                                FusionChipSeverity.GREEN -> EntropyNominalGreen
                            }
                            Box(
                                modifier = Modifier
                                    .clip(RoundedCornerShape(4.dp))
                                    .background(chipColor.copy(alpha = 0.14f))
                                    .border(1.dp, chipColor, RoundedCornerShape(4.dp))
                                    .padding(horizontal = 8.dp, vertical = 5.dp)
                            ) {
                                Text(
                                    text = tag.label,
                                    color = chipColor,
                                    style = EntropyTypography.CaptionMono.copy(fontWeight = FontWeight.Bold)
                                )
                            }
                        }
                    }
                }

                Text(
                    text = uiState.fusion.explanation,
                    color = if (uiState.fusion.timedOut) EntropyAmber else EntropyTextSecondary,
                    style = EntropyTypography.CaptionMono
                )
            }
        }

        // Section 10: Baseline Calibration
        EntropyFramedPanel(
            modifier = Modifier.fillMaxWidth(),
            backgroundColor = EntropySurface
        ) {
            Column(
                modifier = Modifier
                    .fillMaxWidth()
                    .padding(14.dp),
                verticalArrangement = Arrangement.spacedBy(10.dp)
            ) {
                Row(
                    modifier = Modifier.fillMaxWidth(),
                    horizontalArrangement = Arrangement.SpaceBetween,
                    verticalAlignment = Alignment.CenterVertically
                ) {
                    Text(
                        text = "BASELINE CALIBRATION",
                        color = EntropyTextBody,
                        style = EntropyTypography.SectionHeader
                    )
                    Text(
                        text = "${(progress * 100).toInt()}% (${cal.sampleCount}/${cal.totalSamples})",
                        color = if (cal.isCalibrating) EntropyOrange else EntropyNominalGreen,
                        style = EntropyTypography.CaptionMono.copy(fontWeight = FontWeight.Bold)
                    )
                }

                Box(
                    modifier = Modifier
                        .fillMaxWidth()
                        .height(10.dp)
                        .clip(RoundedCornerShape(3.dp))
                        .background(EntropySurfaceDark)
                        .border(1.dp, EntropyBorder, RoundedCornerShape(3.dp))
                ) {
                    Box(
                        modifier = Modifier
                            .fillMaxWidth(progress)
                            .height(10.dp)
                            .background(if (cal.isCalibrating) EntropyOrange else EntropyNominalGreen)
                    )
                }

                if (cal.statusMessage.isNotEmpty()) {
                    Text(
                        text = cal.statusMessage,
                        color = EntropyTextSecondary,
                        style = EntropyTypography.CaptionMono
                    )
                }

                Row(
                    modifier = Modifier.fillMaxWidth(),
                    horizontalArrangement = Arrangement.spacedBy(8.dp)
                ) {
                    Box(
                        modifier = Modifier
                            .weight(1f)
                            .height(40.dp)
                            .clip(RoundedCornerShape(4.dp))
                            .background(EntropyOrange)
                            .clickable(enabled = !cal.isCalibrating) { showCalibrateConfirm = true },
                        contentAlignment = Alignment.Center
                    ) {
                        Text(
                            text = if (cal.isCalibrating) "CALIBRATING..." else "START CALIBRATION",
                            color = EntropyButtonTextDark,
                            style = EntropyTypography.CaptionMono.copy(fontWeight = FontWeight.Bold)
                        )
                    }

                    Box(
                        modifier = Modifier
                            .weight(1f)
                            .height(40.dp)
                            .clip(RoundedCornerShape(4.dp))
                            .background(EntropySurfaceElevated)
                            .border(1.dp, EntropyCriticalRed.copy(alpha = 0.7f), RoundedCornerShape(4.dp))
                            .clickable(onClick = onCalibrateAbort),
                        contentAlignment = Alignment.Center
                    ) {
                        Text(
                            text = "ABORT",
                            color = EntropyCriticalRed,
                            style = EntropyTypography.CaptionMono.copy(fontWeight = FontWeight.Bold)
                        )
                    }
                }

                Row(
                    modifier = Modifier.fillMaxWidth(),
                    horizontalArrangement = Arrangement.spacedBy(8.dp)
                ) {
                    InfoBox(
                        if (cal.isCalibratedSaved) "NVS THRESHOLD (SAVED)" else "NVS THRESHOLD",
                        String.format(Locale.US, "%.6f", cal.nvsThreshold),
                        Modifier.weight(1f)
                    )
                    InfoBox(
                        "DEFAULT THRESHOLD",
                        String.format(Locale.US, "%.6f", cal.defaultThreshold),
                        Modifier.weight(1f)
                    )
                }

                Box(
                    modifier = Modifier
                        .fillMaxWidth()
                        .height(36.dp)
                        .clip(RoundedCornerShape(4.dp))
                        .background(EntropySurfaceDark)
                        .border(1.dp, EntropyBorder, RoundedCornerShape(4.dp))
                        .clickable(onClick = onCheckCalibrationStatus),
                    contentAlignment = Alignment.Center
                ) {
                    Text(
                        text = "CHECK STATUS",
                        color = EntropyTextPrimary,
                        style = EntropyTypography.CaptionMono.copy(fontWeight = FontWeight.Bold)
                    )
                }
            }
        }

        // Section 11: AI Watchdog Health
        EntropyFramedPanel(
            modifier = Modifier.fillMaxWidth(),
            backgroundColor = EntropySurface
        ) {
            Column(
                modifier = Modifier
                    .fillMaxWidth()
                    .padding(14.dp),
                verticalArrangement = Arrangement.spacedBy(10.dp)
            ) {
                Row(
                    modifier = Modifier.fillMaxWidth(),
                    horizontalArrangement = Arrangement.SpaceBetween,
                    verticalAlignment = Alignment.CenterVertically
                ) {
                    Text(
                        text = "AI WATCHDOG HEALTH",
                        color = EntropyTextBody,
                        style = EntropyTypography.SectionHeader
                    )
                    Box(
                        modifier = Modifier
                            .clip(RoundedCornerShape(4.dp))
                            .background(EntropySurfaceElevated)
                            .border(1.dp, EntropyOrangeDim, RoundedCornerShape(4.dp))
                            .clickable(enabled = !uiState.watchdog.isChecking, onClick = onCheckWatchdog)
                            .padding(horizontal = 10.dp, vertical = 7.dp)
                    ) {
                        Text(
                            text = if (uiState.watchdog.isChecking) "CHECKING..." else "CHECK WATCHDOG",
                            color = EntropyOrange,
                            style = EntropyTypography.CaptionMono.copy(fontWeight = FontWeight.Bold)
                        )
                    }
                }

                val wd = uiState.watchdog
                val healthColor = when (wd.isHealthy) {
                    true -> EntropyNominalGreen
                    false -> EntropyCriticalRed
                    null -> EntropyTextSecondary
                }
                val healthLabel = when {
                    wd.timedOut -> "▲ TIMED OUT"
                    wd.isHealthy == true -> "● HEALTHY"
                    wd.isHealthy == false -> "■ FAULT (${wd.faultCode})"
                    else -> "○ STANDBY — TAP CHECK WATCHDOG"
                }

                Column(
                    modifier = Modifier
                        .fillMaxWidth()
                        .clip(RoundedCornerShape(4.dp))
                        .background(EntropySurfaceDark)
                        .border(1.dp, EntropyBorder, RoundedCornerShape(4.dp))
                        .padding(10.dp),
                    verticalArrangement = Arrangement.spacedBy(4.dp)
                ) {
                    Text(
                        text = healthLabel,
                        color = healthColor,
                        style = EntropyTypography.ActionStep.copy(fontWeight = FontWeight.Bold)
                    )
                    Text(text = wd.faultDescription, color = EntropyTextBody, style = EntropyTypography.CaptionMono)
                    Text(
                        text = "ReInitCount: ${wd.reInitCount}  |  ConsecErrors: ${wd.consecErrors}  |  Boot #${uiState.bootCount}",
                        color = EntropyTextSecondary,
                        style = EntropyTypography.CaptionMono
                    )
                }
            }
        }

        // Alert Notification Toggles
        EntropyFramedPanel(
            modifier = Modifier.fillMaxWidth(),
            backgroundColor = EntropySurface
        ) {
            Column(
                modifier = Modifier
                    .fillMaxWidth()
                    .padding(14.dp),
                verticalArrangement = Arrangement.spacedBy(8.dp)
            ) {
                Text(
                    text = "ALERT NOTIFICATIONS",
                    color = EntropyTextBody,
                    style = EntropyTypography.SectionHeader
                )

                ToggleRow(
                    title = "CRITICAL ALARM SOUND",
                    subtitle = "Play audible alarm on CRITICAL grade (score >= 9.0)",
                    checked = uiState.soundAlertsEnabled,
                    onCheckedChange = onToggleSoundAlerts
                )

                ToggleRow(
                    title = "HAPTIC VIBRATION",
                    subtitle = "Long-short-short-long pattern on CRITICAL, pulse on HIGH",
                    checked = uiState.vibrationAlertsEnabled,
                    onCheckedChange = onToggleVibrationAlerts
                )

                ToggleRow(
                    title = "BACKGROUND NOTIFICATIONS",
                    subtitle = "Keep ECU fault notifications active while minimized",
                    checked = uiState.backgroundAlertsEnabled,
                    onCheckedChange = onToggleBackgroundAlerts
                )
            }
        }

        // Supabase Cloud Sync Status & Controls
        EntropyFramedPanel(
            modifier = Modifier.fillMaxWidth(),
            backgroundColor = EntropySurface
        ) {
            val cloud = uiState.cloudSync
            val syncStatusColor = when {
                cloud.lastError.isNotEmpty() -> EntropyCriticalRed
                cloud.isSyncing -> EntropyAmber
                cloud.isConnected -> EntropyNominalGreen
                else -> EntropyTextSecondary
            }
            val syncStatusLabel = when {
                !cloud.isEnabled -> "○ DISABLED"
                cloud.lastError.isNotEmpty() -> "✗ SYNC ERROR"
                cloud.isSyncing -> "⟳ SYNCING..."
                cloud.isConnected -> "● SYNCED"
                else -> "○ STANDBY"
            }

            Column(
                modifier = Modifier
                    .fillMaxWidth()
                    .padding(14.dp),
                verticalArrangement = Arrangement.spacedBy(10.dp)
            ) {
                Row(
                    modifier = Modifier.fillMaxWidth(),
                    horizontalArrangement = Arrangement.SpaceBetween,
                    verticalAlignment = Alignment.CenterVertically
                ) {
                    Column(modifier = Modifier.weight(1f)) {
                        Text(
                            text = "SUPABASE CLOUD SYNC",
                            color = EntropyTextBody,
                            style = EntropyTypography.SectionHeader
                        )
                        Text(
                            text = syncStatusLabel,
                            color = syncStatusColor,
                            style = EntropyTypography.CaptionMono.copy(fontWeight = FontWeight.Bold)
                        )
                    }
                    Switch(
                        checked = cloud.isEnabled,
                        onCheckedChange = onToggleCloudSync,
                        colors = SwitchDefaults.colors(
                            checkedThumbColor = EntropyButtonTextDark,
                            checkedTrackColor = EntropyOrange
                        )
                    )
                }

                Row(
                    modifier = Modifier.fillMaxWidth(),
                    horizontalArrangement = Arrangement.spacedBy(8.dp)
                ) {
                    InfoBox(
                        label = "SAMPLES SYNCED",
                        value = cloud.syncedSamplesCount.toString(),
                        modifier = Modifier.weight(1f)
                    )
                    InfoBox(
                        label = "EVENTS SYNCED",
                        value = cloud.syncedEventsCount.toString(),
                        modifier = Modifier.weight(1f)
                    )
                }

                Row(
                    modifier = Modifier.fillMaxWidth(),
                    horizontalArrangement = Arrangement.spacedBy(8.dp)
                ) {
                    InfoBox(
                        label = "QUEUED",
                        value = cloud.pendingSamplesCount.toString(),
                        modifier = Modifier.weight(1f)
                    )
                    InfoBox(
                        label = "LAST SYNC",
                        value = cloud.lastSyncTime.ifEmpty { "—" },
                        modifier = Modifier.weight(1f)
                    )
                }

                if (cloud.activeSessionId.isNotEmpty()) {
                    Text(
                        text = "Session: ${cloud.activeSessionId.take(18)}...",
                        color = EntropyTextMuted,
                        style = EntropyTypography.CaptionMono
                    )
                }

                if (cloud.lastError.isNotEmpty()) {
                    Box(
                        modifier = Modifier
                            .fillMaxWidth()
                            .clip(RoundedCornerShape(4.dp))
                            .background(EntropyCriticalRed.copy(alpha = 0.12f))
                            .border(1.dp, EntropyCriticalRed.copy(alpha = 0.7f), RoundedCornerShape(4.dp))
                            .padding(10.dp)
                    ) {
                        Text(
                            text = cloud.lastError,
                            color = EntropyCriticalRed,
                            style = EntropyTypography.CaptionMono
                        )
                    }
                }

                Box(
                    modifier = Modifier
                        .fillMaxWidth()
                        .height(40.dp)
                        .clip(RoundedCornerShape(4.dp))
                        .background(if (cloud.isSyncing) EntropySurfaceElevated else EntropyOrange)
                        .clickable(enabled = !cloud.isSyncing, onClick = onSyncCloudNow),
                    contentAlignment = Alignment.Center
                ) {
                    if (cloud.isSyncing) {
                        CircularProgressIndicator(
                            modifier = Modifier.size(18.dp),
                            color = EntropyOrange,
                            strokeWidth = 2.dp
                        )
                    } else {
                        Text(
                            text = "SYNC NOW",
                            color = EntropyButtonTextDark,
                            style = EntropyTypography.ButtonMono
                        )
                    }
                }
            }
        }
    }

    if (showCalibrateConfirm) {
        AlertDialog(
            onDismissRequest = { showCalibrateConfirm = false },
            containerColor = EntropySurfaceElevated,
            titleContentColor = EntropyTextPrimary,
            textContentColor = EntropyTextBody,
            title = {
                Text(
                    text = "Confirm Baseline Calibration",
                    style = EntropyTypography.SectionHeader
                )
            },
            text = {
                Text(
                    text = "Keep vehicle idling or parked in a normal, healthy state for ~60 seconds. Do not rev the engine or disconnect BLE.",
                    style = EntropyTypography.CaptionMono
                )
            },
            confirmButton = {
                TextButton(
                    onClick = {
                        showCalibrateConfirm = false
                        onCalibrateStart()
                    }
                ) {
                    Text("START", color = EntropyOrange, style = EntropyTypography.ButtonMono)
                }
            },
            dismissButton = {
                TextButton(onClick = { showCalibrateConfirm = false }) {
                    Text("CANCEL", color = EntropyTextSecondary, style = EntropyTypography.CaptionMono)
                }
            }
        )
    }
}

@Composable
private fun InfoBox(label: String, value: String, modifier: Modifier = Modifier) {
    Column(
        modifier = modifier
            .clip(RoundedCornerShape(4.dp))
            .background(EntropySurfaceDark)
            .border(1.dp, EntropyBorder, RoundedCornerShape(4.dp))
            .padding(10.dp),
        verticalArrangement = Arrangement.spacedBy(3.dp)
    ) {
        Text(text = label, color = EntropyTextSecondary, style = EntropyTypography.CaptionMono)
        Text(text = value, color = EntropyTextPrimary, style = EntropyTypography.ActionStep)
    }
}

@Composable
private fun ToggleRow(
    title: String,
    subtitle: String,
    checked: Boolean,
    onCheckedChange: (Boolean) -> Unit
) {
    Row(
        modifier = Modifier
            .fillMaxWidth()
            .clip(RoundedCornerShape(4.dp))
            .background(EntropySurfaceDark)
            .border(1.dp, EntropyBorder, RoundedCornerShape(4.dp))
            .padding(horizontal = 10.dp, vertical = 6.dp),
        horizontalArrangement = Arrangement.SpaceBetween,
        verticalAlignment = Alignment.CenterVertically
    ) {
        Column(modifier = Modifier.weight(1f)) {
            Text(text = title, color = EntropyTextPrimary, style = EntropyTypography.CaptionMono.copy(fontWeight = FontWeight.Bold))
            Text(text = subtitle, color = EntropyTextSecondary, style = EntropyTypography.CaptionMono)
        }
        Switch(
            checked = checked,
            onCheckedChange = onCheckedChange,
            colors = SwitchDefaults.colors(
                checkedThumbColor = EntropyButtonTextDark,
                checkedTrackColor = EntropyOrange
            )
        )
    }
}
