package com.example.entropy.ui.screens

import androidx.compose.animation.animateColorAsState
import androidx.compose.animation.core.FastOutSlowInEasing
import androidx.compose.animation.core.RepeatMode
import androidx.compose.animation.core.animateFloat
import androidx.compose.animation.core.animateFloatAsState
import androidx.compose.animation.core.infiniteRepeatable
import androidx.compose.animation.core.rememberInfiniteTransition
import androidx.compose.animation.core.tween
import androidx.compose.foundation.Canvas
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
import androidx.compose.foundation.layout.offset
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.text.BasicTextField
import androidx.compose.foundation.text.KeyboardActions
import androidx.compose.foundation.text.KeyboardOptions
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.geometry.CornerRadius
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.SolidColor
import androidx.compose.ui.text.SpanStyle
import androidx.compose.ui.text.buildAnnotatedString
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.input.ImeAction
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.text.withStyle
import androidx.compose.ui.tooling.preview.Devices
import androidx.compose.ui.tooling.preview.Preview
import androidx.compose.ui.unit.IntOffset
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.example.entropy.model.AiGrade
import com.example.entropy.model.AlertBannerState
import com.example.entropy.model.EntropyUiState
import com.example.entropy.model.SensorCardData
import com.example.entropy.model.SystemStatus
import com.example.entropy.ui.components.AiBrainIcon
import com.example.entropy.ui.components.AiGradePill
import com.example.entropy.ui.components.ArrowRightIcon
import com.example.entropy.ui.components.BleStatusChip
import com.example.entropy.ui.components.BluetoothSmallIcon
import com.example.entropy.ui.components.ConfidenceArcGauge
import com.example.entropy.ui.components.CriticalFaultBadge
import com.example.entropy.ui.components.EntropyFramedPanel
import com.example.entropy.ui.components.LedIndicatorBar
import com.example.entropy.ui.components.MicrochipIcon
import com.example.entropy.ui.components.MseOscilloscopeChart
import com.example.entropy.ui.components.MseRatioGaugeBar
import com.example.entropy.ui.components.PaperclipIcon
import com.example.entropy.ui.components.SensorSparklineCanvas
import com.example.entropy.ui.components.TrendIndicatorBadge
import com.example.entropy.ui.components.ValidFlagsDots
import com.example.entropy.ui.components.VoiceWaveIcon
import com.example.entropy.ui.components.accentColor
import com.example.entropy.ui.theme.EntropyAmber
import com.example.entropy.ui.theme.EntropyBackground
import com.example.entropy.ui.theme.EntropyBorder
import com.example.entropy.ui.theme.EntropyButtonTextDark
import com.example.entropy.ui.theme.EntropyCriticalRed
import com.example.entropy.ui.theme.EntropyCriticalRedBg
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
import com.example.entropy.ui.theme.EntropyTheme
import com.example.entropy.ui.theme.EntropyTypography
import java.util.Locale
import kotlin.math.roundToInt

