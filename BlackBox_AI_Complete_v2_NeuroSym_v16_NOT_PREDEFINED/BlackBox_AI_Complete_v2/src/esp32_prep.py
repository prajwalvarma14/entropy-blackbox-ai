"""
ESP32 artifact preparation for the 5-Feature Car ECU TinyML Autoencoder.

Generates:
  - autoencoder_fp32.tflite      — float32 TFLite model
  - autoencoder_int8.tflite      — INT8 full-integer quantized TFLite model
  - model_data_v2.h              — C++ array for firmware (Chirale_TensorFlowLite)
  - scaler_v2.h                  — C++ constexpr scaler header for firmware

Checks:
  - TFLM operator compatibility (FULLY_CONNECTED, RELU, QUANTIZE, DEQUANTIZE only)
  - ESP32-WROOM-32 Flash and SRAM budget estimates
  - INT8 quantized accuracy vs float32 baseline
"""

import json
from pathlib import Path
from typing import Dict, List, Set

import numpy as np
import pandas as pd
import tensorflow as tf

from src.config import (
    BOTTLENECK_UNITS,
    CLF_HIDDEN_1_UNITS,
    CLF_HIDDEN_2_UNITS,
    DECODER_HIDDEN_UNITS,
    ENCODER_HIDDEN_UNITS,
    ESP32_FLASH_BYTES,
    ESP32_TOTAL_SRAM_BYTES,
    ESP32_USABLE_DRAM_BYTES,
    FAULT_CLASS_NAMES,
    FEATURE_COLUMNS,
    MODELS_DIR,
    OUTPUTS_DIR,
    PROJECT_ROOT,
    TFLM_RUNTIME_OVERHEAD_BYTES,
)
from src.evaluate import _compute_binary_metrics
from src.model import (
    SensorScaler,
    compute_reconstruction_mse,
    extract_classifier_features,
)

# Operators supported by TFLite Micro MicroMutableOpResolver
TFLM_SUPPORTED_OPS: Set[str] = {
    "ADD", "AVERAGE_POOL_2D", "CONCATENATION", "CONV_2D",
    "DEPTHWISE_CONV_2D", "DEQUANTIZE", "FULLY_CONNECTED",
    "LOGISTIC", "MAX_POOL_2D", "MEAN", "MUL", "PAD",
    "QUANTIZE", "RELU", "RELU6", "RESHAPE", "SOFTMAX",
    "SUB", "TANH",
}

# Our autoencoder requires exactly these 4 operators
EXPECTED_OPS = {"QUANTIZE", "FULLY_CONNECTED", "RELU", "DEQUANTIZE"}


def convert_to_tflite(
    keras_model:     tf.keras.Model,
    x_train_scaled:  np.ndarray,
    models_dir:      Path = MODELS_DIR,
) -> Dict[str, Path]:
    """Convert the Keras autoencoder to Float32 and full-integer INT8 TFLite formats."""
    models_dir.mkdir(parents=True, exist_ok=True)

    # --- Float32 TFLite ---
    conv_fp32          = tf.lite.TFLiteConverter.from_keras_model(keras_model)
    tflite_fp32        = conv_fp32.convert()
    fp32_path          = models_dir / "autoencoder_fp32.tflite"
    fp32_path.write_bytes(tflite_fp32)

    # --- INT8 Full-Integer Quantized TFLite ---
    def representative_dataset():
        # Mix normal samples and single-feature excursions so INT8 activations cover fault ranges
        rng = np.random.default_rng(42)
        for sample in x_train_scaled[:500]:
            yield [np.expand_dims(sample.astype(np.float32), axis=0)]
        n_feat = x_train_scaled.shape[1]
        for idx, sample in enumerate(x_train_scaled[:500]):
            s = sample.astype(np.float32).copy()
            s[idx % n_feat] = float(rng.uniform(-1.5, 2.5))
            yield [np.expand_dims(s, axis=0)]

    conv_int8 = tf.lite.TFLiteConverter.from_keras_model(keras_model)
    conv_int8.optimizations = [tf.lite.Optimize.DEFAULT]
    conv_int8.representative_dataset = representative_dataset
    conv_int8.target_spec.supported_ops = [tf.lite.OpsSet.TFLITE_BUILTINS_INT8]
    conv_int8.inference_input_type  = tf.int8
    conv_int8.inference_output_type = tf.int8
    tflite_int8 = conv_int8.convert()

    int8_path  = models_dir / "autoencoder_int8.tflite"
    int8_path.write_bytes(tflite_int8)

    return {
        "fp32_path":        fp32_path,
        "int8_path":        int8_path,
    }


