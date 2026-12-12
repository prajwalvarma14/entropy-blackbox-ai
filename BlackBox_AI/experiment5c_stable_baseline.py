"""
Experiment 5C: Stable Real Temperature Baseline Extraction

Uses the real Experiment 5B dataset (data/real_temperature_data_20261208_204737.csv)
and its paired invalid log (data/real_temperature_invalid_20261208_204737.csv) to
extract a stationary ambient-temperature baseline WITHOUT modifying or deleting
original measurements.

IMPORTANT NOTICE:
- Preserves all original datasets and invalid logs untouched.
- Does NOT train or modify any AI model.
- Does NOT describe ambient temperature as drone motor temperature.
"""

import json
from pathlib import Path
from typing import Dict, List

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np
import pandas as pd

from src.config import DATA_DIR, OUTPUTS_DIR

MAIN_CSV = DATA_DIR / "real_temperature_data_20261208_204737.csv"
INVALID_CSV = DATA_DIR / "real_temperature_invalid_20261208_204737.csv"


def _find_longest_true_run(mask: np.ndarray) -> tuple[int, int]:
    """Return (start_idx, end_idx_inclusive) of the longest contiguous True run."""
    best_start, best_len = 0, 0
    cur_start, cur_len = 0, 0
    for i, val in enumerate(mask):
        if val:
            if cur_len == 0:
                cur_start = i
            cur_len += 1
            if cur_len > best_len:
                best_start, best_len = cur_start, cur_len
        else:
            cur_len = 0
    return best_start, best_start + best_len - 1


