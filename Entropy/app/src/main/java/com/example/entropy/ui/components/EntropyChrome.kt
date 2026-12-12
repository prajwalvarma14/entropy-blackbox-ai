package com.example.entropy.ui.components

import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxScope
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.draw.drawBehind
import androidx.compose.ui.draw.drawWithContent
import androidx.compose.ui.geometry.CornerRadius
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.Path
import androidx.compose.ui.graphics.StrokeCap
import androidx.compose.ui.graphics.StrokeJoin
import androidx.compose.ui.graphics.drawscope.DrawScope
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.graphics.drawscope.clipRect
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.example.entropy.model.AiGrade
import com.example.entropy.model.BleLinkStatus
import com.example.entropy.model.TelemetrySeverity
import com.example.entropy.model.TrendDirection
import com.example.entropy.ui.theme.EntropyAmber
import com.example.entropy.ui.theme.EntropyBorder
import com.example.entropy.ui.theme.EntropyCriticalRed
import com.example.entropy.ui.theme.EntropyCrosshair
import com.example.entropy.ui.theme.EntropyGridLine
import com.example.entropy.ui.theme.EntropyLowBlue
import com.example.entropy.ui.theme.EntropyNominalGreen
import com.example.entropy.ui.theme.EntropyOrange
import com.example.entropy.ui.theme.EntropyOrangeBadgeBg
import com.example.entropy.ui.theme.EntropyOrangeDim
import com.example.entropy.ui.theme.EntropyOrangeStripe
import com.example.entropy.ui.theme.EntropyOrangeSubtext
import com.example.entropy.ui.theme.EntropySurface
import com.example.entropy.ui.theme.EntropySurfaceDark
import com.example.entropy.ui.theme.EntropyTextBody
import com.example.entropy.ui.theme.EntropyTextMuted
import com.example.entropy.ui.theme.EntropyTextPrimary
import com.example.entropy.ui.theme.EntropyTextSecondary
import com.example.entropy.ui.theme.EntropyTypography
import java.util.Locale

fun DrawScope.drawCrosshair(
    center: Offset,
    armLengthPx: Float,
    color: Color = EntropyCrosshair,
    strokeWidthPx: Float = 1.2.dp.toPx()
) {
    drawLine(
        color = color,
        start = Offset(center.x - armLengthPx, center.y),
        end = Offset(center.x + armLengthPx, center.y),
        strokeWidth = strokeWidthPx
    )
    drawLine(
        color = color,
        start = Offset(center.x, center.y - armLengthPx),
        end = Offset(center.x, center.y + armLengthPx),
        strokeWidth = strokeWidthPx
    )
}

@Composable
fun EntropyFramedPanel(
    modifier: Modifier = Modifier,
    backgroundColor: Color = EntropySurface,
    borderColor: Color = EntropyBorder,
    showCrosshairs: Boolean = true,
    onClick: (() -> Unit)? = null,
    content: @Composable BoxScope.() -> Unit
) {
    val baseModifier = modifier
        .drawWithContent {
            drawContent()
            if (showCrosshairs) {
                val arm = 4.dp.toPx()
                val stroke = 1.1.dp.toPx()
                val ext = 10.dp.toPx()

                drawLine(EntropyGridLine, Offset(-ext, 0f), Offset(0f, 0f), strokeWidth = 1.dp.toPx())
                drawLine(EntropyGridLine, Offset(size.width, 0f), Offset(size.width + ext, 0f), strokeWidth = 1.dp.toPx())
                drawLine(EntropyGridLine, Offset(-ext, size.height), Offset(0f, size.height), strokeWidth = 1.dp.toPx())
                drawLine(EntropyGridLine, Offset(size.width, size.height), Offset(size.width + ext, size.height), strokeWidth = 1.dp.toPx())

                drawLine(EntropyGridLine, Offset(0f, -ext * 1.4f), Offset(0f, 0f), strokeWidth = 1.dp.toPx())
                drawLine(EntropyGridLine, Offset(size.width, -ext * 1.4f), Offset(size.width, 0f), strokeWidth = 1.dp.toPx())
                drawLine(EntropyGridLine, Offset(0f, size.height), Offset(0f, size.height + ext * 1.4f), strokeWidth = 1.dp.toPx())
                drawLine(EntropyGridLine, Offset(size.width, size.height), Offset(size.width, size.height + ext * 1.4f), strokeWidth = 1.dp.toPx())

                drawCrosshair(Offset(0f, 0f), arm, EntropyCrosshair, stroke)
                drawCrosshair(Offset(size.width, 0f), arm, EntropyCrosshair, stroke)
                drawCrosshair(Offset(0f, size.height), arm, EntropyCrosshair, stroke)
                drawCrosshair(Offset(size.width, size.height), arm, EntropyCrosshair, stroke)
            }
        }
        .background(backgroundColor, RoundedCornerShape(2.dp))
        .let { m ->
            if (borderColor.alpha > 0f) m.border(1.dp, borderColor, RoundedCornerShape(2.dp)) else m
        }
        .let { m ->
            if (onClick != null) m.clickable(onClick = onClick) else m
        }

    Box(modifier = baseModifier, content = content)
}

