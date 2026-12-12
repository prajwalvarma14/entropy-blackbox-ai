package com.example.entropy.ui.theme

import androidx.compose.material3.Typography
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.sp

val EntropyMono = FontFamily.Monospace
val EntropySans = FontFamily.SansSerif

object EntropyTypography {
    val AppTitle = TextStyle(
        fontFamily = EntropyMono,
        fontWeight = FontWeight.Bold,
        fontSize = 18.sp,
        lineHeight = 20.sp,
        letterSpacing = 1.4.sp
    )

    val HeroMetric = TextStyle(
        fontFamily = EntropyMono,
        fontWeight = FontWeight.Bold,
        fontSize = 40.sp,
        lineHeight = 42.sp,
        letterSpacing = (-1).sp,
        fontFeatureSettings = "tnum"
    )

    val CardMetric = TextStyle(
        fontFamily = EntropyMono,
        fontWeight = FontWeight.Bold,
        fontSize = 21.sp,
        lineHeight = 24.sp,
        letterSpacing = (-0.5).sp,
        fontFeatureSettings = "tnum"
    )

    val SectionHeader = TextStyle(
        fontFamily = EntropyMono,
        fontWeight = FontWeight.SemiBold,
        fontSize = 11.5.sp,
        lineHeight = 14.sp,
        letterSpacing = 0.8.sp
    )

    val BadgeTitle = TextStyle(
        fontFamily = EntropyMono,
        fontWeight = FontWeight.Bold,
        fontSize = 11.5.sp,
        lineHeight = 14.sp,
        letterSpacing = 0.7.sp
    )

    val BadgeSubtitle = TextStyle(
        fontFamily = EntropyMono,
        fontWeight = FontWeight.Medium,
        fontSize = 8.5.sp,
        lineHeight = 11.sp,
        letterSpacing = 0.4.sp,
        fontFeatureSettings = "tnum"
    )

    val CardLabel = TextStyle(
        fontFamily = EntropyMono,
        fontWeight = FontWeight.SemiBold,
        fontSize = 11.sp,
        lineHeight = 14.sp,
        letterSpacing = 0.8.sp
    )

    val CaptionMono = TextStyle(
        fontFamily = EntropyMono,
        fontWeight = FontWeight.Normal,
        fontSize = 9.sp,
        lineHeight = 12.sp,
        letterSpacing = 0.4.sp,
        fontFeatureSettings = "tnum"
    )

    val MetadataMono = TextStyle(
        fontFamily = EntropyMono,
        fontWeight = FontWeight.Normal,
        fontSize = 10.sp,
        lineHeight = 13.sp,
        letterSpacing = 0.3.sp,
        fontFeatureSettings = "tnum"
    )

    val ActionStep = TextStyle(
        fontFamily = EntropyMono,
        fontWeight = FontWeight.Normal,
        fontSize = 11.sp,
        lineHeight = 16.sp,
        letterSpacing = 0.3.sp,
        fontFeatureSettings = "tnum"
    )

    val ButtonMono = TextStyle(
        fontFamily = EntropyMono,
        fontWeight = FontWeight.Bold,
        fontSize = 12.sp,
        lineHeight = 14.sp,
        letterSpacing = 1.sp
    )
}

val Typography = Typography(
    bodyLarge = TextStyle(
        fontFamily = EntropyMono,
        fontWeight = FontWeight.Normal,
        fontSize = 14.sp,
        lineHeight = 20.sp,
        letterSpacing = 0.3.sp
    ),
    titleMedium = EntropyTypography.SectionHeader,
    labelSmall = EntropyTypography.CaptionMono
)
