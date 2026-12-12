"""
Training pipeline for the 5-Feature Car ECU TinyML Autoencoder.

Improvements:
- ReduceLROnPlateau scheduler: automatically halves LR when val_loss plateaus
- Tighter EarlyStopping with min_delta (stops on micro-improvements)
- 99.5th percentile threshold (tighter false-positive rate)
- Safety multiplier applied to threshold before saving
- Full training metadata exported to JSON
- scaler_v2.h auto-exported after training
"""

import json
import random
from pathlib import Path
from typing import Dict, Tuple

import numpy as np
import pandas as pd
import tensorflow as tf

from src.config import (
    ANOMALY_SCENARIOS,
    BATCH_SIZE,
    BOTTLENECK_UNITS,
    CLF_BATCH_SIZE,
    CLF_EPOCHS,
    CLF_HIDDEN_1_UNITS,
    CLF_HIDDEN_2_UNITS,
    DECODER_HIDDEN_UNITS,
    ENCODER_HIDDEN_UNITS,
    EPOCHS,
    ES_MIN_DELTA,
    ES_PATIENCE,
    FAULT_CLASS_NAMES,
    FEATURE_COLUMNS,
    LR_FACTOR,
    LR_PATIENCE,
    MODELS_DIR,
    NUM_FAULT_CLASSES,
    RANDOM_SEED,
    THRESHOLD_PERCENTILE,
)
from src.data_generator import _generate_anomaly_scenario, _generate_normal_samples
from src.model import (
    SensorScaler,
    build_autoencoder,
    build_fault_classifier,
    compute_reconstruction_mse,
    compute_sequence_ema_deltas,
    extract_classifier_features,
)


def set_global_seeds(seed: int = RANDOM_SEED) -> None:
    """Fix Python, NumPy, and TensorFlow random seeds for full reproducibility."""
    random.seed(seed)
    np.random.seed(seed)
    tf.random.set_seed(seed)


