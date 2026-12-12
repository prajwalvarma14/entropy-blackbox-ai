package com.example.entropy.ui.screens

import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.horizontalScroll
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.remember
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.Path
import androidx.compose.ui.graphics.PathEffect
import androidx.compose.ui.graphics.StrokeCap
import androidx.compose.ui.graphics.StrokeJoin
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.drawText
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.rememberTextMeasurer
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.example.entropy.model.AiGrade
import com.example.entropy.model.ChartTimeWindow
import com.example.entropy.model.EntropyUiState
import com.example.entropy.model.TelemetrySamplePoint
import com.example.entropy.ui.components.EntropyFramedPanel
import com.example.entropy.ui.components.SensorSparklineCanvas
import com.example.entropy.ui.components.SubScreenTopBar
import com.example.entropy.ui.theme.EntropyAmber
import com.example.entropy.ui.theme.EntropyAxisLine
import com.example.entropy.ui.theme.EntropyBackground
import com.example.entropy.ui.theme.EntropyBorder
import com.example.entropy.ui.theme.EntropyButtonTextDark
import com.example.entropy.ui.theme.EntropyCriticalRed
import com.example.entropy.ui.theme.EntropyDotGrid
import com.example.entropy.ui.theme.EntropyLowBlue
import com.example.entropy.ui.theme.EntropyNominalGreen
import com.example.entropy.ui.theme.EntropyOrange
import com.example.entropy.ui.theme.EntropySurface
import com.example.entropy.ui.theme.EntropySurfaceDark
import com.example.entropy.ui.theme.EntropyTextBody
import com.example.entropy.ui.theme.EntropyTextMuted
import com.example.entropy.ui.theme.EntropyTextPrimary
import com.example.entropy.ui.theme.EntropyTextSecondary
import com.example.entropy.ui.theme.EntropyTypography
import java.util.Locale
import kotlin.math.max
import kotlin.math.min

