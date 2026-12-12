"""
Experiment 2: Unseen Data Generalization Test

Evaluates the ALREADY TRAINED autoencoder, scaler, and threshold on a completely
new simulated test dataset generated with a different random seed and 8 unseen
scenarios. Does NOT retrain the model, refit the scaler, or adjust the threshold.

IMPORTANT NOTICE:
All data generated here is SYNTHETIC / SIMULATED, not real measurements.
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

from src.config import DATA_DIR, FEATURE_COLUMNS, MODELS_DIR, OUTPUTS_DIR
from src.data_generator import DATA_SOURCE_LABEL
from src.model import SensorScaler, compute_reconstruction_mse

EXPERIMENT2_SEED: int = 2026
SAMPLES_PER_SCENARIO: int = 250


def _normal_manifold(
    rng: np.random.Generator,
    n_samples: int,
    load_low: float = 0.15,
    load_high: float = 0.85,
    noise_scale: float = 1.0,
) -> pd.DataFrame:
    """Generate normal coupled sensor readings on the physical load manifold."""
    load = rng.uniform(load_low, load_high, size=n_samples)
    temp = 31.0 + 26.0 * load + rng.normal(0.0, 1.2 * noise_scale, size=n_samples)
    vib = 0.10 + 0.55 * load + rng.normal(0.0, 0.035 * noise_scale, size=n_samples)
    vib = np.clip(vib, 0.02, None)
    volt = 16.45 - 1.75 * load + rng.normal(0.0, 0.08 * noise_scale, size=n_samples)
    return pd.DataFrame(
        {
            "temperature_c": temp,
            "vibration_g": vib,
            "voltage_v": volt,
        }
    )


def generate_unseen_test_dataset(
    seed: int = EXPERIMENT2_SEED, n_per_scenario: int = SAMPLES_PER_SCENARIO
) -> pd.DataFrame:
    """Generate 8 unseen test scenarios using a completely new random seed."""
    rng = np.random.default_rng(seed)
    parts: List[pd.DataFrame] = []

    # 1. Unseen normal combinations (wider load range near boundaries [0.10, 0.90])
    df1 = _normal_manifold(rng, n_per_scenario, load_low=0.10, load_high=0.90, noise_scale=1.0)
    df1["label"] = 0
    df1["scenario"] = "1_unseen_normal_combinations"
    parts.append(df1)

    # 2. Gradual temperature increase (ramp from +2°C to +30°C)
    df2 = _normal_manifold(rng, n_per_scenario)
    df2["temperature_c"] += np.linspace(2.0, 30.0, n_per_scenario)
    df2["label"] = 1
    df2["scenario"] = "2_gradual_temp_increase"
    parts.append(df2)

    # 3. Short vibration spikes (impulses ranging from mild +0.18g to strong +1.5g)
    df3 = _normal_manifold(rng, n_per_scenario)
    df3["vibration_g"] += rng.uniform(0.18, 1.50, size=n_per_scenario)
    df3["label"] = 1
    df3["scenario"] = "3_short_vibration_spikes"
    parts.append(df3)

    # 4. Sustained high vibration (+0.60g to +1.90g)
    df4 = _normal_manifold(rng, n_per_scenario)
    df4["vibration_g"] += rng.uniform(0.60, 1.90, size=n_per_scenario)
    df4["label"] = 1
    df4["scenario"] = "4_sustained_high_vibration"
    parts.append(df4)

    # 5. Gradual voltage decline (ramp from -0.25V down to -3.8V)
    df5 = _normal_manifold(rng, n_per_scenario)
    df5["voltage_v"] -= np.linspace(0.25, 3.80, n_per_scenario)
    df5["label"] = 1
    df5["scenario"] = "5_gradual_voltage_decline"
    parts.append(df5)

    # 6. Sudden voltage drops (-2.0V to -4.8V)
    df6 = _normal_manifold(rng, n_per_scenario)
    df6["voltage_v"] -= rng.uniform(2.0, 4.8, size=n_per_scenario)
    df6["label"] = 1
    df6["scenario"] = "6_sudden_voltage_drops"
    parts.append(df6)

    # 7. Combined anomalies (multi-sensor deviations + unusual cross-sensor combinations)
    df7 = _normal_manifold(rng, n_per_scenario)
    half = n_per_scenario // 2
    df7.loc[: half - 1, "temperature_c"] += rng.uniform(12.0, 32.0, size=half)
    df7.loc[: half - 1, "vibration_g"] += rng.uniform(0.50, 1.50, size=half)
    df7.loc[: half - 1, "voltage_v"] -= rng.uniform(1.5, 3.8, size=half)
    rest = n_per_scenario - half
    df7.loc[half:, "temperature_c"] = rng.uniform(23.0, 31.0, size=rest)
    df7.loc[half:, "vibration_g"] = rng.uniform(0.70, 1.35, size=rest)
    df7.loc[half:, "voltage_v"] = rng.uniform(16.5, 17.4, size=rest)
    df7["label"] = 1
    df7["scenario"] = "7_combined_anomalies"
    parts.append(df7)

    # 8. Normal sensor fluctuations (1.4x sensor noise along normal manifold; should NOT alert)
    df8 = _normal_manifold(rng, n_per_scenario, load_low=0.15, load_high=0.85, noise_scale=1.4)
    df8["label"] = 0
    df8["scenario"] = "8_normal_fluctuations"
    parts.append(df8)

    test_df = pd.concat(parts, ignore_index=True)
    test_df["data_source"] = DATA_SOURCE_LABEL
    return test_df


def compute_metrics(y_true: np.ndarray, y_pred: np.ndarray) -> Dict[str, object]:
    """Compute confusion matrix, accuracy, precision, recall, F1 score, and FPR."""
    tp = int(np.sum((y_true == 1) & (y_pred == 1)))
    tn = int(np.sum((y_true == 0) & (y_pred == 0)))
    fp = int(np.sum((y_true == 0) & (y_pred == 1)))
    fn = int(np.sum((y_true == 1) & (y_pred == 0)))

    total = len(y_true)
    accuracy = (tp + tn) / total if total > 0 else 0.0
    precision = tp / (tp + fp) if (tp + fp) > 0 else 0.0
    recall = tp / (tp + fn) if (tp + fn) > 0 else 0.0
    f1 = (2 * precision * recall / (precision + recall)) if (precision + recall) > 0 else 0.0
    fpr = fp / (fp + tn) if (fp + tn) > 0 else 0.0

    return {
        "confusion_matrix": {"tp": tp, "fp": fp, "tn": tn, "fn": fn},
        "accuracy": round(accuracy, 4),
        "precision": round(precision, 4),
        "recall": round(recall, 4),
        "f1_score": round(f1, 4),
        "false_positive_rate": round(fpr, 4),
    }


def _summarize_errors(df: pd.DataFrame, mask: np.ndarray) -> Dict[str, object]:
    """Summarize sensor ranges and MSE for misclassified samples."""
    sub = df.loc[mask]
    if sub.empty:
        return {"count": 0}
    return {
        "count": int(len(sub)),
        "scenarios": sub["scenario"].value_counts().to_dict(),
        "mse_min": round(float(sub["mse"].min()), 6),
        "mse_max": round(float(sub["mse"].max()), 6),
        "temperature_c_range": [round(float(sub["temperature_c"].min()), 2), round(float(sub["temperature_c"].max()), 2)],
        "vibration_g_range": [round(float(sub["vibration_g"].min()), 3), round(float(sub["vibration_g"].max()), 3)],
        "voltage_v_range": [round(float(sub["voltage_v"].min()), 2), round(float(sub["voltage_v"].max()), 2)],
    }


def main() -> None:
    print("=" * 72)
    print("Experiment 2: Unseen Data Generalization Test (SIMULATED DATA)")
    print("Using existing model, scaler, and threshold WITHOUT modification.")
    print("=" * 72)

    # Load frozen artifacts (do NOT retrain, refit, or recalibrate)
    model = tf.keras.models.load_model(MODELS_DIR / "autoencoder.keras")
    scaler = SensorScaler.load(MODELS_DIR / "scaler.json")
    threshold_data = json.loads((MODELS_DIR / "threshold.json").read_text(encoding="utf-8"))
    threshold = float(threshold_data["threshold_mse"])

    # Generate unseen dataset
    test_df = generate_unseen_test_dataset(seed=EXPERIMENT2_SEED)
    csv_path = DATA_DIR / "simulated_exp2_unseen_test.csv"
    test_df.to_csv(csv_path, index=False)

    # Run inference using frozen scaler and model
    x_raw = test_df[FEATURE_COLUMNS].to_numpy(dtype=np.float32)
    x_scaled = scaler.transform(x_raw)
    x_recon = model.predict(x_scaled, verbose=0)
    mse = compute_reconstruction_mse(x_scaled, x_recon)
    y_true = test_df["label"].to_numpy(dtype=int)
    y_pred = (mse > threshold).astype(int)

    test_df["mse"] = mse
    test_df["predicted_label"] = y_pred

    overall = compute_metrics(y_true, y_pred)
    print(f"\nThreshold (fixed): {threshold:.6f}")
    print(f"Overall Confusion Matrix: {overall['confusion_matrix']}")
    print(
        f"Overall -> Accuracy: {overall['accuracy']:.4f}, Precision: {overall['precision']:.4f}, "
        f"Recall: {overall['recall']:.4f}, F1: {overall['f1_score']:.4f}, FPR: {overall['false_positive_rate']:.4f}"
    )

    # Per-scenario breakdown
    per_scenario: Dict[str, Dict[str, object]] = {}
    print("\nPer-scenario results:")
    for scenario, group in test_df.groupby("scenario", sort=True):
        idx = group.index.to_numpy()
        s_true = y_true[idx]
        s_pred = y_pred[idx]
        s_mse = mse[idx]
        metrics = compute_metrics(s_true, s_pred)
        metrics["samples"] = int(len(idx))
        metrics["mean_mse"] = round(float(np.mean(s_mse)), 6)
        per_scenario[str(scenario)] = metrics
        print(f"  - {scenario}: {metrics}")

    # Error analysis: missed anomalies (FN) and false alarms (FP)
    fn_mask = (y_true == 1) & (y_pred == 0)
    fp_mask = (y_true == 0) & (y_pred == 1)
    missed_summary = _summarize_errors(test_df, fn_mask)
    false_alarm_summary = _summarize_errors(test_df, fp_mask)

    print("\nMissed anomalies (False Negatives):", missed_summary)
    print("Incorrectly flagged normal readings (False Positives):", false_alarm_summary)

    # Compare with Experiment 1 baseline report
    orig_report = json.loads((OUTPUTS_DIR / "evaluation_report.json").read_text(encoding="utf-8"))
    orig_overall = orig_report["overall_metrics"]
    orig_prec = orig_overall["precision"]
    orig_rec = orig_overall["recall"]
    orig_f1 = round(2 * orig_prec * orig_rec / (orig_prec + orig_rec), 4) if (orig_prec + orig_rec) > 0 else 0.0

    comparison = {
        "experiment_1_baseline": {
            "accuracy": orig_overall["accuracy"],
            "precision": orig_prec,
            "recall": orig_rec,
            "f1_score": orig_f1,
            "false_positive_rate": orig_overall["false_positive_rate"],
        },
        "experiment_2_unseen": {
            "accuracy": overall["accuracy"],
            "precision": overall["precision"],
            "recall": overall["recall"],
            "f1_score": overall["f1_score"],
            "false_positive_rate": overall["false_positive_rate"],
        },
        "delta_exp2_minus_exp1": {
            "accuracy": round(overall["accuracy"] - orig_overall["accuracy"], 4),
            "precision": round(overall["precision"] - orig_prec, 4),
            "recall": round(overall["recall"] - orig_rec, 4),
            "f1_score": round(overall["f1_score"] - orig_f1, 4),
            "false_positive_rate": round(overall["false_positive_rate"] - orig_overall["false_positive_rate"], 4),
        },
    }
    print("\nComparison vs Experiment 1:", json.dumps(comparison, indent=2))

    # Plot MSE across the 8 scenarios
    fig, ax = plt.subplots(figsize=(11, 5))
    scenarios_sorted = sorted(test_df["scenario"].unique())
    data_to_plot = [mse[test_df["scenario"].to_numpy() == s] for s in scenarios_sorted]
    ax.boxplot(data_to_plot, tick_labels=scenarios_sorted, showfliers=True)
    ax.axhline(threshold, color="red", linestyle="--", linewidth=1.5, label=f"Fixed Threshold = {threshold:.5f}")
    ax.set_yscale("log")
    ax.set_ylabel("Reconstruction Error (MSE, log scale)")
    ax.set_title("Experiment 2: Unseen Scenarios Anomaly Score (SIMULATED DATA)")
    ax.tick_params(axis="x", rotation=25)
    ax.legend()
    ax.grid(True, which="both", linestyle=":", alpha=0.5)
    fig.tight_layout()
    plot_path = OUTPUTS_DIR / "experiment2_reconstruction_errors.png"
    fig.savefig(plot_path, dpi=150)
    plt.close(fig)

    # Save separate Experiment 2 report
    report = {
        "experiment": "Experiment 2 - Unseen Data Generalization Test",
        "data_notice": "All data is SYNTHETIC / SIMULATED, not real measurements.",
        "seed": EXPERIMENT2_SEED,
        "frozen_model_used": str(MODELS_DIR / "autoencoder.keras"),
        "frozen_scaler_used": str(MODELS_DIR / "scaler.json"),
        "fixed_threshold_mse": threshold,
        "overall_metrics": overall,
        "per_scenario_results": per_scenario,
        "error_analysis": {
            "missed_anomalies_false_negatives": missed_summary,
            "flagged_normal_false_positives": false_alarm_summary,
        },
        "comparison_with_original_test": comparison,
        "artifacts": {
            "dataset_csv": str(csv_path),
            "plot_png": str(plot_path),
        },
    }
    report_path = OUTPUTS_DIR / "experiment2_generalization_report.json"
    report_path.write_text(json.dumps(report, indent=2), encoding="utf-8")
    print(f"\nSaved Experiment 2 report to: {report_path}")


if __name__ == "__main__":
    main()
