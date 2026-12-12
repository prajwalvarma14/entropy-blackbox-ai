package com.example.entropy.ui.screens

import androidx.compose.animation.core.RepeatMode
import androidx.compose.animation.core.animateFloat
import androidx.compose.animation.core.infiniteRepeatable
import androidx.compose.animation.core.rememberInfiniteTransition
import androidx.compose.animation.core.tween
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
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.widthIn
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.text.BasicTextField
import androidx.compose.foundation.text.KeyboardActions
import androidx.compose.foundation.text.KeyboardOptions
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.alpha
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.SolidColor
import androidx.compose.ui.text.SpanStyle
import androidx.compose.ui.text.buildAnnotatedString
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.input.ImeAction
import androidx.compose.ui.unit.dp
import com.example.entropy.model.AiChatMessage
import com.example.entropy.model.EntropyUiState
import com.example.entropy.ui.components.AiBrainIcon
import com.example.entropy.ui.components.ArrowRightIcon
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

private data class QuickChipCommand(
    val chipLabel: String,
    val exactMessage: String
)

private val QUICK_CHIPS_ROW_1 = listOf(
    QuickChipCommand("Is it safe?", "Is it safe to drive?"),
    QuickChipCommand("What's wrong?", "What's wrong?"),
    QuickChipCommand("How severe?", "How severe is this?"),
    QuickChipCommand("How to fix?", "How to fix?"),
    QuickChipCommand("Engine temperature", "Engine temperature"),
    QuickChipCommand("Battery status", "Battery status"),
    QuickChipCommand("Electrical problem", "Electrical problem")
)

private val QUICK_CHIPS_ROW_2 = listOf(
    QuickChipCommand("Show trend", "Show trend"),
    QuickChipCommand("Sensor fusion", "Sensor fusion"),
    QuickChipCommand("How confident?", "How confident?"),
    QuickChipCommand("Full report", "Give me a full car report"),
    QuickChipCommand("Fault history", "Fault history"),
    QuickChipCommand("Self diagnostic", "Self diagnostic")
)