@Composable
fun ChartsScreen(
    uiState: EntropyUiState,
    onBackClick: () -> Unit,
    onBleClick: () -> Unit,
    onSelectTimeWindow: (ChartTimeWindow) -> Unit,
    onToggleDemoMode: () -> Unit,
    onExportCsvClick: () -> Unit,
    modifier: Modifier = Modifier
) {
    val sourceLog = uiState.fullSessionLog.ifEmpty { uiState.telemetryHistory }
    val windowPoints = sourceLog.takeLast(uiState.chartTimeWindow.maxPoints)

    val tempPoints = windowPoints.mapNotNull { pt -> pt.tempC?.let { pt to it } }
    val msePoints = windowPoints.mapNotNull { it.mse }
    val voltPoints = windowPoints.mapNotNull { it.voltV }.takeLast(30)
    val vibPoints = windowPoints.mapNotNull { it.vibG }.takeLast(30)
    val currPoints = windowPoints.mapNotNull { it.currA }.takeLast(30)
    val accelPoints = windowPoints.mapNotNull { it.accelG }.takeLast(30)

    val tempMin = tempPoints.minOfOrNull { it.second }
    val tempMax = tempPoints.maxOfOrNull { it.second }
    val tempAvg = if (tempPoints.isNotEmpty()) tempPoints.map { it.second }.average().toFloat() else null

    Column(
        modifier = modifier
            .fillMaxSize()
            .background(EntropyBackground)
            .verticalScroll(rememberScrollState())
            .padding(horizontal = 14.dp, vertical = 10.dp),
        verticalArrangement = Arrangement.spacedBy(12.dp)
    ) {
        SubScreenTopBar(
            title = "CHARTS // REAL-TIME",
            subtitle = "${windowPoints.size} SAMPLES • ${uiState.chartTimeWindow.label.uppercase()}",
            bleStatus = uiState.bleStatus,
            isDemoMode = uiState.isDemoMode,
            onBackClick = onBackClick,
            onBleStatusClick = onBleClick
        )

        // Window Selector ("1 min", "5 min", "Full session")
        Row(
            modifier = Modifier.fillMaxWidth(),
            horizontalArrangement = Arrangement.spacedBy(6.dp)
        ) {
            ChartTimeWindow.entries.forEach { window ->
                val selected = uiState.chartTimeWindow == window
                Box(
                    modifier = Modifier
                        .weight(1f)
                        .clip(RoundedCornerShape(4.dp))
                        .background(if (selected) EntropyOrange else EntropySurface)
                        .border(
                            1.dp,
                            if (selected) EntropyOrange else EntropyBorder,
                            RoundedCornerShape(4.dp)
                        )
                        .clickable { onSelectTimeWindow(window) }
                        .padding(vertical = 8.dp),
                    contentAlignment = Alignment.Center
                ) {
                    Text(
                        text = window.label,
                        color = if (selected) EntropyButtonTextDark else EntropyTextSecondary,
                        style = EntropyTypography.CaptionMono.copy(fontWeight = FontWeight.Bold)
                    )
                }
            }
        }

        // Action row: Demo Mode + Export to Downloads CSV
        Row(
            modifier = Modifier.fillMaxWidth(),
            horizontalArrangement = Arrangement.spacedBy(8.dp)
        ) {
            Box(
                modifier = Modifier
                    .weight(1f)
                    .height(40.dp)
                    .clip(RoundedCornerShape(4.dp))
                    .background(if (uiState.isDemoMode) EntropyAmber else EntropySurface)
                    .border(
                        1.dp,
                        if (uiState.isDemoMode) EntropyAmber else EntropyBorder,
                        RoundedCornerShape(4.dp)
                    )
                    .clickable(onClick = onToggleDemoMode),
                contentAlignment = Alignment.Center
            ) {
                Text(
                    text = if (uiState.isDemoMode) "STOP SIMULATION" else "SIMULATE STREAM",
                    color = if (uiState.isDemoMode) EntropyButtonTextDark else EntropyAmber,
                    style = EntropyTypography.CaptionMono.copy(fontWeight = FontWeight.Bold)
                )
            }

            Box(
                modifier = Modifier
                    .weight(1f)
                    .height(40.dp)
                    .clip(RoundedCornerShape(4.dp))
                    .background(EntropyOrange)
                    .clickable(onClick = onExportCsvClick),
                contentAlignment = Alignment.Center
            ) {
                Text(
                    text = "EXPORT CSV (${sourceLog.size})",
                    color = EntropyButtonTextDark,
                    style = EntropyTypography.ButtonMono
                )
            }
        }

        // Chart 1 — Temperature Line Chart (auto-scale 5°C pad, min 20°C, 95°C/105°C ref lines, red anomaly dots)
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
                Row(
                    modifier = Modifier.fillMaxWidth(),
                    horizontalArrangement = Arrangement.SpaceBetween,
                    verticalAlignment = Alignment.CenterVertically
                ) {
                    Text(
                        text = "TEMPERATURE LINE CHART",
                        color = EntropyTextBody,
                        style = EntropyTypography.SectionHeader
                    )
                    Text(
                        text = tempPoints.lastOrNull()?.second?.let {
                            String.format(Locale.US, "%.1f°C", it)
                        } ?: "—",
                        color = EntropyOrange,
                        style = EntropyTypography.ActionStep.copy(fontWeight = FontWeight.Bold)
                    )
                }

                TemperatureRollingChart(
                    points = tempPoints,
                    modifier = Modifier
                        .fillMaxWidth()
                        .height(190.dp)
                )

                Row(
                    modifier = Modifier.fillMaxWidth(),
                    horizontalArrangement = Arrangement.SpaceBetween
                ) {
                    TempStatPill("MIN", tempMin?.let { String.format(Locale.US, "%.1f°C", it) } ?: "—")
                    TempStatPill("AVG", tempAvg?.let { String.format(Locale.US, "%.1f°C", it) } ?: "—")
                    TempStatPill("MAX", tempMax?.let { String.format(Locale.US, "%.1f°C", it) } ?: "—")
                }
            }
        }

        // Chart 2 — MSE Trend Chart (green fill below threshold, red fill above threshold)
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
                Row(
                    modifier = Modifier.fillMaxWidth(),
                    horizontalArrangement = Arrangement.SpaceBetween
                ) {
                    Text(
                        text = "MSE TREND // THR ${uiState.mseThreshold}",
                        color = EntropyTextBody,
                        style = EntropyTypography.SectionHeader
                    )
                    Text(
                        text = uiState.mseValue,
                        color = if (uiState.mseNumeric >= uiState.mseThresholdNumeric) EntropyCriticalRed else EntropyNominalGreen,
                        style = EntropyTypography.CaptionMono.copy(fontWeight = FontWeight.Bold)
                    )
                }

                MseTrendFillChart(
                    samples = msePoints,
                    threshold = uiState.mseThresholdNumeric,
                    modifier = Modifier
                        .fillMaxWidth()
                        .height(165.dp)
                )
            }
        }

        // Chart 3 — 4 Horizontal-Scrolling Sparkline Cards (30 data points each)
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
                    text = "SENSOR SPARKLINES (LAST 30 SAMPLES)",
                    color = EntropyTextBody,
                    style = EntropyTypography.SectionHeader
                )

                Row(
                    modifier = Modifier
                        .fillMaxWidth()
                        .horizontalScroll(rememberScrollState()),
                    horizontalArrangement = Arrangement.spacedBy(10.dp)
                ) {
                    SparklineCard(
                        title = "Voltage (V)",
                        values = voltPoints,
                        valueText = voltPoints.lastOrNull()?.let { String.format(Locale.US, "%.2f V", it) } ?: "—",
                        color = EntropyNominalGreen
                    )
                    SparklineCard(
                        title = "Vibration (g)",
                        values = vibPoints,
                        valueText = vibPoints.lastOrNull()?.let { String.format(Locale.US, "%.3f g", it) } ?: "—",
                        color = EntropyOrange
                    )
                    SparklineCard(
                        title = "Current (A)",
                        values = currPoints,
                        valueText = currPoints.lastOrNull()?.let { String.format(Locale.US, "%.2f A", it) } ?: "—",
                        color = EntropyAmber
                    )
                    SparklineCard(
                        title = "Accel Mag (g)",
                        values = accelPoints,
                        valueText = accelPoints.lastOrNull()?.let { String.format(Locale.US, "%.3f g", it) } ?: "—",
                        color = EntropyLowBlue
                    )
                }
            }
        }
    }
}