def main() -> None:
    OUTPUTS_DIR.mkdir(parents=True, exist_ok=True)
    df = pd.read_csv(MAIN_CSV)
    inv_df = pd.read_csv(INVALID_CSV)

    df["parsed_time"] = pd.to_datetime(df["timestamp"])
    t0 = df["parsed_time"].min()
    df["elapsed_min"] = (df["parsed_time"] - t0).dt.total_seconds() / 60.0
    df["dt_s"] = df["parsed_time"].diff().dt.total_seconds().fillna(1.0)
    df["roll10_mean"] = df["temperature_c"].rolling(window=10, min_periods=1).mean()
    df["roll10_std"] = df["temperature_c"].rolling(window=10, min_periods=1).std().fillna(0.0)

    # 1 & 2. Identify disconnection periods
    disconnect_gaps = df.index[df["dt_s"] > 2.0].tolist()
    disconnection_periods: List[Dict[str, object]] = []
    for idx in disconnect_gaps:
        disconnection_periods.append(
            {
                "last_valid_before": str(df.loc[idx - 1, "timestamp"]),
                "first_valid_after": str(df.loc[idx, "timestamp"]),
                "gap_seconds": round(float(df.loc[idx, "dt_s"]), 3),
                "invalid_events_logged": int(len(inv_df)),
                "invalid_reason_counts": {str(k): int(v) for k, v in inv_df["reason"].value_counts().to_dict().items()},
            }
        )

    # 3 & 4. Examine suspicious jump flags and surrounding readings (±4 samples)
    flagged_indices = df.index[df["quality_flag"] != "OK"].tolist()
    flagged_context: List[Dict[str, object]] = []
    if flagged_indices:
        ctx_start = max(0, min(flagged_indices) - 4)
        ctx_end = min(len(df) - 1, max(flagged_indices) + 4)
        for i in range(ctx_start, ctx_end + 1):
            flagged_context.append(
                {
                    "row_index": int(i),
                    "timestamp": str(df.loc[i, "timestamp"]),
                    "temperature_c": float(df.loc[i, "temperature_c"]),
                    "quality_flag": str(df.loc[i, "quality_flag"]),
                }
            )

    # 5. Identify longest continuous stable ambient window:
    # Criteria: gap-free (dt_s <= 2.5), quality_flag == "OK",
    # 10-reading rolling std <= 0.35 °C, and within ±0.75 °C of steady late-session median
    steady_ref = float(df["temperature_c"].iloc[len(df) // 2 :].median())
    stable_mask = (
        (df["dt_s"] <= 2.5)
        & (df["quality_flag"] == "OK")
        & (df["roll10_std"] <= 0.35)
        & ((df["temperature_c"] - steady_ref).abs() <= 0.75)
    ).to_numpy()

    win_start, win_end = _find_longest_true_run(stable_mask)
    stable_df = df.iloc[win_start : win_end + 1].copy()

    # 6. Statistics for the selected stable window
    s_temps = stable_df["temperature_c"]
    win_duration_min = float(stable_df["elapsed_min"].iloc[-1] - stable_df["elapsed_min"].iloc[0])
    slope_c_per_min = float(
        np.polyfit(stable_df["elapsed_min"].to_numpy(), s_temps.to_numpy(), 1)[0]
    )

    stable_stats = {
        "row_start": int(win_start),
        "row_end": int(win_end),
        "sample_count": int(len(stable_df)),
        "start_timestamp": str(stable_df["timestamp"].iloc[0]),
        "end_timestamp": str(stable_df["timestamp"].iloc[-1]),
        "duration_minutes": round(win_duration_min, 2),
        "mean_c": round(float(s_temps.mean()), 4),
        "median_c": round(float(s_temps.median()), 4),
        "min_c": round(float(s_temps.min()), 4),
        "max_c": round(float(s_temps.max()), 4),
        "std_c": round(float(s_temps.std(ddof=1)), 4),
        "variance_c2": round(float(s_temps.var(ddof=1)), 4),
        "range_c": round(float(s_temps.max() - s_temps.min()), 4),
        "linear_drift_c_per_min": round(slope_c_per_min, 5),
    }

    # 7. Rolling 10-reading statistics within the selected stable window
    s_roll_mean = s_temps.rolling(window=10, min_periods=1).mean()
    s_roll_std = s_temps.rolling(window=10, min_periods=1).std().fillna(0.0)
    rolling_10_stats = {
        "window_size": 10,
        "rolling_mean_min_c": round(float(s_roll_mean.min()), 4),
        "rolling_mean_max_c": round(float(s_roll_mean.max()), 4),
        "rolling_std_mean_c": round(float(s_roll_std.mean()), 4),
        "rolling_std_max_c": round(float(s_roll_std.max()), 4),
    }

    # 8. Visualization: original readings, flagged readings, disconnection band, and selected stable window
    fig, ax = plt.subplots(figsize=(13, 5.2))
    ax.plot(df["elapsed_min"], df["temperature_c"], color="steelblue", alpha=0.55, linewidth=1.0, label="Original Readings (980 samples)")

    # Highlight disconnection period
    for idx in disconnect_gaps:
        t_before = float(df.loc[idx - 1, "elapsed_min"])
        t_after = float(df.loc[idx, "elapsed_min"])
        ax.axvspan(t_before, t_after, color="orange", alpha=0.30, label="Thermocouple Disconnected (10.99 s)")

    # Highlight flagged suspicious jump readings
    if flagged_indices:
        ax.scatter(
            df.loc[flagged_indices, "elapsed_min"],
            df.loc[flagged_indices, "temperature_c"],
            color="red",
            marker="x",
            s=70,
            zorder=5,
            label="Flagged Suspicious Jumps (24.0 °C glitch)",
        )

    # Highlight selected stable baseline window
    ax.axvspan(
        float(stable_df["elapsed_min"].iloc[0]),
        float(stable_df["elapsed_min"].iloc[-1]),
        color="green",
        alpha=0.14,
        label=f"Selected Stable Window ({len(stable_df)} samples, {win_duration_min:.2f} min)",
    )
    ax.plot(
        stable_df["elapsed_min"],
        stable_df["temperature_c"],
        color="darkgreen",
        linewidth=1.2,
        label="Stable Baseline Readings",
    )
    ax.axhline(
        stable_stats["mean_c"],
        color="black",
        linestyle="--",
        linewidth=1.1,
        label=f"Baseline Mean = {stable_stats['mean_c']:.2f} °C",
    )

    ax.set_title("Experiment 5C: Stable Real Ambient-Temperature Baseline Extraction (MAX6675)")
    ax.set_xlabel("Elapsed Time (minutes)")
    ax.set_ylabel("Temperature (°C)")
    ax.legend(loc="upper right", fontsize=8.5)
    ax.grid(True, alpha=0.3)
    fig.tight_layout()
    plot_path = OUTPUTS_DIR / "experiment5c_baseline_graph.png"
    fig.savefig(plot_path, dpi=150)
    plt.close(fig)

    # 9. Export selected readings into a NEW CSV (preserving original CSVs untouched)
    baseline_csv_path = DATA_DIR / "real_temperature_stable_baseline.csv"
    stable_export = stable_df[["timestamp", "temperature_c", "quality_flag"]].copy()
    stable_export.to_csv(baseline_csv_path, index=False)

    report = {
        "experiment": "Experiment 5C - Stable Real Temperature Baseline Extraction",
        "data_type": "REAL_AMBIENT_TEMPERATURE_DATA",
        "source_csv": str(MAIN_CSV),
        "invalid_log_csv": str(INVALID_CSV),
        "exported_baseline_csv": str(baseline_csv_path),
        "plot_png": str(plot_path),
        "disconnection_periods": disconnection_periods,
        "suspicious_jump_investigation": {
            "flagged_rows_context": flagged_context,
            "interpretation": (
                "The single-sample drop from 28.50 °C to 24.00 °C (-4.50 °C) and immediate return "
                "to 28.75 °C (+4.75 °C) in 2 seconds is physically inconsistent with thermal inertia "
                "in ambient air and indicates a momentary sensor/connection read glitch ~29 seconds "
                "before the 10.99-second full thermocouple disconnection. In contrast, the gradual "
                "cooling from ~34.75 °C down to ~29.0 °C after reconnection reflects real thermal settling."
            ),
        },
        "selected_stable_window": stable_stats,
        "rolling_10_statistics": rolling_10_stats,
        "selection_justification": (
            "The selected window is the longest contiguous gap-free segment (dt <= 2.5 s, all flags OK) "
            "after thermal settling, where 10-reading rolling std remains <= 0.35 °C and readings stay "
            "within ±0.75 °C of the stationary room-ambient median."
        ),
        "suitability_conclusion": {
            "suitable_for_initial_ambient_reference_testing": True,
            "validates_drone_motor_temperature_or_faults": False,
            "note": (
                f"Suitable as an initial stationary room-ambient reference baseline "
                f"({stable_stats['mean_c']:.2f} °C, std {stable_stats['std_c']:.2f} °C over "
                f"{stable_stats['sample_count']} samples). Does NOT represent drone motor "
                "temperature or flight fault conditions."
            ),
        },
    }

    report_path = OUTPUTS_DIR / "experiment5c_baseline_report.json"
    report_path.write_text(json.dumps(report, indent=2), encoding="utf-8")
    print(json.dumps(report, indent=2))


if __name__ == "__main__":
    main()
