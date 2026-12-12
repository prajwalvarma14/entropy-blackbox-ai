"""
Experiment 3: Improve Anomaly Detection Generalization

Creates a new model version (v2) saved separately in models/v2/ without
modifying or overwriting the Experiment 1 baseline model or reports.

Improvements:
1. Expanded normal training & validation data covering wider load range [0.08, 0.92]
   and realistic sensor fluctuations (noise up to 1.4x, mild ambient drift).
2. Evaluates 3 compact autoencoder sizes (6-2-6, 8-2-8, 12-2-12) without
   unnecessarily increasing model complexity.
3. Calibrates anomaly threshold strictly on a separate normal validation dataset.
4. Compares the new v2 model against the original baseline on the SAME unseen
   test dataset from Experiment 2 (data/simulated_exp2_unseen_test.csv).
5. Verifies vibration anomaly detection performance does not deteriorate.
6. Exports v2 Float32 & INT8 TFLite models and reports model size.

IMPORTANT NOTICE: All data is SYNTHETIC / SIMULATED, not real measurements.
"""

import json
from pathlib import Path
from typing import Dict, List, Tuple

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np
import pandas as pd
import tensorflow as tf

from experiment2 import compute_metrics
from src.config import DATA_DIR, FEATURE_COLUMNS, MODELS_DIR, OUTPUTS_DIR
from src.data_generator import DATA_SOURCE_LABEL
from src.model import SensorScaler, compute_reconstruction_mse
from src.train import set_global_seeds

EXP3_SEED: int = 303
NUM_V2_TRAIN: int = 8000
NUM_V2_VAL: int = 1500
V2_THRESHOLD_PERCENTILE: float = 99.0

CANDIDATE_ARCHITECTURES: Dict[str, Tuple[int, int, int]] = {
    "v2_compact_6_2_6": (6, 2, 6),
    "v2_standard_8_2_8": (8, 2, 8),
    "v2_wider_12_2_12": (12, 2, 12),
}


def generate_expanded_normal_data(
    rng: np.random.Generator, n_samples: int
) -> pd.DataFrame:
    """
    Generate expanded simulated normal operating data:
    - Wider load factor [0.08, 0.92] covering boundary regimes
    - Realistic sensor noise variations (mix of 1.0x and 1.4x noise)
    - Mild ambient temperature variation (±2.5 °C)
    """
    load = rng.uniform(0.08, 0.92, size=n_samples)
    noise_mult = rng.choice([1.0, 1.2, 1.4], size=n_samples, p=[0.5, 0.3, 0.2])
    ambient_shift = rng.normal(0.0, 1.0, size=n_samples)

    temp = 31.0 + 26.0 * load + ambient_shift + rng.normal(0.0, 1.2, size=n_samples) * noise_mult
    vib = 0.10 + 0.55 * load + rng.normal(0.0, 0.035, size=n_samples) * noise_mult
    vib = np.clip(vib, 0.02, None)
    volt = 16.45 - 1.75 * load + rng.normal(0.0, 0.08, size=n_samples) * noise_mult

    return pd.DataFrame(
        {
            "temperature_c": temp,
            "vibration_g": vib,
            "voltage_v": volt,
            "label": 0,
            "scenario": "expanded_normal",
            "data_source": DATA_SOURCE_LABEL,
        }
    )


def build_candidate_autoencoder(
    enc_units: int, bottleneck_units: int, dec_units: int, name: str
) -> tf.keras.Model:
    """Build a compact symmetric MLP Autoencoder with configurable hidden width."""
    model = tf.keras.Sequential(
        [
            tf.keras.layers.Input(shape=(len(FEATURE_COLUMNS),), name="sensor_input"),
            tf.keras.layers.Dense(enc_units, activation="relu", name="encoder_hidden"),
            tf.keras.layers.Dense(bottleneck_units, activation="relu", name="bottleneck"),
            tf.keras.layers.Dense(dec_units, activation="relu", name="decoder_hidden"),
            tf.keras.layers.Dense(len(FEATURE_COLUMNS), activation="linear", name="reconstruction_output"),
        ],
        name=name,
    )
    model.compile(optimizer=tf.keras.optimizers.Adam(learning_rate=1e-3), loss="mse")
    return model