@Composable
private fun TempStatPill(label: String, value: String) {
    Row(
        modifier = Modifier
            .clip(RoundedCornerShape(3.dp))
            .background(EntropySurfaceDark)
            .border(1.dp, EntropyBorder, RoundedCornerShape(3.dp))
            .padding(horizontal = 10.dp, vertical = 5.dp),
        horizontalArrangement = Arrangement.spacedBy(6.dp),
        verticalAlignment = Alignment.CenterVertically
    ) {
        Text(text = label, color = EntropyTextMuted, style = EntropyTypography.CaptionMono)
        Text(
            text = value,
            color = EntropyTextPrimary,
            style = EntropyTypography.CaptionMono.copy(fontWeight = FontWeight.Bold)
        )
    }
}

@Composable
private fun SparklineCard(
    title: String,
    values: List<Float>,
    valueText: String,
    color: Color
) {
    Column(
        modifier = Modifier
            .width(156.dp)
            .clip(RoundedCornerShape(4.dp))
            .background(EntropySurfaceDark)
            .border(1.dp, EntropyBorder, RoundedCornerShape(4.dp))
            .padding(10.dp),
        verticalArrangement = Arrangement.spacedBy(6.dp)
    ) {
        Text(text = title, color = EntropyTextSecondary, style = EntropyTypography.CaptionMono)
        Text(
            text = valueText,
            color = if (values.isEmpty()) EntropyTextMuted else color,
            style = EntropyTypography.ActionStep.copy(fontWeight = FontWeight.Bold)
        )
        if (values.size >= 2) {
            SensorSparklineCanvas(
                samples = values,
                lineColor = color,
                modifier = Modifier
                    .fillMaxWidth()
                    .height(46.dp)
            )
        } else {
            Box(
                modifier = Modifier
                    .fillMaxWidth()
                    .height(46.dp),
                contentAlignment = Alignment.CenterStart
            ) {
                Text(text = "UNWIRED", color = EntropyTextMuted, style = EntropyTypography.CaptionMono)
            }
        }
    }
}