fun AiGrade.accentColor(): Color = when (this) {
    AiGrade.NORMAL -> EntropyNominalGreen
    AiGrade.LOW -> EntropyLowBlue
    AiGrade.MEDIUM -> EntropyAmber
    AiGrade.HIGH -> EntropyOrange
    AiGrade.CRITICAL -> EntropyCriticalRed
}

fun TelemetrySeverity.accentColor(): Color = when (this) {
    TelemetrySeverity.CRITICAL -> EntropyCriticalRed
    TelemetrySeverity.WARNING -> EntropyAmber
    TelemetrySeverity.NOMINAL -> EntropyNominalGreen
    TelemetrySeverity.COLD, TelemetrySeverity.HIGH_BLUE -> EntropyLowBlue
    TelemetrySeverity.UNWIRED -> EntropyTextMuted
}

/**
 * Section 1 four-state BLE Status Chip:
 * Green "● CONNECTED", Blue "◌ SCANNING", Amber "⟳ RECONNECTING", Grey "○ OFFLINE"
 */
@Composable
fun BleStatusChip(
    bleStatus: BleLinkStatus,
    isDemoMode: Boolean = false,
    onClick: (() -> Unit)? = null,
    modifier: Modifier = Modifier
) {
    val (color, label) = when {
        isDemoMode -> EntropyAmber to "● SIM"
        bleStatus == BleLinkStatus.CONNECTED -> EntropyNominalGreen to "● CONNECTED"
        bleStatus == BleLinkStatus.SCANNING -> EntropyLowBlue to "◌ SCANNING"
        bleStatus == BleLinkStatus.RECONNECTING -> EntropyAmber to "⟳ RECONNECTING"
        else -> EntropyTextMuted to "○ OFFLINE"
    }

    Box(
        modifier = modifier
            .clip(RoundedCornerShape(4.dp))
            .background(color.copy(alpha = 0.14f))
            .border(1.dp, color.copy(alpha = 0.7f), RoundedCornerShape(4.dp))
            .let { m -> if (onClick != null) m.clickable(onClick = onClick) else m }
            .padding(horizontal = 8.dp, vertical = 4.dp)
    ) {
        Text(
            text = label,
            color = color,
            style = EntropyTypography.CaptionMono.copy(fontWeight = FontWeight.Bold),
            maxLines = 1
        )
    }
}

@Composable
fun AiGradePill(
    grade: AiGrade,
    modifier: Modifier = Modifier
) {
    val color = grade.accentColor()
    Box(
        modifier = modifier
            .clip(RoundedCornerShape(3.dp))
            .background(color.copy(alpha = 0.14f))
            .border(1.dp, color.copy(alpha = 0.7f), RoundedCornerShape(3.dp))
            .padding(horizontal = 8.dp, vertical = 4.dp)
    ) {
        Text(
            text = grade.name,
            color = color,
            style = EntropyTypography.CaptionMono.copy(fontWeight = FontWeight.Bold)
        )
    }
}

@Composable
fun TrendIndicatorBadge(
    trend: TrendDirection,
    modifier: Modifier = Modifier
) {
    val (glyph, color) = when (trend) {
        TrendDirection.STABLE -> "↔ STABLE" to EntropyTextSecondary
        TrendDirection.RISING -> "↑ RISING" to EntropyAmber
        TrendDirection.FALLING -> "↓ FALLING" to EntropyNominalGreen
        TrendDirection.UNSTABLE -> "⚡ UNSTABLE" to EntropyOrange
    }
    Box(
        modifier = modifier
            .clip(RoundedCornerShape(3.dp))
            .background(EntropySurfaceDark)
            .border(1.dp, EntropyBorder, RoundedCornerShape(3.dp))
            .padding(horizontal = 7.dp, vertical = 4.dp)
    ) {
        Text(
            text = glyph,
            color = color,
            style = EntropyTypography.CaptionMono.copy(fontWeight = FontWeight.Bold)
        )
    }
}

