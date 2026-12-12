package com.example.entropy.ui.screens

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
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableFloatStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import com.example.entropy.model.EntropyUiState
import com.example.entropy.ui.components.CriticalFaultBadge
import com.example.entropy.ui.components.EntropyFramedPanel
import com.example.entropy.ui.components.MseOscilloscopeChart
import com.example.entropy.ui.components.SubScreenTopBar
import com.example.entropy.ui.theme.EntropyBackground
import com.example.entropy.ui.theme.EntropyBorder
import com.example.entropy.ui.theme.EntropyButtonTextDark
import com.example.entropy.ui.theme.EntropyNominalGreen
import com.example.entropy.ui.theme.EntropyOrange
import com.example.entropy.ui.theme.EntropyOrangeDim
import com.example.entropy.ui.theme.EntropySurface
import com.example.entropy.ui.theme.EntropySurfaceDark
import com.example.entropy.ui.theme.EntropySurfaceElevated
import com.example.entropy.ui.theme.EntropyTextBody
import com.example.entropy.ui.theme.EntropyTextPrimary
import com.example.entropy.ui.theme.EntropyTextSecondary
import com.example.entropy.ui.theme.EntropyTypography
import kotlinx.coroutines.delay

@Composable
fun TelemetryDetailScreen(
    uiState: EntropyUiState,
    onBackClick: () -> Unit,
    onBleClick: () -> Unit,
    onToggleStream: () -> Unit,
    onToggleJsonSimulator: () -> Unit,
    modifier: Modifier = Modifier
) {
    var phase by remember { mutableFloatStateOf(0f) }

    LaunchedEffect(uiState.isWaveformLive, uiState.hasLiveEspData) {
        while (uiState.isWaveformLive && !uiState.hasLiveEspData) {
            delay(60L)
            phase += 0.25f
        }
    }

    Column(
        modifier = modifier
            .fillMaxSize()
            .background(EntropyBackground)
            .verticalScroll(rememberScrollState())
            .padding(horizontal = 14.dp, vertical = 10.dp),
        verticalArrangement = Arrangement.spacedBy(12.dp)
    ) {
        SubScreenTopBar(
            title = "MSE ANOMALY // INSPECTOR",
            subtitle = "${uiState.nodeLabel} • ${uiState.linkBand} TELEMETRY",
            bleStatus = uiState.bleStatus,
            isDemoMode = uiState.isDemoMode,
            onBackClick = onBackClick,
            onBleStatusClick = onBleClick
        )

        EntropyFramedPanel(
            modifier = Modifier.fillMaxWidth(),
            backgroundColor = EntropySurface
        ) {
            Column(
                modifier = Modifier
                    .fillMaxWidth()
                    .padding(14.dp),
                verticalArrangement = Arrangement.spacedBy(12.dp)
            ) {
                Row(
                    modifier = Modifier.fillMaxWidth(),
                    horizontalArrangement = Arrangement.SpaceBetween,
                    verticalAlignment = Alignment.CenterVertically
                ) {
                    Text(
                        text = uiState.mseValue,
                        color = EntropyTextPrimary,
                        style = EntropyTypography.HeroMetric
                    )
                    if (uiState.isCriticalFault) {
                        CriticalFaultBadge(
                            title = "CRITICAL FAULT",
                            subtitle = "THRESHOLD (>${uiState.mseThreshold})"
                        )
                    } else {
                        Box(
                            modifier = Modifier
                                .clip(RoundedCornerShape(4.dp))
                                .background(EntropySurfaceElevated)
                                .border(1.dp, EntropyNominalGreen.copy(alpha = 0.6f), RoundedCornerShape(4.dp))
                                .padding(horizontal = 10.dp, vertical = 7.dp)
                        ) {
                            Column {
                                Text(
                                    text = "NOMINAL STATE",
                                    color = EntropyNominalGreen,
                                    style = EntropyTypography.BadgeTitle
                                )
                                Text(
                                    text = "LIMIT (<${uiState.mseThreshold})",
                                    color = EntropyTextSecondary,
                                    style = EntropyTypography.BadgeSubtitle
                                )
                            }
                        }
                    }
                }

                MseOscilloscopeChart(
                    samples = uiState.waveformSamples,
                    threshold = uiState.mseThresholdNumeric,
                    phaseShift = phase,
                    modifier = Modifier.fillMaxWidth()
                )

                Row(
                    modifier = Modifier.fillMaxWidth(),
                    horizontalArrangement = Arrangement.spacedBy(8.dp)
                ) {
                    Box(
                        modifier = Modifier
                            .weight(1f)
                            .height(40.dp)
                            .clip(RoundedCornerShape(4.dp))
                            .background(if (uiState.isWaveformLive) EntropyOrange else EntropySurfaceElevated)
                            .border(1.dp, EntropyOrangeDim, RoundedCornerShape(4.dp))
                            .clickable(onClick = onToggleStream),
                        contentAlignment = Alignment.Center
                    ) {
                        Text(
                            text = if (uiState.isWaveformLive) "PAUSE GRAPH" else "RESUME GRAPH",
                            color = if (uiState.isWaveformLive) EntropyButtonTextDark else EntropyOrange,
                            style = EntropyTypography.ButtonMono
                        )
                    }

                    Box(
                        modifier = Modifier
                            .weight(1f)
                            .height(40.dp)
                            .clip(RoundedCornerShape(4.dp))
                            .background(if (uiState.isSimulatingStream) EntropyOrange.copy(alpha = 0.16f) else EntropySurfaceElevated)
                            .border(1.dp, if (uiState.isSimulatingStream) EntropyOrange else EntropyBorder, RoundedCornerShape(4.dp))
                            .clickable(onClick = onToggleJsonSimulator),
                        contentAlignment = Alignment.Center
                    ) {
                        Text(
                            text = if (uiState.isSimulatingStream) "STOP SIMULATION" else "SIMULATE STREAM",
                            color = if (uiState.isSimulatingStream) EntropyOrange else EntropyTextPrimary,
                            style = EntropyTypography.CaptionMono.copy(fontWeight = FontWeight.Bold)
                        )
                    }
                }
            }
        }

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
                    text = "SPECTRUM & TELEMETRY METADATA",
                    color = EntropyTextBody,
                    style = EntropyTypography.SectionHeader
                )
                Spacer(modifier = Modifier.height(2.dp))
                MetadataRow("GRAPH SOURCE", if (uiState.hasLiveEspData) "LIVE ECU STREAM (${uiState.waveformSamples.size} PTS)" else "DEFAULT SIGNATURE")
                MetadataRow("BANDWIDTH", "0 Hz — 500 Hz")
                MetadataRow("FAULT THRESHOLD", "> ${uiState.mseThreshold} MSE")
                MetadataRow("BLE STATUS", uiState.bleStatusMessage)
            }
        }
    }
}

@Composable
private fun MetadataRow(label: String, value: String) {
    Row(
        modifier = Modifier
            .fillMaxWidth()
            .clip(RoundedCornerShape(3.dp))
            .background(EntropySurfaceDark)
            .border(1.dp, EntropyBorder, RoundedCornerShape(3.dp))
            .padding(horizontal = 10.dp, vertical = 8.dp),
        horizontalArrangement = Arrangement.SpaceBetween
    ) {
        Text(text = label, color = EntropyTextSecondary, style = EntropyTypography.CaptionMono)
        Text(text = value, color = EntropyTextPrimary, style = EntropyTypography.CaptionMono)
    }
}
