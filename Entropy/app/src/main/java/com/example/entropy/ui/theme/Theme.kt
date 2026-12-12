package com.example.entropy.ui.theme

import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.darkColorScheme
import androidx.compose.runtime.Composable

private val EntropyDarkColorScheme = darkColorScheme(
    primary = EntropyOrange,
    onPrimary = EntropyButtonTextDark,
    secondary = EntropyTextSecondary,
    onSecondary = EntropyTextPrimary,
    background = EntropyBackground,
    onBackground = EntropyTextPrimary,
    surface = EntropySurface,
    onSurface = EntropyTextPrimary,
    surfaceVariant = EntropySurfaceElevated,
    onSurfaceVariant = EntropyTextSecondary,
    outline = EntropyBorder,
    error = EntropyOrange
)

@Composable
fun EntropyTheme(
    content: @Composable () -> Unit
) {
    MaterialTheme(
        colorScheme = EntropyDarkColorScheme,
        typography = Typography,
        content = content
    )
}
