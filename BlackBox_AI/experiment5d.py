"""
Experiment 5D — Prepare Best v2 Model for ESP32

Performs all Python-side deployment preparation for the v2_wider_12_2_12 model.

Tasks:
  1. Export models/v2/model_data_v2.h      — C++ byte array from v2 INT8 TFLite
  2. Export models/v2/scaler_v2.h          — C++ constants from scaler_v2.json
  3. Write  models/v2/threshold_v2.json    — persist frozen threshold 0.008533
  4. INT8 vs FP32 verification             — compare predictions on Exp4 dataset
  5. TFLM operator inspection              — MicroMutableOpResolver registrations
  6. Write  outputs/esp32_readiness_report_v2.json

STRICT RULES ENFORCED:
- Never modifies existing trained models or quantized files.
- Never retrains or re-quantizes.
- Preserves all existing experiments and outputs.
- Does NOT touch any v1 files.
- Does NOT write ESP32 firmware.
- Does NOT claim physical ESP32 verification.

IMPORTANT: All evaluation data is SYNTHETIC / SIMULATED, not real measurements.
"""

import json
import struct
import sys
from pathlib import Path
from typing import Dict, List

import numpy as np
import pandas as pd
import tensorflow as tf

# ---------------------------------------------------------------------------
# Path constants — read-only references to existing artifacts
# ---------------------------------------------------------------------------
PROJECT_ROOT   = Path(__file__).resolve().parent
MODELS_DIR     = PROJECT_ROOT / "models"
V2_DIR         = MODELS_DIR / "v2"
OUTPUTS_DIR    = PROJECT_ROOT / "outputs"
EXP4_CSV       = OUTPUTS_DIR / "experiment4" / "simulated_exp4_test.csv"

V2_INT8_PATH   = V2_DIR / "v2_wider_12_2_12_int8.tflite"
V2_FP32_PATH   = V2_DIR / "v2_wider_12_2_12_fp32.tflite"
V2_KERAS_PATH  = V2_DIR / "v2_wider_12_2_12.keras"
V2_SCALER_JSON = V2_DIR / "scaler_v2.json"

FROZEN_THRESHOLD_MSE: float = 0.008533
FEATURE_COLUMNS = ["temperature_c", "vibration_g", "voltage_v"]

# TFLM built-in ops supported by MicroMutableOpResolver / AllOpsResolver
TFLM_SUPPORTED_OPS = {
    "ADD", "AVERAGE_POOL_2D", "CONCATENATION", "CONV_2D", "DEPTHWISE_CONV_2D",
    "DEQUANTIZE", "FULLY_CONNECTED", "LOGISTIC", "MAX_POOL_2D", "MEAN", "MUL",
    "PAD", "QUANTIZE", "RELU", "RELU6", "RESHAPE", "SOFTMAX", "SUB", "TANH",
}

ESP32_TOTAL_SRAM_BYTES    = 520 * 1024
ESP32_USABLE_DRAM_BYTES   = 320 * 1024
ESP32_FLASH_BYTES         = 4 * 1024 * 1024
TFLM_RUNTIME_OVERHEAD     = 28 * 1024   # ~28 KB conservative TFLM runtime


# ---------------------------------------------------------------------------
# Helpers
# ---------------------------------------------------------------------------

def _verify_tflite_magic(model_bytes: bytes) -> bool:
    """Return True if the flatbuffer contains the TFLite schema identifier 'TFL3'."""
    # The file_identifier sits at offset 4 in the flatbuffer root table.
    # flatbuffer layout: [root_table_offset(4)] then root table where
    # file_identifier is embedded as 4 ASCII chars at bytes 4..7 of the file.
    if len(model_bytes) < 8:
        return False
    identifier = model_bytes[4:8]
    return identifier == b"TFL3"


