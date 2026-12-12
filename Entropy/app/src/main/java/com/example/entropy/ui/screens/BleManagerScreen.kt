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
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.text.BasicTextField
import androidx.compose.foundation.text.KeyboardActions
import androidx.compose.foundation.text.KeyboardOptions
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.Switch
import androidx.compose.material3.SwitchDefaults
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.SolidColor
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.input.ImeAction
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.example.entropy.model.BleLinkStatus
import com.example.entropy.model.BleNodeInfo
import com.example.entropy.model.EntropyUiState
import com.example.entropy.ui.components.ArrowRightIcon
import com.example.entropy.ui.components.BluetoothSmallIcon
import com.example.entropy.ui.components.EntropyFramedPanel
import com.example.entropy.ui.components.SubScreenTopBar
import com.example.entropy.ui.theme.EntropyAmber
import com.example.entropy.ui.theme.EntropyBackground
import com.example.entropy.ui.theme.EntropyBorder
import com.example.entropy.ui.theme.EntropyButtonTextDark
import com.example.entropy.ui.theme.EntropyCriticalRed
import com.example.entropy.ui.theme.EntropyNominalGreen
import com.example.entropy.ui.theme.EntropyOrange
import com.example.entropy.ui.theme.EntropyOrangeBadgeBg
import com.example.entropy.ui.theme.EntropyOrangeDim
import com.example.entropy.ui.theme.EntropySurface
import com.example.entropy.ui.theme.EntropySurfaceDark
import com.example.entropy.ui.theme.EntropySurfaceElevated
import com.example.entropy.ui.theme.EntropyTextBody
import com.example.entropy.ui.theme.EntropyTextMuted
import com.example.entropy.ui.theme.EntropyTextPrimary
import com.example.entropy.ui.theme.EntropyTextSecondary
import com.example.entropy.ui.theme.EntropyTypography

