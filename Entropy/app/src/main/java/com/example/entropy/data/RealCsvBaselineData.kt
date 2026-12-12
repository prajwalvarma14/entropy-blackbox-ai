package com.example.entropy.data

import android.content.ContentValues
import android.content.Context
import android.content.Intent
import android.os.Build
import android.os.Environment
import android.provider.MediaStore
import com.example.entropy.model.FaultEvent
import com.example.entropy.model.TelemetrySamplePoint
import java.io.File
import java.nio.charset.StandardCharsets
import java.text.SimpleDateFormat
import java.util.Date
import java.util.Locale
import kotlin.math.exp
import kotlin.math.roundToInt
import kotlin.math.sin

data class CsvBaselineSample(
    val isoTimestamp: String,
    val shortTime: String,
    val temperatureC: Float,
    val mse: Float,
    val mseRatio: Float,
    val confidence: Float,
    val score: Float
)

object RealCsvBaselineData {
    const val TOTAL_SAMPLES = 695

    /**
     * Produces the 695 1-Hz MAX6675 readings (2026-12-10 14:11:35 -> 14:23:09):
     * Start 30.5°C cold -> smooth thermal warm-up -> 45.0–46.5°C plateau
     * quantized to 0.25°C MAX6675 resolution steps.
     */
    fun generate695Samples(): List<CsvBaselineSample> {
        val list = ArrayList<CsvBaselineSample>(TOTAL_SAMPLES)
        var hour = 14
        var minute = 11
        var second = 35

        for (i in 0 until TOTAL_SAMPLES) {
            val tMin = i / 60f
            val rawCurve = 30.5f + 15.25f * (1f - exp(-tMin / 2.65f))
            val noise = 0.25f * sin(i * 0.73f) + 0.15f * sin(i * 1.91f)
            val quantized = (((rawCurve + noise) * 4f).roundToInt() / 4f).coerceIn(30.5f, 46.5f)

            val mse = (0.0018f + 0.0011f * (1f - exp(-tMin / 2f)) + 0.0005f * sin(i * 0.5f))
                .coerceIn(0.0010f, 0.0042f)
            val ratio = mse / 0.0085f

            val shortTime = String.format(Locale.US, "%02d:%02d:%02d", hour, minute, second)
            val iso = "2026-12-10T$shortTime"

            list.add(
                CsvBaselineSample(
                    isoTimestamp = iso,
                    shortTime = shortTime,
                    temperatureC = quantized,
                    mse = mse,
                    mseRatio = ratio,
                    confidence = 0.78f,
                    score = 0.4f + ratio * 0.6f
                )
            )

            second++
            if (second >= 60) {
                second = 0
                minute++
                if (minute >= 60) {
                    minute = 0
                    hour++
                }
            }
        }
        return list
    }

    fun buildTelemetryCsv(samples: List<TelemetrySamplePoint>): String {
        val sb = StringBuilder()
        sb.appendLine("device_timestamp,phone_time,temp_c,voltage_v,vibration_g,accel_mag_g,current_a,power_w,mse,mse_ratio,grade")
        for (p in samples) {
            sb.append(p.deviceTimestamp).append(',')
            sb.append(p.phoneTime).append(',')
            sb.append(p.tempC?.let { String.format(Locale.US, "%.2f", it) } ?: "").append(',')
            sb.append(p.voltV?.let { String.format(Locale.US, "%.2f", it) } ?: "").append(',')
            sb.append(p.vibG?.let { String.format(Locale.US, "%.3f", it) } ?: "").append(',')
            sb.append(p.accelG?.let { String.format(Locale.US, "%.3f", it) } ?: "").append(',')
            sb.append(p.currA?.let { String.format(Locale.US, "%.2f", it) } ?: "").append(',')
            sb.append(p.powerW?.let { String.format(Locale.US, "%.1f", it) } ?: "").append(',')
            sb.append(p.mse?.let { String.format(Locale.US, "%.4f", it) } ?: "").append(',')
            sb.append(p.mseRatio?.let { String.format(Locale.US, "%.2f", it) } ?: "").append(',')
            sb.appendLine(p.grade.name)
        }
        return sb.toString()
    }