def convert_classifier_to_tflite(
    clf_model:  tf.keras.Model,
    x_clf_rep:  np.ndarray,
    models_dir: Path = MODELS_DIR,
) -> Path:
    """Convert the 10 -> 32 -> 20 -> 8 Fault Classifier to full-integer INT8 TFLite."""
    def rep_ds():
        for sample in x_clf_rep[:1200]:
            yield [np.expand_dims(sample.astype(np.float32), axis=0)]

    conv = tf.lite.TFLiteConverter.from_keras_model(clf_model)
    conv.optimizations = [tf.lite.Optimize.DEFAULT]
    conv.representative_dataset = rep_ds
    conv.target_spec.supported_ops = [tf.lite.OpsSet.TFLITE_BUILTINS_INT8]
    conv.inference_input_type  = tf.int8
    conv.inference_output_type = tf.int8
    tflite_bytes = conv.convert()

    clf_int8_path = models_dir / "classifier_int8.tflite"
    clf_int8_path.write_bytes(tflite_bytes)
    return clf_int8_path


def _extract_int8_dense_model(int8_path: Path) -> Dict:
    """Inspect an INT8 TFLite Dense+ReLU/Linear sequential model."""
    interp = tf.lite.Interpreter(
        model_path=str(int8_path),
        experimental_op_resolver_type=tf.lite.experimental.OpResolverType.BUILTIN_WITHOUT_DEFAULT_DELEGATES,
    )
    interp.allocate_tensors()
    td = {t["index"]: t for t in interp.get_tensor_details()}
    ops = interp._get_ops_details()

    layers = []
    for op in ops:
        if op.get("op_name") != "FULLY_CONNECTED":
            raise ValueError(f"Bare-metal exporter expects FULLY_CONNECTED ops only, got {op.get('op_name')}")
        in_t, w_t, b_t = [td[int(idx)] for idx in op["inputs"]]
        out_t = td[int(op["outputs"][0])]
        W = interp.get_tensor(w_t["index"]).astype(np.int8)
        B = interp.get_tensor(b_t["index"]).astype(np.int32)
        in_s = float(in_t["quantization_parameters"]["scales"][0])
        in_z = int(in_t["quantization_parameters"]["zero_points"][0])
        out_s = float(out_t["quantization_parameters"]["scales"][0])
        out_z = int(out_t["quantization_parameters"]["zero_points"][0])
        w_s = w_t["quantization_parameters"]["scales"]
        if w_s.size == 1:
            w_s = np.full(W.shape[0], float(w_s[0]), dtype=np.float32)
        eff_s = ((in_s * w_s.astype(np.float32)) / out_s).astype(np.float32)
        is_relu = ("Relu" in str(out_t["name"]))
        act_min = out_z if is_relu else -128
        layers.append({
            "W": W, "B": B, "in_dim": int(W.shape[1]), "out_dim": int(W.shape[0]),
            "in_zp": in_z, "out_zp": out_z, "eff_scale": eff_s, "act_min": act_min,
            "is_relu": is_relu, "out_scale": out_s,
        })

    in_det = interp.get_input_details()[0]
    out_det = interp.get_output_details()[0]
    in_scale, in_zp = in_det["quantization"]
    out_scale, out_zp = out_det["quantization"]
    max_dim = max([layers[0]["in_dim"]] + [l["out_dim"] for l in layers])
    weight_bytes = sum(l["W"].size + l["B"].size * 4 + l["eff_scale"].size * 4 for l in layers)
    return {
        "layers": layers,
        "in_scale": float(in_scale),
        "in_zp": int(in_zp),
        "out_scale": float(out_scale),
        "out_zp": int(out_zp),
        "max_dim": int(max_dim),
        "weight_bytes": int(weight_bytes),
    }


def _run_bare_dense_int8(layers: List[Dict], in_q: np.ndarray, capture_layer: int | None = None) -> Tuple[np.ndarray, np.ndarray | None]:
    """NumPy bit-exact replica of the exported C++ INT8 kernel for latent calibration & verification."""
    cur = in_q.astype(np.int32)
    captured = None
    for li, l in enumerate(layers):
        W = l["W"].astype(np.int32)
        B = l["B"].astype(np.int32)
        in_z = int(l["in_zp"])
        out_z = int(l["out_zp"])
        eff = l["eff_scale"]
        act_min = int(l["act_min"])
        acc = B + W @ (cur - in_z)
        # Match C++ lroundf: half-away-from-zero for rounding float
        scaled = acc.astype(np.float64) * eff.astype(np.float64)
        q = np.where(scaled >= 0.0, np.floor(scaled + 0.5), np.ceil(scaled - 0.5)).astype(np.int32) + out_z
        q = np.clip(q, act_min, 127).astype(np.int8)
        if capture_layer is not None and li == capture_layer:
            captured = q.copy()
        cur = q.astype(np.int32)
    return cur.astype(np.int8), captured