@Composable
private fun TemperatureRollingChart(
    points: List<Pair<TelemetrySamplePoint, Float>>,
    modifier: Modifier = Modifier
) {
    val textMeasurer = rememberTextMeasurer()
    val labelStyle = remember {
        TextStyle(
            fontFamily = FontFamily.Monospace,
            fontSize = 9.sp,
            color = EntropyTextSecondary
        )
    }
    val warnLabelStyle = remember {
        TextStyle(
            fontFamily = FontFamily.Monospace,
            fontSize = 8.5.sp,
            color = EntropyAmber,
            fontWeight = FontWeight.Bold
        )
    }
    val critLabelStyle = remember {
        TextStyle(
            fontFamily = FontFamily.Monospace,
            fontSize = 8.5.sp,
            color = EntropyCriticalRed,
            fontWeight = FontWeight.Bold
        )
    }
    val floatingStyle = remember {
        TextStyle(
            fontFamily = FontFamily.Monospace,
            fontSize = 9.5.sp,
            color = EntropyTextPrimary,
            fontWeight = FontWeight.Bold
        )
    }

    Canvas(modifier = modifier) {
        val leftPad = 40.dp.toPx()
        val rightPad = 12.dp.toPx()
        val topPad = 14.dp.toPx()
        val bottomPad = 18.dp.toPx()
        val plotLeft = leftPad
        val plotRight = size.width - rightPad
        val plotTop = topPad
        val plotBottom = size.height - bottomPad
        val plotWidth = (plotRight - plotLeft).coerceAtLeast(1f)
        val plotHeight = (plotBottom - plotTop).coerceAtLeast(1f)

        var gx = plotLeft + 10.dp.toPx()
        while (gx < plotRight) {
            var gy = plotTop + 10.dp.toPx()
            while (gy < plotBottom) {
                drawCircle(EntropyDotGrid, radius = 0.8.dp.toPx(), center = Offset(gx, gy))
                gy += 10.dp.toPx()
            }
            gx += 10.dp.toPx()
        }

        drawLine(EntropyAxisLine, Offset(plotLeft, plotTop), Offset(plotLeft, plotBottom), strokeWidth = 1.dp.toPx())
        drawLine(EntropyAxisLine, Offset(plotLeft, plotBottom), Offset(plotRight, plotBottom), strokeWidth = 1.dp.toPx())

        if (points.isEmpty()) return@Canvas

        // Auto-scale Y with 5°C padding above max and below min (minimum Y = 20°C)
        val minRaw = points.minOf { it.second }
        val maxRaw = points.maxOf { it.second }
        val minY = max(20.0f, minRaw - 5.0f)
        val maxY = max(minY + 10.0f, max(maxRaw + 5.0f, if (maxRaw > 85f) 110.0f else maxRaw + 5.0f))
        val span = (maxY - minY).coerceAtLeast(1f)

        fun yFor(temp: Float): Float = plotBottom - ((temp - minY) / span) * plotHeight

        // Dashed 95°C Warning & 105°C Overheat lines when within scale
        val dash = PathEffect.dashPathEffect(floatArrayOf(10f, 8f))
        if (95f in minY..maxY) {
            val yWarn = yFor(95f)
            drawLine(EntropyAmber, Offset(plotLeft, yWarn), Offset(plotRight, yWarn), strokeWidth = 1.2.dp.toPx(), pathEffect = dash)
            val lbl = textMeasurer.measure("95°C Warning", style = warnLabelStyle)
            drawText(lbl, topLeft = Offset(plotLeft + 4.dp.toPx(), yWarn - lbl.size.height - 2.dp.toPx()))
        }
        if (105f in minY..maxY) {
            val yCrit = yFor(105f)
            drawLine(EntropyCriticalRed, Offset(plotLeft, yCrit), Offset(plotRight, yCrit), strokeWidth = 1.2.dp.toPx(), pathEffect = dash)
            val lbl = textMeasurer.measure("105°C Overheat", style = critLabelStyle)
            drawText(lbl, topLeft = Offset(plotLeft + 4.dp.toPx(), yCrit - lbl.size.height - 2.dp.toPx()))
        }

        val topLbl = textMeasurer.measure(String.format(Locale.US, "%.0f°", maxY), style = labelStyle)
        val midLbl = textMeasurer.measure(String.format(Locale.US, "%.0f°", (minY + maxY) / 2f), style = labelStyle)
        val botLbl = textMeasurer.measure(String.format(Locale.US, "%.0f°", minY), style = labelStyle)
        drawText(topLbl, topLeft = Offset(0f, plotTop - 4.dp.toPx()))
        drawText(midLbl, topLeft = Offset(0f, (plotTop + plotBottom) / 2f - midLbl.size.height / 2f))
        drawText(botLbl, topLeft = Offset(0f, plotBottom - botLbl.size.height / 2f))

        val firstTs = points.first().first.phoneTime
        val lastTs = points.last().first.phoneTime
        val startLbl = textMeasurer.measure(firstTs, style = labelStyle)
        val endLbl = textMeasurer.measure(lastTs, style = labelStyle)
        drawText(startLbl, topLeft = Offset(plotLeft, plotBottom + 4.dp.toPx()))
        drawText(endLbl, topLeft = Offset(plotRight - endLbl.size.width, plotBottom + 4.dp.toPx()))

        val path = Path()
        val anomalyCenters = mutableListOf<Offset>()
        val denom = (points.size - 1).coerceAtLeast(1)
        var lastPointOffset = Offset(plotRight, plotBottom)

        points.forEachIndexed { idx, (sample, temp) ->
            val x = plotLeft + (idx.toFloat() / denom) * plotWidth
            val y = yFor(temp)
            lastPointOffset = Offset(x, y)
            if (idx == 0) path.moveTo(x, y) else path.lineTo(x, y)
            if (sample.grade != AiGrade.NORMAL || sample.isAnomaly) {
                anomalyCenters.add(Offset(x, y))
            }
        }

        drawPath(
            path = path,
            color = EntropyOrange,
            style = Stroke(width = 2.dp.toPx(), cap = StrokeCap.Round, join = StrokeJoin.Round)
        )

        anomalyCenters.forEach { pt ->
            drawCircle(color = EntropyCriticalRed, radius = 3.8.dp.toPx(), center = pt)
        }

        // Floating current value label on rightmost point
        val curTemp = points.last().second
        val curText = textMeasurer.measure(String.format(Locale.US, "%.1f°C", curTemp), style = floatingStyle)
        val badgeX = (lastPointOffset.x - curText.size.width - 8.dp.toPx()).coerceAtLeast(plotLeft + 4.dp.toPx())
        val badgeY = (lastPointOffset.y - curText.size.height - 6.dp.toPx()).coerceAtLeast(plotTop)
        drawText(curText, topLeft = Offset(badgeX, badgeY))
    }
}

