package com.example.entropy.ui.screens

import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.horizontalScroll
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.IntrinsicSize
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.ExperimentalMaterial3Api
import androidx.compose.material3.ModalBottomSheet
import androidx.compose.material3.Text
import androidx.compose.material3.rememberModalBottomSheetState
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
import com.example.entropy.ble.EspTelemetryParser
import com.example.entropy.model.AiGrade
import com.example.entropy.model.EntropyUiState
import com.example.entropy.model.FaultEvent
import com.example.entropy.ui.components.AiGradePill
import com.example.entropy.ui.components.EntropyFramedPanel
import com.example.entropy.ui.components.SubScreenTopBar
import com.example.entropy.ui.components.accentColor
import com.example.entropy.ui.theme.EntropyBackground
import com.example.entropy.ui.theme.EntropyBorder
import com.example.entropy.ui.theme.EntropyButtonTextDark
import com.example.entropy.ui.theme.EntropyNominalGreen
import com.example.entropy.ui.theme.EntropyOrange
import com.example.entropy.ui.theme.EntropySurface
import com.example.entropy.ui.theme.EntropySurfaceDark
import com.example.entropy.ui.theme.EntropySurfaceElevated
import com.example.entropy.ui.theme.EntropyTextBody
import com.example.entropy.ui.theme.EntropyTextMuted
import com.example.entropy.ui.theme.EntropyTextPrimary
import com.example.entropy.ui.theme.EntropyTextSecondary
import com.example.entropy.ui.theme.EntropyTypography
import java.util.Locale

