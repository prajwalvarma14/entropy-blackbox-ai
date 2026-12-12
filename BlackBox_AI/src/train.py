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
    BATCH_SIZE,
    EPOCHS,
    ES_MIN_DELTA,
    ES_PATIENCE,
    FEATURE_COLUMNS,
    LR_FACTOR,
    LR_PATIENCE,
    MODELS_DIR,
    RANDOM_SEED,
    THRESHOLD_PERCENTILE,
)
from src.model import SensorScaler, build_autoencoder, compute_reconstruction_mse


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
        x_train, x_train,
        validation_data=(x_val, x_val),
        epochs=EPOCHS,
        batch_size=BATCH_SIZE,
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
        "architecture":           f"{len(FEATURE_COLUMNS)}->16->4->16->{len(FEATURE_COLUMNS)}",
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
          f"arch 16-4-16, {training_info['epochs_trained']} epochs")
    print(f"[TRAIN] val_loss(best)={training_info['best_val_loss']:.6f} "
          f"threshold={threshold:.6f} (raw {threshold_raw:.6f} × 1.20)")
    print(f"[TRAIN] scaler_v2.h → {scaler_h_path}")

    return model, scaler, threshold, training_info