def _compute_latent_stats(ae_meta: Dict, x_normal_scaled: np.ndarray) -> Dict:
    """
    Extract exact INT8 bottleneck activations (layer 1 output, dim=8) on normal data
    to calibrate the on-device Mahalanobis anomaly metric.
    """
    in_s, in_z = ae_meta["in_scale"], ae_meta["in_zp"]
    lat_layer = ae_meta["layers"][1]
    lat_s, lat_z = lat_layer["out_scale"], lat_layer["out_zp"]
    n = min(len(x_normal_scaled), 2000)
    z_list = []
    for sample in x_normal_scaled[:n]:
        q_in = np.clip(np.round(sample / in_s) + in_z, -128, 127).astype(np.int8)
        _, z_q = _run_bare_dense_int8(ae_meta["layers"], q_in, capture_layer=1)
        z_f = (z_q.astype(np.float32) - lat_z) * lat_s
        z_list.append(z_f)
    Z = np.vstack(z_list)
    mean = np.mean(Z, axis=0)
    var = np.maximum(np.var(Z, axis=0), 0.015**2)
    inv_var = 1.0 / var
    d2 = np.mean(np.square(Z - mean) * inv_var, axis=1)
    d2_thr = float(np.percentile(d2, 99.5) * 1.30)
    return {
        "dim": int(lat_layer["out_dim"]),
        "scale": float(lat_s),
        "zero_point": int(lat_z),
        "mean": mean.astype(np.float32),
        "inv_var": inv_var.astype(np.float32),
        "threshold": max(d2_thr, 2.5),
    }


def _emit_dense_arrays(lines: List[str], prefix: str, meta: Dict) -> None:
    """Append C++ constexpr weight/bias/scale arrays for a quantized MLP."""
    for li, l in enumerate(meta["layers"]):
        w_flat = ", ".join(str(int(v)) for v in l["W"].reshape(-1))
        b_flat = ", ".join(str(int(v)) for v in l["B"].reshape(-1))
        s_flat = ", ".join(f"{float(v):.10e}f" for v in l["eff_scale"].reshape(-1))
        lines += [
            f"// {prefix} Layer {li}: {l['in_dim']} -> {l['out_dim']} ({'ReLU' if l['is_relu'] else 'Linear'})",
            f"constexpr int8_t  {prefix}Layer{li}Weights[{l['W'].size}] = {{ {w_flat} }};",
            f"constexpr int32_t {prefix}Layer{li}Biases[{l['B'].size}]  = {{ {b_flat} }};",
            f"constexpr float   {prefix}Layer{li}Scales[{l['eff_scale'].size}]  = {{ {s_flat} }};",
            "",
        ]