@OptIn(ExperimentalMaterial3Api::class)
@Composable
fun FaultHistoryScreen(
    uiState: EntropyUiState,
    onBackClick: () -> Unit,
    onBleClick: () -> Unit,
    onExportFaultCsv: () -> Unit,
    modifier: Modifier = Modifier
) {
    var selectedFilter by remember { mutableStateOf<AiGrade?>(null) }
    var selectedEvent by remember { mutableStateOf<FaultEvent?>(null) }

    val filteredEvents = remember(uiState.faultHistory, selectedFilter) {
        if (selectedFilter == null) uiState.faultHistory
        else uiState.faultHistory.filter { it.grade == selectedFilter }
    }

    val elapsedMinutes = ((System.currentTimeMillis() - uiState.sessionStartMs) / 60_000L).coerceAtLeast(0L)
    val sessionDurationStr = String.format(Locale.US, "%02d:%02d", elapsedMinutes / 60L, elapsedMinutes % 60L)

    Column(
        modifier = modifier
            .fillMaxSize()
            .background(EntropyBackground)
            .verticalScroll(rememberScrollState())
            .padding(horizontal = 14.dp, vertical = 10.dp),
        verticalArrangement = Arrangement.spacedBy(12.dp)
    ) {
        SubScreenTopBar(
            title = "FAULT HISTORY // BLACKBOX",
            subtitle = "CONFIRMED ANOMALIES & SNAPSHOTS",
            bleStatus = uiState.bleStatus,
            isDemoMode = uiState.isDemoMode,
            onBackClick = onBackClick,
            onBleStatusClick = onBleClick
        )

        // Session Stats Bar: X anomalies | Y sensor faults | Boot #N | Session: HH:MM
        Box(
            modifier = Modifier
                .fillMaxWidth()
                .clip(RoundedCornerShape(4.dp))
                .background(EntropySurface)
                .border(1.dp, EntropyBorder, RoundedCornerShape(4.dp))
                .padding(horizontal = 12.dp, vertical = 9.dp)
        ) {
            Text(
                text = "${uiState.anomalyCount} anomalies | ${uiState.sensorFaultCount} sensor faults | Boot #${uiState.bootCount} | Session: $sessionDurationStr",
                color = EntropyTextPrimary,
                style = EntropyTypography.CaptionMono.copy(fontWeight = FontWeight.Bold)
            )
        }

        // Export Fault Report
        Box(
            modifier = Modifier
                .fillMaxWidth()
                .height(40.dp)
                .clip(RoundedCornerShape(4.dp))
                .background(EntropyOrange)
                .clickable(onClick = onExportFaultCsv),
            contentAlignment = Alignment.Center
        ) {
            Text(
                text = "EXPORT FAULT REPORT (CSV)",
                color = EntropyButtonTextDark,
                style = EntropyTypography.ButtonMono
            )
        }

        // Severity Filter Bar: ALL | LOW | MEDIUM | HIGH | CRITICAL
        Row(
            modifier = Modifier
                .fillMaxWidth()
                .horizontalScroll(rememberScrollState()),
            horizontalArrangement = Arrangement.spacedBy(6.dp)
        ) {
            FilterChip("ALL", selectedFilter == null) { selectedFilter = null }
            listOf(AiGrade.LOW, AiGrade.MEDIUM, AiGrade.HIGH, AiGrade.CRITICAL).forEach { grade ->
                FilterChip(grade.name, selectedFilter == grade) {
                    selectedFilter = if (selectedFilter == grade) null else grade
                }
            }
        }

        // Event List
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
                    text = "ANOMALY LOG (${filteredEvents.size})",
                    color = EntropyTextBody,
                    style = EntropyTypography.SectionHeader
                )

                if (filteredEvents.isEmpty()) {
                    Column(
                        modifier = Modifier
                            .fillMaxWidth()
                            .clip(RoundedCornerShape(4.dp))
                            .background(EntropySurfaceDark)
                            .border(1.dp, EntropyNominalGreen.copy(alpha = 0.35f), RoundedCornerShape(4.dp))
                            .padding(16.dp),
                        verticalArrangement = Arrangement.spacedBy(4.dp)
                    ) {
                        Text(
                            text = "● NO FAULTS RECORDED IN THIS SESSION",
                            color = EntropyNominalGreen,
                            style = EntropyTypography.ActionStep.copy(fontWeight = FontWeight.Bold)
                        )
                        Text(
                            text = "All ECU telemetry channels are operating within nominal limits.",
                            color = EntropyTextSecondary,
                            style = EntropyTypography.CaptionMono
                        )
                    }
                } else {
                    filteredEvents.forEach { ev ->
                        val gradeColor = ev.grade.accentColor()
                        Row(
                            modifier = Modifier
                                .fillMaxWidth()
                                .height(IntrinsicSize.Min)
                                .clip(RoundedCornerShape(4.dp))
                                .background(EntropySurfaceDark)
                                .border(1.dp, EntropyBorder, RoundedCornerShape(4.dp))
                                .clickable { selectedEvent = ev }
                        ) {
                            // Left grade color bar
                            Box(
                                modifier = Modifier
                                    .width(5.dp)
                                    .fillMaxHeight()
                                    .background(gradeColor)
                            )

                            Row(
                                modifier = Modifier
                                    .weight(1f)
                                    .padding(10.dp),
                                horizontalArrangement = Arrangement.SpaceBetween,
                                verticalAlignment = Alignment.CenterVertically
                            ) {
                                Column(
                                    verticalArrangement = Arrangement.spacedBy(4.dp),
                                    modifier = Modifier.weight(1f)
                                ) {
                                    Text(
                                        text = "${ev.timestamp} • ${EspTelemetryParser.translatePrimaryFault(ev.primarySensor)}",
                                        color = EntropyTextPrimary,
                                        style = EntropyTypography.ActionStep
                                    )
                                    Text(
                                        text = "T=${ev.tempSnapshot}  V=${ev.voltSnapshot}  Vib=${ev.vibSnapshot}  I=${ev.currSnapshot}",
                                        color = EntropyTextSecondary,
                                        style = EntropyTypography.CaptionMono
                                    )
                                    Text(
                                        text = "MSE ${String.format(Locale.US, "%.2f×", ev.mseRatio)} threshold • Score ${String.format(Locale.US, "%.1f", ev.severityScore)}/10",
                                        color = gradeColor,
                                        style = EntropyTypography.CaptionMono.copy(fontWeight = FontWeight.Bold)
                                    )
                                }
                                AiGradePill(grade = ev.grade)
                            }
                        }
                    }
                }
            }
        }
    }

    // Detail Bottom Sheet when event is tapped
    selectedEvent?.let { ev ->
        val sheetState = rememberModalBottomSheetState(skipPartiallyExpanded = true)
        ModalBottomSheet(
            onDismissRequest = { selectedEvent = null },
            sheetState = sheetState,
            containerColor = EntropySurfaceElevated,
            contentColor = EntropyTextPrimary
        ) {
            Column(
                modifier = Modifier
                    .fillMaxWidth()
                    .padding(horizontal = 18.dp, vertical = 12.dp),
                verticalArrangement = Arrangement.spacedBy(10.dp)
            ) {
                Row(
                    modifier = Modifier.fillMaxWidth(),
                    horizontalArrangement = Arrangement.SpaceBetween,
                    verticalAlignment = Alignment.CenterVertically
                ) {
                    Text(
                        text = EspTelemetryParser.translatePrimaryFault(ev.primarySensor),
                        color = ev.grade.accentColor(),
                        style = EntropyTypography.SectionHeader
                    )
                    AiGradePill(grade = ev.grade)
                }

                Text(
                    text = "Time: ${ev.timestamp} • Boot #${ev.bootCount} • Uptime: ${ev.uptimeMs}ms",
                    color = EntropyTextSecondary,
                    style = EntropyTypography.CaptionMono
                )

                Text(
                    text = "MSE ${String.format(Locale.US, "%.4f", ev.mse)} vs Thr ${String.format(Locale.US, "%.4f", ev.threshold)} (${String.format(Locale.US, "%.2f×", ev.mseRatio)}) • Confidence ${(ev.confidence * 100).toInt()}% • Trend ${ev.trend.name}",
                    color = EntropyTextPrimary,
                    style = EntropyTypography.CaptionMono
                )

                Row(
                    modifier = Modifier.fillMaxWidth(),
                    horizontalArrangement = Arrangement.spacedBy(6.dp)
                ) {
                    SnapshotTag("TEMP", ev.tempSnapshot, Modifier.weight(1f))
                    SnapshotTag("BATTERY", ev.voltSnapshot, Modifier.weight(1f))
                    SnapshotTag("VIB", ev.vibSnapshot, Modifier.weight(1f))
                }
                Row(
                    modifier = Modifier.fillMaxWidth(),
                    horizontalArrangement = Arrangement.spacedBy(6.dp)
                ) {
                    SnapshotTag("CURRENT", ev.currSnapshot, Modifier.weight(1f))
                    SnapshotTag("ACCEL", ev.accelSnapshot, Modifier.weight(1f))
                    SnapshotTag("SEVERITY", "${String.format(Locale.US, "%.1f", ev.severityScore)}/10", Modifier.weight(1f))
                }

                if (ev.aiExplanation.isNotEmpty()) {
                    Box(
                        modifier = Modifier
                            .fillMaxWidth()
                            .clip(RoundedCornerShape(4.dp))
                            .background(EntropySurfaceDark)
                            .border(1.dp, EntropyBorder, RoundedCornerShape(4.dp))
                            .padding(10.dp)
                    ) {
                        Text(
                            text = ev.aiExplanation,
                            color = EntropyTextBody,
                            style = EntropyTypography.CaptionMono
                        )
                    }
                }

                Box(
                    modifier = Modifier
                        .fillMaxWidth()
                        .padding(top = 4.dp, bottom = 14.dp)
                        .height(42.dp)
                        .clip(RoundedCornerShape(4.dp))
                        .background(EntropyOrange)
                        .clickable { selectedEvent = null },
                    contentAlignment = Alignment.Center
                ) {
                    Text(
                        text = "CLOSE",
                        color = EntropyButtonTextDark,
                        style = EntropyTypography.ButtonMono
                    )
                }
            }
        }
    }
}