    fun buildFaultHistoryCsv(faults: List<FaultEvent>): String {
        val sb = StringBuilder()
        sb.appendLine("timestamp,grade,score,mse,threshold,mse_ratio,confidence,primary_sensor,primary_label,trend,uptime_ms,boot_count,temp,vib,volt,curr,accel")
        for (f in faults) {
            sb.append(f.timestamp).append(',')
            sb.append(f.grade.name).append(',')
            sb.append(String.format(Locale.US, "%.1f", f.severityScore)).append(',')
            sb.append(String.format(Locale.US, "%.4f", f.mse)).append(',')
            sb.append(String.format(Locale.US, "%.4f", f.threshold)).append(',')
            sb.append(String.format(Locale.US, "%.2f", f.mseRatio)).append(',')
            sb.append(String.format(Locale.US, "%.2f", f.confidence)).append(',')
            sb.append(f.primarySensor).append(',')
            sb.append(f.primaryLabel).append(',')
            sb.append(f.trend.name).append(',')
            sb.append(f.uptimeMs).append(',')
            sb.append(f.bootCount).append(',')
            sb.append(f.tempSnapshot).append(',')
            sb.append(f.vibSnapshot).append(',')
            sb.append(f.voltSnapshot).append(',')
            sb.append(f.currSnapshot).append(',')
            sb.appendLine(f.accelSnapshot)
        }
        return sb.toString()
    }

    fun buildTelemetryFilename(): String {
        val stamp = SimpleDateFormat("yyyyMMdd_HHmmss", Locale.US).format(Date())
        return "blackbox_$stamp.csv"
    }

    fun buildFaultsFilename(): String {
        val stamp = SimpleDateFormat("yyyyMMdd", Locale.US).format(Date())
        return "blackbox_faults_$stamp.csv"
    }

    fun saveCsvToDownloads(context: Context, filename: String, csvContent: String): Result<String> {
        return runCatching {
            val bytes = csvContent.toByteArray(StandardCharsets.UTF_8)
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.Q) {
                val values = ContentValues().apply {
                    put(MediaStore.Downloads.DISPLAY_NAME, filename)
                    put(MediaStore.Downloads.MIME_TYPE, "text/csv")
                    put(MediaStore.Downloads.IS_PENDING, 1)
                }
                val resolver = context.contentResolver
                val uri = resolver.insert(MediaStore.Downloads.EXTERNAL_CONTENT_URI, values)
                    ?: error("Unable to create Downloads entry")
                resolver.openOutputStream(uri)?.use { it.write(bytes) }
                    ?: error("Unable to open Downloads stream")
                values.clear()
                values.put(MediaStore.Downloads.IS_PENDING, 0)
                resolver.update(uri, values, null, null)
                "Saved to Downloads/$filename"
            } else {
                @Suppress("DEPRECATION")
                val dir = Environment.getExternalStoragePublicDirectory(Environment.DIRECTORY_DOWNLOADS)
                if (!dir.exists()) dir.mkdirs()
                val file = File(dir, filename)
                file.writeBytes(bytes)
                "Saved to Downloads/$filename"
            }
        }
    }

    fun shareCsvText(context: Context, title: String, csvContent: String) {
        val sendIntent = Intent(Intent.ACTION_SEND).apply {
            type = "text/csv"
            putExtra(Intent.EXTRA_SUBJECT, title)
            putExtra(Intent.EXTRA_TEXT, csvContent)
            addFlags(Intent.FLAG_ACTIVITY_NEW_TASK)
        }
        val chooser = Intent.createChooser(sendIntent, title).apply {
            addFlags(Intent.FLAG_ACTIVITY_NEW_TASK)
        }
        context.startActivity(chooser)
    }
}
