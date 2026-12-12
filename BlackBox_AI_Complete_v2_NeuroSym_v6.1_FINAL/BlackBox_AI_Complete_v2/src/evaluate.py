"""
5-Feature Car ECU TinyML Model Evaluation.

Improvements over v1:
- 5-feature support (temperature, vibration, accel_mag, voltage, current)
- 7 anomaly scenarios
- F1 score and AUC-ROC per scenario
- Per-feature error analysis: which sensor drives each anomaly type
- Richer diagnostic plots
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

from src.config import ANOMALY_SCENARIOS, FEATURE_COLUMNS, FEATURE_UNITS, OUTPUTS_DIR
from src.model import (
    SensorScaler,
    compute_per_feature_squared_error,
    compute_reconstruction_mse,
    get_primary_error_feature,
)


def _compute_binary_metrics(y_true: np.ndarray, y_pred: np.ndarray) -> Dict:
    """Compute Accuracy, Precision, Recall, F1, and False-Positive Rate."""
    tp = int(np.sum((y_true == 1) & (y_pred == 1)))
    tn = int(np.sum((y_true == 0) & (y_pred == 0)))
    fp = int(np.sum((y_true == 0) & (y_pred == 1)))
    fn = int(np.sum((y_true == 1) & (y_pred == 0)))

    total     = len(y_true)
    accuracy  = (tp + tn) / total if total > 0 else 0.0
    precision = tp / (tp + fp)    if (tp + fp) > 0 else 0.0
    recall    = tp / (tp + fn)    if (tp + fn) > 0 else 0.0
    f1        = (2 * precision * recall) / (precision + recall) if (precision + recall) > 0 else 0.0
    fpr       = fp / (fp + tn)    if (fp + tn) > 0 else 0.0

    return {
        "accuracy":           round(accuracy,  4),
        "precision":          round(precision, 4),
        "recall":             round(recall,    4),
        "f1_score":           round(f1,        4),
        "false_positive_rate": round(fpr,      4),
        "tp": tp, "tn": tn, "fp": fp, "fn": fn,
    }


def _compute_auc_roc(y_true: np.ndarray, scores: np.ndarray) -> float:
    """Compute AUC-ROC via trapezoidal rule without sklearn dependency."""
    thresholds = np.unique(scores)[::-1]
    tprs, fprs = [0.0], [0.0]
    pos = int(np.sum(y_true == 1))
    neg = int(np.sum(y_true == 0))
    if pos == 0 or neg == 0:
        return float("nan")
    for thr in thresholds:
        pred = (scores >= thr).astype(int)
        tp = int(np.sum((y_true == 1) & (pred == 1)))
        fp = int(np.sum((y_true == 0) & (pred == 1)))
        tprs.append(tp / pos)
        fprs.append(fp / neg)
    tprs.append(1.0)
    fprs.append(1.0)
    trapz_fn = getattr(np, "trapezoid", None) or getattr(np, "trapz")
    return float(trapz_fn(tprs, fprs))


def evaluate_model(
    model:      tf.keras.Model,
    scaler:     SensorScaler,
    threshold:  float,
    test_df:    pd.DataFrame,
    outputs_dir: Path = OUTPUTS_DIR,
) -> Dict:
    """
    Evaluate the autoencoder on the 5-feature test set.
    Generates metrics JSON + diagnostic plots.
    """
    outputs_dir.mkdir(parents=True, exist_ok=True)

    x_test_raw = test_df[FEATURE_COLUMNS].to_numpy(dtype=np.float32)
    x_test     = scaler.transform(x_test_raw)
    y_true     = test_df["label"].to_numpy(dtype=int)

    x_recon        = model.predict(x_test, verbose=0)
    mse_scores     = compute_reconstruction_mse(x_test, x_recon)
    per_feat_sq    = compute_per_feature_squared_error(x_test, x_recon)
    primary_feat   = get_primary_error_feature(per_feat_sq)
    y_pred         = (mse_scores > threshold).astype(int)
    auc            = _compute_auc_roc(y_true, mse_scores)

    overall_metrics = _compute_binary_metrics(y_true, y_pred)
    overall_metrics["auc_roc"] = round(auc, 4)

    # Per-scenario breakdown
    scenario_results: Dict = {}
    for scenario, group in test_df.groupby("scenario"):
        idx        = group.index.to_numpy()
        s_true     = y_true[idx]
        s_pred     = y_pred[idx]
        s_mse      = mse_scores[idx]
        s_pf       = per_feat_sq[idx]
        s_primary  = primary_feat[idx]

        result: Dict = {
            "samples":  int(len(idx)),
            "mean_mse": round(float(np.mean(s_mse)), 6),
            "max_mse":  round(float(np.max(s_mse)),  6),
        }

        if scenario == "normal":
            fp = int(np.sum(s_pred == 1))
            tn = int(np.sum(s_pred == 0))
            result.update({
                "false_positive_rate": round(fp / len(idx), 4),
                "tn": tn, "fp": fp,
            })
        else:
            tp = int(np.sum(s_pred == 1))
            fn = int(np.sum(s_pred == 0))
            s_auc = _compute_auc_roc(s_true, s_mse)
            result.update({
                "detection_rate_recall": round(tp / len(idx), 4),
                "f1_score": round(
                    _compute_binary_metrics(s_true, s_pred)["f1_score"], 4
                ),
                "auc_roc": round(s_auc, 4),
                "tp": tp, "fn": fn,
            })
            # Which feature drives this anomaly type?
            primary_counts = {
                f"primary_{FEATURE_COLUMNS[i]}": int(np.sum(s_primary == i))
                for i in range(len(FEATURE_COLUMNS))
            }
            result["primary_error_feature_counts"] = primary_counts

            # Per-feature mean squared error for this scenario
            result["mean_per_feature_sq_err"] = {
                FEATURE_COLUMNS[i]: round(float(np.mean(s_pf[:, i])), 6)
                for i in range(len(FEATURE_COLUMNS))
            }

        scenario_results[str(scenario)] = result

    # Diagnostic plots
    _plot_mse_distribution(test_df, mse_scores, threshold, outputs_dir)
    _plot_feature_contributions(test_df, per_feat_sq, outputs_dir)
    _plot_roc_curve(y_true, mse_scores, auc, threshold, outputs_dir)
    _plot_sensor_scatter_5feat(test_df, y_pred, outputs_dir)

    report = {
        "data_notice":          "Evaluation on SIMULATED car ECU synthetic data.",
        "features":             FEATURE_COLUMNS,
        "threshold_mse":        threshold,
        "overall_metrics":      overall_metrics,
        "per_scenario_breakdown": scenario_results,
    }
    report_path = outputs_dir / "evaluation_report.json"
    report_path.write_text(json.dumps(report, indent=2), encoding="utf-8")
    return report


def _plot_mse_distribution(
    test_df: pd.DataFrame, mse_scores: np.ndarray, threshold: float, outputs_dir: Path
) -> None:
    scenarios = ["normal"] + ANOMALY_SCENARIOS
    data_to_plot = [
        mse_scores[test_df["scenario"].to_numpy() == s]
        for s in scenarios
    ]
    labels = [s.replace("_", "\n") for s in scenarios]

    fig, ax = plt.subplots(figsize=(12, 5))
    import inspect
    lbl_kw = "tick_labels" if "tick_labels" in inspect.signature(ax.boxplot).parameters else "labels"
    bp = ax.boxplot(data_to_plot, **{lbl_kw: labels}, showfliers=True,
                    patch_artist=True, medianprops={"color": "black", "linewidth": 1.5})

    colors = ["#4CAF50"] + ["#F44336"] * len(ANOMALY_SCENARIOS)
    for patch, color in zip(bp["boxes"], colors):
        patch.set_facecolor(color)
        patch.set_alpha(0.65)

    ax.axhline(threshold, color="navy", linestyle="--", linewidth=1.5,
               label=f"Threshold = {threshold:.5f}")
    ax.set_yscale("log")
    ax.set_ylabel("Reconstruction MSE (log scale)")
    ax.set_title("5-Feature Car ECU — Anomaly Score Distribution by Scenario (Simulated)")
    ax.legend()
    ax.grid(True, which="both", linestyle=":", alpha=0.4)
    fig.tight_layout()
    fig.savefig(outputs_dir / "reconstruction_error_by_scenario.png", dpi=150)
    plt.close(fig)


def _plot_feature_contributions(
    test_df: pd.DataFrame, per_feat_sq: np.ndarray, outputs_dir: Path
) -> None:
    """Bar chart: mean per-feature squared error per anomaly scenario."""
    scenarios = [s for s in ANOMALY_SCENARIOS if s in test_df["scenario"].unique()]
    n_feat    = len(FEATURE_COLUMNS)
    x         = np.arange(len(scenarios))
    width     = 0.14

    fig, ax = plt.subplots(figsize=(13, 5))
    colors = ["#E53935", "#FB8C00", "#43A047", "#1E88E5", "#8E24AA"]

    for fi in range(n_feat):
        means = []
        for sc in scenarios:
            idx = (test_df["scenario"].to_numpy() == sc)
            means.append(float(np.mean(per_feat_sq[idx, fi])))
        offset = (fi - n_feat / 2.0 + 0.5) * width
        bars = ax.bar(x + offset, means, width,
                      label=f"{FEATURE_COLUMNS[fi]} ({FEATURE_UNITS[fi]})",
                      color=colors[fi % len(colors)], alpha=0.80)

    ax.set_xticks(x)
    ax.set_xticklabels([s.replace("_", "\n") for s in scenarios], fontsize=8)
    ax.set_ylabel("Mean Squared Error per Feature")
    ax.set_title("Feature Contribution to Anomaly Score per Scenario (Root-Cause Map)")
    ax.legend(fontsize=8)
    ax.grid(True, axis="y", alpha=0.3)
    fig.tight_layout()
    fig.savefig(outputs_dir / "feature_contributions_by_scenario.png", dpi=150)
    plt.close(fig)


def _plot_roc_curve(
    y_true: np.ndarray, scores: np.ndarray, auc: float, threshold: float, outputs_dir: Path
) -> None:
    thresholds = np.unique(scores)[::-1]
    pos = int(np.sum(y_true == 1))
    neg = int(np.sum(y_true == 0))
    if pos == 0 or neg == 0:
        return

    fprs, tprs = [0.0], [0.0]
    for thr in thresholds:
        pred = (scores >= thr).astype(int)
        tp = int(np.sum((y_true == 1) & (pred == 1)))
        fp = int(np.sum((y_true == 0) & (pred == 1)))
        tprs.append(tp / pos)
        fprs.append(fp / neg)
    fprs.append(1.0)
    tprs.append(1.0)

    # Operating point
    op_pred = (scores >= threshold).astype(int)
    op_tp   = int(np.sum((y_true == 1) & (op_pred == 1)))
    op_fp   = int(np.sum((y_true == 0) & (op_pred == 1)))
    op_tpr  = op_tp / pos if pos > 0 else 0
    op_fpr  = op_fp / neg if neg > 0 else 0

    fig, ax = plt.subplots(figsize=(6, 5))
    ax.plot(fprs, tprs, color="#1E88E5", linewidth=2, label=f"ROC (AUC={auc:.3f})")
    ax.plot([0, 1], [0, 1], "k--", linewidth=1, alpha=0.4, label="Random")
    ax.scatter([op_fpr], [op_tpr], color="red", s=80, zorder=5,
               label=f"Operating point (thr={threshold:.5f})")
    ax.set_xlabel("False Positive Rate")
    ax.set_ylabel("True Positive Rate")
    ax.set_title("ROC Curve — 5-Feature Car ECU Autoencoder")
    ax.legend()
    ax.grid(True, alpha=0.3)
    fig.tight_layout()
    fig.savefig(outputs_dir / "roc_curve.png", dpi=150)
    plt.close(fig)


def _plot_sensor_scatter_5feat(
    test_df: pd.DataFrame, y_pred: np.ndarray, outputs_dir: Path
) -> None:
    """2×2 scatter plot of key feature pairs with predicted anomaly labels."""
    pairs = [
        ("temperature_c", "vibration_g"),
        ("voltage_v",     "current_a"),
        ("temperature_c", "voltage_v"),
        ("accel_mag_g",   "vibration_g"),
    ]
    fig, axes = plt.subplots(2, 2, figsize=(12, 9))
    normal_mask = y_pred == 0
    anom_mask   = y_pred == 1

    for ax, (xf, yf) in zip(axes.flat, pairs):
        ax.scatter(test_df.loc[normal_mask, xf], test_df.loc[normal_mask, yf],
                   s=8, alpha=0.35, label="Normal", c="#1E88E5")
        ax.scatter(test_df.loc[anom_mask, xf],   test_df.loc[anom_mask, yf],
                   s=12, alpha=0.6, label="Anomaly", c="#E53935", marker="x")
        xi = FEATURE_COLUMNS.index(xf)
        yi = FEATURE_COLUMNS.index(yf)
        ax.set_xlabel(f"{xf} ({FEATURE_UNITS[xi]})")
        ax.set_ylabel(f"{yf} ({FEATURE_UNITS[yi]})")
        ax.legend(fontsize=7)
        ax.grid(True, alpha=0.25)

    fig.suptitle("Predicted Anomalies — 5-Feature Sensor Space (Simulated Car ECU)", fontsize=11)
    fig.tight_layout()
    fig.savefig(outputs_dir / "sensor_space_predictions.png", dpi=150)
    plt.close(fig)