@Composable
private fun FilterChip(
    label: String,
    selected: Boolean,
    onClick: () -> Unit
) {
    Box(
        modifier = Modifier
            .clip(RoundedCornerShape(4.dp))
            .background(if (selected) EntropyOrange else EntropySurfaceElevated)
            .border(1.dp, if (selected) EntropyOrange else EntropyBorder, RoundedCornerShape(4.dp))
            .clickable(onClick = onClick)
            .padding(horizontal = 10.dp, vertical = 6.dp)
    ) {
        Text(
            text = label,
            color = if (selected) EntropyButtonTextDark else EntropyTextSecondary,
            style = EntropyTypography.CaptionMono.copy(fontWeight = FontWeight.Bold)
        )
    }
}

@Composable
private fun SnapshotTag(label: String, value: String, modifier: Modifier = Modifier) {
    Column(
        modifier = modifier
            .clip(RoundedCornerShape(3.dp))
            .background(EntropySurfaceDark)
            .border(1.dp, EntropyBorder, RoundedCornerShape(3.dp))
            .padding(8.dp),
        verticalArrangement = Arrangement.spacedBy(2.dp)
    ) {
        Text(text = label, color = EntropyTextMuted, style = EntropyTypography.CaptionMono)
        Text(
            text = value,
            color = EntropyTextPrimary,
            style = EntropyTypography.CaptionMono.copy(fontWeight = FontWeight.Bold)
        )
    }
}
