package com.example.entropy.ui.components

import androidx.compose.foundation.Canvas
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.runtime.Composable
import androidx.compose.runtime.remember
import androidx.compose.ui.Modifier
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
import androidx.compose.ui.text.rememberTextMeasurer
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.example.entropy.ui.theme.EntropyAxisLine
import com.example.entropy.ui.theme.EntropyDotGrid
import com.example.entropy.ui.theme.EntropyOrange
import com.example.entropy.ui.theme.EntropyTextSecondary
import com.example.entropy.ui.theme.EntropyWaveformTail
import com.example.entropy.ui.theme.EntropyZeroLine
import kotlin.math.PI
import kotlin.math.abs
import kotlin.math.exp
import kotlin.math.max
import kotlin.math.sin

private fun sampleDefaultWaveform(t: Float, phaseShift: Float = 0f): Float {
    val split = 0.725f
    return if (t <= split) {
        val local = t / split
        val baseRipple = 0.075f * sin(local * 28f * PI.toFloat() + phaseShift) +
            0.04f * sin(local * 53f * PI.toFloat() + 0.8f)
        val deltaBump = exp(-((t - 0.525f) * (t - 0.525f)) / 0.0012f) *
            0.34f * sin((t - 0.50f) * 42f * PI.toFloat())
        val preTrigger = exp(-((t - 0.695f) * (t - 0.695f)) / 0.00055f) *
            0.22f * sin((t - 0.68f) * 34f * PI.toFloat())
        (baseRipple + deltaBump + preTrigger).coerceIn(-0.95f, 0.95f)
    } else {
        val u = (t - split) / (1f - split)
        val decay = exp(-u * 4.4f)
        val carrier = sin(u * 9.5f * PI.toFloat() + 0.15f)
        (0.86f * decay * carrier).coerceIn(-0.95f, 0.95f)
    }
}

