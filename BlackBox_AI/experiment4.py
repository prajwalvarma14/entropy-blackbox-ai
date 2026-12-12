"""
Experiment 4: Independent Generalization Test for v2 (v2_wider_12_2_12)

IMPORTANT RULES ENFORCED:
- Does NOT retrain the model.
- Does NOT modify the scaler (loads frozen models/v2/scaler_v2.json).
- Does NOT change the threshold (fixed at 0.008533).
- Does NOT use Experiment 1 or Experiment 2 test data.
- Does NOT tune anything based on Experiment 4 results.
- Preserves all existing artifacts; saves all outputs under outputs/experiment4/.

IMPORTANT NOTICE:
All data generated here is SYNTHETIC / SIMULATED. Synthetic results do NOT
constitute real-world validation.
"""

import json
from pathlib import Path
from typing import Dict, List

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np
import pandas as pd
import tensorflow as tf

from experiment2 import _summarize_errors, compute_metrics
from src.config import FEATURE_COLUMNS, MODELS_DIR, OUTPUTS_DIR
from src.data_generator import DATA_SOURCE_LABEL
from src.model import SensorScaler, compute_reconstruction_mse

EXP4_SEED: int = 4040
FROZEN_THRESHOLD_MSE: float = 0.008533
SAMPLES_PER_SCENARIO: int = 250
EXP4_DIR: Path = OUTPUTS_DIR / "experiment4"


def _normal_manifold(
    rng: np.random.Generator,
    n_samples: int,
    load_low: float = 0.10,
    load_high: float = 0.90,
    noise_mult: np.ndarray | float = 1.0,
    ambient_std: float = 1.0,
) -> pd.DataFrame:
    """Generate normal coupled sensor readings on the physical load manifold."""
    load = rng.uniform(load_low, load_high, size=n_samples)
    ambient = rng.normal(0.0, ambient_std, size=n_samples)
    temp = 31.0 + 26.0 * load + ambient + rng.normal(0.0, 1.2, size=n_samples) * noise_mult
    vib = 0.10 + 0.55 * load + rng.normal(0.0, 0.035, size=n_samples) * noise_mult
    vib = np.clip(vib, 0.02, None)
    volt = 16.45 - 1.75 * load + rng.normal(0.0, 0.08, size=n_samples) * noise_mult
    return pd.DataFrame({"temperature_c": temp, "vibration_g": vib, "voltage_v": volt})


def generate_exp4_dataset(
    seed: int = EXP4_SEED, n_per_scenario: int = SAMPLES_PER_SCENARIO
) -> pd.DataFrame:
    """Generate a completely new independent synthetic test dataset (9 scenarios)."""
    rng = np.random.default_rng(seed)
    parts: List[pd.DataFrame] = []

    # 1. Unseen normal operating conditions with mixed sensor noise combinations
    noise_mix = rng.choice([0.8, 1.2, 1.5], size=n_per_scenario, p=[0.4, 0.4, 0.2])
    df1 = _normal_manifold(rng, n_per_scenario, load_low=0.08, load_high=0.92, noise_mult=noise_mix)
    df1["label"] = 0
    df1["scenario"] = "1_unseen_normal_multi_noise"
    parts.append(df1)

    # 2. Difficult normal cases resembling anomalies (sustained high load, warm ambient, 1.4x noise)
    df2 = _normal_manifold(rng, n_per_scenario, load_low=0.84, load_high=0.94, noise_mult=1.4, ambient_std=1.5)
    df2["temperature_c"] += 1.5
    df2["voltage_v"] -= 0.12
    df2["label"] = 0
    df2["scenario"] = "2_difficult_normal_edge"
    parts.append(df2)

    # 3. Gradual temperature increases (+2°C to +32°C ramp)
    df3 = _normal_manifold(rng, n_per_scenario)
    df3["temperature_c"] += np.linspace(2.0, 32.0, n_per_scenario)
    df3["label"] = 1
    df3["scenario"] = "3_gradual_temp_increase"
    parts.append(df3)

    # 4. Sudden temperature changes (half sudden heat spike +18..+42°C, half sudden drop -15..-25°C)
    df4 = _normal_manifold(rng, n_per_scenario)
    half = n_per_scenario // 2
    df4.loc[: half - 1, "temperature_c"] += rng.uniform(18.0, 42.0, size=half)
    df4.loc[half:, "temperature_c"] -= rng.uniform(15.0, 25.0, size=n_per_scenario - half)
    df4["label"] = 1
    df4["scenario"] = "4_sudden_temp_changes"
    parts.append(df4)

    # 5. Short vibration spikes (+0.20g to +1.60g)
    df5 = _normal_manifold(rng, n_per_scenario)
    df5["vibration_g"] += rng.uniform(0.20, 1.60, size=n_per_scenario)
    df5["label"] = 1
    df5["scenario"] = "5_short_vibration_spikes"
    parts.append(df5)

    # 6. Sustained vibration (+0.65g to +2.00g)
    df6 = _normal_manifold(rng, n_per_scenario)
    df6["vibration_g"] += rng.uniform(0.65, 2.00, size=n_per_scenario)
    df6["label"] = 1
    df6["scenario"] = "6_sustained_vibration"
    parts.append(df6)

    # 7. Gradual voltage decline (-0.25V to -4.00V ramp)
    df7 = _normal_manifold(rng, n_per_scenario)
    df7["voltage_v"] -= np.linspace(0.25, 4.00, n_per_scenario)
    df7["label"] = 1
    df7["scenario"] = "7_gradual_voltage_decline"
    parts.append(df7)

    # 8. Sudden voltage drops (-2.0V to -5.0V)
    df8 = _normal_manifold(rng, n_per_scenario)
    df8["voltage_v"] -= rng.uniform(2.0, 5.0, size=n_per_scenario)
    df8["label"] = 1
    df8["scenario"] = "8_sudden_voltage_drops"
    parts.append(df8)

    # 9. Combined anomalies (simultaneous deviations + unusual cross-sensor combinations)
    df9 = _normal_manifold(rng, n_per_scenario)
    df9.loc[: half - 1, "temperature_c"] += rng.uniform(12.0, 34.0, size=half)
    df9.loc[: half - 1, "vibration_g"] += rng.uniform(0.50, 1.60, size=half)
    df9.loc[: half - 1, "voltage_v"] -= rng.uniform(1.5, 4.0, size=half)
    rest = n_per_scenario - half
    df9.loc[half:, "temperature_c"] = rng.uniform(21.0, 30.0, size=rest)
    df9.loc[half:, "vibration_g"] = rng.uniform(0.75, 1.40, size=rest)
    df9.loc[half:, "voltage_v"] = rng.uniform(16.6, 17.5, size=rest)
    df9["label"] = 1
    df9["scenario"] = "9_combined_anomalies"
    parts.append(df9)

    df = pd.concat(parts, ignore_index=True)
    df["data_source"] = DATA_SOURCE_LABEL
    return df