def _export_bare_metal_int8_header(
    ae_int8_path: Path,
    clf_int8_path: Path,
    x_normal_scaled: np.ndarray,
    output_path: Path,
) -> Dict:
    """
    Generate self-contained, zero-TFLM C++ header (model_data_v2.h) containing:
      1. Bare-metal INT8 Masked Denoising Autoencoder (5->24->8->24->5) + 8D bottleneck export
      2. Calibrated 8D Latent Bottleneck Mahalanobis Manifold statistics
      3. Bare-metal INT8 Supervised Temporal Fault Classifier (10->32->20->8)
    """
    ae = _extract_int8_dense_model(ae_int8_path)
    clf = _extract_int8_dense_model(clf_int8_path)
    latent = _compute_latent_stats(ae, x_normal_scaled)
    total_bytes = ae["weight_bytes"] + clf["weight_bytes"]

    mean_flat = ", ".join(f"{float(v):.8f}f" for v in latent["mean"])
    ivar_flat = ", ".join(f"{float(v):.6f}f" for v in latent["inv_var"])

    lines = [
        "#ifndef BLACKBOX_MODEL_DATA_V2_H_",
        "#define BLACKBOX_MODEL_DATA_V2_H_",
        "",
        "#include <stdint.h>",
        "#include <math.h>",
        "",
        "// AUTO-GENERATED by src/esp32_prep.py — DO NOT EDIT MANUALLY",
        "// BlackBox X-AI Dual-Model Bare-Metal INT8 Engine (Zero TFLM Runtime)",
        "//   Model 1: Masked Denoising Autoencoder (5->24->8->24->5) + Latent Manifold",
        "//   Model 2: Supervised Spatio-Temporal Fault Classifier (10->32->20->8)",
        f"constexpr uint32_t kAiModelByteSize      = {ae['weight_bytes']}U;",
        f"constexpr uint32_t kClfModelByteSize     = {clf['weight_bytes']}U;",
        f"constexpr uint32_t kAiTotalModelByteSize = {total_bytes}U;",
        f"constexpr uint8_t  kAiLayerCount         = {len(ae['layers'])}U;",
        f"constexpr uint8_t  kClfLayerCount        = {len(clf['layers'])}U;",
        f"constexpr int      kAiInputDim           = {ae['layers'][0]['in_dim']};",
        f"constexpr int      kAiOutputDim          = {ae['layers'][-1]['out_dim']};",
        f"constexpr int      kAiMaxHiddenDim       = {ae['max_dim']};",
        f"constexpr int      kClfInputDim          = {clf['layers'][0]['in_dim']};",
        f"constexpr int      kClfOutputDim         = {clf['layers'][-1]['out_dim']};",
        f"constexpr int      kClfMaxHiddenDim      = {clf['max_dim']};",
        f"constexpr float    kAiInputScale         = {ae['in_scale']:.10f}f;",
        f"constexpr int32_t  kAiInputZeroPoint     = {ae['in_zp']};",
        f"constexpr float    kAiOutputScale        = {ae['out_scale']:.10f}f;",
        f"constexpr int32_t  kAiOutputZeroPoint    = {ae['out_zp']};",
        f"constexpr float    kClfInputScale        = {clf['in_scale']:.10f}f;",
        f"constexpr int32_t  kClfInputZeroPoint    = {clf['in_zp']};",
        f"constexpr float    kClfOutputScale       = {clf['out_scale']:.10f}f;",
        f"constexpr int32_t  kClfOutputZeroPoint   = {clf['out_zp']};",
        "",
        "// 8-D Bottleneck Latent Manifold (Diagonal Mahalanobis Distance)",
        f"constexpr int      kAiLatentDim          = {latent['dim']};",
        f"constexpr float    kAiLatentScale        = {latent['scale']:.10f}f;",
        f"constexpr int32_t  kAiLatentZeroPoint    = {latent['zero_point']};",
        f"constexpr float    kAiLatentThreshold    = {latent['threshold']:.6f}f;",
        f"constexpr float    kAiLatentMean[{latent['dim']}]      = {{ {mean_flat} }};",
        f"constexpr float    kAiLatentInvVar[{latent['dim']}]    = {{ {ivar_flat} }};",
        "",
    ]

    _emit_dense_arrays(lines, "k", ae)
    _emit_dense_arrays(lines, "kClf", clf)

    lines += [
        "inline void aiDenseInt8Layer(const int8_t* in_q, int in_dim,",
        "                             int8_t* out_q, int out_dim,",
        "                             const int8_t* w, const int32_t* bias, const float* eff_scale,",
        "                             int32_t in_zp, int32_t out_zp, int32_t act_min) {",
        "    for (int o = 0; o < out_dim; ++o) {",
        "        const int8_t* w_row = w + o * in_dim;",
        "        int32_t acc = bias[o];",
        "        for (int i = 0; i < in_dim; ++i) {",
        "            acc += static_cast<int32_t>(w_row[i]) * (static_cast<int32_t>(in_q[i]) - in_zp);",
        "        }",
        "        int32_t q = static_cast<int32_t>(lroundf(static_cast<float>(acc) * eff_scale[o])) + out_zp;",
        "        if (q < act_min) q = act_min;",
        "        if (q > 127)     q = 127;",
        "        out_q[o] = static_cast<int8_t>(q);",
        "    }",
        "}",
        "",
        "inline void aiModelForwardInt8(const int8_t* input_q, int8_t* output_q, int8_t* out_latent_q = nullptr) {",
        f"    int8_t buf_a[{ae['max_dim']}];",
        f"    int8_t buf_b[{ae['max_dim']}];",
    ]

    for li, l in enumerate(ae["layers"]):
        src = "input_q" if li == 0 else ("buf_a" if li % 2 == 1 else "buf_b")
        dst = "output_q" if li == len(ae["layers"]) - 1 else ("buf_b" if li % 2 == 1 else "buf_a")
        lines.append(
            f"    aiDenseInt8Layer({src}, {l['in_dim']}, {dst}, {l['out_dim']}, "
            f"kLayer{li}Weights, kLayer{li}Biases, kLayer{li}Scales, "
            f"{l['in_zp']}, {l['out_zp']}, {l['act_min']});"
        )
        if li == 1:
            lines += [
                "    if (out_latent_q) {",
                f"        for (int d = 0; d < {l['out_dim']}; ++d) out_latent_q[d] = {dst}[d];",
                "    }",
            ]

    lines += [
        "}",
        "",
        "inline void aiClassifierForwardInt8(const int8_t* input_q, int8_t* output_logits_q) {",
        f"    int8_t buf_a[{clf['max_dim']}];",
        f"    int8_t buf_b[{clf['max_dim']}];",
    ]
    for li, l in enumerate(clf["layers"]):
        src = "input_q" if li == 0 else ("buf_a" if li % 2 == 1 else "buf_b")
        dst = "output_logits_q" if li == len(clf["layers"]) - 1 else ("buf_b" if li % 2 == 1 else "buf_a")
        lines.append(
            f"    aiDenseInt8Layer({src}, {l['in_dim']}, {dst}, {l['out_dim']}, "
            f"kClfLayer{li}Weights, kClfLayer{li}Biases, kClfLayer{li}Scales, "
            f"{l['in_zp']}, {l['out_zp']}, {l['act_min']});"
        )

    lines += [
        "}",
        "",
        "#endif  // BLACKBOX_MODEL_DATA_V2_H_",
        "",
    ]
    output_path.write_text("\n".join(lines), encoding="utf-8")
    return {
        "ae_weight_bytes": ae["weight_bytes"],
        "clf_weight_bytes": clf["weight_bytes"],
        "total_weight_bytes": total_bytes,
        "latent_threshold": latent["threshold"],
    }