def train_and_calibrate(
    train_df: pd.DataFrame,
    val_df:   pd.DataFrame,
    models_dir: Path = MODELS_DIR,
    seed: int = RANDOM_SEED,
) -> Tuple[tf.keras.Model, SensorScaler, float, Dict]:
    """
    Train the 5-feature autoencoder on normal car operating data and calibrate
    the anomaly threshold from held-out normal validation reconstruction errors.

    Returns: (model, scaler, threshold, training_metadata_dict)
    """
    set_global_seeds(seed)
    models_dir.mkdir(parents=True, exist_ok=True)

    x_train_raw = train_df[FEATURE_COLUMNS].to_numpy(dtype=np.float32)
    x_val_raw   = val_df[FEATURE_COLUMNS].to_numpy(dtype=np.float32)

    # Fit scaler strictly on training normal data — prevents data leakage
    scaler    = SensorScaler().fit(x_train_raw)
    x_train   = scaler.transform(x_train_raw)
    x_val     = scaler.transform(x_val_raw)

    model = build_autoencoder(num_features=len(FEATURE_COLUMNS))

    # Build Masked Denoising Autoencoder (MAE/DAE) training pairs:
    # 1. Clean normal samples -> clean normal targets
    # 2. Single-feature masked/perturbed views -> clean normal targets (fixes correlated fault spill)
    # 3. Mild Gaussian denoising -> clean normal targets
    rng = np.random.default_rng(seed)
    aug_in  = [x_train]
    aug_out = [x_train]
    n_feat  = x_train.shape[1]
    for feat_idx in range(n_feat):
        xc = x_train.copy()
        # Mix extreme excursions [-1.5, 2.5] with neutral midpoint masking (0.5, used in degraded mode)
        mask_vals = np.where(
            rng.random(len(x_train)) < 0.25,
            0.5,
            rng.uniform(-1.5, 2.5, size=len(x_train)),
        ).astype(np.float32)
        xc[:, feat_idx] = mask_vals
        aug_in.append(xc)
        aug_out.append(x_train)
    aug_in.append(
        x_train + rng.normal(0.0, 0.03, size=x_train.shape).astype(np.float32)
    )
    aug_out.append(x_train)
    x_train_aug_in  = np.vstack(aug_in)
    x_train_aug_out = np.vstack(aug_out)

    callbacks = [
        # Stop when val_loss stops improving (with min delta guard)
        tf.keras.callbacks.EarlyStopping(
            monitor="val_loss",
            patience=ES_PATIENCE,
            min_delta=ES_MIN_DELTA,
            restore_best_weights=True,
            verbose=1,
        ),
        # Halve LR when val_loss plateaus (escapes shallow minima)
        tf.keras.callbacks.ReduceLROnPlateau(
            monitor="val_loss",
            factor=LR_FACTOR,
            patience=LR_PATIENCE,
            min_delta=ES_MIN_DELTA,
            min_lr=1e-6,
            verbose=1,
        ),
        # Save the best model checkpoint automatically
        tf.keras.callbacks.ModelCheckpoint(
            filepath=str(models_dir / "autoencoder_best.keras"),
            monitor="val_loss",
            save_best_only=True,
            verbose=0,
        ),
    ]

    history = model.fit(
        x_train_aug_in, x_train_aug_out,
        validation_data=(x_val, x_val),
        epochs=EPOCHS,
        batch_size=128,
        shuffle=True,
        verbose=1,
        callbacks=callbacks,
    )

    # Calibrate threshold using held-out normal validation reconstruction error
    # 99.5th percentile → ~0.5% false-positive rate on normal operating data
    val_recon = model.predict(x_val, verbose=0)
    val_mse   = compute_reconstruction_mse(x_val, val_recon)
    threshold_raw = float(np.percentile(val_mse, THRESHOLD_PERCENTILE))

    # Apply 20% safety margin so real-hardware sensor noise doesn't cause false alarms
    threshold = round(threshold_raw * 1.20, 8)

    # Save artifacts
    keras_path     = models_dir / "autoencoder.keras"
    best_path      = models_dir / "autoencoder_best.keras"
    scaler_path    = models_dir / "scaler.json"
    threshold_path = models_dir / "threshold.json"
    scaler_h_path  = models_dir / "scaler_v2.h"

    model.save(keras_path)
    scaler.save(scaler_path)
    scaler.export_cpp_header(scaler_h_path, feature_count=len(FEATURE_COLUMNS))

    training_info: Dict = {
        "features":               FEATURE_COLUMNS,
        "num_features":           len(FEATURE_COLUMNS),
        "architecture":           (
            f"{len(FEATURE_COLUMNS)}->{ENCODER_HIDDEN_UNITS}->"
            f"{BOTTLENECK_UNITS}->{DECODER_HIDDEN_UNITS}->{len(FEATURE_COLUMNS)}"
        ),
        "threshold_mse":          threshold,
        "threshold_raw_pct":      threshold_raw,
        "threshold_safety_mult":  1.20,
        "calibration_method":     f"{THRESHOLD_PERCENTILE}th_percentile_normal_validation_mse",
        "val_mse_mean":           float(np.mean(val_mse)),
        "val_mse_std":            float(np.std(val_mse)),
        "val_mse_p50":            float(np.percentile(val_mse, 50)),
        "val_mse_p95":            float(np.percentile(val_mse, 95)),
        "val_mse_p99":            float(np.percentile(val_mse, 99)),
        "val_mse_p99_5":          threshold_raw,
        "val_mse_max":            float(np.max(val_mse)),
        "epochs_trained":         len(history.history["loss"]),
        "final_train_loss":       float(history.history["loss"][-1]),
        "final_val_loss":         float(history.history["val_loss"][-1]),
        "best_val_loss":          float(min(history.history["val_loss"])),
        "keras_model_path":       str(keras_path),
        "best_model_path":        str(best_path),
        "scaler_path":            str(scaler_path),
        "scaler_cpp_header_path": str(scaler_h_path),
        "scaler_data_min":        scaler.data_min.tolist() if scaler.data_min is not None else [],
        "scaler_data_range":      scaler.data_range.tolist() if scaler.data_range is not None else [],
    }
    threshold_path.write_text(json.dumps(training_info, indent=2), encoding="utf-8")

    print(f"\n[TRAIN] Done — {len(FEATURE_COLUMNS)} features, "
          f"arch {ENCODER_HIDDEN_UNITS}-{BOTTLENECK_UNITS}-{DECODER_HIDDEN_UNITS}, "
          f"{training_info['epochs_trained']} epochs")
    print(f"[TRAIN] val_loss(best)={training_info['best_val_loss']:.6f} "
          f"threshold={threshold:.6f} (raw {threshold_raw:.6f} × 1.20)")
    print(f"[TRAIN] scaler_v2.h → {scaler_h_path}")

    return model, scaler, threshold, training_info


