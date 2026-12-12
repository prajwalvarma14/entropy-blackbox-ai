package com.example.entropy.ui.screens

import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.unit.dp
import com.example.entropy.model.EntropyUiState
import com.example.entropy.model.SensorCardData
import com.example.entropy.ui.components.EntropyFramedPanel
import com.example.entropy.ui.components.LedIndicatorBar
import com.example.entropy.ui.components.SubScreenTopBar
import com.example.entropy.ui.components.accentColor
import com.example.entropy.ui.theme.EntropyBackground
import com.example.entropy.ui.theme.EntropyBorder
import com.example.entropy.ui.theme.EntropyButtonTextDark
import com.example.entropy.ui.theme.EntropyOrange
import com.example.entropy.ui.theme.EntropySurface
import com.example.entropy.ui.theme.EntropySurfaceDark
import com.example.entropy.ui.theme.EntropyTextBody
import com.example.entropy.ui.theme.EntropyTextPrimary
import com.example.entropy.ui.theme.EntropyTextSecondary
import com.example.entropy.ui.theme.EntropyTypography

@Composable
fun SensorDetailScreen(
    uiState: EntropyUiState,
    sensor: SensorCardData,
    onBackClick: () -> Unit,
    onBleClick: () -> Unit,
    onDispatchEspCommand: (String) -> Unit,
    modifier: Modifier = Modifier
) {
    val ledColor = sensor.severity.accentColor()

    Column(
        modifier = modifier
            .fillMaxSize()
            .background(EntropyBackground)
            .verticalScroll(rememberScrollState())
            .padding(horizontal = 14.dp, vertical = 10.dp),
        verticalArrangement = Arrangement.spacedBy(12.dp)
    ) {
        SubScreenTopBar(
            title = "SENSOR // ${sensor.label} CHANNEL",
            subtitle = "${uiState.nodeLabel} • ESP32 TELEMETRY",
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
                        text = "${sensor.label} LIVE READOUT",
                        color = EntropyTextBody,
                        style = EntropyTypography.SectionHeader
                    )
                    LedIndicatorBar(color = ledColor)
                }

                Text(
                    text = sensor.valueText,
                    color = EntropyTextPrimary,
                    style = EntropyTypography.HeroMetric
                )

                Text(
                    text = "${sensor.statusLine1} // ${sensor.statusLine2}",
                    color = EntropyOrange,
                    style = EntropyTypography.ActionStep
                )

                Row(
                    modifier = Modifier.fillMaxWidth(),
                    horizontalArrangement = Arrangement.spacedBy(8.dp)
                ) {
                    ThresholdBox("MIN LIMIT", sensor.minThreshold, Modifier.weight(1f))
                    ThresholdBox("MAX LIMIT", sensor.maxThreshold, Modifier.weight(1f))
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
                verticalArrangement = Arrangement.spacedBy(10.dp)
            ) {
                Text(
                    text = "ECU CHANNEL DIAGNOSTIC",
                    color = EntropyTextBody,
                    style = EntropyTypography.SectionHeader
                )
                Text(
                    text = "Dispatch an on-demand diagnostic query for this channel to the connected ECU.",
                    color = EntropyTextSecondary,
                    style = EntropyTypography.CaptionMono
                )

                Box(
                    modifier = Modifier
                        .fillMaxWidth()
                        .height(42.dp)
                        .clip(RoundedCornerShape(4.dp))
                        .background(EntropyOrange)
                        .clickable { onDispatchEspCommand(sensor.espCommandHint) },
                    contentAlignment = Alignment.Center
                ) {
                    Text(
                        text = "QUERY ${sensor.label} CHANNEL",
                        color = EntropyButtonTextDark,
                        style = EntropyTypography.ButtonMono
                    )
                }
            }
        }
    }
}

@Composable
private fun ThresholdBox(label: String, value: String, modifier: Modifier = Modifier) {
    Column(
        modifier = modifier
            .clip(RoundedCornerShape(4.dp))
            .background(EntropySurfaceDark)
            .border(1.dp, EntropyBorder, RoundedCornerShape(4.dp))
            .padding(10.dp),
        verticalArrangement = Arrangement.spacedBy(4.dp)
    ) {
        Text(text = label, color = EntropyTextSecondary, style = EntropyTypography.CaptionMono)
        Text(text = value, color = EntropyTextPrimary, style = EntropyTypography.CardMetric)
    }
}