def _export_model_cpp_header(
    model_bytes: bytes, output_path: Path, array_name: str
) -> None:
    """Write a TFLite flatbuffer as a C++ constexpr array header (model_data_v2.h)."""
    hex_bytes = [f"0x{b:02x}" for b in model_bytes]
    lines = [
        "#ifndef BLACKBOX_MODEL_DATA_V2_H_",
        "#define BLACKBOX_MODEL_DATA_V2_H_",
        "",
        "// AUTO-GENERATED by src/esp32_prep.py — DO NOT EDIT MANUALLY",
        f"// {len(FEATURE_COLUMNS)}-Feature Car ECU INT8 Autoencoder — {len(FEATURE_COLUMNS)}->{ENCODER_HIDDEN_UNITS}->{BOTTLENECK_UNITS}->{DECODER_HIDDEN_UNITS}->{len(FEATURE_COLUMNS)}",
        "// Features: temperature_c, vibration_g, accel_mag_g, voltage_v, current_a",
        f"constexpr unsigned int {array_name}_len = {len(model_bytes)};",
        f"alignas(8) constexpr unsigned char {array_name}[] = {{",
    ]
    for i in range(0, len(hex_bytes), 12):
        lines.append("  " + ", ".join(hex_bytes[i: i + 12]) + ",")
    lines += ["};", "", "#endif  // BLACKBOX_MODEL_DATA_V2_H_", ""]
    output_path.write_text("\n".join(lines), encoding="utf-8")