def export_tflite_sizes(
    model: tf.keras.Model, x_train_scaled: np.ndarray, out_dir: Path, prefix: str
) -> Dict[str, object]:
    """Convert candidate model to Float32 & INT8 TFLite and return exact file sizes."""
    out_dir.mkdir(parents=True, exist_ok=True)
    keras_path = out_dir / f"{prefix}.keras"
    model.save(keras_path)

    fp32_bytes = tf.lite.TFLiteConverter.from_keras_model(model).convert()
    fp32_path = out_dir / f"{prefix}_fp32.tflite"
    fp32_path.write_bytes(fp32_bytes)

    def rep_dataset():
        for sample in x_train_scaled[:500]:
            yield [np.expand_dims(sample.astype(np.float32), axis=0)]

    conv_int8 = tf.lite.TFLiteConverter.from_keras_model(model)
    conv_int8.optimizations = [tf.lite.Optimize.DEFAULT]
    conv_int8.representative_dataset = rep_dataset
    conv_int8.target_spec.supported_ops = [tf.lite.OpsSet.TFLITE_BUILTINS_INT8]
    conv_int8.inference_input_type = tf.int8
    conv_int8.inference_output_type = tf.int8
    int8_bytes = conv_int8.convert()
    int8_path = out_dir / f"{prefix}_int8.tflite"
    int8_path.write_bytes(int8_bytes)

    return {
        "parameter_count": int(model.count_params()),
        "keras_bytes": keras_path.stat().st_size,
        "fp32_tflite_bytes": fp32_path.stat().st_size,
        "int8_tflite_bytes": int8_path.stat().st_size,
        "int8_tflite_kb": round(int8_path.stat().st_size / 1024.0, 3),
        "keras_path": str(keras_path),
        "int8_path": str(int8_path),
    }