@Composable
fun EntropyDashboardScreen(
    uiState: EntropyUiState,
    onBleHeaderClick: () -> Unit,
    onMseCardClick: () -> Unit,
    onSensorCardClick: (SensorCardData) -> Unit,
    onAiHeaderClick: () -> Unit,
    onPromptChange: (String) -> Unit,
    onPromptSubmit: () -> Unit,
    onVoiceInputClick: () -> Unit,
    onAttachLogClick: () -> Unit,
    onDismissBanner: () -> Unit = {},
    modifier: Modifier = Modifier
) {
    Column(
        modifier = modifier
            .fillMaxSize()
            .background(EntropyBackground)
            .verticalScroll(rememberScrollState())
            .padding(horizontal = 14.dp, vertical = 10.dp),
        verticalArrangement = Arrangement.spacedBy(12.dp)
    ) {
        // 1. TOP HUD HEADER
        EntropyHeaderBar(
            uiState = uiState,
            onClick = onBleHeaderClick
        )

        // 2. FULL-WIDTH ANIMATED SYSTEM STATUS BANNER (NORMAL / PENDING / ANOMALY / FAULT)
        TopSystemStatusBanner(
            uiState = uiState,
            onClick = onMseCardClick
        )

        // Optional persistent threshold / alert banner
        uiState.activeAlertBanner?.let { banner ->
            AlertBannerStrip(
                banner = banner,
                onDismiss = onDismissBanner
            )
        }

        // 3. 6 COLOR-CODED SENSOR TILES (2 COLUMNS x 3 ROWS) WITH 10-PT SPARKLINES
        Column(verticalArrangement = Arrangement.spacedBy(10.dp)) {
            uiState.sensors.chunked(2).forEach { rowItems ->
                Row(
                    modifier = Modifier.fillMaxWidth(),
                    horizontalArrangement = Arrangement.spacedBy(10.dp)
                ) {
                    rowItems.forEach { sensor ->
                        SensorTelemetryCard(
                            sensor = sensor,
                            onClick = { onSensorCardClick(sensor) },
                            modifier = Modifier.weight(1f)
                        )
                    }
                    repeat(2 - rowItems.size) {
                        Spacer(modifier = Modifier.weight(1f))
                    }
                }
            }
        }

        // 4. AI PANEL & MSE OSCILLOSCOPE METER
        MseAnomalyCard(
            uiState = uiState,
            onClick = onMseCardClick
        )

        // 5. OFFLINE AI FIX / CAR ASSISTANT QUICK CONSOLE
        OfflineAiFixCard(
            uiState = uiState,
            onHeaderClick = onAiHeaderClick,
            onPromptChange = onPromptChange,
            onPromptSubmit = onPromptSubmit,
            onVoiceInputClick = onVoiceInputClick,
            onAttachLogClick = onAttachLogClick
        )
    }
}

@Composable
private fun TopSystemStatusBanner(
    uiState: EntropyUiState,
    onClick: () -> Unit
) {
    val transition = rememberInfiniteTransition(label = "status_banner_anim")
    val slowPulse by transition.animateFloat(
        initialValue = 0.45f,
        targetValue = 1.0f,
        animationSpec = infiniteRepeatable(
            animation = tween(1200, easing = FastOutSlowInEasing),
            repeatMode = RepeatMode.Reverse
        ),
        label = "pending_pulse"
    )
    val fastPulse by transition.animateFloat(
        initialValue = 0.40f,
        targetValue = 1.0f,
        animationSpec = infiniteRepeatable(
            animation = tween(480, easing = FastOutSlowInEasing),
            repeatMode = RepeatMode.Reverse
        ),
        label = "anomaly_pulse"
    )
    val criticalShake by transition.animateFloat(
        initialValue = -4f,
        targetValue = 4f,
        animationSpec = infiniteRepeatable(
            animation = tween(90),
            repeatMode = RepeatMode.Reverse
        ),
        label = "critical_shake"
    )

    val isCritical = uiState.aiGrade == AiGrade.CRITICAL
    val (baseAccent, statusLabel, bgAlpha) = when (uiState.systemStatus) {
        SystemStatus.NORMAL -> Triple(EntropyNominalGreen, "● SYSTEM NOMINAL", 0.14f)
        SystemStatus.PENDING -> Triple(EntropyAmber, "▲ ANOMALY PENDING", 0.14f * slowPulse)
        SystemStatus.ANOMALY -> Triple(
            EntropyCriticalRed,
            if (isCritical) "■ CRITICAL ANOMALY" else "■ ANOMALY DETECTED",
            0.22f * fastPulse
        )
        SystemStatus.SENSOR_FAULT -> Triple(EntropyAmber, "▲ SENSOR FAULT", 0.18f)
        SystemStatus.AI_FAULT -> Triple(EntropyCriticalRed, "■ AI ENGINE FAULT", 0.20f)
    }

    val animatedBg by animateColorAsState(
        targetValue = if (uiState.systemStatus == SystemStatus.ANOMALY && isCritical) {
            EntropyCriticalRedBg
        } else {
            baseAccent.copy(alpha = bgAlpha)
        },
        animationSpec = tween(300),
        label = "banner_bg"
    )
    val shakeOffsetPx = if (uiState.systemStatus == SystemStatus.ANOMALY && isCritical) criticalShake else 0f

    Row(
        modifier = Modifier
            .fillMaxWidth()
            .offset { IntOffset(shakeOffsetPx.roundToInt(), 0) }
            .clip(RoundedCornerShape(4.dp))
            .background(animatedBg)
            .border(1.2.dp, baseAccent.copy(alpha = 0.85f), RoundedCornerShape(4.dp))
            .clickable(onClick = onClick)
            .padding(horizontal = 12.dp, vertical = 10.dp),
        horizontalArrangement = Arrangement.SpaceBetween,
        verticalAlignment = Alignment.CenterVertically
    ) {
        Column(verticalArrangement = Arrangement.spacedBy(2.dp)) {
            Text(
                text = statusLabel,
                color = baseAccent,
                style = EntropyTypography.SectionHeader.copy(
                    fontWeight = FontWeight.Bold,
                    fontSize = 14.sp,
                    letterSpacing = 1.sp
                )
            )
            Text(
                text = "SEVERITY ${String.format(Locale.US, "%.1f", uiState.severityScore)}/10 • MSE ${uiState.mseValue}",
                color = EntropyTextPrimary,
                style = EntropyTypography.CaptionMono
            )
        }

        AiGradePill(grade = uiState.aiGrade)
    }
}