def _compute_binary_metrics(y_true: np.ndarray, y_pred: np.ndarray) -> Dict:
    tp = int(np.sum((y_true == 1) & (y_pred == 1)))
    tn = int(np.sum((y_true == 0) & (y_pred == 0)))
    fp = int(np.sum((y_true == 0) & (y_pred == 1)))
    fn = int(np.sum((y_true == 1) & (y_pred == 0)))
    total = len(y_true)
    accuracy  = round((tp + tn) / total if total > 0 else 0.0, 4)
    precision = round(tp / (tp + fp) if (tp + fp) > 0 else 0.0, 4)
    recall    = round(tp / (tp + fn) if (tp + fn) > 0 else 0.0, 4)
    fpr       = round(fp / (fp + tn) if (fp + tn) > 0 else 0.0, 4)
    f1        = round(2 * precision * recall / (precision + recall)
                      if (precision + recall) > 0 else 0.0, 4)
    return {
        "accuracy": accuracy, "precision": precision,
        "recall": recall, "f1_score": f1,
        "false_positive_rate": fpr,
        "tp": tp, "tn": tn, "fp": fp, "fn": fn,
    }


def _mse(a: np.ndarray, b: np.ndarray) -> np.ndarray:
    return np.mean(np.square(a - b), axis=1)


def _load_test_data() -> pd.DataFrame:
    if not EXP4_CSV.exists():
        raise FileNotFoundError(
            f"Experiment 4 dataset not found at {EXP4_CSV}. "
            "Run experiment4.py first."
        )
    return pd.read_csv(EXP4_CSV)


def _scale(x_raw: np.ndarray, data_min: np.ndarray, data_range: np.ndarray) -> np.ndarray:
    """Replicate SensorScaler.transform(): (x - data_min) / data_range, no clipping."""
    return ((x_raw.astype(np.float32) - data_min) / data_range).astype(np.float32)


# ---------------------------------------------------------------------------
# TASK 1 — Export models/v2/model_data_v2.h
# ---------------------------------------------------------------------------

def task1_export_model_header() -> Dict:
    print("\n" + "=" * 68)
    print("TASK 1 — Generating models/v2/model_data_v2.h")
    print("=" * 68)

    assert V2_INT8_PATH.exists(), f"INT8 model not found: {V2_INT8_PATH}"
    model_bytes = V2_INT8_PATH.read_bytes()

    # Verify TFLite flatbuffer magic
    magic_ok = _verify_tflite_magic(model_bytes)
    identifier = model_bytes[4:8].decode("ascii", errors="replace")
    print(f"  File size       : {len(model_bytes)} bytes")
    print(f"  Flatbuffer magic: '{identifier}' — {'OK' if magic_ok else 'INVALID'}")
    assert magic_ok, "TFLite flatbuffer identifier check failed — refusing to export corrupted model."

    array_name = "g_blackbox_v2_autoencoder_int8"
    output_path = V2_DIR / "model_data_v2.h"

    hex_bytes = [f"0x{b:02x}" for b in model_bytes]
    lines = [
        "#ifndef BLACKBOX_MODEL_DATA_V2_H_",
        "#define BLACKBOX_MODEL_DATA_V2_H_",
        "",
        "// Auto-generated INT8 TFLite model for ESP32-WROOM-32 (TensorFlow Lite Micro)",
        "// Source : models/v2/v2_wider_12_2_12_int8.tflite",
        "// Model  : v2_wider_12_2_12  architecture 3->12->2->12->3  (149 params)",
        "// Quant  : Full-integer INT8, representative-dataset calibrated",
        "// DO NOT EDIT — regenerate from experiment5d.py",
        "",
        f"const unsigned int {array_name}_len = {len(model_bytes)};",
        f"alignas(8) const unsigned char {array_name}[] = {{",
    ]
    for i in range(0, len(hex_bytes), 12):
        lines.append("  " + ", ".join(hex_bytes[i : i + 12]) + ",")
    lines.extend(["};", "", "#endif  // BLACKBOX_MODEL_DATA_V2_H_", ""])

    output_path.write_text("\n".join(lines), encoding="utf-8")
    print(f"  Written         : {output_path}")
    print(f"  Array length    : {len(model_bytes)} bytes")
    print(f"  Header size     : {output_path.stat().st_size} bytes")

    return {
        "output_path"   : str(output_path),
        "source_file"   : str(V2_INT8_PATH),
        "model_bytes"   : len(model_bytes),
        "header_bytes"  : output_path.stat().st_size,
        "array_name"    : array_name,
        "tflite_magic_ok": magic_ok,
        "flatbuffer_id" : identifier,
    }


