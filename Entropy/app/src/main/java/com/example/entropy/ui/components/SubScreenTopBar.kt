package com.example.entropy.ui.components

import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.unit.dp
import com.example.entropy.model.BleLinkStatus
import com.example.entropy.ui.theme.EntropyBackground
import com.example.entropy.ui.theme.EntropyBorder
import com.example.entropy.ui.theme.EntropySurfaceElevated
import com.example.entropy.ui.theme.EntropyTextPrimary
import com.example.entropy.ui.theme.EntropyTextSecondary
import com.example.entropy.ui.theme.EntropyTypography

@Composable
fun SubScreenTopBar(
    title: String,
    subtitle: String,
    bleStatus: BleLinkStatus,
    isDemoMode: Boolean = false,
    onBackClick: () -> Unit,
    onBleStatusClick: (() -> Unit)? = null,
    modifier: Modifier = Modifier
) {
    EntropyFramedPanel(
        modifier = modifier.fillMaxWidth(),
        backgroundColor = EntropyBackground,
        borderColor = EntropyBorder.copy(alpha = 0.7f)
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
                        .size(36.dp)
                        .clip(RoundedCornerShape(5.dp))
                        .background(EntropySurfaceElevated)
                        .border(1.dp, EntropyBorder, RoundedCornerShape(5.dp))
                        .clickable(onClick = onBackClick),
                    contentAlignment = Alignment.Center
                ) {
                    BackArrowIcon(
                        color = EntropyTextPrimary,
                        modifier = Modifier.size(16.dp)
                    )
                }

                Column(verticalArrangement = Arrangement.spacedBy(2.dp)) {
                    Text(
                        text = title,
                        color = EntropyTextPrimary,
                        style = EntropyTypography.SectionHeader
                    )
                    Text(
                        text = subtitle,
                        color = EntropyTextSecondary,
                        style = EntropyTypography.CaptionMono
                    )
                }
            }

            BleStatusChip(
                bleStatus = bleStatus,
                isDemoMode = isDemoMode,
                onClick = onBleStatusClick
            )
        }
    }
}