/**
 * 5 labeled sensor validity dots:
 * bit 0=T, bit 1=Vib, bit 2=V, bit 3=I, bit 4=Acc
 */
@Composable
fun ValidFlagsDots(
    flags: Int,
    showLabels: Boolean = true,
    modifier: Modifier = Modifier
) {
    val labels = listOf("T", "Vib", "V", "I", "Acc")
    Row(
        modifier = modifier,
        horizontalArrangement = Arrangement.spacedBy(if (showLabels) 6.dp else 3.dp),
        verticalAlignment = Alignment.CenterVertically
    ) {
        for (bit in 0..4) {
            val active = (flags and (1 shl bit)) != 0
            Row(
                verticalAlignment = Alignment.CenterVertically,
                horizontalArrangement = Arrangement.spacedBy(3.dp)
            ) {
                Box(
                    modifier = Modifier
                        .size(6.dp)
                        .clip(CircleShape)
                        .background(if (active) EntropyNominalGreen else EntropyTextMuted.copy(alpha = 0.35f))
                )
                if (showLabels) {
                    Text(
                        text = labels[bit],
                        color = if (active) EntropyTextBody else EntropyTextMuted,
                        style = EntropyTypography.CaptionMono.copy(fontSize = 8.5.sp)
                    )
                }
            }
        }
    }
}

/**
 * Circular arc gauge (0-100%) for AI confidence display.
 */
@Composable
fun ConfidenceArcGauge(
    confidence: Float,
    accentColor: Color = EntropyOrange,
    modifier: Modifier = Modifier
) {
    val clamped = confidence.coerceIn(0f, 1f)
    Box(
        modifier = modifier.size(46.dp),
        contentAlignment = Alignment.Center
    ) {
        Canvas(modifier = Modifier.matchParentSize()) {
            val stroke = 3.5.dp.toPx()
            drawArc(
                color = EntropyBorder,
                startAngle = 135f,
                sweepAngle = 270f,
                useCenter = false,
                style = Stroke(width = stroke, cap = StrokeCap.Round)
            )
            drawArc(
                color = accentColor,
                startAngle = 135f,
                sweepAngle = 270f * clamped,
                useCenter = false,
                style = Stroke(width = stroke, cap = StrokeCap.Round)
            )
        }
        Text(
            text = "${(clamped * 100).toInt()}%",
            color = EntropyTextPrimary,
            style = EntropyTypography.CaptionMono.copy(fontWeight = FontWeight.Bold, fontSize = 9.5.sp)
        )
    }
}

/**
 * Section 3 Horizontal MSE ratio bar (0.0 -> 3.0x capped) with red threshold line at 1.0x.
 */
@Composable
fun MseRatioGaugeBar(
    mseRatio: Float,
    modifier: Modifier = Modifier
) {
    val clampedRatio = mseRatio.coerceIn(0f, 3.0f)
    val fillFraction = (clampedRatio / 3.0f).coerceIn(0f, 1f)
    val barColor = when {
        mseRatio >= 1.5f -> EntropyCriticalRed
        mseRatio >= 1.0f -> EntropyAmber
        else -> EntropyNominalGreen
    }

    Column(
        modifier = modifier.fillMaxWidth(),
        verticalArrangement = Arrangement.spacedBy(4.dp)
    ) {
        Row(
            modifier = Modifier.fillMaxWidth(),
            horizontalArrangement = Arrangement.SpaceBetween
        ) {
            Text(
                text = "MSE RATIO: ${String.format(Locale.US, "%.2f×", mseRatio)}",
                color = EntropyTextSecondary,
                style = EntropyTypography.CaptionMono
            )
            Text(
                text = "1.0× THRESHOLD (SCALE 0–3.0×)",
                color = EntropyOrangeSubtext,
                style = EntropyTypography.CaptionMono
            )
        }
        Canvas(
            modifier = Modifier
                .fillMaxWidth()
                .height(9.dp)
        ) {
            drawRoundRect(
                color = EntropySurfaceDark,
                size = size,
                cornerRadius = CornerRadius(2.dp.toPx())
            )
            drawRoundRect(
                color = barColor,
                size = Size(size.width * fillFraction, size.height),
                cornerRadius = CornerRadius(2.dp.toPx())
            )
            // Red threshold marker line at 1.0x (1/3 across 0..3.0x)
            val markerX = size.width * (1f / 3f)
            drawLine(
                color = EntropyCriticalRed,
                start = Offset(markerX, -1.5.dp.toPx()),
                end = Offset(markerX, size.height + 1.5.dp.toPx()),
                strokeWidth = 2.dp.toPx()
            )
        }
    }
}