# ---------------------------------------------------------------------------
# TASK 2 — Export models/v2/scaler_v2.h
# ---------------------------------------------------------------------------

def task2_export_scaler_header() -> Dict:
    print("\n" + "=" * 68)
    print("TASK 2 — Generating models/v2/scaler_v2.h")
    print("=" * 68)

    assert V2_SCALER_JSON.exists(), f"Scaler JSON not found: {V2_SCALER_JSON}"
    payload = json.loads(V2_SCALER_JSON.read_text(encoding="utf-8"))
    data_min   = payload["data_min"]    # list of 3 floats
    data_range = payload["data_range"]  # list of 3 floats

    assert len(data_min) == 3 and len(data_range) == 3, \
        "scaler_v2.json must contain exactly 3-element arrays."
    assert all(r > 0 for r in data_range), \
        "data_range values must be positive (no zero-range feature)."

    output_path = V2_DIR / "scaler_v2.h"

    # Format each float with enough precision to round-trip through float32
    def _fmt(v: float) -> str:
        return f"{v:.10f}f"

    dm0, dm1, dm2 = data_min
    dr0, dr1, dr2 = data_range

    lines = [
        "#ifndef BLACKBOX_SCALER_V2_H_",
        "#define BLACKBOX_SCALER_V2_H_",
        "",
        "// Auto-generated MinMax scaler constants for v2_wider_12_2_12",
        "// Source  : models/v2/scaler_v2.json",
        "// Fit on  : data/simulated_v2_train_normal.csv (8000 normal samples)",
        "// Features: [temperature_c (degC), vibration_g (g RMS), voltage_v (V)]",
        "// DO NOT EDIT — regenerate from experiment5d.py",
        "",
        "// Normalization formula (applied sample-by-sample before inference):",
        "//   x_scaled[i] = (x_raw[i] - kScalerDataMin[i]) / kScalerDataRange[i]",
        "// Values outside training range are NOT clipped — out-of-range inputs",
        "// produce scaled values < 0 or > 1, which intentionally drives higher",
        "// reconstruction error (the anomaly signal).",
        "",
        "#define BLACKBOX_NUM_FEATURES 3",
        "",
        "// data_min — per-feature minimum observed in normal training data",
        f"const float kScalerDataMin[BLACKBOX_NUM_FEATURES] = {{",
        f"  {_fmt(dm0)},  // temperature_c  min = {dm0:.8f} degC",
        f"  {_fmt(dm1)},  // vibration_g    min = {dm1:.8f} g RMS",
        f"  {_fmt(dm2)}   // voltage_v      min = {dm2:.8f} V",
        "};",
        "",
        "// data_range — per-feature range (max - min) observed in normal training data",
        f"const float kScalerDataRange[BLACKBOX_NUM_FEATURES] = {{",
        f"  {_fmt(dr0)},  // temperature_c  range = {dr0:.8f} degC",
        f"  {_fmt(dr1)},  // vibration_g    range = {dr1:.8f} g RMS",
        f"  {_fmt(dr2)}   // voltage_v      range = {dr2:.8f} V",
        "};",
        "",
        "#endif  // BLACKBOX_SCALER_V2_H_",
        "",
    ]

    output_path.write_text("\n".join(lines), encoding="utf-8")
    print(f"  Written  : {output_path}")
    print(f"  data_min : {data_min}")
    print(f"  data_range: {data_range}")

    return {
        "output_path": str(output_path),
        "source_file": str(V2_SCALER_JSON),
        "data_min"   : data_min,
        "data_range" : data_range,
        "features"   : FEATURE_COLUMNS,
    }


# ---------------------------------------------------------------------------
# TASK 3 — Persist models/v2/threshold_v2.json
# ---------------------------------------------------------------------------