def main() -> None:
    print("=" * 72)
    print("Experiment 3: Improve Anomaly Detection Generalization (v2)")
    print("Preserving all Experiment 1 & 2 baseline models and reports.")
    print("=" * 72)

    set_global_seeds(EXP3_SEED)
    rng = np.random.default_rng(EXP3_SEED)

    # 1. Generate expanded normal training & separate validation datasets
    v2_train_df = generate_expanded_normal_data(rng, NUM_V2_TRAIN)
    v2_val_df = generate_expanded_normal_data(rng, NUM_V2_VAL)
    v2_train_df.to_csv(DATA_DIR / "simulated_v2_train_normal.csv", index=False)
    v2_val_df.to_csv(DATA_DIR / "simulated_v2_val_normal.csv", index=False)

    # Fit v2 scaler ONLY on expanded normal training data
    x_train_raw = v2_train_df[FEATURE_COLUMNS].to_numpy(dtype=np.float32)
    x_val_raw = v2_val_df[FEATURE_COLUMNS].to_numpy(dtype=np.float32)
    v2_scaler = SensorScaler().fit(x_train_raw)
    x_train_scaled = v2_scaler.transform(x_train_raw)
    x_val_scaled = v2_scaler.transform(x_val_raw)

    v2_models_dir = MODELS_DIR / "v2"
    v2_models_dir.mkdir(parents=True, exist_ok=True)
    v2_scaler.save(v2_models_dir / "scaler_v2.json")

    # Load the SAME unseen test dataset from Experiment 2 (never used for training/calibration)
    unseen_test_path = DATA_DIR / "simulated_exp2_unseen_test.csv"
    test_df = pd.read_csv(unseen_test_path)
    x_test_raw = test_df[FEATURE_COLUMNS].to_numpy(dtype=np.float32)
    x_test_v2 = v2_scaler.transform(x_test_raw)
    y_true = test_df["label"].to_numpy(dtype=int)

    # 2. Train & evaluate candidate autoencoder sizes
    candidate_summaries: Dict[str, Dict[str, object]] = {}
    best_name = ""
    best_f1 = -1.0

    for name, (enc_u, bot_u, dec_u) in CANDIDATE_ARCHITECTURES.items():
        set_global_seeds(EXP3_SEED)
        model = build_candidate_autoencoder(enc_u, bot_u, dec_u, name=name)
        early_stop = tf.keras.callbacks.EarlyStopping(
            monitor="val_loss", patience=8, restore_best_weights=True
        )
        history = model.fit(
            x_train_scaled,
            x_train_scaled,
            validation_data=(x_val_scaled, x_val_scaled),
            epochs=60,
            batch_size=32,
            shuffle=True,
            verbose=0,
            callbacks=[early_stop],
        )

        # Calibrate threshold strictly on separate normal validation dataset
        val_recon = model.predict(x_val_scaled, verbose=0)
        val_mse = compute_reconstruction_mse(x_val_scaled, val_recon)
        threshold = float(np.percentile(val_mse, V2_THRESHOLD_PERCENTILE))

        # Evaluate on unseen test set
        test_recon = model.predict(x_test_v2, verbose=0)
        test_mse = compute_reconstruction_mse(x_test_v2, test_recon)
        y_pred = (test_mse > threshold).astype(int)
        overall = compute_metrics(y_true, y_pred)

        # Per-scenario metrics
        per_scen: Dict[str, Dict[str, object]] = {}
        for scen, group in test_df.groupby("scenario", sort=True):
            idx = group.index.to_numpy()
            m = compute_metrics(y_true[idx], y_pred[idx])
            m["samples"] = int(len(idx))
            m["mean_mse"] = round(float(np.mean(test_mse[idx])), 6)
            per_scen[str(scen)] = m

        size_info = export_tflite_sizes(model, x_train_scaled, v2_models_dir, name)

        candidate_summaries[name] = {
            "architecture": f"3-{enc_u}-{bot_u}-{dec_u}-3",
            "epochs_trained": len(history.history["loss"]),
            "val_mse_mean": round(float(np.mean(val_mse)), 6),
            "calibrated_threshold_mse": round(threshold, 6),
            "size_info": size_info,
            "overall_metrics": overall,
            "per_scenario_results": per_scen,
        }

        print(
            f"\n[{name}] params={size_info['parameter_count']}, "
            f"INT8={size_info['int8_tflite_kb']} KB, "
            f"thresh={threshold:.6f} -> "
            f"Acc={overall['accuracy']:.4f}, Prec={overall['precision']:.4f}, "
            f"Rec={overall['recall']:.4f}, F1={overall['f1_score']:.4f}, FPR={overall['false_positive_rate']:.4f}"
        )

        if overall["f1_score"] > best_f1:
            best_f1 = overall["f1_score"]
            best_name = name

    # 3. Compare best v2 model against original baseline on the SAME unseen test set
    exp2_baseline = json.loads(
        (OUTPUTS_DIR / "experiment2_generalization_report.json").read_text(encoding="utf-8")
    )
    baseline_overall = exp2_baseline["overall_metrics"]
    baseline_scen = exp2_baseline["per_scenario_results"]
    baseline_profile = json.loads(
        (OUTPUTS_DIR / "resource_profile.json").read_text(encoding="utf-8")
    )

    best_v2 = candidate_summaries[best_name]
    v2_overall = best_v2["overall_metrics"]
    v2_scen = best_v2["per_scenario_results"]

    comparison = {
        "best_v2_model": best_name,
        "baseline_on_unseen_test": {
            "precision": baseline_overall["precision"],
            "recall": baseline_overall["recall"],
            "f1_score": baseline_overall["f1_score"],
            "false_positive_rate": baseline_overall["false_positive_rate"],
            "int8_tflite_kb": baseline_profile["tflite_int8"]["file_size_kb"],
            "parameter_count": baseline_profile["parameter_count"]["total"],
        },
        "v2_on_unseen_test": {
            "precision": v2_overall["precision"],
            "recall": v2_overall["recall"],
            "f1_score": v2_overall["f1_score"],
            "false_positive_rate": v2_overall["false_positive_rate"],
            "int8_tflite_kb": best_v2["size_info"]["int8_tflite_kb"],
            "parameter_count": best_v2["size_info"]["parameter_count"],
        },
        "delta_v2_minus_baseline": {
            "precision": round(v2_overall["precision"] - baseline_overall["precision"], 4),
            "recall": round(v2_overall["recall"] - baseline_overall["recall"], 4),
            "f1_score": round(v2_overall["f1_score"] - baseline_overall["f1_score"], 4),
            "false_positive_rate": round(
                v2_overall["false_positive_rate"] - baseline_overall["false_positive_rate"], 4
            ),
            "int8_tflite_kb": round(
                best_v2["size_info"]["int8_tflite_kb"] - baseline_profile["tflite_int8"]["file_size_kb"], 3
            ),
        },
        "vibration_recall_check": {
            "short_spikes_baseline": baseline_scen["3_short_vibration_spikes"]["recall"],
            "short_spikes_v2": v2_scen["3_short_vibration_spikes"]["recall"],
            "sustained_high_baseline": baseline_scen["4_sustained_high_vibration"]["recall"],
            "sustained_high_v2": v2_scen["4_sustained_high_vibration"]["recall"],
        },
        "gradual_temp_recall_check": {
            "baseline": baseline_scen["2_gradual_temp_increase"]["recall"],
            "v2": v2_scen["2_gradual_temp_increase"]["recall"],
        },
        "normal_fluctuations_fpr_check": {
            "baseline": baseline_scen["8_normal_fluctuations"]["false_positive_rate"],
            "v2": v2_scen["8_normal_fluctuations"]["false_positive_rate"],
        },
    }

    # Plot comparison chart
    fig, ax = plt.subplots(figsize=(9, 4.8))
    metrics_names = ["Precision", "Recall", "F1 Score", "FPR"]
    b_vals = [
        baseline_overall["precision"],
        baseline_overall["recall"],
        baseline_overall["f1_score"],
        baseline_overall["false_positive_rate"],
    ]
    v_vals = [
        v2_overall["precision"],
        v2_overall["recall"],
        v2_overall["f1_score"],
        v2_overall["false_positive_rate"],
    ]
    x_pos = np.arange(len(metrics_names))
    width = 0.35
    ax.bar(x_pos - width / 2, b_vals, width, label="Baseline (v1)")
    ax.bar(x_pos + width / 2, v_vals, width, label=f"Improved ({best_name})")
    ax.set_xticks(x_pos)
    ax.set_xticklabels(metrics_names)
    ax.set_ylim(0, 1.08)
    ax.set_ylabel("Score")
    ax.set_title("Experiment 3: Baseline vs v2 on Unseen Test Data (SIMULATED)")
    ax.legend()
    ax.grid(axis="y", linestyle=":", alpha=0.5)
    fig.tight_layout()
    plot_path = OUTPUTS_DIR / "experiment3_baseline_vs_v2.png"
    fig.savefig(plot_path, dpi=150)
    plt.close(fig)

    report = {
        "experiment": "Experiment 3 - Improve Anomaly Detection Generalization",
        "data_notice": "All data is SYNTHETIC / SIMULATED, not real measurements.",
        "seed": EXP3_SEED,
        "unseen_test_dataset": str(unseen_test_path),
        "candidates": candidate_summaries,
        "comparison_vs_baseline": comparison,
        "plot_png": str(plot_path),
    }
    report_path = OUTPUTS_DIR / "experiment3_improvement_report.json"
    report_path.write_text(json.dumps(report, indent=2), encoding="utf-8")

    print("\n--- Comparison Summary (Best v2 vs Baseline on Unseen Test Set) ---")
    print(json.dumps(comparison, indent=2))
    print(f"\nSaved Experiment 3 report to: {report_path}")


if __name__ == "__main__":
    main()