/**
 * Compact sparkline for 10-pt sensor tiles and 30-pt Charts sparkline cards.
 */
@Composable
fun SensorSparklineCanvas(
    samples: List<Float>,
    lineColor: Color,
    modifier: Modifier = Modifier
) {
    Canvas(modifier = modifier) {
        if (samples.size < 2) {
            val midY = size.height * 0.5f
            drawLine(
                color = lineColor.copy(alpha = 0.25f),
                start = Offset(0f, midY),
                end = Offset(size.width, midY),
                strokeWidth = 1.dp.toPx()
            )
            return@Canvas
        }
        val minV = samples.minOrNull() ?: 0f
        val maxV = samples.maxOrNull() ?: 1f
        val span = (maxV - minV).coerceAtLeast(0.0001f)
        val padY = size.height * 0.12f
        val usableH = (size.height - padY * 2f).coerceAtLeast(1f)

        val path = Path()
        val fillPath = Path()
        samples.forEachIndexed { idx, value ->
            val x = (idx.toFloat() / (samples.size - 1).coerceAtLeast(1)) * size.width
            val norm = (value - minV) / span
            val y = padY + (1f - norm) * usableH
            if (idx == 0) {
                path.moveTo(x, y)
                fillPath.moveTo(x, size.height)
                fillPath.lineTo(x, y)
            } else {
                path.lineTo(x, y)
                fillPath.lineTo(x, y)
            }
        }
        fillPath.lineTo(size.width, size.height)
        fillPath.close()

        drawPath(
            path = fillPath,
            brush = Brush.verticalGradient(
                colors = listOf(lineColor.copy(alpha = 0.28f), Color.Transparent)
            )
        )
        drawPath(
            path = path,
            color = lineColor,
            style = Stroke(width = 1.5.dp.toPx(), cap = StrokeCap.Round, join = StrokeJoin.Round)
        )
    }
}

@Composable
fun GlowingStatusDot(
    color: Color = EntropyOrange,
    size: Dp = 8.dp
) {
    Canvas(modifier = Modifier.size(size * 2f)) {
        val center = Offset(this.size.width / 2f, this.size.height / 2f)
        drawCircle(
            brush = Brush.radialGradient(
                colors = listOf(color.copy(alpha = 0.65f), Color.Transparent),
                center = center,
                radius = this.size.minDimension / 2f
            ),
            radius = this.size.minDimension / 2f,
            center = center
        )
        drawCircle(
            color = color,
            radius = size.toPx() / 2.4f,
            center = center
        )
    }
}

@Composable
fun LedIndicatorBar(
    color: Color = EntropyOrange,
    modifier: Modifier = Modifier
) {
    Canvas(modifier = modifier.size(width = 18.dp, height = 6.dp)) {
        drawRoundRect(
            color = color.copy(alpha = 0.3f),
            topLeft = Offset(-2.dp.toPx(), -1.dp.toPx()),
            size = Size(size.width + 4.dp.toPx(), size.height + 2.dp.toPx()),
            cornerRadius = CornerRadius(2.dp.toPx(), 2.dp.toPx())
        )
        drawRoundRect(
            color = color,
            topLeft = Offset.Zero,
            size = size,
            cornerRadius = CornerRadius(1.5.dp.toPx(), 1.5.dp.toPx())
        )
    }
}