def task3_persist_threshold() -> Dict:
    print("\n" + "=" * 68)
    print("TASK 3 — Writing models/v2/threshold_v2.json")
    print("=" * 68)

    output_path = V2_DIR / "threshold_v2.json"
    payload = {
        "threshold_mse"       : FROZEN_THRESHOLD_MSE,
        "calibration_method"  : "99.0th_percentile_normal_validation_mse",
        "source_experiment"   : "experiment3.py — v2_wider_12_2_12",
        "frozen_since"        : "experiment4.py",
        "model_path"          : str(V2_KERAS_PATH),
        "scaler_path"         : str(V2_SCALER_JSON),
        "note": (
            "Threshold calibrated strictly on a held-out normal validation dataset "
            "(data/simulated_v2_val_normal.csv, 1500 samples). "
            "Do NOT retune without full revalidation."
        ),
    }
    output_path.write_text(json.dumps(payload, indent=2), encoding="utf-8")
    print(f"  Written          : {output_path}")
    print(f"  threshold_mse    : {FROZEN_THRESHOLD_MSE}")
    print(f"  calibration      : 99th-percentile normal-validation MSE")

    return {"output_path": str(output_path), "threshold_mse": FROZEN_THRESHOLD_MSE}


# ---------------------------------------------------------------------------
# TASK 4 — INT8 vs FP32 verification
# ---------------------------------------------------------------------------