def _build_classifier_split(
    rng: np.random.Generator,
    scaler: SensorScaler,
    n_normal: int,
    n_per_fault: int,
    base_normal_df: pd.DataFrame,
) -> Tuple[np.ndarray, np.ndarray]:
    """
    Build balanced 8-class spatio-temporal feature matrices mixing static frames,
    causal EMA drift episodes, and GPIO34 masked-current degraded snapshots.
    """
    xs: list[np.ndarray] = []
    ys: list[np.ndarray] = []

    # Class 0: normal (provided normal DataFrame + idle/driving + masked-current copies)
    x_norm_raw = base_normal_df[FEATURE_COLUMNS].to_numpy(dtype=np.float32)
    if len(x_norm_raw) > n_normal:
        idx = rng.choice(len(x_norm_raw), size=n_normal, replace=False)
        x_norm_raw = x_norm_raw[idx]
    x_norm = scaler.transform(x_norm_raw)
    dt_norm, dv_norm = compute_sequence_ema_deltas(x_norm)
    # Mix sequence EMA deltas + static noise deltas (simulates stationary/step reads)
    static_mask = rng.random(len(x_norm)) < 0.5
    dt_norm[static_mask] = rng.normal(0.0, 0.015, size=int(static_mask.sum())).astype(np.float32)
    dv_norm[static_mask] = rng.normal(0.0, 0.015, size=int(static_mask.sum())).astype(np.float32)
    # 20% masked-current (GPIO34 4-sensor degraded normal)
    mask_curr = rng.random(len(x_norm)) < 0.20
    x_norm_aug = x_norm.copy()
    x_norm_aug[mask_curr, 4] = 0.5
    xs.append(extract_classifier_features(x_norm_aug, dt_norm, dv_norm))
    ys.append(np.zeros(len(x_norm_aug), dtype=np.int32))

    # Classes 1..7: anomaly scenarios
    for class_idx, scenario in enumerate(ANOMALY_SCENARIOS, start=1):
        df_sc = _generate_anomaly_scenario(rng, n_per_fault, scenario)
        x_sc = scaler.transform(df_sc[FEATURE_COLUMNS].to_numpy(dtype=np.float32))
        if scenario == "gradual_thermal_drift":
            # Compute causal EMA drift over realistic sub-episodes + include late snapshots
            dt_sc, dv_sc = compute_sequence_ema_deltas(x_sc)
            # Clip episode breaks so early onset frames carry genuine drift rate
            sub_dt = np.zeros_like(dt_sc)
            sub_dv = np.zeros_like(dv_sc)
            ep_len = max(20, n_per_fault // 10)
            for start in range(0, len(x_sc), ep_len):
                end = min(start + ep_len, len(x_sc))
                edt, edv = compute_sequence_ema_deltas(x_sc[start:end])
                sub_dt[start:end] = edt
                sub_dv[start:end] = edv
            dt_sc = 0.5 * dt_sc + 0.5 * sub_dt
            dv_sc = 0.5 * dv_sc + 0.5 * sub_dv
        else:
            dt_sc = rng.normal(0.0, 0.03, size=len(x_sc)).astype(np.float32)
            dv_sc = rng.normal(0.0, 0.03, size=len(x_sc)).astype(np.float32)

        if scenario not in ("electrical_overcurrent", "multiple_simultaneous"):
            m_curr = rng.random(len(x_sc)) < 0.20
            x_sc[m_curr, 4] = 0.5
        xs.append(extract_classifier_features(x_sc, dt_sc, dv_sc))
        ys.append(np.full(len(x_sc), class_idx, dtype=np.int32))

    return np.vstack(xs), np.concatenate(ys)


def train_fault_classifier(
    scaler: SensorScaler,
    train_df: pd.DataFrame,
    val_df: pd.DataFrame,
    models_dir: Path = MODELS_DIR,
    seed: int = RANDOM_SEED,
) -> Tuple[tf.keras.Model, Dict]:
    """
    Train the 10 -> 32 -> 20 -> 8 Supervised Spatio-Temporal Fault Classifier.
    """
    set_global_seeds(seed + 1)
    models_dir.mkdir(parents=True, exist_ok=True)
    rng = np.random.default_rng(seed + 101)

    extra_train_normal = pd.concat(
        [train_df, _generate_normal_samples(rng, 2500)], ignore_index=True
    )
    x_tr, y_tr = _build_classifier_split(
        rng, scaler, n_normal=4200, n_per_fault=1400, base_normal_df=extra_train_normal
    )
    x_va, y_va = _build_classifier_split(
        rng, scaler, n_normal=1200, n_per_fault=350, base_normal_df=val_df
    )

    # Extra weight on normal class (0) and early gradual_thermal_drift (7)
    class_weight = {i: 1.0 for i in range(NUM_FAULT_CLASSES)}
    class_weight[0] = 1.6
    class_weight[7] = 1.3

    clf = build_fault_classifier()
    callbacks = [
        tf.keras.callbacks.EarlyStopping(
            monitor="val_accuracy",
            mode="max",
            patience=10,
            restore_best_weights=True,
            verbose=1,
        ),
        tf.keras.callbacks.ReduceLROnPlateau(
            monitor="val_loss",
            factor=0.5,
            patience=5,
            min_lr=1e-5,
            verbose=0,
        ),
    ]
    history = clf.fit(
        x_tr, y_tr,
        validation_data=(x_va, y_va),
        epochs=CLF_EPOCHS,
        batch_size=CLF_BATCH_SIZE,
        shuffle=True,
        class_weight=class_weight,
        callbacks=callbacks,
        verbose=1,
    )

    clf_path = models_dir / "classifier.keras"
    clf.save(clf_path)

    logits_va = clf.predict(x_va, verbose=0)
    preds_va = np.argmax(logits_va, axis=1)
    overall_acc = float(np.mean(preds_va == y_va))
    per_class_acc = {
        FAULT_CLASS_NAMES[c]: round(float(np.mean(preds_va[y_va == c] == c)), 4)
        for c in range(NUM_FAULT_CLASSES)
    }

    clf_info = {
        "architecture": f"10->{CLF_HIDDEN_1_UNITS}->{CLF_HIDDEN_2_UNITS}->{NUM_FAULT_CLASSES}",
        "classes": FAULT_CLASS_NAMES,
        "epochs_trained": len(history.history["loss"]),
        "val_accuracy": round(overall_acc, 4),
        "per_class_val_accuracy": per_class_acc,
        "keras_path": str(clf_path),
    }
    (models_dir / "classifier_info.json").write_text(
        json.dumps(clf_info, indent=2), encoding="utf-8"
    )
    print(f"[TRAIN-CLF] Done — arch {clf_info['architecture']} | val_acc={overall_acc:.4f}")
    print(f"[TRAIN-CLF] Per-class val accuracy: {per_class_acc}")
    return clf, clf_info