@Composable
fun BleManagerScreen(
    uiState: EntropyUiState,
    onBackClick: () -> Unit,
    onRequestPermissions: () -> Unit,
    onToggleScan: () -> Unit,
    onConnectNode: (BleNodeInfo) -> Unit,
    onReconnectLastClick: () -> Unit,
    onDisconnectClick: () -> Unit,
    onToggleAutoReconnect: (Boolean) -> Unit,
    onToggleDemoMode: () -> Unit,
    onSendRawCommand: (String) -> Unit,
    modifier: Modifier = Modifier
) {
    var txDraft by remember { mutableStateOf("") }
    var showRawConsole by remember { mutableStateOf(false) }
    val activeNode = uiState.availableNodes.firstOrNull { it.id == uiState.activeNodeId }

    Column(
        modifier = modifier
            .fillMaxSize()
            .background(EntropyBackground)
            .verticalScroll(rememberScrollState())
            .padding(horizontal = 14.dp, vertical = 10.dp),
        verticalArrangement = Arrangement.spacedBy(12.dp)
    ) {
        SubScreenTopBar(
            title = "CONNECT // ECU LINK",
            subtitle = uiState.bleStatusMessage,
            bleStatus = uiState.bleStatus,
            isDemoMode = uiState.isDemoMode,
            onBackClick = onBackClick
        )

        if (!uiState.hasBlePermissions) {
            EntropyFramedPanel(
                modifier = Modifier.fillMaxWidth(),
                backgroundColor = EntropyOrangeBadgeBg,
                borderColor = EntropyOrangeDim,
                onClick = onRequestPermissions
            ) {
                Row(
                    modifier = Modifier
                        .fillMaxWidth()
                        .padding(12.dp),
                    horizontalArrangement = Arrangement.SpaceBetween,
                    verticalAlignment = Alignment.CenterVertically
                ) {
                    Column(
                        modifier = Modifier.weight(1f),
                        verticalArrangement = Arrangement.spacedBy(2.dp)
                    ) {
                        Text(
                            text = "BLUETOOTH PERMISSIONS REQUIRED",
                            color = EntropyOrange,
                            style = EntropyTypography.BadgeTitle
                        )
                        Text(
                            text = "Tap to allow BLE scanning & connection to BLACKBOX_ESP32.",
                            color = EntropyTextBody,
                            style = EntropyTypography.CaptionMono
                        )
                    }
                    Box(
                        modifier = Modifier
                            .clip(RoundedCornerShape(4.dp))
                            .background(EntropyOrange)
                            .padding(horizontal = 10.dp, vertical = 6.dp)
                    ) {
                        Text(
                            text = "GRANT",
                            color = EntropyButtonTextDark,
                            style = EntropyTypography.CaptionMono.copy(fontWeight = FontWeight.Bold)
                        )
                    }
                }
            }
        }

        // BLE Link Control + Remembered Device + 3-Phase Demo Mode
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
                    Column {
                        Text(
                            text = "NORDIC UART BLE (NUS)",
                            color = EntropyTextBody,
                            style = EntropyTypography.SectionHeader
                        )
                        Text(
                            text = "TARGET: BLACKBOX_ESP32 • MTU 247+",
                            color = EntropyTextSecondary,
                            style = EntropyTypography.CaptionMono
                        )
                    }

                    Row(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                        if (uiState.activeNodeId.isNotEmpty()) {
                            Box(
                                modifier = Modifier
                                    .clip(RoundedCornerShape(4.dp))
                                    .background(EntropySurfaceElevated)
                                    .border(1.dp, EntropyBorder, RoundedCornerShape(4.dp))
                                    .clickable(onClick = onDisconnectClick)
                                    .padding(horizontal = 9.dp, vertical = 6.dp)
                            ) {
                                Text(
                                    text = "DISCONNECT",
                                    color = EntropyTextSecondary,
                                    style = EntropyTypography.CaptionMono.copy(fontWeight = FontWeight.Bold)
                                )
                            }
                        }

                        Box(
                            modifier = Modifier
                                .clip(RoundedCornerShape(4.dp))
                                .background(if (uiState.bleStatus == BleLinkStatus.SCANNING) EntropyOrange else EntropySurfaceElevated)
                                .border(1.dp, EntropyOrangeDim, RoundedCornerShape(4.dp))
                                .clickable(onClick = onToggleScan)
                                .padding(horizontal = 11.dp, vertical = 6.dp)
                        ) {
                            Text(
                                text = if (uiState.bleStatus == BleLinkStatus.SCANNING) "STOP SCAN" else "SCAN 10S",
                                color = if (uiState.bleStatus == BleLinkStatus.SCANNING) EntropyButtonTextDark else EntropyOrange,
                                style = EntropyTypography.CaptionMono.copy(fontWeight = FontWeight.Bold)
                            )
                        }
                    }
                }

                if (activeNode != null) {
                    Text(
                        text = "${activeNode.name} (${activeNode.macAddress}) • MTU ${uiState.connectedMtu}",
                        color = EntropyNominalGreen,
                        style = EntropyTypography.ActionStep
                    )
                }

                // Remembered Device & 3-Attempt Auto-Reconnect
                Column(
                    modifier = Modifier
                        .fillMaxWidth()
                        .clip(RoundedCornerShape(4.dp))
                        .background(EntropySurfaceDark)
                        .border(
                            1.dp,
                            if (uiState.reconnectExhausted) EntropyAmber else EntropyBorder,
                            RoundedCornerShape(4.dp)
                        )
                        .padding(horizontal = 10.dp, vertical = 8.dp),
                    verticalArrangement = Arrangement.spacedBy(6.dp)
                ) {
                    Row(
                        modifier = Modifier.fillMaxWidth(),
                        horizontalArrangement = Arrangement.SpaceBetween,
                        verticalAlignment = Alignment.CenterVertically
                    ) {
                        Column(modifier = Modifier.weight(1f)) {
                            Text(
                                text = if (uiState.rememberedDeviceAddress.isNotEmpty()) {
                                    "REMEMBERED: ${uiState.rememberedDeviceName.ifEmpty { uiState.rememberedDeviceAddress }}"
                                } else {
                                    "AUTO-RECONNECT (3 ATTEMPTS)"
                                },
                                color = EntropyTextPrimary,
                                style = EntropyTypography.CaptionMono
                            )
                            Text(
                                text = when {
                                    uiState.bleStatus == BleLinkStatus.RECONNECTING ->
                                        "⟳ Reconnecting (attempt ${uiState.reconnectAttempt}/3)..."
                                    uiState.reconnectExhausted ->
                                        "Auto-reconnect stopped after 3 failures."
                                    uiState.rememberedDeviceAddress.isNotEmpty() ->
                                        uiState.rememberedDeviceAddress
                                    else -> "Remembers last BLACKBOX_ESP32 across launches"
                                },
                                color = if (uiState.reconnectExhausted || uiState.bleStatus == BleLinkStatus.RECONNECTING) {
                                    EntropyAmber
                                } else {
                                    EntropyTextSecondary
                                },
                                style = EntropyTypography.CaptionMono
                            )
                        }
                        Switch(
                            checked = uiState.autoReconnect,
                            onCheckedChange = onToggleAutoReconnect,
                            colors = SwitchDefaults.colors(
                                checkedThumbColor = EntropyButtonTextDark,
                                checkedTrackColor = EntropyOrange
                            )
                        )
                    }

                    if (uiState.rememberedDeviceAddress.isNotEmpty() && uiState.activeNodeId.isEmpty()) {
                        Box(
                            modifier = Modifier
                                .fillMaxWidth()
                                .clip(RoundedCornerShape(4.dp))
                                .background(
                                    if (uiState.reconnectExhausted) EntropyAmber.copy(alpha = 0.18f) else EntropySurfaceElevated
                                )
                                .border(
                                    1.dp,
                                    if (uiState.reconnectExhausted) EntropyAmber else EntropyBorder,
                                    RoundedCornerShape(4.dp)
                                )
                                .clickable(onClick = onReconnectLastClick)
                                .padding(vertical = 8.dp),
                            contentAlignment = Alignment.Center
                        ) {
                            Text(
                                text = if (uiState.reconnectExhausted) "Tap to reconnect" else "RECONNECT LAST DEVICE",
                                color = if (uiState.reconnectExhausted) EntropyAmber else EntropyTextPrimary,
                                style = EntropyTypography.CaptionMono.copy(fontWeight = FontWeight.Bold)
                            )
                        }
                    }
                }

                // 3-Phase Demo Mode Button
                Box(
                    modifier = Modifier
                        .fillMaxWidth()
                        .clip(RoundedCornerShape(4.dp))
                        .background(
                            if (uiState.isDemoMode) EntropyAmber.copy(alpha = 0.16f) else EntropySurfaceDark
                        )
                        .border(
                            1.2.dp,
                            if (uiState.isDemoMode) EntropyAmber else EntropyOrangeDim,
                            RoundedCornerShape(4.dp)
                        )
                        .clickable(onClick = onToggleDemoMode)
                        .padding(horizontal = 12.dp, vertical = 10.dp)
                ) {
                    Row(
                        modifier = Modifier.fillMaxWidth(),
                        horizontalArrangement = Arrangement.SpaceBetween,
                        verticalAlignment = Alignment.CenterVertically
                    ) {
                        Column(modifier = Modifier.weight(1f)) {
                            Text(
                                text = if (uiState.isDemoMode) "STOP SIMULATION" else "ECU SIMULATION",
                                color = if (uiState.isDemoMode) EntropyAmber else EntropyOrange,
                                style = EntropyTypography.ButtonMono
                            )
                            Text(
                                text = if (uiState.isDemoMode) {
                                    uiState.demoPhaseLabel
                                } else {
                                    "Synthetic 60s Cycle: Cold Start → Anomaly → Recovery"
                                },
                                color = EntropyTextSecondary,
                                style = EntropyTypography.CaptionMono
                            )
                        }
                        Text(
                            text = if (uiState.isDemoMode) "${uiState.demoProgressIndex}/60s" else "START ▶",
                            color = if (uiState.isDemoMode) EntropyAmber else EntropyTextPrimary,
                            style = EntropyTypography.CaptionMono.copy(fontWeight = FontWeight.Bold)
                        )
                    }
                }
            }
        }

        // Discovered Devices List (BLACKBOX_ESP32 highlighted at top with "BlackBox Device" chip)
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
                    text = "NEARBY BLE DEVICES (${uiState.availableNodes.size})",
                    color = EntropyTextBody,
                    style = EntropyTypography.SectionHeader
                )

                if (uiState.availableNodes.isEmpty()) {
                    Text(
                        text = if (uiState.bleStatus == BleLinkStatus.SCANNING) {
                            "Scanning for BLACKBOX_ESP32 (10s window)..."
                        } else {
                            "Tap SCAN 10S to discover nearby ECU nodes, or start ECU Simulation above."
                        },
                        color = EntropyTextMuted,
                        style = EntropyTypography.CaptionMono
                    )
                } else {
                    uiState.availableNodes.forEach { node ->
                        val isSelected = node.id == uiState.activeNodeId && node.isConnected
                        val borderColor = when {
                            isSelected -> EntropyNominalGreen
                            node.isBlackBoxTarget -> EntropyOrange
                            else -> EntropyBorder
                        }
                        Row(
                            modifier = Modifier
                                .fillMaxWidth()
                                .clip(RoundedCornerShape(4.dp))
                                .background(EntropySurfaceDark)
                                .border(1.dp, borderColor, RoundedCornerShape(4.dp))
                                .clickable { onConnectNode(node) }
                                .padding(10.dp),
                            verticalAlignment = Alignment.CenterVertically,
                            horizontalArrangement = Arrangement.SpaceBetween
                        ) {
                            Row(
                                verticalAlignment = Alignment.CenterVertically,
                                horizontalArrangement = Arrangement.spacedBy(10.dp),
                                modifier = Modifier.weight(1f)
                            ) {
                                BluetoothSmallIcon(
                                    color = if (isSelected) EntropyNominalGreen else if (node.isBlackBoxTarget) EntropyOrange else EntropyTextSecondary,
                                    modifier = Modifier.size(16.dp)
                                )
                                Column(verticalArrangement = Arrangement.spacedBy(3.dp)) {
                                    Row(
                                        verticalAlignment = Alignment.CenterVertically,
                                        horizontalArrangement = Arrangement.spacedBy(6.dp)
                                    ) {
                                        Text(
                                            text = node.name,
                                            color = EntropyTextPrimary,
                                            style = EntropyTypography.ActionStep,
                                            maxLines = 1,
                                            overflow = TextOverflow.Ellipsis
                                        )
                                        if (node.isBlackBoxTarget) {
                                            Box(
                                                modifier = Modifier
                                                    .clip(RoundedCornerShape(3.dp))
                                                    .background(EntropyOrange.copy(alpha = 0.16f))
                                                    .border(1.dp, EntropyOrange, RoundedCornerShape(3.dp))
                                                    .padding(horizontal = 5.dp, vertical = 1.dp)
                                            ) {
                                                Text(
                                                    text = "BlackBox Device",
                                                    color = EntropyOrange,
                                                    style = EntropyTypography.CaptionMono.copy(
                                                        fontWeight = FontWeight.Bold,
                                                        fontSize = 8.5.sp
                                                    )
                                                )
                                            }
                                        }
                                    }
                                    Text(
                                        text = "${node.macAddress} • ${node.rssiDbm} dBm",
                                        color = EntropyTextSecondary,
                                        style = EntropyTypography.CaptionMono
                                    )
                                }
                            }

                            Spacer(modifier = Modifier.width(8.dp))

                            Row(
                                verticalAlignment = Alignment.CenterVertically,
                                horizontalArrangement = Arrangement.spacedBy(8.dp)
                            ) {
                                RssiBarsIndicator(rssiDbm = node.rssiDbm)
                                Box(
                                    modifier = Modifier
                                        .clip(RoundedCornerShape(3.dp))
                                        .background(if (isSelected) EntropyNominalGreen.copy(alpha = 0.14f) else EntropySurfaceElevated)
                                        .border(
                                            1.dp,
                                            if (isSelected) EntropyNominalGreen else EntropyOrangeDim,
                                            RoundedCornerShape(3.dp)
                                        )
                                        .padding(horizontal = 7.dp, vertical = 4.dp)
                                ) {
                                    Text(
                                        text = if (isSelected) "DISCONNECT" else "CONNECT",
                                        color = if (isSelected) EntropyNominalGreen else EntropyOrange,
                                        style = EntropyTypography.CaptionMono.copy(fontWeight = FontWeight.Bold)
                                    )
                                }
                            }
                        }
                    }
                }
            }
        }

        // Collapsible Advanced UART Diagnostics Console (RX / TX)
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
                    modifier = Modifier
                        .fillMaxWidth()
                        .clickable { showRawConsole = !showRawConsole },
                    horizontalArrangement = Arrangement.SpaceBetween,
                    verticalAlignment = Alignment.CenterVertically
                ) {
                    Column {
                        Text(
                            text = "ADVANCED UART TERMINAL",
                            color = EntropyTextBody,
                            style = EntropyTypography.SectionHeader
                        )
                        Text(
                            text = "${uiState.packetLog.size} buffered frames • Tap to ${if (showRawConsole) "collapse" else "inspect"}",
                            color = EntropyTextSecondary,
                            style = EntropyTypography.CaptionMono
                        )
                    }
                    Text(
                        text = if (showRawConsole) "HIDE ▲" else "OPEN ▼",
                        color = EntropyOrange,
                        style = EntropyTypography.CaptionMono.copy(fontWeight = FontWeight.Bold)
                    )
                }

                if (showRawConsole) {
                    Column(
                        modifier = Modifier
                            .fillMaxWidth()
                            .clip(RoundedCornerShape(4.dp))
                            .background(EntropySurfaceDark)
                            .border(1.dp, EntropyBorder, RoundedCornerShape(4.dp))
                            .padding(10.dp),
                        verticalArrangement = Arrangement.spacedBy(6.dp)
                    ) {
                        if (uiState.packetLog.isEmpty()) {
                            Text(
                                text = "No UART frames captured yet.",
                                color = EntropyTextMuted,
                                style = EntropyTypography.CaptionMono
                            )
                        } else {
                            uiState.packetLog.take(10).forEach { entry ->
                                val dirColor = when (entry.direction) {
                                    "TX" -> EntropyOrange
                                    "RX" -> EntropyNominalGreen
                                    else -> EntropyTextMuted
                                }
                                Row(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                                    Text(
                                        text = "[${entry.timestamp}]",
                                        color = EntropyTextMuted,
                                        style = EntropyTypography.CaptionMono
                                    )
                                    Text(
                                        text = entry.direction,
                                        color = dirColor,
                                        style = EntropyTypography.CaptionMono.copy(fontWeight = FontWeight.Bold)
                                    )
                                    Text(
                                        text = entry.payload,
                                        color = EntropyTextBody,
                                        style = EntropyTypography.CaptionMono,
                                        maxLines = 2,
                                        overflow = TextOverflow.Ellipsis
                                    )
                                }
                            }
                        }
                    }

                    Row(
                        modifier = Modifier.fillMaxWidth(),
                        verticalAlignment = Alignment.CenterVertically,
                        horizontalArrangement = Arrangement.spacedBy(8.dp)
                    ) {
                        Box(
                            modifier = Modifier
                                .weight(1f)
                                .height(42.dp)
                                .clip(RoundedCornerShape(4.dp))
                                .background(EntropySurfaceDark)
                                .border(1.2.dp, EntropyOrangeDim, RoundedCornerShape(4.dp))
                                .padding(horizontal = 10.dp),
                            contentAlignment = Alignment.CenterStart
                        ) {
                            if (txDraft.isEmpty()) {
                                Text(
                                    text = "Send raw command to ECU...",
                                    color = EntropyTextMuted,
                                    style = EntropyTypography.CaptionMono
                                )
                            }
                            BasicTextField(
                                value = txDraft,
                                onValueChange = { txDraft = it },
                                singleLine = true,
                                textStyle = EntropyTypography.ActionStep.copy(color = EntropyTextPrimary),
                                cursorBrush = SolidColor(EntropyOrange),
                                keyboardOptions = KeyboardOptions(imeAction = ImeAction.Send),
                                keyboardActions = KeyboardActions(
                                    onSend = {
                                        if (txDraft.isNotBlank()) {
                                            onSendRawCommand(txDraft.trim())
                                            txDraft = ""
                                        }
                                    }
                                ),
                                modifier = Modifier.fillMaxWidth()
                            )
                        }

                        Box(
                            modifier = Modifier
                                .height(42.dp)
                                .clip(RoundedCornerShape(4.dp))
                                .background(EntropyOrange)
                                .clickable {
                                    if (txDraft.isNotBlank()) {
                                        onSendRawCommand(txDraft.trim())
                                        txDraft = ""
                                    }
                                }
                                .padding(horizontal = 14.dp),
                            contentAlignment = Alignment.Center
                        ) {
                            Row(
                                verticalAlignment = Alignment.CenterVertically,
                                horizontalArrangement = Arrangement.spacedBy(4.dp)
                            ) {
                                ArrowRightIcon(color = EntropyButtonTextDark, modifier = Modifier.size(12.dp))
                                Text(
                                    text = "TX",
                                    color = EntropyButtonTextDark,
                                    style = EntropyTypography.ButtonMono
                                )
                            }
                        }
                    }
                }
            }
        }
    }
}

/**
 * Section 1 RSSI Signal Strength Bars:
 * > -60 dBm: 3 green bars (Strong)
 * -60 to -80 dBm: 2 amber bars (Medium)
 * < -80 dBm: 1 red bar (Weak)
 */
@Composable
private fun RssiBarsIndicator(rssiDbm: Int) {
    val activeBars = when {
        rssiDbm > -60 -> 3
        rssiDbm >= -80 -> 2
        else -> 1
    }
    val barColor = when (activeBars) {
        3 -> EntropyNominalGreen
        2 -> EntropyAmber
        else -> EntropyCriticalRed
    }
    Row(
        verticalAlignment = Alignment.Bottom,
        horizontalArrangement = Arrangement.spacedBy(2.dp)
    ) {
        val heights = listOf(6.dp, 10.dp, 14.dp)
        heights.forEachIndexed { idx, h ->
            Box(
                modifier = Modifier
                    .width(3.dp)
                    .height(h)
                    .clip(RoundedCornerShape(1.dp))
                    .background(if (idx < activeBars) barColor else EntropyBorder)
            )
        }
    }
}
