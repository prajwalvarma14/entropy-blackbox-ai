"""
Experiment 5A: Real Temperature Data Analysis (Arduino UNO + MAX6675)

IMPORTANT NOTICE:
This script analyzes REAL ambient-temperature sensor data ONLY.
It does NOT mix real data with synthetic datasets, does NOT train or modify
any AI model, and does NOT claim to validate drone motor fault detection.
"""

import json
from pathlib import Path
from typing import Dict

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np
import pandas as pd

from src.config import OUTPUTS_DIR, PROJECT_ROOT


def locate_real_csv() -> Path:
    """Locate real_temperature_data.csv in data/ or project root."""
    candidates = [
        PROJECT_ROOT / "data" / "real_temperature_data.csv",
        PROJECT_ROOT / "real_temperature_data.csv",
    ]
    for path in candidates:
        if path.exists():
            return path
    raise FileNotFoundError("Could not find real_temperature_data.csv in data/ or project root.")


def analyze_real_temperature() -> Dict[str, object]:
    csv_path = locate_real_csv()
    OUTPUTS_DIR.mkdir(parents=True, exist_ok=True)

    df = pd.read_csv(csv_path)
    total_rows = int(len(df))

    # Task 1: Data Quality Analysis
    missing_counts = df.isna().sum().to_dict()
    df["parsed_time"] = pd.to_datetime(df["timestamp"], errors="coerce")
    invalid_timestamps = int(df["parsed_time"].isna().sum())

    df["temp_num"] = pd.to_numeric(df["temperature_c"], errors="coerce")
    non_numeric_temps = int(df["temp_num"].isna().sum())
    non_positive_temps = int((df["temp_num"] <= 0).sum())
    extreme_high_temps = int((df["temp_num"] > 1000).sum())

    # Duplicate timestamps
    dup_mask = df.duplicated(subset=["timestamp"], keep=False)
    duplicate_rows_count = int(dup_mask.sum())
    unique_duplicate_timestamps = df.loc[dup_mask, "timestamp"].value_counts().to_dict()

    # Sampling intervals
    dt_seconds = df["parsed_time"].diff().dt.total_seconds().dropna()
    zero_interval_count = int((dt_seconds == 0).sum())
    gap_gt_2s_count = int((dt_seconds > 2.0).sum())
    negative_interval_count = int((dt_seconds < 0).sum())

    # Sudden jumps & suspicious readings
    temp_diff = df["temp_num"].diff()
    abs_diff = temp_diff.abs()
    sudden_jumps_ge_1c = int((abs_diff >= 1.0).sum())
    sudden_jumps_ge_2c = int((abs_diff >= 2.0).sum())

    start_time = df["parsed_time"].min()
    end_time = df["parsed_time"].max()
    duration_seconds = float((end_time - start_time).total_seconds())

    quality_analysis = {
        "source_file": str(csv_path),
        "sensor_hardware": "Arduino UNO + MAX6675 K-type thermocouple",
        "data_type": "REAL_AMBIENT_TEMPERATURE_DATA",
        "total_rows": total_rows,
        "missing_values": {k: int(v) for k, v in missing_counts.items()},
        "invalid_timestamps": invalid_timestamps,
        "invalid_temperatures": {
            "non_numeric": non_numeric_temps,
            "non_positive_le_0": non_positive_temps,
            "extreme_gt_1000": extreme_high_temps,
        },
        "duplicate_timestamps": {
            "rows_with_duplicate_timestamp": duplicate_rows_count,
            "extra_duplicate_entries": int(df.duplicated(subset=["timestamp"]).sum()),
            "duplicate_timestamp_counts": {str(k): int(v) for k, v in unique_duplicate_timestamps.items()},
        },
        "sampling_intervals_seconds": {
            "min": round(float(dt_seconds.min()), 3),
            "median": round(float(dt_seconds.median()), 3),
            "mean": round(float(dt_seconds.mean()), 3),
            "max": round(float(dt_seconds.max()), 3),
            "zero_second_intervals_count": zero_interval_count,
            "gaps_gt_2s_count": gap_gt_2s_count,
            "negative_intervals_count": negative_interval_count,
        },
        "sudden_jumps": {
            "abs_delta_ge_1C_count": sudden_jumps_ge_1c,
            "abs_delta_ge_2C_count": sudden_jumps_ge_2c,
            "max_abs_step_change_C": round(float(abs_diff.max()), 3) if not abs_diff.dropna().empty else 0.0,
        },
        "recording_duration": {
            "start_timestamp": start_time.isoformat(),
            "end_timestamp": end_time.isoformat(),
            "total_seconds": round(duration_seconds, 2),
            "total_minutes": round(duration_seconds / 60.0, 2),
        },
    }

    # Task 2: Statistical Analysis
    temps = df["temp_num"].dropna()
    stats = {
        "valid_sample_count": int(len(temps)),
        "mean_c": round(float(temps.mean()), 4),
        "median_c": round(float(temps.median()), 4),
        "min_c": round(float(temps.min()), 4),
        "max_c": round(float(temps.max()), 4),
        "std_c": round(float(temps.std(ddof=1)), 4),
        "variance_c2": round(float(temps.var(ddof=1)), 4),
        "range_c": round(float(temps.max() - temps.min()), 4),
        "unique_values_c": sorted([float(x) for x in temps.unique()]),
    }

    # Task 3: Visualization (4-panel figure)
    elapsed_s = (df["parsed_time"] - start_time).dt.total_seconds()
    rolling_mean = df["temp_num"].rolling(window=15, min_periods=1).mean()
    rolling_std = df["temp_num"].rolling(window=15, min_periods=1).std().fillna(0.0)

    fig, axes = plt.subplots(2, 2, figsize=(13, 8.5))

    # Panel 1: Temperature vs Time
    axes[0, 0].plot(elapsed_s, df["temp_num"], marker=".", markersize=3, linewidth=1.0, color="tab:blue")
    axes[0, 0].set_title("Temperature vs. Time (Real Ambient Data)")
    axes[0, 0].set_xlabel("Elapsed Time (s)")
    axes[0, 0].set_ylabel("Temperature (°C)")
    axes[0, 0].grid(True, alpha=0.3)

    # Panel 2: Temperature Distribution Histogram
    bins = np.arange(temps.min() - 0.125, temps.max() + 0.375, 0.25)
    axes[0, 1].hist(temps, bins=bins, edgecolor="black", alpha=0.75, color="tab:orange")
    axes[0, 1].axvline(stats["mean_c"], color="red", linestyle="--", label=f"Mean = {stats['mean_c']:.2f} °C")
    axes[0, 1].set_title("Temperature Distribution (0.25 °C MAX6675 Bins)")
    axes[0, 1].set_xlabel("Temperature (°C)")
    axes[0, 1].set_ylabel("Count")
    axes[0, 1].legend()
    axes[0, 1].grid(True, alpha=0.3)

    # Panel 3: Rolling Average Graph
    axes[1, 0].plot(elapsed_s, df["temp_num"], alpha=0.35, label="Raw Reading", color="gray")
    axes[1, 0].plot(elapsed_s, rolling_mean, linewidth=2.0, label="15-Sample Rolling Mean", color="tab:green")
    axes[1, 0].set_title("Rolling Average Temperature")
    axes[1, 0].set_xlabel("Elapsed Time (s)")
    axes[1, 0].set_ylabel("Temperature (°C)")
    axes[1, 0].legend()
    axes[1, 0].grid(True, alpha=0.3)

    # Panel 4: Temperature Variation Graph (step change + rolling std)
    axes[1, 1].plot(elapsed_s, temp_diff.fillna(0.0), linewidth=1.0, label="Step Change ΔT (°C)", color="tab:purple", alpha=0.8)
    axes[1, 1].plot(elapsed_s, rolling_std, linewidth=1.5, label="15-Sample Rolling Std (°C)", color="tab:red")
    axes[1, 1].set_title("Temperature Variation (ΔT & Rolling Std)")
    axes[1, 1].set_xlabel("Elapsed Time (s)")
    axes[1, 1].set_ylabel("Variation (°C)")
    axes[1, 1].legend()
    axes[1, 1].grid(True, alpha=0.3)

    fig.suptitle("Experiment 5A: Real Ambient Temperature Analysis (Arduino UNO + MAX6675)", fontsize=13)
    fig.tight_layout()
    plot_path = OUTPUTS_DIR / "real_temperature_analysis.png"
    fig.savefig(plot_path, dpi=150)
    plt.close(fig)

    # Baseline suitability assessment
    assessment = {
        "suitable_for_ambient_baseline": True,
        "caveats": [
            f"Initial startup burst produced {duplicate_rows_count} rows sharing the same 1-second timestamp ({list(unique_duplicate_timestamps.keys())[0] if unique_duplicate_timestamps else 'none'}), caused by buffered serial lines and second-level timestamp granularity.",
            "MAX6675 has 0.25 °C quantization steps, so ambient readings toggle between discrete 0.25 °C levels.",
            f"Recording covers {round(duration_seconds / 60.0, 2)} minutes of stationary ambient room temperature ({stats['min_c']} °C to {stats['max_c']} °C); longer multi-hour/multi-condition runs are needed for full thermal drift baselines.",
        ],
        "validates_drone_motor_fault_detection": False,
        "scope_disclaimer": "This dataset measures stationary ambient temperature only and does NOT validate drone motor fault detection or dynamic flight anomaly detection.",
    }

    report = {
        "experiment": "Experiment 5A - Real Temperature Data Analysis",
        "data_quality": quality_analysis,
        "statistics": stats,
        "baseline_suitability_assessment": assessment,
        "plot_png": str(plot_path),
    }

    report_path = OUTPUTS_DIR / "real_temperature_quality_report.json"
    report_path.write_text(json.dumps(report, indent=2), encoding="utf-8")
    print(json.dumps(report, indent=2))
    return report


if __name__ == "__main__":
    analyze_real_temperature()