def main() -> None:
    print("=" * 72)
    print("Experiment 4: Independent Generalization Test for v2 (SIMULATED DATA)")
    print("Frozen model: v2_wider_12_2_12 | Frozen threshold: 0.008533")
    print("=" * 72)

    EXP4_DIR.mkdir(parents=True, exist_ok=True)

    # Load frozen v2 artifacts (no retraining, no scaler refit, no threshold tuning)
    v2_dir = MODELS_DIR / "v2"
    model = tf.keras.models.load_model(v2_dir / "v2_wider_12_2_12.keras")
    scaler = SensorScaler.load(v2_dir / "scaler_v2.json")
    threshold = FROZEN_THRESHOLD_MSE

    # Generate independent Experiment 4 dataset
    test_df = generate_exp4_dataset(seed=EXP4_SEED)
    csv_path = EXP4_DIR / "simulated_exp4_test.csv"
    test_df.to_csv(csv_path, index=False)

    # Inference
    x_raw = test_df[FEATURE_COLUMNS].to_numpy(dtype=np.float32)
    x_scaled = scaler.transform(x_raw)
    x_recon = model.predict(x_scaled, verbose=0)
    mse = compute_reconstruction_mse(x_scaled, x_recon)
    y_true = test_df["label"].to_numpy(dtype=int)
    y_pred = (mse > threshold).astype(int)

    test_df["mse"] = mse
    test_df["predicted_label"] = y_pred

    overall = compute_metrics(y_true, y_pred)
    print(f"\nOverall Confusion Matrix: {overall['confusion_matrix']}")
    print(
        f"Overall -> Accuracy: {overall['accuracy']:.4f}, Precision: {overall['precision']:.4f}, "
        f"Recall: {overall['recall']:.4f}, F1: {overall['f1_score']:.4f}, FPR: {overall['false_positive_rate']:.4f}"
    )

    per_scenario: Dict[str, Dict[str, object]] = {}
    print("\nPer-scenario results:")
    for scenario, group in test_df.groupby("scenario", sort=True):
        idx = group.index.to_numpy()
        m = compute_metrics(y_true[idx], y_pred[idx])
        m["samples"] = int(len(idx))
        m["mean_mse"] = round(float(np.mean(mse[idx])), 6)
        per_scenario[str(scenario)] = m
        print(f"  - {scenario}: {m}")

    # Missed anomalies & false alarms
    fn_mask = (y_true == 1) & (y_pred == 0)
    fp_mask = (y_true == 0) & (y_pred == 1)
    missed_summary = _summarize_errors(test_df, fn_mask)
    false_alarm_summary = _summarize_errors(test_df, fp_mask)
    print("\nMissed anomalies (FN):", missed_summary)
    print("False alarms (FP):", false_alarm_summary)

    # Compare against previous v1 (Exp 2) and v2 (Exp 3) results
    exp3_report = json.loads((OUTPUTS_DIR / "experiment3_improvement_report.json").read_text(encoding="utf-8"))
    comp_prev = exp3_report["comparison_vs_baseline"]

    comparison = {
        "v1_baseline_exp2_unseen": comp_prev["baseline_on_unseen_test"],
        "v2_exp3_unseen": comp_prev["v2_on_unseen_test"],
        "v2_exp4_independent": {
            "accuracy": overall["accuracy"],
            "precision": overall["precision"],
            "recall": overall["recall"],
            "f1_score": overall["f1_score"],
            "false_positive_rate": overall["false_positive_rate"],
        },
    }

    # Plot 1: MSE boxplot across all 9 scenarios
    fig, ax = plt.subplots(figsize=(12, 5))
    scenarios_sorted = sorted(test_df["scenario"].unique())
    data_to_plot = [mse[test_df["scenario"].to_numpy() == s] for s in scenarios_sorted]
    ax.boxplot(data_to_plot, tick_labels=scenarios_sorted, showfliers=True)
    ax.axhline(threshold, color="red", linestyle="--", linewidth=1.5, label=f"Frozen Threshold = {threshold:.6f}")
    ax.set_yscale("log")
    ax.set_ylabel("Reconstruction Error (MSE, log scale)")
    ax.set_title("Experiment 4: Independent v2 Evaluation (SIMULATED DATA)")
    ax.tick_params(axis="x", rotation=28)
    ax.legend()
    ax.grid(True, which="both", linestyle=":", alpha=0.5)
    fig.tight_layout()
    mse_plot_path = EXP4_DIR / "experiment4_mse_by_scenario.png"
    fig.savefig(mse_plot_path, dpi=150)
    plt.close(fig)

    # Plot 2: Comparison across v1 (Exp 2), v2 (Exp 3), and v2 (Exp 4)
    fig2, ax2 = plt.subplots(figsize=(9, 4.8))
    m_names = ["Precision", "Recall", "F1 Score", "FPR"]
    v1_vals = [
        comp_prev["baseline_on_unseen_test"]["precision"],
        comp_prev["baseline_on_unseen_test"]["recall"],
        comp_prev["baseline_on_unseen_test"]["f1_score"],
        comp_prev["baseline_on_unseen_test"]["false_positive_rate"],
    ]
    v2_e3_vals = [
        comp_prev["v2_on_unseen_test"]["precision"],
        comp_prev["v2_on_unseen_test"]["recall"],
        comp_prev["v2_on_unseen_test"]["f1_score"],
        comp_prev["v2_on_unseen_test"]["false_positive_rate"],
    ]
    v2_e4_vals = [
        overall["precision"],
        overall["recall"],
        overall["f1_score"],
        overall["false_positive_rate"],
    ]
    x = np.arange(len(m_names))
    w = 0.25
    ax2.bar(x - w, v1_vals, w, label="v1 Baseline (Exp 2)")
    ax2.bar(x, v2_e3_vals, w, label="v2 (Exp 3)")
    ax2.bar(x + w, v2_e4_vals, w, label="v2 Independent (Exp 4)")
    ax2.set_xticks(x)
    ax2.set_xticklabels(m_names)
    ax2.set_ylim(0, 1.08)
    ax2.set_ylabel("Score")
    ax2.set_title("v1 vs v2 (Exp 3) vs v2 Independent (Exp 4) - SIMULATED DATA")
    ax2.legend()
    ax2.grid(axis="y", linestyle=":", alpha=0.5)
    fig2.tight_layout()
    comp_plot_path = EXP4_DIR / "experiment4_comparison.png"
    fig2.savefig(comp_plot_path, dpi=150)
    plt.close(fig2)

    report = {
        "experiment": "Experiment 4 - Independent Generalization Test for v2",
        "data_notice": "All data is SYNTHETIC / SIMULATED. Synthetic results are NOT real-world validation.",
        "seed": EXP4_SEED,
        "frozen_model": str(v2_dir / "v2_wider_12_2_12.keras"),
        "frozen_scaler": str(v2_dir / "scaler_v2.json"),
        "frozen_threshold_mse": threshold,
        "overall_metrics": overall,
        "per_scenario_results": per_scenario,
        "error_analysis": {
            "missed_anomalies_false_negatives": missed_summary,
            "false_alarms_false_positives": false_alarm_summary,
        },
        "comparison_vs_previous": comparison,
        "artifacts": {
            "dataset_csv": str(csv_path),
            "mse_plot_png": str(mse_plot_path),
            "comparison_plot_png": str(comp_plot_path),
        },
    }
    report_path = EXP4_DIR / "experiment4_report.json"
    report_path.write_text(json.dumps(report, indent=2), encoding="utf-8")
    print(f"\nSaved Experiment 4 report to: {report_path}")


if __name__ == "__main__":
    main()