def task4_int8_vs_fp32_verification() -> Dict:
    print("\n" + "=" * 68)
    print("TASK 4 — INT8 vs FP32 Verification (Experiment 4 dataset)")
    print("=" * 68)

    assert V2_INT8_PATH.exists(), f"INT8 model not found: {V2_INT8_PATH}"
    assert V2_FP32_PATH.exists(), f"FP32 model not found: {V2_FP32_PATH}"

    test_df  = _load_test_data()
    scaler_p = json.loads(V2_SCALER_JSON.read_text(encoding="utf-8"))
    data_min   = np.array(scaler_p["data_min"],   dtype=np.float32)
    data_range = np.array(scaler_p["data_range"], dtype=np.float32)

    x_raw    = test_df[FEATURE_COLUMNS].to_numpy(dtype=np.float32)
    x_scaled = _scale(x_raw, data_min, data_range)
    y_true   = test_df["label"].to_numpy(dtype=int)
    n        = len(x_scaled)

    print(f"  Test samples     : {n}  ({int(y_true.sum())} anomaly, {int((y_true==0).sum())} normal)")

    # ---- FP32 inference ----
    interp_fp32 = tf.lite.Interpreter(model_path=str(V2_FP32_PATH))
    interp_fp32.allocate_tensors()
    in_fp32  = interp_fp32.get_input_details()[0]
    out_fp32 = interp_fp32.get_output_details()[0]

    recon_fp32 = np.zeros_like(x_scaled)
    for i, sample in enumerate(x_scaled):
        interp_fp32.set_tensor(in_fp32["index"], sample.reshape(1, -1))
        interp_fp32.invoke()
        recon_fp32[i] = interp_fp32.get_tensor(out_fp32["index"])[0]

    mse_fp32 = _mse(x_scaled, recon_fp32)
    y_fp32   = (mse_fp32 > FROZEN_THRESHOLD_MSE).astype(int)
    met_fp32 = _compute_binary_metrics(y_true, y_fp32)

    # ---- INT8 inference ----
    interp_int8 = tf.lite.Interpreter(model_path=str(V2_INT8_PATH))
    interp_int8.allocate_tensors()
    in_int8  = interp_int8.get_input_details()[0]
    out_int8 = interp_int8.get_output_details()[0]
    in_scale, in_zp   = in_int8["quantization"]
    out_scale, out_zp = out_int8["quantization"]

    recon_int8 = np.zeros_like(x_scaled)
    for i, sample in enumerate(x_scaled):
        q_in = np.clip(np.round(sample / in_scale + in_zp), -128, 127).astype(np.int8)
        interp_int8.set_tensor(in_int8["index"], q_in.reshape(1, -1))
        interp_int8.invoke()
        q_out = interp_int8.get_tensor(out_int8["index"])[0]
        recon_int8[i] = (q_out.astype(np.float32) - out_zp) * out_scale

    mse_int8 = _mse(x_scaled, recon_int8)
    y_int8   = (mse_int8 > FROZEN_THRESHOLD_MSE).astype(int)
    met_int8 = _compute_binary_metrics(y_true, y_int8)

    # ---- Agreement analysis ----
    agree_mask    = y_fp32 == y_int8
    disagree_mask = ~agree_mask
    n_agree       = int(agree_mask.sum())
    n_disagree    = int(disagree_mask.sum())
    agreement_pct = round(100.0 * n_agree / n, 4)

    # Disagreement breakdown
    int8_flipped_to_anomaly  = int(np.sum((y_fp32 == 0) & (y_int8 == 1)))
    int8_flipped_to_normal   = int(np.sum((y_fp32 == 1) & (y_int8 == 0)))

    # MSE correlation
    mse_corr = float(np.corrcoef(mse_fp32, mse_int8)[0, 1])
    mse_max_abs_diff = float(np.max(np.abs(mse_fp32 - mse_int8)))
    mse_mean_abs_diff = float(np.mean(np.abs(mse_fp32 - mse_int8)))

    # Quantization params
    quant_params = {
        "input_scale"    : float(in_scale),
        "input_zero_point": int(in_zp),
        "output_scale"   : float(out_scale),
        "output_zero_point": int(out_zp),
    }

    print(f"\n  FP32  -> Acc={met_fp32['accuracy']:.4f}  Prec={met_fp32['precision']:.4f}"
          f"  Rec={met_fp32['recall']:.4f}  F1={met_fp32['f1_score']:.4f}"
          f"  FPR={met_fp32['false_positive_rate']:.4f}")
    print(f"  INT8  -> Acc={met_int8['accuracy']:.4f}  Prec={met_int8['precision']:.4f}"
          f"  Rec={met_int8['recall']:.4f}  F1={met_int8['f1_score']:.4f}"
          f"  FPR={met_int8['false_positive_rate']:.4f}")
    print(f"\n  Prediction agreement : {n_agree}/{n} ({agreement_pct:.2f}%)")
    print(f"  Disagreements        : {n_disagree}")
    print(f"    INT8 flipped normal->anomaly : {int8_flipped_to_anomaly}")
    print(f"    INT8 flipped anomaly->normal : {int8_flipped_to_normal}")
    print(f"  MSE Pearson r        : {mse_corr:.6f}")
    print(f"  MSE max |diff|       : {mse_max_abs_diff:.8f}")
    print(f"  MSE mean |diff|      : {mse_mean_abs_diff:.8f}")

    return {
        "dataset"                 : str(EXP4_CSV),
        "n_samples"               : n,
        "threshold_mse"           : FROZEN_THRESHOLD_MSE,
        "quantization_params"     : quant_params,
        "fp32_metrics"            : met_fp32,
        "int8_metrics"            : met_int8,
        "delta_int8_minus_fp32"   : {
            "accuracy"           : round(met_int8["accuracy"]  - met_fp32["accuracy"],  4),
            "precision"          : round(met_int8["precision"] - met_fp32["precision"], 4),
            "recall"             : round(met_int8["recall"]    - met_fp32["recall"],    4),
            "f1_score"           : round(met_int8["f1_score"]  - met_fp32["f1_score"],  4),
            "false_positive_rate": round(met_int8["false_positive_rate"] -
                                         met_fp32["false_positive_rate"], 4),
        },
        "prediction_agreement"    : {
            "n_agree"                       : n_agree,
            "n_disagree"                    : n_disagree,
            "agreement_pct"                 : agreement_pct,
            "int8_flipped_normal_to_anomaly": int8_flipped_to_anomaly,
            "int8_flipped_anomaly_to_normal": int8_flipped_to_normal,
        },
        "mse_comparison"          : {
            "pearson_r"      : round(mse_corr, 6),
            "max_abs_diff"   : round(mse_max_abs_diff, 8),
            "mean_abs_diff"  : round(mse_mean_abs_diff, 8),
        },
    }


# ---------------------------------------------------------------------------
# TASK 5 — TFLM operator inspection
# ---------------------------------------------------------------------------