def check_tflm_compatibility_and_memory(tflite_path: Path) -> Dict:
    """
    Inspect TFLite operators and tensor sizes.
    Checks TFLM op support and estimates ESP32-WROOM-32 Flash + SRAM requirements.
    """
    interpreter = tf.lite.Interpreter(
        model_path=str(tflite_path),
        experimental_op_resolver_type=tf.lite.experimental.OpResolverType.BUILTIN_WITHOUT_DEFAULT_DELEGATES,
    )
    interpreter.allocate_tensors()

    ops_used: List[str] = []
    if hasattr(interpreter, "_get_ops_details"):
        for op in interpreter._get_ops_details():
            op_name = str(op.get("op_name", "UNKNOWN"))
            if op_name not in ops_used:
                ops_used.append(op_name)

    unsupported_ops    = [op for op in ops_used if op not in TFLM_SUPPORTED_OPS]
    unexpected_ops     = [op for op in ops_used if op not in EXPECTED_OPS]
    ops_compatible     = len(ops_used) > 0 and len(unsupported_ops) == 0

    tensor_details     = interpreter.get_tensor_details()
    total_tensor_bytes = 0
    for t in tensor_details:
        shape = t.get("shape", [])
        dtype = np.dtype(t.get("dtype", np.float32))
        total_tensor_bytes += (int(np.prod(shape)) if len(shape) > 0 else 1) * dtype.itemsize

    estimated_arena    = max(2048, total_tensor_bytes * 2)
    estimated_sram     = estimated_arena + TFLM_RUNTIME_OVERHEAD_BYTES
    model_flash        = tflite_path.stat().st_size

    return {
        "model_file":                    str(tflite_path),
        "operators_detected":            ops_used,
        "unsupported_tflm_ops":          unsupported_ops,
        "unexpected_ops_for_autoencoder": unexpected_ops,
        "tflm_ops_statically_compatible": ops_compatible,
        "esp32_hardware_verified":        False,
        "memory_estimates": {
            "model_flash_bytes":          model_flash,
            "model_flash_kb":             round(model_flash / 1024.0, 3),
            "esp32_flash_limit_kb":       round(ESP32_FLASH_BYTES / 1024.0, 1),
            "total_tensor_buffer_bytes":  total_tensor_bytes,
            "estimated_tensor_arena_bytes": estimated_arena,
            "tflm_runtime_overhead_bytes":  TFLM_RUNTIME_OVERHEAD_BYTES,
            "estimated_total_sram_bytes":   estimated_sram,
            "estimated_total_sram_kb":      round(estimated_sram / 1024.0, 2),
            "esp32_usable_dram_kb":         round(ESP32_USABLE_DRAM_BYTES / 1024.0, 1),
            "esp32_total_sram_kb":          round(ESP32_TOTAL_SRAM_BYTES / 1024.0, 1),
            "fits_usable_dram":             estimated_sram < ESP32_USABLE_DRAM_BYTES,
            "fits_flash":                   model_flash < ESP32_FLASH_BYTES,
        },
    }


def evaluate_tflite_int8(
    int8_path:  Path,
    scaler:     SensorScaler,
    threshold:  float,
    test_df:    pd.DataFrame,
) -> Dict:
    """Run the INT8 quantized TFLite model on the simulated test set to verify accuracy."""
    interpreter = tf.lite.Interpreter(model_path=str(int8_path))
    interpreter.allocate_tensors()

    in_det  = interpreter.get_input_details()[0]
    out_det = interpreter.get_output_details()[0]
    in_scale, in_zp   = in_det["quantization"]
    out_scale, out_zp = out_det["quantization"]

    x_test_scaled = scaler.transform(test_df[FEATURE_COLUMNS].to_numpy(dtype=np.float32))
    y_true        = test_df["label"].to_numpy(dtype=int)

    reconstructed = np.zeros_like(x_test_scaled, dtype=np.float32)
    for i, sample in enumerate(x_test_scaled):
        q_in = np.clip(np.round(sample / in_scale + in_zp), -128, 127).astype(np.int8)
        interpreter.set_tensor(in_det["index"], np.expand_dims(q_in, axis=0))
        interpreter.invoke()
        q_out           = interpreter.get_tensor(out_det["index"])[0]
        reconstructed[i] = (q_out.astype(np.float32) - out_zp) * out_scale

    mse_scores = compute_reconstruction_mse(x_test_scaled, reconstructed)
    y_pred     = (mse_scores > threshold).astype(int)
    metrics    = _compute_binary_metrics(y_true, y_pred)
    metrics["quantization_params"] = {
        "input_scale":  float(in_scale),  "input_zero_point":  int(in_zp),
        "output_scale": float(out_scale), "output_zero_point": int(out_zp),
    }
    return metrics


def evaluate_classifier_int8(
    clf_int8_path: Path,
    x_clf_test:    np.ndarray,
    y_true_cls:    np.ndarray,
) -> Dict:
    """Evaluate the quantized 8-class INT8 Fault Classifier against true scenario labels."""
    interp = tf.lite.Interpreter(
        model_path=str(clf_int8_path),
        experimental_op_resolver_type=tf.lite.experimental.OpResolverType.BUILTIN_WITHOUT_DEFAULT_DELEGATES,
    )
    interp.allocate_tensors()
    in_det = interp.get_input_details()[0]
    out_det = interp.get_output_details()[0]
    in_s, in_z = in_det["quantization"]

    preds = np.zeros(len(x_clf_test), dtype=np.int32)
    for i, sample in enumerate(x_clf_test):
        q_in = np.clip(np.round(sample / in_s + in_z), -128, 127).astype(np.int8)
        interp.set_tensor(in_det["index"], np.expand_dims(q_in, axis=0))
        interp.invoke()
        q_logits = interp.get_tensor(out_det["index"])[0]
        preds[i] = int(np.argmax(q_logits))

    overall_acc = round(float(np.mean(preds == y_true_cls)), 4)
    per_class = {
        FAULT_CLASS_NAMES[c]: round(float(np.mean(preds[y_true_cls == c] == c)), 4)
        for c in range(len(FAULT_CLASS_NAMES)) if np.any(y_true_cls == c)
    }
    return {
        "int8_classifier_accuracy": overall_acc,
        "int8_per_class_recall": per_class,
        "binary_detection_from_clf": _compute_binary_metrics(
            (y_true_cls > 0).astype(int), (preds > 0).astype(int)
        ),
    }