@Composable
fun CriticalFaultBadge(
    title: String = "CRITICAL FAULT",
    subtitle: String = "THRESHOLD EXCEEDED (>0.0150)",
    modifier: Modifier = Modifier
) {
    val shape = RoundedCornerShape(4.dp)
    Box(
        modifier = modifier
            .clip(shape)
            .background(EntropyOrangeBadgeBg)
            .drawBehind {
                val stripeStart = size.width * 0.56f
                clipRect(left = stripeStart, top = 0f, right = size.width, bottom = size.height * 0.72f) {
                    val step = 6.dp.toPx()
                    var x = stripeStart - size.height
                    while (x < size.width + size.height) {
                        drawLine(
                            color = EntropyOrangeStripe,
                            start = Offset(x, size.height),
                            end = Offset(x + size.height, 0f),
                            strokeWidth = 2.4.dp.toPx()
                        )
                        x += step
                    }
                }
            }
            .border(1.2.dp, EntropyOrangeDim, shape)
            .padding(horizontal = 10.dp, vertical = 7.dp)
    ) {
        Column(verticalArrangement = Arrangement.spacedBy(2.dp)) {
            Row(verticalAlignment = Alignment.CenterVertically) {
                WarningTriangleIcon(
                    color = EntropyOrange,
                    modifier = Modifier.size(12.dp)
                )
                Spacer(modifier = Modifier.width(5.dp))
                Text(
                    text = title,
                    color = EntropyOrange,
                    style = EntropyTypography.BadgeTitle,
                    maxLines = 1
                )
            }
            Text(
                text = subtitle,
                color = EntropyOrangeSubtext,
                style = EntropyTypography.BadgeSubtitle,
                maxLines = 1
            )
        }
    }
}

@Composable
fun MicrochipIcon(
    color: Color,
    modifier: Modifier = Modifier
) {
    Canvas(modifier = modifier) {
        val stroke = 1.4.dp.toPx()
        val pad = size.minDimension * 0.22f
        val bodySize = size.minDimension - pad * 2f

        drawRoundRect(
            color = color,
            topLeft = Offset(pad, pad),
            size = Size(bodySize, bodySize),
            cornerRadius = CornerRadius(2.dp.toPx()),
            style = Stroke(width = stroke)
        )
        val innerPad = size.minDimension * 0.36f
        val innerSize = size.minDimension - innerPad * 2f
        drawRect(
            color = color,
            topLeft = Offset(innerPad, innerPad),
            size = Size(innerSize, innerSize),
            style = Stroke(width = stroke * 0.9f)
        )
        val pinLen = pad * 0.58f
        for (i in 0..2) {
            val offset = pad + bodySize * (0.22f + i * 0.28f)
            drawLine(color, Offset(offset, pad), Offset(offset, pad - pinLen), strokeWidth = stroke)
            drawLine(color, Offset(offset, pad + bodySize), Offset(offset, pad + bodySize + pinLen), strokeWidth = stroke)
            drawLine(color, Offset(pad, offset), Offset(pad - pinLen, offset), strokeWidth = stroke)
            drawLine(color, Offset(pad + bodySize, offset), Offset(pad + bodySize + pinLen, offset), strokeWidth = stroke)
        }
    }
}

@Composable
fun BluetoothSmallIcon(
    color: Color,
    modifier: Modifier = Modifier
) {
    Canvas(modifier = modifier) {
        val w = size.width
        val h = size.height
        val cx = w * 0.48f
        val path = Path().apply {
            moveTo(cx - w * 0.22f, h * 0.30f)
            lineTo(cx + w * 0.24f, h * 0.70f)
            lineTo(cx, h * 0.90f)
            lineTo(cx, h * 0.10f)
            lineTo(cx + w * 0.24f, h * 0.30f)
            lineTo(cx - w * 0.22f, h * 0.70f)
        }
        drawPath(
            path = path,
            color = color,
            style = Stroke(width = 1.1.dp.toPx(), cap = StrokeCap.Round, join = StrokeJoin.Round)
        )
    }
}

@Composable
fun WarningTriangleIcon(
    color: Color,
    modifier: Modifier = Modifier
) {
    Canvas(modifier = modifier) {
        val w = size.width
        val h = size.height
        val path = Path().apply {
            moveTo(w * 0.5f, h * 0.10f)
            lineTo(w * 0.94f, h * 0.88f)
            lineTo(w * 0.06f, h * 0.88f)
            close()
        }
        drawPath(path = path, color = color)
        drawLine(
            color = EntropyOrangeBadgeBg,
            start = Offset(w * 0.5f, h * 0.36f),
            end = Offset(w * 0.5f, h * 0.62f),
            strokeWidth = 1.5.dp.toPx(),
            cap = StrokeCap.Round
        )
        drawCircle(
            color = EntropyOrangeBadgeBg,
            radius = 0.9.dp.toPx(),
            center = Offset(w * 0.5f, h * 0.76f)
        )
    }
}