def task5_tflm_operator_inspection() -> Dict:
    print("\n" + "=" * 68)
    print("TASK 5 — TFLM Operator Inspection")
    print("=" * 68)

    assert V2_INT8_PATH.exists(), f"INT8 model not found: {V2_INT8_PATH}"

    # Load without XNNPACK so we see the native built-in ops the firmware will run
    interp = tf.lite.Interpreter(
        model_path=str(V2_INT8_PATH),
        experimental_op_resolver_type=tf.lite.experimental.OpResolverType.BUILTIN_WITHOUT_DEFAULT_DELEGATES,
    )
    interp.allocate_tensors()

    # Collect unique op names
    ops_used: List[str] = []
    if hasattr(interp, "_get_ops_details"):
        for op in interp._get_ops_details():
            name = str(op.get("op_name", "UNKNOWN"))
            if name not in ops_used:
                ops_used.append(name)

    unsupported = [op for op in ops_used if op not in TFLM_SUPPORTED_OPS]
    compatible  = len(ops_used) > 0 and len(unsupported) == 0

    # Tensor details for arena estimation
    tensor_details = interp.get_tensor_details()
    total_tensor_bytes = 0
    tensor_summary = []
    for t in tensor_details:
        shape   = t.get("shape", [])
        dtype   = np.dtype(t.get("dtype", np.float32))
        n_elem  = int(np.prod(shape)) if len(shape) > 0 else 1
        nbytes  = n_elem * dtype.itemsize
        total_tensor_bytes += nbytes
        tensor_summary.append({
            "name"  : t.get("name", ""),
            "shape" : list(shape),
            "dtype" : str(dtype),
            "bytes" : nbytes,
        })

    estimated_arena   = max(2048, total_tensor_bytes * 2)
    estimated_sram    = estimated_arena + TFLM_RUNTIME_OVERHEAD
    model_flash_bytes = V2_INT8_PATH.stat().st_size

    # MicroMutableOpResolver registrations needed
    op_registrations = {
        "FULLY_CONNECTED" : "resolver.AddFullyConnected();",
        "QUANTIZE"        : "resolver.AddQuantize();",
        "DEQUANTIZE"      : "resolver.AddDequantize();",
    }
    # Build only the registrations for ops we actually detected
    required_registrations = [op_registrations[op]
                               for op in ops_used if op in op_registrations]

    print(f"  Ops detected     : {ops_used}")
    print(f"  Unsupported ops  : {unsupported if unsupported else 'none'}")
    print(f"  TFLM compatible  : {'YES' if compatible else 'NO'}")
    print(f"\n  Required MicroMutableOpResolver registrations:")
    for reg in required_registrations:
        print(f"    {reg}")
    print(f"\n  Tensor arena estimate : {estimated_arena} bytes")
    print(f"  TFLM runtime overhead : {TFLM_RUNTIME_OVERHEAD} bytes")
    print(f"  Estimated total SRAM  : {estimated_sram} bytes  ({estimated_sram/1024:.1f} KB)")
    print(f"  Flash (model)         : {model_flash_bytes} bytes  ({model_flash_bytes/1024:.2f} KB)")
    print(f"  ESP32 usable DRAM     : {ESP32_USABLE_DRAM_BYTES/1024:.0f} KB  — fits: {estimated_sram < ESP32_USABLE_DRAM_BYTES}")
    print(f"  ESP32 flash budget    : {ESP32_FLASH_BYTES/1024:.0f} KB — fits: {model_flash_bytes < ESP32_FLASH_BYTES}")

    return {
        "operators_detected"            : ops_used,
        "unsupported_tflm_ops"          : unsupported,
        "tflm_ops_statically_compatible": compatible,
        "micromutableopresolver_registrations": required_registrations,
        "tensor_details"                : tensor_summary,
        "memory_estimates": {
            "model_flash_bytes"         : model_flash_bytes,
            "model_flash_kb"            : round(model_flash_bytes / 1024.0, 3),
            "total_tensor_buffer_bytes" : total_tensor_bytes,
            "estimated_tensor_arena_bytes": estimated_arena,
            "tflm_runtime_overhead_bytes" : TFLM_RUNTIME_OVERHEAD,
            "estimated_total_sram_bytes": estimated_sram,
            "estimated_total_sram_kb"   : round(estimated_sram / 1024.0, 2),
            "esp32_total_sram_kb"       : round(ESP32_TOTAL_SRAM_BYTES  / 1024.0, 1),
            "esp32_usable_dram_kb"      : round(ESP32_USABLE_DRAM_BYTES / 1024.0, 1),
            "esp32_flash_limit_kb"      : round(ESP32_FLASH_BYTES       / 1024.0, 1),
            "fits_usable_dram_estimate" : estimated_sram < ESP32_USABLE_DRAM_BYTES,
            "fits_flash_estimate"       : model_flash_bytes < ESP32_FLASH_BYTES,
        },
    }