@Composable
private fun MseTrendFillChart(
    samples: List<Float>,
    threshold: Float,
    modifier: Modifier = Modifier
) {
    val textMeasurer = rememberTextMeasurer()
    val labelStyle = remember {
        TextStyle(
            fontFamily = FontFamily.Monospace,
            fontSize = 8.5.sp,
            color = EntropyCriticalRed,
            fontWeight = FontWeight.Bold
        )
    }

    Canvas(modifier = modifier) {
        val leftPad = 6.dp.toPx()
        val rightPad = 6.dp.toPx()
        val topPad = 10.dp.toPx()
        val bottomPad = 10.dp.toPx()
        val plotLeft = leftPad
        val plotRight = size.width - rightPad
        val plotTop = topPad
        val plotBottom = size.height - bottomPad
        val plotWidth = (plotRight - plotLeft).coerceAtLeast(1f)
        val plotHeight = (plotBottom - plotTop).coerceAtLeast(1f)

        drawLine(EntropyAxisLine, Offset(plotLeft, plotBottom), Offset(plotRight, plotBottom), strokeWidth = 1.dp.toPx())

        if (samples.size < 2) return@Canvas

        val maxMse = max(threshold * 1.5f, (samples.maxOrNull() ?: threshold) * 1.15f).coerceAtLeast(0.01f)
        fun yFor(v: Float) = plotBottom - ((v / maxMse).coerceIn(0f, 1f)) * plotHeight

        val yThr = yFor(threshold)
        val denom = (samples.size - 1).coerceAtLeast(1)

        val linePath = Path()
        val greenFill = Path()
        val redFill = Path()

        samples.forEachIndexed { idx, v ->
            val x = plotLeft + (idx.toFloat() / denom) * plotWidth
            val y = yFor(v)
            val yGreenTop = max(y, yThr) // clamp to threshold below
            val yRedTop = min(y, yThr)

            if (idx == 0) {
                linePath.moveTo(x, y)
                greenFill.moveTo(x, plotBottom)
                greenFill.lineTo(x, yGreenTop)
                redFill.moveTo(x, yThr)
                redFill.lineTo(x, yRedTop)
            } else {
                linePath.lineTo(x, y)
                greenFill.lineTo(x, yGreenTop)
                redFill.lineTo(x, yRedTop)
            }
        }
        greenFill.lineTo(plotRight, plotBottom)
        greenFill.close()
        redFill.lineTo(plotRight, yThr)
        redFill.close()

        drawPath(
            path = greenFill,
            brush = Brush.verticalGradient(listOf(EntropyNominalGreen.copy(alpha = 0.28f), Color.Transparent))
        )
        drawPath(
            path = redFill,
            brush = Brush.verticalGradient(listOf(EntropyCriticalRed.copy(alpha = 0.35f), EntropyCriticalRed.copy(alpha = 0.08f)))
        )

        drawPath(
            path = linePath,
            color = EntropyOrange,
            style = Stroke(width = 1.8.dp.toPx(), cap = StrokeCap.Round, join = StrokeJoin.Round)
        )

        val dash = PathEffect.dashPathEffect(floatArrayOf(10f, 8f))
        drawLine(EntropyCriticalRed, Offset(plotLeft, yThr), Offset(plotRight, yThr), strokeWidth = 1.2.dp.toPx(), pathEffect = dash)
        val lbl = textMeasurer.measure("THRESHOLD", style = labelStyle)
        drawText(lbl, topLeft = Offset(plotRight - lbl.size.width - 4.dp.toPx(), yThr - lbl.size.height - 2.dp.toPx()))
    }
}
