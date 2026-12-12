"""
BlackBox AI — Test Vector Generator
=====================================
Generates deterministic test vectors from the same distributions used in
training, with known expected outcomes.

Output: data/test_vectors.json
  - normal_vectors:  100 inputs that MUST produce MSE < threshold (T03)
  - anomaly_vectors: 20 inputs per scenario that MUST produce MSE > threshold (T04)
  - cross_check_vectors: 100 inputs with both FP32 and INT8 MSE pre-computed (T05)

These vectors are fixed (seed=42) so they can be re-used across Python and
ESP32 Serial output comparisons without re-generating.

Usage:
    python generate_test_vectors.py

The output file is loaded automatically by validate_esp32.py.
"""

import json
import sys
from pathlib import Path
from typing import Dict, List

import numpy as np
import tensorflow as tf

# ---------------------------------------------------------------------------
# Paths
# ---------------------------------------------------------------------------
PROJECT_ROOT = Path(__file__).resolve().parent
MODELS_V2    = PROJECT_ROOT / "models" / "v2"
INT8_PATH    = MODELS_V2 / "v2_wider_12_2_12_int8.tflite"
FP32_PATH    = MODELS_V2 / "v2_wider_12_2_12_fp32.tflite"
SCALER_PATH  = MODELS_V2 / "scaler_v2.json"
THRESHOLD_PATH = MODELS_V2 / "threshold_v2.json"
OUTPUT_PATH  = PROJECT_ROOT / "data" / "test_vectors.json"

ANOMALY_THRESHOLD = 0.008533
NUM_FEATURES      = 3

# ---------------------------------------------------------------------------
# Helpers (identical logic to validate_esp32.py — keep in sync)
# ---------------------------------------------------------------------------
def _load_scaler():
    payload = json.loads(SCALER_PATH.read_text())
    return (
        np.array(payload["data_min"],   dtype=np.float32),
        np.array(payload["data_range"], dtype=np.float32),
    )


def _scale(x, data_min, data_range):
    return (x.astype(np.float32) - data_min) / data_range


def _run_fp32(interp, scaled):
    in_det  = interp.get_input_details()[0]
    out_det = interp.get_output_details()[0]
    interp.set_tensor(in_det["index"], scaled.reshape(1, NUM_FEATURES))
    interp.invoke()
    recon = interp.get_tensor(out_det["index"])[0]
    return float(np.mean(np.square(scaled - recon)))


def _run_int8(interp, scaled):
    in_det  = interp.get_input_details()[0]
    out_det = interp.get_output_details()[0]
    in_scale, in_zp   = in_det["quantization"]
    out_scale, out_zp = out_det["quantization"]
    q_in  = np.clip(np.round(scaled / in_scale + in_zp), -128, 127).astype(np.int8)
    interp.set_tensor(in_det["index"], q_in.reshape(1, NUM_FEATURES))
    interp.invoke()
    q_out = interp.get_tensor(out_det["index"])[0]
    recon = (q_out.astype(np.float32) - out_zp) * out_scale
    return float(np.mean(np.square(scaled - recon)))


def _normal_raw(rng, n):
    load   = rng.uniform(0.15, 0.85, size=n)
    temp_c = 31.0 + 26.0 * load + rng.normal(0.0, 1.2, size=n)
    vib_g  = np.clip(0.10 + 0.55 * load + rng.normal(0.0, 0.035, size=n), 0.02, None)
    volt_v = 16.45 - 1.75 * load + rng.normal(0.0, 0.08, size=n)
    return np.stack([temp_c, vib_g, volt_v], axis=1).astype(np.float32)