@Composable
private fun AlertBannerStrip(
    banner: AlertBannerState,
    onDismiss: () -> Unit
) {
    val accent = banner.grade.accentColor()
    Row(
        modifier = Modifier
            .fillMaxWidth()
            .clip(RoundedCornerShape(4.dp))
            .background(accent.copy(alpha = 0.14f))
            .border(1.dp, accent, RoundedCornerShape(4.dp))
            .clickable(onClick = onDismiss)
            .padding(horizontal = 10.dp, vertical = 8.dp),
        horizontalArrangement = Arrangement.SpaceBetween,
        verticalAlignment = Alignment.CenterVertically
    ) {
        Column(modifier = Modifier.weight(1f)) {
            Text(
                text = banner.title,
                color = accent,
                style = EntropyTypography.CaptionMono.copy(fontWeight = FontWeight.Bold)
            )
            Text(
                text = banner.message,
                color = EntropyTextPrimary,
                style = EntropyTypography.CaptionMono
            )
        }
        Text(
            text = "DISMISS",
            color = EntropyTextSecondary,
            style = EntropyTypography.CaptionMono
        )
    }
}

@Composable
private fun EntropyHeaderBar(
    uiState: EntropyUiState,
    onClick: () -> Unit
) {
    EntropyFramedPanel(
        modifier = Modifier.fillMaxWidth(),
        backgroundColor = EntropyBackground,
        borderColor = EntropyBorder.copy(alpha = 0.35f),
        onClick = onClick
    ) {
        Row(
            modifier = Modifier
                .fillMaxWidth()
                .padding(horizontal = 10.dp, vertical = 10.dp),
            verticalAlignment = Alignment.CenterVertically,
            horizontalArrangement = Arrangement.SpaceBetween
        ) {
            Row(
                verticalAlignment = Alignment.CenterVertically,
                horizontalArrangement = Arrangement.spacedBy(10.dp),
                modifier = Modifier.weight(1f)
            ) {
                Box(
                    modifier = Modifier
                        .size(38.dp)
                        .clip(RoundedCornerShape(6.dp))
                        .background(EntropySurfaceElevated)
                        .border(1.dp, EntropyBorder, RoundedCornerShape(6.dp)),
                    contentAlignment = Alignment.Center
                ) {
                    MicrochipIcon(
                        color = EntropyTextSecondary,
                        modifier = Modifier.size(21.dp)
                    )
                }

                Column(verticalArrangement = Arrangement.spacedBy(2.dp)) {
                    Text(
                        text = uiState.appTitle,
                        color = EntropyTextPrimary,
                        style = EntropyTypography.AppTitle
                    )
                    Row(
                        verticalAlignment = Alignment.CenterVertically,
                        horizontalArrangement = Arrangement.spacedBy(6.dp)
                    ) {
                        BluetoothSmallIcon(
                            color = EntropyTextSecondary,
                            modifier = Modifier.size(11.dp)
                        )
                        Text(
                            text = "${uiState.nodeLabel} • ${uiState.firmwareVersion}",
                            color = EntropyTextSecondary,
                            style = EntropyTypography.CaptionMono,
                            maxLines = 1,
                            overflow = TextOverflow.Ellipsis
                        )
                    }
                }
            }

            BleStatusChip(
                bleStatus = uiState.bleStatus,
                isDemoMode = uiState.isDemoMode,
                onClick = onClick
            )
        }
    }
}