@Composable
fun AiBrainIcon(
    color: Color,
    modifier: Modifier = Modifier
) {
    Canvas(modifier = modifier) {
        val w = size.width
        val h = size.height
        val stroke = 1.2.dp.toPx()

        drawRoundRect(
            color = color,
            topLeft = Offset(w * 0.16f, h * 0.18f),
            size = Size(w * 0.32f, h * 0.64f),
            cornerRadius = CornerRadius(w * 0.16f, w * 0.16f),
            style = Stroke(width = stroke)
        )
        drawRoundRect(
            color = color,
            topLeft = Offset(w * 0.52f, h * 0.18f),
            size = Size(w * 0.32f, h * 0.64f),
            cornerRadius = CornerRadius(w * 0.16f, w * 0.16f),
            style = Stroke(width = stroke)
        )
        drawLine(color, Offset(w * 0.25f, h * 0.42f), Offset(w * 0.42f, h * 0.42f), strokeWidth = stroke * 0.85f)
        drawLine(color, Offset(w * 0.28f, h * 0.60f), Offset(w * 0.42f, h * 0.60f), strokeWidth = stroke * 0.85f)
        drawLine(color, Offset(w * 0.58f, h * 0.38f), Offset(w * 0.74f, h * 0.38f), strokeWidth = stroke * 0.85f)
        drawLine(color, Offset(w * 0.58f, h * 0.58f), Offset(w * 0.72f, h * 0.58f), strokeWidth = stroke * 0.85f)
    }
}

@Composable
fun VoiceWaveIcon(
    color: Color,
    modifier: Modifier = Modifier
) {
    Canvas(modifier = modifier) {
        val w = size.width
        val h = size.height
        val stroke = 1.4.dp.toPx()
        val heights = listOf(0.28f, 0.58f, 0.84f, 0.46f, 0.26f)
        heights.forEachIndexed { index, frac ->
            val x = w * (0.14f + index * 0.18f)
            val top = h * (0.5f - frac / 2f)
            val bottom = h * (0.5f + frac / 2f)
            drawLine(
                color = color,
                start = Offset(x, top),
                end = Offset(x, bottom),
                strokeWidth = stroke,
                cap = StrokeCap.Round
            )
        }
    }
}

@Composable
fun PaperclipIcon(
    color: Color,
    modifier: Modifier = Modifier
) {
    Canvas(modifier = modifier) {
        val w = size.width
        val h = size.height
        val path = Path().apply {
            moveTo(w * 0.68f, h * 0.24f)
            lineTo(w * 0.30f, h * 0.62f)
            cubicTo(w * 0.18f, h * 0.74f, w * 0.34f, h * 0.90f, w * 0.46f, h * 0.78f)
            lineTo(w * 0.82f, h * 0.42f)
            cubicTo(w * 0.92f, h * 0.32f, w * 0.74f, h * 0.14f, w * 0.62f, h * 0.26f)
            lineTo(w * 0.28f, h * 0.60f)
        }
        drawPath(
            path = path,
            color = color,
            style = Stroke(width = 1.35.dp.toPx(), cap = StrokeCap.Round, join = StrokeJoin.Round)
        )
    }
}

@Composable
fun ArrowRightIcon(
    color: Color,
    modifier: Modifier = Modifier
) {
    Canvas(modifier = modifier) {
        val w = size.width
        val h = size.height
        val stroke = 1.8.dp.toPx()
        drawLine(color, Offset(w * 0.15f, h * 0.5f), Offset(w * 0.82f, h * 0.5f), strokeWidth = stroke, cap = StrokeCap.Round)
        drawLine(color, Offset(w * 0.56f, h * 0.24f), Offset(w * 0.84f, h * 0.5f), strokeWidth = stroke, cap = StrokeCap.Round)
        drawLine(color, Offset(w * 0.56f, h * 0.76f), Offset(w * 0.84f, h * 0.5f), strokeWidth = stroke, cap = StrokeCap.Round)
    }
}