# ---------------------------------------------------------------------------
# Main
# ---------------------------------------------------------------------------
def main():
    OUTPUT_PATH.parent.mkdir(parents=True, exist_ok=True)

    for p in [INT8_PATH, FP32_PATH, SCALER_PATH]:
        if not p.exists():
            print(f"[ERROR] Required file missing: {p}")
            return 1

    data_min, data_range = _load_scaler()

    interp_int8 = tf.lite.Interpreter(
        model_path=str(INT8_PATH),
        experimental_op_resolver_type=tf.lite.experimental.OpResolverType.BUILTIN_WITHOUT_DEFAULT_DELEGATES,
    )
    interp_int8.allocate_tensors()

    interp_fp32 = tf.lite.Interpreter(
        model_path=str(FP32_PATH),
        experimental_op_resolver_type=tf.lite.experimental.OpResolverType.BUILTIN_WITHOUT_DEFAULT_DELEGATES,
    )
    interp_fp32.allocate_tensors()

    rng = np.random.default_rng(42)

    # ------------------------------------------------------------------
    # Normal vectors (T03) — 100 samples from normal distribution
    # ------------------------------------------------------------------
    print("Generating normal vectors (T03)...")
    normal_raw = _normal_raw(rng, 100)
    normal_vectors: List[Dict] = []
    for sample in normal_raw:
        scaled = _scale(sample, data_min, data_range)
        mse_fp32 = _run_fp32(interp_fp32, scaled)
        mse_int8 = _run_int8(interp_int8, scaled)
        normal_vectors.append({
            "features": {
                "temperature_c": float(sample[0]),
                "vibration_g":   float(sample[1]),
                "voltage_v":     float(sample[2]),
            },
            "scaled": scaled.tolist(),
            "expected_label": 0,
            "expected_status": "NORMAL",
            "fp32_mse": mse_fp32,
            "int8_mse": mse_int8,
            "fp32_flagged": mse_fp32 > ANOMALY_THRESHOLD,
            "int8_flagged": mse_int8 > ANOMALY_THRESHOLD,
        })

    n_fp32_fp = sum(1 for v in normal_vectors if v["fp32_flagged"])
    n_int8_fp = sum(1 for v in normal_vectors if v["int8_flagged"])
    print(f"  Normal vectors: {len(normal_vectors)}  "
          f"FP32 false-positives: {n_fp32_fp}/100  "
          f"INT8 false-positives: {n_int8_fp}/100")

    # ------------------------------------------------------------------
    # Anomaly vectors (T04) — 20 per scenario
    # ------------------------------------------------------------------
    print("Generating anomaly vectors (T04)...")
    anomaly_vectors: List[Dict] = []
    baseline_raw = _normal_raw(rng, 80)  # 20 × 4 scenarios

    scenario_configs = [
        ("sudden_temp_increase",  {"temp_add": (18.0, 42.0), "vib_add": None, "volt_add": None}),
        ("abnormal_vibration",    {"temp_add": None, "vib_add": (0.65, 2.0), "volt_add": None}),
        ("sudden_voltage_drop",   {"temp_add": None, "vib_add": None, "volt_sub": (2.2, 5.0)}),
        ("multiple_simultaneous", {"temp_add": (15.0, 35.0), "vib_add": (0.55, 1.6), "volt_sub": (1.8, 4.0)}),
    ]

    for s_idx, (scenario, cfg) in enumerate(scenario_configs):
        base = baseline_raw[s_idx * 20 : (s_idx + 1) * 20].copy()
        if cfg.get("temp_add"):
            lo, hi = cfg["temp_add"]
            base[:, 0] += rng.uniform(lo, hi, size=20).astype(np.float32)
        if cfg.get("vib_add"):
            lo, hi = cfg["vib_add"]
            base[:, 1] += rng.uniform(lo, hi, size=20).astype(np.float32)
        if cfg.get("volt_sub"):
            lo, hi = cfg["volt_sub"]
            base[:, 2] -= rng.uniform(lo, hi, size=20).astype(np.float32)

        for sample in base:
            scaled = _scale(sample, data_min, data_range)
            mse_fp32 = _run_fp32(interp_fp32, scaled)
            mse_int8 = _run_int8(interp_int8, scaled)
            anomaly_vectors.append({
                "scenario": scenario,
                "features": {
                    "temperature_c": float(sample[0]),
                    "vibration_g":   float(sample[1]),
                    "voltage_v":     float(sample[2]),
                },
                "scaled": scaled.tolist(),
                "expected_label": 1,
                "expected_status": "ANOMALY",
                "fp32_mse": mse_fp32,
                "int8_mse": mse_int8,
                "fp32_flagged": mse_fp32 > ANOMALY_THRESHOLD,
                "int8_flagged": mse_int8 > ANOMALY_THRESHOLD,
            })

    for scenario, _ in scenario_configs:
        svecs = [v for v in anomaly_vectors if v["scenario"] == scenario]
        n_fp32 = sum(1 for v in svecs if v["fp32_flagged"])
        n_int8 = sum(1 for v in svecs if v["int8_flagged"])
        print(f"  {scenario}: FP32 detected {n_fp32}/20  INT8 detected {n_int8}/20")

    # ------------------------------------------------------------------
    # Cross-check vectors (T05) — 100 samples covering full operating range
    # ------------------------------------------------------------------
    print("Generating cross-check vectors (T05)...")
    rng2 = np.random.default_rng(2025)
    n_cc = 100
    load = rng2.uniform(0.0, 1.0, size=n_cc)
    cc_raw = np.stack([
        (31.0 + 26.0 * load + rng2.normal(0.0, 2.0, size=n_cc)).astype(np.float32),
        np.clip(0.10 + 0.55 * load + rng2.normal(0.0, 0.05, size=n_cc), 0.01, None).astype(np.float32),
        (16.45 - 1.75 * load + rng2.normal(0.0, 0.1, size=n_cc)).astype(np.float32),
    ], axis=1)

    cross_check_vectors: List[Dict] = []
    for sample in cc_raw:
        scaled = _scale(sample, data_min, data_range)
        mse_fp32 = _run_fp32(interp_fp32, scaled)
        mse_int8 = _run_int8(interp_int8, scaled)
        cross_check_vectors.append({
            "features": {
                "temperature_c": float(sample[0]),
                "vibration_g":   float(sample[1]),
                "voltage_v":     float(sample[2]),
            },
            "scaled": scaled.tolist(),
            "fp32_mse": mse_fp32,
            "int8_mse": mse_int8,
            "fp32_decision": "ANOMALY" if mse_fp32 > ANOMALY_THRESHOLD else "NORMAL",
            "int8_decision": "ANOMALY" if mse_int8 > ANOMALY_THRESHOLD else "NORMAL",
        })

    decisions_match = sum(1 for v in cross_check_vectors
                          if v["fp32_decision"] == v["int8_decision"])
    print(f"  Cross-check vectors: {n_cc}  Decision agreement: {decisions_match}/{n_cc}")

    # ------------------------------------------------------------------
    # Write output
    # ------------------------------------------------------------------
    output = {
        "_meta": {
            "description": "Deterministic test vectors for BlackBox AI ESP32 validation",
            "threshold_mse": ANOMALY_THRESHOLD,
            "model": "v2_wider_12_2_12  (3->12->2->12->3 INT8)",
            "features": ["temperature_c", "vibration_g", "voltage_v"],
            "seed": 42,
            "normal_count": len(normal_vectors),
            "anomaly_count": len(anomaly_vectors),
            "cross_check_count": len(cross_check_vectors),
            "tests_covered": ["T03", "T04", "T05"],
        },
        "normal_vectors":        normal_vectors,
        "anomaly_vectors":       anomaly_vectors,
        "cross_check_vectors":   cross_check_vectors,
    }

    OUTPUT_PATH.write_text(json.dumps(output, indent=2), encoding="utf-8")
    print(f"\nWrote {OUTPUT_PATH}")
    print(f"  {len(normal_vectors)} normal  |  "
          f"{len(anomaly_vectors)} anomaly  |  "
          f"{len(cross_check_vectors)} cross-check")
    return 0


if __name__ == "__main__":
    sys.exit(main())