@Composable
private fun SensorTelemetryCard(
    sensor: SensorCardData,
    onClick: () -> Unit,
    modifier: Modifier = Modifier
) {
    val targetColor = sensor.severity.accentColor()
    val accentColor by animateColorAsState(
        targetValue = targetColor,
        animationSpec = tween(300),
        label = "sensor_accent_${sensor.key}"
    )

    val animatedNumeric by animateFloatAsState(
        targetValue = sensor.numericValue ?: 0f,
        animationSpec = tween(300),
        label = "sensor_val_${sensor.key}"
    )

    val formattedValue = if (!sensor.isWired || sensor.numericValue == null) {
        "—"
    } else {
        when (sensor.key) {
            "TEMP" -> String.format(Locale.US, "%.1f°C", animatedNumeric)
            "VOLT" -> String.format(Locale.US, "%.2fV", animatedNumeric)
            "VIB" -> String.format(Locale.US, "%.3fg", animatedNumeric)
            "CURR" -> String.format(Locale.US, "%.2fA", animatedNumeric)
            "POWER" -> String.format(Locale.US, "%.1fW", animatedNumeric)
            "ACCEL" -> String.format(Locale.US, "%.3fg", animatedNumeric)
            else -> sensor.valueText
        }
    }

    EntropyFramedPanel(
        modifier = modifier,
        backgroundColor = EntropySurface,
        borderColor = if (sensor.isWired) accentColor.copy(alpha = 0.45f) else EntropyBorder.copy(alpha = 0.5f),
        onClick = onClick
    ) {
        Column(
            modifier = Modifier
                .fillMaxWidth()
                .padding(horizontal = 11.dp, vertical = 10.dp),
            verticalArrangement = Arrangement.spacedBy(6.dp)
        ) {
            Row(
                modifier = Modifier.fillMaxWidth(),
                horizontalArrangement = Arrangement.SpaceBetween,
                verticalAlignment = Alignment.CenterVertically
            ) {
                Text(
                    text = sensor.label,
                    color = if (sensor.isWired) EntropyTextBody else EntropyTextMuted,
                    style = EntropyTypography.CardLabel,
                    maxLines = 1
                )
                LedIndicatorBar(color = accentColor)
            }

            Row(
                modifier = Modifier.fillMaxWidth(),
                horizontalArrangement = Arrangement.SpaceBetween,
                verticalAlignment = Alignment.Bottom
            ) {
                Text(
                    text = formattedValue,
                    color = if (sensor.isWired) EntropyTextPrimary else EntropyTextMuted,
                    style = EntropyTypography.CardMetric,
                    maxLines = 1
                )

                // Battery fill indicator on BATTERY tile
                if (sensor.key == "VOLT" && sensor.isWired && sensor.numericValue != null) {
                    val fillFrac = ((sensor.numericValue - 6.5f) / (10.0f - 6.5f)).coerceIn(0.05f, 1f)
                    Canvas(modifier = Modifier.size(width = 24.dp, height = 12.dp)) {
                        drawRoundRect(
                            color = EntropyBorder,
                            size = Size(size.width - 2.dp.toPx(), size.height),
                            cornerRadius = CornerRadius(2.dp.toPx())
                        )
                        drawRoundRect(
                            color = accentColor,
                            size = Size((size.width - 4.dp.toPx()) * fillFrac, size.height - 2.dp.toPx()),
                            cornerRadius = CornerRadius(1.dp.toPx())
                        )
                    }
                }
            }

            // 10-point sparkline inside tile
            if (sensor.isWired && sensor.sparkline.size >= 2) {
                SensorSparklineCanvas(
                    samples = sensor.sparkline.takeLast(10),
                    lineColor = accentColor,
                    modifier = Modifier
                        .fillMaxWidth()
                        .height(22.dp)
                )
            } else {
                Box(
                    modifier = Modifier
                        .fillMaxWidth()
                        .height(22.dp),
                    contentAlignment = Alignment.CenterStart
                ) {
                    Text(
                        text = if (sensor.isWired) "AWAITING STREAM..." else "NOT WIRED",
                        color = EntropyTextMuted,
                        style = EntropyTypography.CaptionMono.copy(fontSize = 8.5.sp)
                    )
                }
            }

            Row(
                modifier = Modifier.fillMaxWidth(),
                horizontalArrangement = Arrangement.SpaceBetween,
                verticalAlignment = Alignment.CenterVertically
            ) {
                Text(
                    text = sensor.statusLine1,
                    color = if (sensor.isWired) accentColor else EntropyTextMuted,
                    style = EntropyTypography.CaptionMono.copy(fontWeight = FontWeight.Bold),
                    maxLines = 1
                )
                Text(
                    text = sensor.statusLine2,
                    color = if (sensor.isWired) EntropyTextSecondary else EntropyTextMuted,
                    style = EntropyTypography.CaptionMono,
                    maxLines = 1
                )
            }
        }
    }
}