@Composable
fun BackArrowIcon(
    color: Color,
    modifier: Modifier = Modifier
) {
    Canvas(modifier = modifier) {
        val w = size.width
        val h = size.height
        val stroke = 1.8.dp.toPx()
        drawLine(color, Offset(w * 0.82f, h * 0.5f), Offset(w * 0.18f, h * 0.5f), strokeWidth = stroke, cap = StrokeCap.Round)
        drawLine(color, Offset(w * 0.44f, h * 0.24f), Offset(w * 0.16f, h * 0.5f), strokeWidth = stroke, cap = StrokeCap.Round)
        drawLine(color, Offset(w * 0.44f, h * 0.76f), Offset(w * 0.16f, h * 0.5f), strokeWidth = stroke, cap = StrokeCap.Round)
    }
}

@Composable
fun NavPulseIcon(
    color: Color,
    modifier: Modifier = Modifier
) {
    Canvas(modifier = modifier) {
        val w = size.width
        val h = size.height
        val path = Path().apply {
            moveTo(w * 0.08f, h * 0.54f)
            lineTo(w * 0.28f, h * 0.54f)
            lineTo(w * 0.40f, h * 0.20f)
            lineTo(w * 0.56f, h * 0.80f)
            lineTo(w * 0.70f, h * 0.40f)
            lineTo(w * 0.78f, h * 0.54f)
            lineTo(w * 0.92f, h * 0.54f)
        }
        drawPath(
            path = path,
            color = color,
            style = Stroke(width = 1.4.dp.toPx(), cap = StrokeCap.Round, join = StrokeJoin.Round)
        )
    }
}

@Composable
fun NavChartIcon(
    color: Color,
    modifier: Modifier = Modifier
) {
    Canvas(modifier = modifier) {
        val w = size.width
        val h = size.height
        val stroke = 1.35.dp.toPx()
        drawLine(color, Offset(w * 0.14f, h * 0.16f), Offset(w * 0.14f, h * 0.84f), strokeWidth = stroke, cap = StrokeCap.Round)
        drawLine(color, Offset(w * 0.14f, h * 0.84f), Offset(w * 0.88f, h * 0.84f), strokeWidth = stroke, cap = StrokeCap.Round)
        val trend = Path().apply {
            moveTo(w * 0.22f, h * 0.68f)
            lineTo(w * 0.44f, h * 0.46f)
            lineTo(w * 0.62f, h * 0.58f)
            lineTo(w * 0.86f, h * 0.24f)
        }
        drawPath(
            path = trend,
            color = color,
            style = Stroke(width = stroke, cap = StrokeCap.Round, join = StrokeJoin.Round)
        )
    }
}

@Composable
fun NavAlertIcon(
    color: Color,
    modifier: Modifier = Modifier
) {
    Canvas(modifier = modifier) {
        val w = size.width
        val h = size.height
        val stroke = 1.35.dp.toPx()
        val path = Path().apply {
            moveTo(w * 0.50f, h * 0.14f)
            lineTo(w * 0.88f, h * 0.82f)
            lineTo(w * 0.12f, h * 0.82f)
            close()
        }
        drawPath(
            path = path,
            color = color,
            style = Stroke(width = stroke, join = StrokeJoin.Round)
        )
        drawLine(color, Offset(w * 0.50f, h * 0.40f), Offset(w * 0.50f, h * 0.60f), strokeWidth = stroke, cap = StrokeCap.Round)
        drawCircle(color = color, radius = 0.9.dp.toPx(), center = Offset(w * 0.50f, h * 0.72f))
    }
}

@Composable
fun NavSettingsIcon(
    color: Color,
    modifier: Modifier = Modifier
) {
    Canvas(modifier = modifier) {
        val w = size.width
        val h = size.height
        val stroke = 1.3.dp.toPx()
        val ys = listOf(0.28f, 0.50f, 0.72f)
        val xs = listOf(0.36f, 0.66f, 0.44f)
        ys.forEachIndexed { idx, yFrac ->
            val y = h * yFrac
            val kx = w * xs[idx]
            drawLine(color, Offset(w * 0.14f, y), Offset(w * 0.86f, y), strokeWidth = stroke, cap = StrokeCap.Round)
            drawCircle(color = color, radius = 2.0.dp.toPx(), center = Offset(kx, y))
        }
    }
}