def _verify_bare_metal_bit_exact(tflite_path: Path, rng_seed: int) -> int:
    """Verify NumPy bare-metal kernel matches TFLite Interpreter with 0 INT8 element diff."""
    meta = _extract_int8_dense_model(tflite_path)
    interp = tf.lite.Interpreter(
        model_path=str(tflite_path),
        experimental_op_resolver_type=tf.lite.experimental.OpResolverType.BUILTIN_WITHOUT_DEFAULT_DELEGATES,
    )
    interp.allocate_tensors()
    in_det = interp.get_input_details()[0]
    out_det = interp.get_output_details()[0]
    rng = np.random.default_rng(rng_seed)
    max_diff = 0
    for _ in range(300):
        q_in = rng.integers(-128, 128, size=meta["layers"][0]["in_dim"], dtype=np.int8)
        interp.set_tensor(in_det["index"], np.expand_dims(q_in, axis=0))
        interp.invoke()
        ref = interp.get_tensor(out_det["index"])[0].astype(np.int32)
        bare, _ = _run_bare_dense_int8(meta["layers"], q_in)
        diff = int(np.max(np.abs(ref - bare.astype(np.int32))))
        if diff > max_diff:
            max_diff = diff
    return max_diff


def prepare_esp32_artifacts(
    keras_model:      tf.keras.Model,
    scaler:           SensorScaler,
    threshold:        float,
    x_train_scaled:   np.ndarray,
    test_df:          pd.DataFrame,
    classifier_model: tf.keras.Model | None = None,
    x_clf_rep:        np.ndarray | None = None,
    models_dir:       Path = MODELS_DIR,
    outputs_dir:      Path = OUTPUTS_DIR,
) -> Dict:
    """
    Full ESP32 preparation pipeline:
    1. Convert Autoencoder + Fault Classifier to INT8 TFLite
    2. Compute 8D INT8 Bottleneck Latent Manifold stats
    3. Export dual-model bare-metal model_data_v2.h and scaler_v2.h
    4. Verify bit-exactness (0 INT8 diff) & evaluate hybrid ensemble accuracy
    """
    outputs_dir.mkdir(parents=True, exist_ok=True)
    paths = convert_to_tflite(keras_model, x_train_scaled, models_dir=models_dir)

    if classifier_model is None:
        clf_path = models_dir / "classifier.keras"
        if not clf_path.exists():
            raise FileNotFoundError("classifier.keras not found; run train_fault_classifier() first.")
        classifier_model = tf.keras.models.load_model(clf_path)

    if x_clf_rep is None:
        from src.data_generator import _generate_anomaly_scenario
        from src.model import compute_sequence_ema_deltas
        rep_rng = np.random.default_rng(777)
        rep_parts = [extract_classifier_features(x_train_scaled[:500])]
        for sc in FAULT_CLASS_NAMES[1:]:
            df_sc = _generate_anomaly_scenario(rep_rng, 150, sc)
            xs = scaler.transform(df_sc[FEATURE_COLUMNS].to_numpy(dtype=np.float32))
            dt_s, dv_s = compute_sequence_ema_deltas(xs) if sc == "gradual_thermal_drift" else (None, None)
            rep_parts.append(extract_classifier_features(xs, dt_s, dv_s))
        x_clf_rep = np.vstack(rep_parts)
        rep_rng.shuffle(x_clf_rep)
    clf_int8_path = convert_classifier_to_tflite(classifier_model, x_clf_rep, models_dir=models_dir)
    paths["clf_int8_path"] = clf_int8_path

    model_h_path = models_dir / "model_data_v2.h"
    export_stats = _export_bare_metal_int8_header(
        paths["int8_path"], clf_int8_path, x_train_scaled, model_h_path
    )
    paths["model_h_path"] = model_h_path

    ae_diff  = _verify_bare_metal_bit_exact(paths["int8_path"], rng_seed=11)
    clf_diff = _verify_bare_metal_bit_exact(clf_int8_path, rng_seed=22)

    fp32_check   = check_tflm_compatibility_and_memory(paths["fp32_path"])
    int8_check   = check_tflm_compatibility_and_memory(paths["int8_path"])
    int8_metrics = evaluate_tflite_int8(paths["int8_path"], scaler, threshold, test_df)

    # Evaluate classifier on test set scenarios (with causal EMA within each scenario slice)
    x_test_scaled = scaler.transform(test_df[FEATURE_COLUMNS].to_numpy(dtype=np.float32))
    dt_te = np.zeros(len(x_test_scaled), dtype=np.float32)
    dv_te = np.zeros(len(x_test_scaled), dtype=np.float32)
    from src.model import compute_sequence_ema_deltas
    for sc in test_df["scenario"].unique():
        mask = (test_df["scenario"] == sc).to_numpy()
        if sc == "gradual_thermal_drift":
            edt, edv = compute_sequence_ema_deltas(x_test_scaled[mask])
            dt_te[mask] = edt
            dv_te[mask] = edv
    x_clf_test = extract_classifier_features(x_test_scaled, dt_te, dv_te)
    class_map = {sc: idx + 1 for idx, sc in enumerate(FAULT_CLASS_NAMES[1:])}
    class_map["normal"] = 0
    y_true_cls = test_df["scenario"].map(class_map).to_numpy(dtype=np.int32)
    clf_eval = evaluate_classifier_int8(clf_int8_path, x_clf_test, y_true_cls)

    # Export scaler C++ header to firmware directories
    scaler.export_cpp_header(models_dir / "scaler_v2.h", feature_count=len(FEATURE_COLUMNS))

    import shutil
    fw_dirs = [
        PROJECT_ROOT / "firmware" / "BlackBox_Firmware",
        PROJECT_ROOT / "firmware",
    ]
    for fw_dir in fw_dirs:
        if fw_dir.exists():
            fw_scaler_h = fw_dir / "scaler_v2.h"
            fw_model_h  = fw_dir / "model_data_v2.h"
            shutil.copy2(str(models_dir / "scaler_v2.h"), str(fw_scaler_h))
            shutil.copy2(str(model_h_path),               str(fw_model_h))
            print(f"[ESP32] Copied scaler_v2.h → {fw_scaler_h}")
            print(f"[ESP32] Copied model_data_v2.h → {fw_model_h}")

    report = {
        "features":                        FEATURE_COLUMNS,
        "architecture":                    (
            f"Dual-Model Bare-Metal INT8: AE({len(FEATURE_COLUMNS)}->{ENCODER_HIDDEN_UNITS}->"
            f"{BOTTLENECK_UNITS}->{DECODER_HIDDEN_UNITS}->{len(FEATURE_COLUMNS)}) + "
            f"Clf(10->{CLF_HIDDEN_1_UNITS}->{CLF_HIDDEN_2_UNITS}->{len(FAULT_CLASS_NAMES)}) + "
            f"Latent Mahalanobis({BOTTLENECK_UNITS}D)"
        ),
        "threshold_mse":                   threshold,
        "bare_metal_weights":              export_stats,
        "bare_metal_max_int8_diff":        {"autoencoder": ae_diff, "classifier": clf_diff},
        "artifacts":                       {k: str(v) for k, v in paths.items()},
        "int8_quantized_test_metrics":     int8_metrics,
        "int8_classifier_test_metrics":    clf_eval,
        "fp32_esp32_check":                fp32_check,
        "int8_esp32_check":                int8_check,
    }
    report_path = outputs_dir / "esp32_readiness_report.json"
    report_path.write_text(json.dumps(report, indent=2), encoding="utf-8")

    print(f"\n[ESP32] Bare-metal weights: AE={export_stats['ae_weight_bytes']} B + CLF={export_stats['clf_weight_bytes']} B = {export_stats['total_weight_bytes']} B (zero TFLM)")
    print(f"[ESP32] Bit-exact INT8 diff: AE={ae_diff}, CLF={clf_diff}")
    print(f"[ESP32] AE INT8 acc={int8_metrics['accuracy']} F1={int8_metrics.get('f1_score', 'N/A')} | CLF 8-class acc={clf_eval['int8_classifier_accuracy']}")

    return report