@Composable
private fun MseAnomalyCard(
    uiState: EntropyUiState,
    onClick: () -> Unit
) {
    val gradeAccent = uiState.aiGrade.accentColor()

    EntropyFramedPanel(
        modifier = Modifier.fillMaxWidth(),
        backgroundColor = EntropySurface,
        borderColor = EntropyBorder,
        onClick = onClick
    ) {
        Column(
            modifier = Modifier
                .fillMaxWidth()
                .padding(horizontal = 14.dp, vertical = 14.dp)
        ) {
            Row(
                modifier = Modifier.fillMaxWidth(),
                horizontalArrangement = Arrangement.SpaceBetween,
                verticalAlignment = Alignment.CenterVertically
            ) {
                Text(
                    text = buildAnnotatedString {
                        withStyle(SpanStyle(color = EntropyTextBody, fontWeight = FontWeight.SemiBold)) {
                            append("AI TELEMETRY ")
                        }
                        withStyle(SpanStyle(color = gradeAccent, fontWeight = FontWeight.Bold)) {
                            append("// MSE METER")
                        }
                    },
                    style = EntropyTypography.SectionHeader,
                    maxLines = 1,
                    overflow = TextOverflow.Ellipsis,
                    modifier = Modifier.weight(1f)
                )

                Row(
                    horizontalArrangement = Arrangement.spacedBy(6.dp),
                    verticalAlignment = Alignment.CenterVertically
                ) {
                    TrendIndicatorBadge(trend = uiState.trend)
                    AiGradePill(grade = uiState.aiGrade)
                }
            }

            Spacer(modifier = Modifier.height(10.dp))

            Row(
                modifier = Modifier.fillMaxWidth(),
                verticalAlignment = Alignment.CenterVertically,
                horizontalArrangement = Arrangement.SpaceBetween
            ) {
                Column(verticalArrangement = Arrangement.spacedBy(3.dp)) {
                    Text(
                        text = uiState.mseValue,
                        color = EntropyTextPrimary,
                        style = EntropyTypography.HeroMetric,
                        maxLines = 1
                    )
                    Text(
                        text = "THR ${uiState.mseThreshold} • SCORE ${String.format(Locale.US, "%.1f", uiState.severityScore)}/10",
                        color = EntropyTextSecondary,
                        style = EntropyTypography.CaptionMono
                    )
                }

                if (uiState.isCriticalFault) {
                    CriticalFaultBadge(
                        title = "${uiState.aiGrade.name} FAULT",
                        subtitle = "THRESHOLD (>${uiState.mseThreshold})"
                    )
                } else {
                    Row(
                        verticalAlignment = Alignment.CenterVertically,
                        horizontalArrangement = Arrangement.spacedBy(8.dp)
                    ) {
                        Column(horizontalAlignment = Alignment.End) {
                            Text(
                                text = "CONFIDENCE",
                                color = EntropyTextSecondary,
                                style = EntropyTypography.CaptionMono
                            )
                            Text(
                                text = "${(uiState.confidence * 100).toInt()}% AI",
                                color = gradeAccent,
                                style = EntropyTypography.CaptionMono.copy(fontWeight = FontWeight.Bold)
                            )
                        }
                        ConfidenceArcGauge(
                            confidence = uiState.confidence,
                            accentColor = gradeAccent
                        )
                    }
                }
            }

            Spacer(modifier = Modifier.height(10.dp))

            // 5 labeled sensor validity dots: T Vib V I Acc
            ValidFlagsDots(flags = uiState.validFlags, showLabels = true)

            Spacer(modifier = Modifier.height(10.dp))

            // MSE Ratio Bar (0 -> 3.0x with red threshold line at 1.0x)
            MseRatioGaugeBar(mseRatio = uiState.mseRatio)

            Spacer(modifier = Modifier.height(12.dp))

            MseOscilloscopeChart(
                samples = uiState.waveformSamples,
                threshold = uiState.mseThresholdNumeric,
                modifier = Modifier
                    .fillMaxWidth()
                    .height(175.dp)
            )
        }
    }
}