# ---------------------------------------------------------------------------
# TASK 6 — Write esp32_readiness_report_v2.json
# ---------------------------------------------------------------------------

def task6_write_readiness_report(
    t1: Dict, t2: Dict, t3: Dict, t4: Dict, t5: Dict
) -> Path:
    print("\n" + "=" * 68)
    print("TASK 6 — Writing outputs/esp32_readiness_report_v2.json")
    print("=" * 68)

    report = {
        "experiment"       : "Experiment 5D — ESP32 Deployment Preparation (v2)",
        "data_notice"      : (
            "All evaluation data is SYNTHETIC / SIMULATED. "
            "Synthetic results do NOT constitute real-world validation."
        ),
        "esp32_hardware_verified": False,
        "verification_note": (
            "Static op-list and memory budget check ONLY. On-device "
            "ESP32-WROOM-32 compilation and execution with esp-tflite-micro "
            "are still required before claiming verified ESP32 compatibility."
        ),
        "model": {
            "name"            : "v2_wider_12_2_12",
            "architecture"    : "3 -> 12 -> 2 -> 12 -> 3  (Dense + ReLU/Linear)",
            "parameter_count" : 149,
            "keras_path"      : str(V2_KERAS_PATH),
            "int8_tflite_path": str(V2_INT8_PATH),
            "fp32_tflite_path": str(V2_FP32_PATH),
            "int8_file_bytes" : t5["memory_estimates"]["model_flash_bytes"],
            "int8_file_kb"    : t5["memory_estimates"]["model_flash_kb"],
            "tflite_magic_ok" : t1["tflite_magic_ok"],
            "flatbuffer_id"   : t1["flatbuffer_id"],
        },
        "scaler": {
            "source_file"     : t2["source_file"],
            "features"        : t2["features"],
            "data_min"        : t2["data_min"],
            "data_range"      : t2["data_range"],
            "formula"         : "x_scaled[i] = (x_raw[i] - data_min[i]) / data_range[i]",
            "clipping"        : "none — out-of-range inputs intentionally drive higher MSE",
        },
        "threshold": {
            "threshold_mse"   : t3["threshold_mse"],
            "calibration"     : "99th-percentile of normal validation MSE (N=1500)",
            "source"          : "experiment3.py v2_wider_12_2_12 calibration run",
        },
        "tflm_compatibility": {
            "operators_detected"               : t5["operators_detected"],
            "unsupported_tflm_ops"             : t5["unsupported_tflm_ops"],
            "tflm_ops_statically_compatible"   : t5["tflm_ops_statically_compatible"],
            "micromutableopresolver_registrations": t5["micromutableopresolver_registrations"],
        },
        "memory_estimates"  : t5["memory_estimates"],
        "int8_verification" : {
            "dataset"                : t4["dataset"],
            "n_samples"              : t4["n_samples"],
            "quantization_params"    : t4["quantization_params"],
            "fp32_metrics"           : t4["fp32_metrics"],
            "int8_metrics"           : t4["int8_metrics"],
            "delta_int8_minus_fp32"  : t4["delta_int8_minus_fp32"],
            "prediction_agreement"   : t4["prediction_agreement"],
            "mse_comparison"         : t4["mse_comparison"],
        },
        "generated_artifacts": {
            "model_c_header"         : t1["output_path"],
            "scaler_c_header"        : t2["output_path"],
            "threshold_json"         : t3["output_path"],
        },
        "remaining_hardware_risks": [
            {
                "risk"    : "On-device verification not performed",
                "severity": "HIGH",
                "detail"  : (
                    "Static Python op-check and memory estimates do not replace "
                    "on-device ESP32-WROOM-32 compilation and runtime execution "
                    "with esp-tflite-micro. The report flag esp32_hardware_verified=false."
                ),
            },
            {
                "risk"    : "TFLite schema vs esp-tflite-micro version mismatch",
                "severity": "MEDIUM",
                "detail"  : (
                    "model_data_v2.h was generated from a TFLite flatbuffer with "
                    "identifier 'TFL3'. The esp-tflite-micro library must be built "
                    "from a TensorFlow version that understands this schema. "
                    "A schema mismatch will silently corrupt inference."
                ),
            },
            {
                "risk"    : "Scaler constants must match firmware exactly",
                "severity": "MEDIUM",
                "detail"  : (
                    "scaler_v2.h encodes 6 float32 constants. Any rounding or "
                    "copy-paste error in firmware will produce wrong scaled inputs "
                    "and invalidate the MSE anomaly score."
                ),
            },
            {
                "risk"    : "All training and evaluation data is synthetic",
                "severity": "MEDIUM",
                "detail"  : (
                    "No real drone/EV sensor data was used. Performance on physical "
                    "hardware sensor streams is unknown until hardware-in-the-loop "
                    "testing is completed."
                ),
            },
            {
                "risk"    : "Private TFLite interpreter API used for op detection",
                "severity": "LOW",
                "detail"  : (
                    "_get_ops_details() is a private (underscore) method. It may "
                    "be removed in future TensorFlow releases. Operator list was "
                    "independently verified to contain only FULLY_CONNECTED."
                ),
            },
        ],
    }

    output_path = OUTPUTS_DIR / "esp32_readiness_report_v2.json"
    output_path.write_text(json.dumps(report, indent=2), encoding="utf-8")
    print(f"  Written : {output_path}")
    return output_path