@Composable
fun MseOscilloscopeChart(
    modifier: Modifier = Modifier,
    samples: List<Float> = emptyList(),
    threshold: Float = 0.0150f,
    phaseShift: Float = 0f
) {
    val textMeasurer = rememberTextMeasurer()
    val axisLabelStyle = remember {
        TextStyle(
            fontFamily = FontFamily.Monospace,
            fontSize = 9.sp,
            color = EntropyTextSecondary,
            letterSpacing = 0.3.sp
        )
    }

    Box(
        modifier = modifier
            .fillMaxWidth()
            .height(210.dp)
    ) {
        Canvas(modifier = Modifier.fillMaxSize()) {
            val leftPad = 24.dp.toPx()
            val rightPad = 6.dp.toPx()
            val topPad = 12.dp.toPx()
            val bottomPad = 20.dp.toPx()

            val plotLeft = leftPad
            val plotRight = size.width - rightPad
            val plotTop = topPad
            val plotBottom = size.height - bottomPad
            val plotWidth = (plotRight - plotLeft).coerceAtLeast(1f)
            val plotHeight = (plotBottom - plotTop).coerceAtLeast(1f)
            val midY = plotTop + plotHeight * 0.5f
            val midX = plotLeft + plotWidth * 0.5f

            // 1. Dot-matrix background grid inside plot region
            val dotSpacingX = 8.dp.toPx()
            val dotSpacingY = 8.dp.toPx()
            var gx = plotLeft + dotSpacingX * 0.5f
            while (gx < plotRight) {
                var gy = plotTop + dotSpacingY * 0.5f
                while (gy < plotBottom) {
                    drawCircle(
                        color = EntropyDotGrid,
                        radius = 0.8.dp.toPx(),
                        center = Offset(gx, gy)
                    )
                    gy += dotSpacingY
                }
                gx += dotSpacingX
            }

            // 2. Horizontal center zero-line
            drawLine(
                color = EntropyZeroLine,
                start = Offset(plotLeft, midY),
                end = Offset(plotRight, midY),
                strokeWidth = 1.dp.toPx()
            )

            // 3. Left Y-axis & Bottom X-axis lines
            val axisStroke = 1.dp.toPx()
            drawLine(EntropyAxisLine, Offset(plotLeft, plotTop), Offset(plotLeft, plotBottom), strokeWidth = axisStroke)
            drawLine(EntropyAxisLine, Offset(plotLeft, plotBottom), Offset(plotRight, plotBottom), strokeWidth = axisStroke)

            val yTicks = 12
            val tickLen = 3.5.dp.toPx()
            for (i in 0..yTicks) {
                val ty = plotTop + (plotHeight * i / yTicks)
                val len = if (i % 3 == 0) tickLen * 1.4f else tickLen * 0.75f
                drawLine(EntropyAxisLine, Offset(plotLeft - len * 0.5f, ty), Offset(plotLeft + len * 0.5f, ty), strokeWidth = 0.9.dp.toPx())
            }

            // Center vertical DELTA ruler axis with tick marks
            drawLine(EntropyZeroLine, Offset(midX, plotTop), Offset(midX, plotBottom), strokeWidth = 0.9.dp.toPx())
            val centerTicks = 22
            for (i in 0..centerTicks) {
                val ty = plotTop + (plotHeight * i / centerTicks)
                val half = if (i % 4 == 0) 4.5.dp.toPx() else 2.2.dp.toPx()
                drawLine(EntropyAxisLine.copy(alpha = 0.8f), Offset(midX - half, ty), Offset(midX + half, ty), strokeWidth = 0.8.dp.toPx())
            }

            // Bottom X-axis tick marks
            val xTicks = 16
            for (i in 0..xTicks) {
                val tx = plotLeft + (plotWidth * i / xTicks)
                val half = if (i % 4 == 0) 3.5.dp.toPx() else 2.dp.toPx()
                drawLine(EntropyAxisLine, Offset(tx, plotBottom - half), Offset(tx, plotBottom + half), strokeWidth = 0.9.dp.toPx())
            }

            // 4. Axis labels
            val mseMeasured = textMeasurer.measure("MSE", style = axisLabelStyle)
            drawText(
                textLayoutResult = mseMeasured,
                topLeft = Offset(0f, (plotTop - mseMeasured.size.height * 0.35f).coerceAtLeast(0f))
            )
            val zeroMeasured = textMeasurer.measure("0", style = axisLabelStyle)
            drawText(
                textLayoutResult = zeroMeasured,
                topLeft = Offset(leftPad - zeroMeasured.size.width - 6.dp.toPx(), midY - zeroMeasured.size.height * 0.5f)
            )
            drawText(
                textLayoutResult = zeroMeasured,
                topLeft = Offset(leftPad - zeroMeasured.size.width - 6.dp.toPx(), plotBottom - zeroMeasured.size.height * 0.65f)
            )
            drawText(
                textLayoutResult = zeroMeasured,
                topLeft = Offset(plotLeft, plotBottom + 5.dp.toPx())
            )
            val deltaMeasured = textMeasurer.measure("DELTA", style = axisLabelStyle)
            drawText(
                textLayoutResult = deltaMeasured,
                topLeft = Offset(midX - deltaMeasured.size.width * 0.5f, plotBottom + 5.dp.toPx())
            )
            val freqMeasured = textMeasurer.measure("500Hz", style = axisLabelStyle)
            drawText(
                textLayoutResult = freqMeasured,
                topLeft = Offset(plotRight - freqMeasured.size.width, plotBottom + 5.dp.toPx())
            )

            // 5. Render real-time JSON samples if available (>= 2 points), else default waveform
            if (samples.size >= 2) {
                val hasNegative = samples.any { it < 0f }
                val livePath = Path()
                var headOffset = Offset(plotLeft, midY)

                if (hasNegative) {
                    // Signed waveform array sent from ESP32 (centered at midY)
                    val maxAbs = max(0.05f, samples.maxOf { abs(it) } * 1.15f)
                    val ampScale = plotHeight * 0.44f
                    samples.forEachIndexed { index, value ->
                        val x = plotLeft + (index.toFloat() / (samples.size - 1)) * plotWidth
                        val y = midY - (value / maxAbs).coerceIn(-1f, 1f) * ampScale
                        if (index == 0) livePath.moveTo(x, y) else livePath.lineTo(x, y)
                        if (index == samples.lastIndex) headOffset = Offset(x, y)
                    }
                } else {
                    // Continuous scalar MSE values streamed in JSON (0 at bottom, scaled smoothly)
                    val maxVal = max(threshold * 3.0f, samples.maxOrNull()?.times(1.18f) ?: 0.05f)
                    val thresholdNorm = (threshold / maxVal).coerceIn(0f, 1f)
                    val thresholdY = plotBottom - thresholdNorm * (plotHeight * 0.92f)

                    drawLine(
                        color = EntropyOrange.copy(alpha = 0.42f),
                        start = Offset(plotLeft, thresholdY),
                        end = Offset(plotRight, thresholdY),
                        strokeWidth = 1.dp.toPx(),
                        pathEffect = PathEffect.dashPathEffect(floatArrayOf(8f, 8f), 0f)
                    )

                    samples.forEachIndexed { index, value ->
                        val x = plotLeft + (index.toFloat() / (samples.size - 1)) * plotWidth
                        val norm = (value / maxVal).coerceIn(0f, 1f)
                        val y = plotBottom - norm * (plotHeight * 0.92f)
                        if (index == 0) livePath.moveTo(x, y) else livePath.lineTo(x, y)
                        if (index == samples.lastIndex) headOffset = Offset(x, y)
                    }
                }

                // Vertical cursor line at the latest live sample
                drawLine(
                    color = EntropyOrange.copy(alpha = 0.55f),
                    start = Offset(headOffset.x, plotTop),
                    end = Offset(headOffset.x, plotBottom),
                    strokeWidth = 1.dp.toPx()
                )
                drawPath(
                    path = livePath,
                    color = EntropyOrange.copy(alpha = 0.24f),
                    style = Stroke(width = 4.2.dp.toPx(), cap = StrokeCap.Round, join = StrokeJoin.Round)
                )
                drawPath(
                    path = livePath,
                    color = EntropyOrange,
                    style = Stroke(width = 1.8.dp.toPx(), cap = StrokeCap.Round, join = StrokeJoin.Round)
                )
                drawCircle(
                    brush = Brush.radialGradient(
                        colors = listOf(EntropyOrange.copy(alpha = 0.7f), Color.Transparent),
                        center = headOffset,
                        radius = 7.dp.toPx()
                    ),
                    radius = 7.dp.toPx(),
                    center = headOffset
                )
                drawCircle(
                    color = EntropyOrange,
                    radius = 2.8.dp.toPx(),
                    center = headOffset
                )
            } else {
                // Default reference signature curve before ESP32 JSON stream begins
                val splitRatio = 0.725f
                val splitX = plotLeft + plotWidth * splitRatio
                val ampScale = plotHeight * 0.43f

                val preSteps = 160
                val postSteps = 90
                val orangePath = Path()
                val tailPath = Path()
                var splitPointY = midY

                for (i in 0..preSteps) {
                    val t = (i.toFloat() / preSteps) * splitRatio
                    val x = plotLeft + plotWidth * t
                    val y = midY - sampleDefaultWaveform(t, phaseShift) * ampScale
                    if (i == 0) orangePath.moveTo(x, y) else orangePath.lineTo(x, y)
                    if (i == preSteps) splitPointY = y
                }

                tailPath.moveTo(splitX, splitPointY)
                for (i in 1..postSteps) {
                    val u = i.toFloat() / postSteps
                    val t = splitRatio + u * (1f - splitRatio)
                    val x = plotLeft + plotWidth * t
                    val rawY = midY - sampleDefaultWaveform(t, phaseShift) * ampScale
                    val y = if (i < 3) {
                        val blend = i / 3f
                        splitPointY * (1f - blend) + rawY * blend
                    } else {
                        rawY
                    }
                    tailPath.lineTo(x, y)
                }

                drawLine(
                    color = EntropyOrange.copy(alpha = 0.55f),
                    start = Offset(splitX, plotTop),
                    end = Offset(splitX, plotBottom),
                    strokeWidth = 1.dp.toPx()
                )
                drawPath(
                    path = orangePath,
                    color = EntropyOrange.copy(alpha = 0.22f),
                    style = Stroke(width = 4.dp.toPx(), cap = StrokeCap.Round, join = StrokeJoin.Round)
                )
                drawPath(
                    path = orangePath,
                    color = EntropyOrange,
                    style = Stroke(width = 1.6.dp.toPx(), cap = StrokeCap.Round, join = StrokeJoin.Round)
                )
                drawPath(
                    path = tailPath,
                    color = EntropyWaveformTail.copy(alpha = 0.20f),
                    style = Stroke(width = 3.5.dp.toPx(), cap = StrokeCap.Round, join = StrokeJoin.Round)
                )
                drawPath(
                    path = tailPath,
                    color = EntropyWaveformTail,
                    style = Stroke(width = 1.6.dp.toPx(), cap = StrokeCap.Round, join = StrokeJoin.Round)
                )

                val cursorCenter = Offset(splitX, splitPointY)
                drawCircle(
                    brush = Brush.radialGradient(
                        colors = listOf(EntropyOrange.copy(alpha = 0.65f), Color.Transparent),
                        center = cursorCenter,
                        radius = 7.dp.toPx()
                    ),
                    radius = 7.dp.toPx(),
                    center = cursorCenter
                )
                drawCircle(
                    color = EntropyOrange,
                    radius = 2.6.dp.toPx(),
                    center = cursorCenter
                )
            }
        }
    }
}