@Composable
private fun OfflineAiFixCard(
    uiState: EntropyUiState,
    onHeaderClick: () -> Unit,
    onPromptChange: (String) -> Unit,
    onPromptSubmit: () -> Unit,
    onVoiceInputClick: () -> Unit,
    onAttachLogClick: () -> Unit
) {
    EntropyFramedPanel(
        modifier = Modifier.fillMaxWidth(),
        backgroundColor = EntropySurface,
        borderColor = EntropyBorder
    ) {
        Column(
            modifier = Modifier
                .fillMaxWidth()
                .padding(horizontal = 14.dp, vertical = 14.dp)
        ) {
            Row(
                modifier = Modifier
                    .fillMaxWidth()
                    .clickable(onClick = onHeaderClick),
                verticalAlignment = Alignment.CenterVertically,
                horizontalArrangement = Arrangement.spacedBy(10.dp)
            ) {
                Box(
                    modifier = Modifier
                        .size(34.dp)
                        .clip(RoundedCornerShape(5.dp))
                        .background(EntropySurfaceElevated)
                        .border(1.dp, EntropyBorder, RoundedCornerShape(5.dp)),
                    contentAlignment = Alignment.Center
                ) {
                    AiBrainIcon(
                        color = EntropyTextSecondary,
                        modifier = Modifier.size(19.dp)
                    )
                }

                Column(verticalArrangement = Arrangement.spacedBy(2.dp)) {
                    Text(
                        text = "OFFLINE AI FIX // ASSISTANT",
                        color = EntropyTextPrimary,
                        style = EntropyTypography.SectionHeader.copy(fontSize = 12.sp)
                    )
                    Text(
                        text = "ON-DEVICE TINYML • TAP TO OPEN ASSISTANT",
                        color = EntropyTextSecondary,
                        style = EntropyTypography.CaptionMono
                    )
                }
            }

            Spacer(modifier = Modifier.height(12.dp))

            Column(verticalArrangement = Arrangement.spacedBy(7.dp)) {
                uiState.aiFixSteps.forEach { step ->
                    Row(
                        modifier = Modifier.fillMaxWidth(),
                        horizontalArrangement = Arrangement.spacedBy(6.dp)
                    ) {
                        Text(
                            text = step.indexLabel,
                            color = EntropyTextSecondary,
                            style = EntropyTypography.ActionStep
                        )
                        Text(
                            text = step.instruction,
                            color = EntropyTextBody,
                            style = EntropyTypography.ActionStep,
                            modifier = Modifier.weight(1f)
                        )
                    }
                }
            }

            Spacer(modifier = Modifier.height(12.dp))

            Row(
                modifier = Modifier.fillMaxWidth(),
                verticalAlignment = Alignment.CenterVertically,
                horizontalArrangement = Arrangement.spacedBy(8.dp)
            ) {
                Box(
                    modifier = Modifier
                        .weight(1f)
                        .height(46.dp)
                        .clip(RoundedCornerShape(4.dp))
                        .background(EntropySurfaceDark)
                        .border(1.3.dp, EntropyOrangeDim, RoundedCornerShape(4.dp))
                        .padding(horizontal = 10.dp),
                    contentAlignment = Alignment.CenterStart
                ) {
                    Row(
                        modifier = Modifier.fillMaxWidth(),
                        verticalAlignment = Alignment.CenterVertically
                    ) {
                        Box(
                            modifier = Modifier.weight(1f),
                            contentAlignment = Alignment.CenterStart
                        ) {
                            if (uiState.aiPromptDraft.isEmpty()) {
                                Text(
                                    text = "Ask Car Assistant...",
                                    color = EntropyTextMuted,
                                    style = EntropyTypography.ActionStep,
                                    maxLines = 1
                                )
                            }
                            BasicTextField(
                                value = uiState.aiPromptDraft,
                                onValueChange = onPromptChange,
                                singleLine = true,
                                textStyle = EntropyTypography.ActionStep.copy(color = EntropyTextPrimary),
                                cursorBrush = SolidColor(EntropyOrange),
                                keyboardOptions = KeyboardOptions(imeAction = ImeAction.Send),
                                keyboardActions = KeyboardActions(onSend = { onPromptSubmit() }),
                                modifier = Modifier.fillMaxWidth()
                            )
                        }

                        Row(
                            verticalAlignment = Alignment.CenterVertically,
                            horizontalArrangement = Arrangement.spacedBy(2.dp),
                            modifier = Modifier.padding(start = 4.dp)
                        ) {
                            Box(
                                modifier = Modifier
                                    .size(width = 30.dp, height = 42.dp)
                                    .clickable(onClick = onVoiceInputClick),
                                contentAlignment = Alignment.Center
                            ) {
                                VoiceWaveIcon(
                                    color = EntropyTextMuted,
                                    modifier = Modifier.size(16.dp)
                                )
                            }
                            Box(
                                modifier = Modifier
                                    .size(width = 30.dp, height = 42.dp)
                                    .clickable(onClick = onAttachLogClick),
                                contentAlignment = Alignment.Center
                            ) {
                                PaperclipIcon(
                                    color = EntropyTextMuted,
                                    modifier = Modifier.size(16.dp)
                                )
                            }
                        }
                    }
                }

                Box(
                    modifier = Modifier
                        .height(46.dp)
                        .clip(RoundedCornerShape(4.dp))
                        .background(EntropyOrange)
                        .clickable(onClick = onPromptSubmit)
                        .padding(horizontal = 14.dp),
                    contentAlignment = Alignment.Center
                ) {
                    Row(
                        verticalAlignment = Alignment.CenterVertically,
                        horizontalArrangement = Arrangement.spacedBy(5.dp)
                    ) {
                        ArrowRightIcon(
                            color = EntropyButtonTextDark,
                            modifier = Modifier.size(13.dp)
                        )
                        Text(
                            text = "ENTER",
                            color = EntropyButtonTextDark,
                            style = EntropyTypography.ButtonMono
                        )
                    }
                }
            }
        }
    }
}

@Preview(name = "Entropy ECU Dashboard", device = Devices.PHONE, showSystemUi = false)
@Composable
private fun EntropyDashboardPreview() {
    EntropyTheme {
        EntropyDashboardScreen(
            uiState = EntropyUiState(),
            onBleHeaderClick = {},
            onMseCardClick = {},
            onSensorCardClick = {},
            onAiHeaderClick = {},
            onPromptChange = {},
            onPromptSubmit = {},
            onVoiceInputClick = {},
            onAttachLogClick = {}
        )
    }
}