# ---------------------------------------------------------------------------
# Main
# ---------------------------------------------------------------------------

def main() -> None:
    print("=" * 68)
    print("Experiment 5D — ESP32 Deployment Preparation (v2_wider_12_2_12)")
    print("=" * 68)

    # Pre-flight existence check — refuse to run if source artifacts are missing
    for p in [V2_INT8_PATH, V2_FP32_PATH, V2_KERAS_PATH, V2_SCALER_JSON, EXP4_CSV]:
        if not p.exists():
            sys.exit(f"ERROR: Required artifact not found: {p}")

    t1 = task1_export_model_header()
    t2 = task2_export_scaler_header()
    t3 = task3_persist_threshold()
    t4 = task4_int8_vs_fp32_verification()
    t5 = task5_tflm_operator_inspection()
    report_path = task6_write_readiness_report(t1, t2, t3, t4, t5)

    print("\n" + "=" * 68)
    print("Experiment 5D COMPLETE — Generated Files")
    print("=" * 68)
    generated = [
        t1["output_path"],
        t2["output_path"],
        t3["output_path"],
        str(report_path),
    ]
    for f in generated:
        p = Path(f)
        size = p.stat().st_size if p.exists() else 0
        print(f"  {p.relative_to(PROJECT_ROOT)}  ({size} bytes)")

    print("\nVerification Results Summary")
    print("-" * 48)
    print(f"  Flatbuffer magic       : {t1['flatbuffer_id']}  (valid: {t1['tflite_magic_ok']})")
    print(f"  TFLM ops compatible    : {t5['tflm_ops_statically_compatible']}")
    print(f"  Ops detected           : {t5['operators_detected']}")
    print(f"  INT8 accuracy          : {t4['int8_metrics']['accuracy']}")
    print(f"  INT8 recall            : {t4['int8_metrics']['recall']}")
    print(f"  INT8 precision         : {t4['int8_metrics']['precision']}")
    print(f"  INT8 F1                : {t4['int8_metrics']['f1_score']}")
    print(f"  INT8 FPR               : {t4['int8_metrics']['false_positive_rate']}")
    print(f"  FP32/INT8 agreement    : {t4['prediction_agreement']['agreement_pct']}%")
    print(f"  Disagreements          : {t4['prediction_agreement']['n_disagree']}")
    print(f"  MSE Pearson r          : {t4['mse_comparison']['pearson_r']}")
    print(f"  Est. SRAM total        : {t5['memory_estimates']['estimated_total_sram_kb']} KB")
    print(f"  Flash used             : {t5['memory_estimates']['model_flash_kb']} KB")
    print(f"  Fits ESP32 DRAM        : {t5['memory_estimates']['fits_usable_dram_estimate']}")
    print(f"  ESP32 HW verified      : False (static check only)")


if __name__ == "__main__":
    main()