@Composable
fun AiConsoleScreen(
    uiState: EntropyUiState,
    onBackClick: () -> Unit,
    onBleClick: () -> Unit,
    onPromptChange: (String) -> Unit,
    onPromptSubmit: () -> Unit,
    onQuickPromptClick: (String) -> Unit,
    modifier: Modifier = Modifier
) {
    val scrollState = rememberScrollState()
    LaunchedEffect(uiState.aiMessages.size) {
        scrollState.animateScrollTo(scrollState.maxValue)
    }

    Column(
        modifier = modifier
            .fillMaxSize()
            .background(EntropyBackground)
            .padding(horizontal = 14.dp, vertical = 10.dp),
        verticalArrangement = Arrangement.spacedBy(10.dp)
    ) {
        SubScreenTopBar(
            title = "CAR ASSISTANT // BLACKBOX AI",
            subtitle = "OFFLINE ECU DIAGNOSTIC ASSISTANT",
            bleStatus = uiState.bleStatus,
            isDemoMode = uiState.isDemoMode,
            onBackClick = onBackClick,
            onBleStatusClick = onBleClick
        )

        if (uiState.chatClearedBanner) {
            Text(
                text = "Showing latest 20 diagnostic exchanges.",
                color = EntropyTextMuted,
                style = EntropyTypography.CaptionMono
            )
        }

        // Chat Bubbles History
        EntropyFramedPanel(
            modifier = Modifier
                .fillMaxWidth()
                .weight(1f),
            backgroundColor = EntropySurface
        ) {
            Column(
                modifier = Modifier
                    .fillMaxSize()
                    .verticalScroll(scrollState)
                    .padding(12.dp),
                verticalArrangement = Arrangement.spacedBy(10.dp)
            ) {
                uiState.aiMessages.forEach { msg ->
                    ChatBubbleRow(msg = msg)
                }
            }
        }

        // 13 Quick-Tap Chips (2 scrollable rows)
        Column(verticalArrangement = Arrangement.spacedBy(6.dp)) {
            Row(
                modifier = Modifier
                    .fillMaxWidth()
                    .horizontalScroll(rememberScrollState()),
                horizontalArrangement = Arrangement.spacedBy(6.dp)
            ) {
                QUICK_CHIPS_ROW_1.forEach { chip ->
                    QuickQuestionChip(
                        label = chip.chipLabel,
                        onClick = { onQuickPromptClick(chip.exactMessage) }
                    )
                }
            }
            Row(
                modifier = Modifier
                    .fillMaxWidth()
                    .horizontalScroll(rememberScrollState()),
                horizontalArrangement = Arrangement.spacedBy(6.dp)
            ) {
                QUICK_CHIPS_ROW_2.forEach { chip ->
                    QuickQuestionChip(
                        label = chip.chipLabel,
                        onClick = { onQuickPromptClick(chip.exactMessage) }
                    )
                }
            }
        }

        // Chat Input Bar (sends {"type":"question","id":...,"message":"..."}\n)
        Row(
            modifier = Modifier.fillMaxWidth(),
            verticalAlignment = Alignment.CenterVertically,
            horizontalArrangement = Arrangement.spacedBy(8.dp)
        ) {
            Box(
                modifier = Modifier
                    .weight(1f)
                    .height(44.dp)
                    .clip(RoundedCornerShape(4.dp))
                    .background(EntropySurfaceDark)
                    .border(1.3.dp, EntropyOrangeDim, RoundedCornerShape(4.dp))
                    .padding(horizontal = 10.dp),
                contentAlignment = Alignment.CenterStart
            ) {
                if (uiState.aiPromptDraft.isEmpty()) {
                    Text(
                        text = "Ask BLACKBOX_ESP32...",
                        color = EntropyTextMuted,
                        style = EntropyTypography.ActionStep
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

            Box(
                modifier = Modifier
                    .height(44.dp)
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
                    ArrowRightIcon(color = EntropyButtonTextDark, modifier = Modifier.size(13.dp))
                    Text(
                        text = "SEND",
                        color = EntropyButtonTextDark,
                        style = EntropyTypography.ButtonMono
                    )
                }
            }
        }
    }
}

@Composable
private fun ChatBubbleRow(msg: AiChatMessage) {
    val alignment = if (msg.isUser) Arrangement.End else Arrangement.Start
    val borderColor = when {
        msg.isUser -> EntropyOrangeDim
        msg.isTimeout || !msg.isValid -> EntropyAmber.copy(alpha = 0.75f)
        else -> EntropyNominalGreen.copy(alpha = 0.45f)
    }

    Row(
        modifier = Modifier.fillMaxWidth(),
        horizontalArrangement = alignment
    ) {
        Column(
            modifier = Modifier
                .widthIn(max = 310.dp)
                .clip(RoundedCornerShape(6.dp))
                .background(if (msg.isUser) EntropySurfaceElevated else EntropySurfaceDark)
                .border(1.dp, borderColor, RoundedCornerShape(6.dp))
                .padding(10.dp),
            verticalArrangement = Arrangement.spacedBy(5.dp)
        ) {
            Row(
                horizontalArrangement = Arrangement.spacedBy(8.dp),
                verticalAlignment = Alignment.CenterVertically
            ) {
                if (!msg.isUser) {
                    AiBrainIcon(color = EntropyOrange, modifier = Modifier.size(13.dp))
                }
                Text(
                    text = msg.senderLabel,
                    color = if (msg.isUser) EntropyOrange else EntropyNominalGreen,
                    style = EntropyTypography.CaptionMono.copy(fontWeight = FontWeight.Bold)
                )
                if (!msg.isUser && !msg.isValid && !msg.isTimeout && !msg.isPendingTyping) {
                    Text(
                        text = "⚠",
                        color = EntropyAmber,
                        style = EntropyTypography.CaptionMono
                    )
                }
                Text(
                    text = msg.timestamp,
                    color = EntropyTextMuted,
                    style = EntropyTypography.CaptionMono
                )
            }

            if (msg.isPendingTyping) {
                AnimatedTypingDots()
            } else {
                Text(
                    text = highlightKeywords(msg.text),
                    color = EntropyTextBody,
                    style = EntropyTypography.ActionStep
                )
            }
        }
    }
}

@Composable
private fun AnimatedTypingDots() {
    val transition = rememberInfiniteTransition(label = "typing_dots")
    val a1 by transition.animateFloat(
        initialValue = 0.25f,
        targetValue = 1f,
        animationSpec = infiniteRepeatable(tween(500), RepeatMode.Reverse),
        label = "d1"
    )
    val a2 by transition.animateFloat(
        initialValue = 0.25f,
        targetValue = 1f,
        animationSpec = infiniteRepeatable(tween(500, delayMillis = 150), RepeatMode.Reverse),
        label = "d2"
    )
    val a3 by transition.animateFloat(
        initialValue = 0.25f,
        targetValue = 1f,
        animationSpec = infiniteRepeatable(tween(500, delayMillis = 300), RepeatMode.Reverse),
        label = "d3"
    )
    Row(
        horizontalArrangement = Arrangement.spacedBy(5.dp),
        verticalAlignment = Alignment.CenterVertically,
        modifier = Modifier.padding(vertical = 4.dp)
    ) {
        listOf(a1, a2, a3).forEach { alpha ->
            Box(
                modifier = Modifier
                    .size(7.dp)
                    .alpha(alpha)
                    .clip(CircleShape)
                    .background(EntropyNominalGreen)
            )
        }
    }
}

private fun highlightKeywords(raw: String) = buildAnnotatedString {
    val rules = listOf(
        Regex("""STOP IMMEDIATELY|CRITICAL""", RegexOption.IGNORE_CASE) to EntropyCriticalRed,
        Regex("""CAUTION|WARNING""", RegexOption.IGNORE_CASE) to EntropyAmber,
        Regex("""NORMAL|safe to drive""", RegexOption.IGNORE_CASE) to EntropyNominalGreen
    )

    data class SpanHit(val start: Int, val end: Int, val color: androidx.compose.ui.graphics.Color)
    val hits = mutableListOf<SpanHit>()
    for ((regex, color) in rules) {
        regex.findAll(raw).forEach { m ->
            hits.add(SpanHit(m.range.first, m.range.last + 1, color))
        }
    }
    hits.sortBy { it.start }

    var cursor = 0
    for (h in hits) {
        if (h.start < cursor) continue
        if (h.start > cursor) {
            append(raw.substring(cursor, h.start))
        }
        pushStyle(SpanStyle(color = h.color, fontWeight = FontWeight.Bold))
        append(raw.substring(h.start, h.end))
        pop()
        cursor = h.end
    }
    if (cursor < raw.length) {
        append(raw.substring(cursor))
    }
}

@Composable
private fun QuickQuestionChip(
    label: String,
    onClick: () -> Unit
) {
    Box(
        modifier = Modifier
            .clip(RoundedCornerShape(4.dp))
            .background(EntropySurfaceElevated)
            .border(1.dp, EntropyBorder, RoundedCornerShape(4.dp))
            .clickable(onClick = onClick)
            .padding(horizontal = 10.dp, vertical = 7.dp)
    ) {
        Text(
            text = label,
            color = EntropyTextSecondary,
            style = EntropyTypography.CaptionMono,
            maxLines = 1
        )
    }
}
