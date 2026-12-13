"""
Resource profiling module: measures model file size, parameter count,
inference latency, CPU usage, and RAM usage during inference.
"""

import json
import os
import time
import tracemalloc
from pathlib import Path
from typing import Dict

import numpy as np
import psutil
import tensorflow as tf

from src.config import OUTPUTS_DIR, PROFILE_TIMED_RUNS, PROFILE_WARMUP_RUNS


def _profile_tflite_interpreter(
    tflite_path: Path, sample_input: np.ndarray
) -> Dict[str, object]:
    """Benchmark a TFLite model (Float32 or INT8) for latency, RAM, and CPU usage."""
    interpreter = tf.lite.Interpreter(model_path=str(tflite_path))
    interpreter.allocate_tensors()

    input_details = interpreter.get_input_details()[0]
    output_details = interpreter.get_output_details()[0]

    # Prepare single-sample input matching the interpreter's expected dtype/quantization
    x = sample_input[:1].astype(np.float32)
    if input_details["dtype"] == np.int8:
        scale, zero_point = input_details["quantization"]
        x_in = np.round(x / scale + zero_point).astype(np.int8)
    else:
        x_in = x

    # Warmup runs
    for _ in range(PROFILE_WARMUP_RUNS):
        interpreter.set_tensor(input_details["index"], x_in)
        interpreter.invoke()
        _ = interpreter.get_tensor(output_details["index"])

    process = psutil.Process(os.getpid())
    rss_before = process.memory_info().rss
    cpu_times_before = process.cpu_times()
    tracemalloc.start()

    t_start = time.perf_counter()
    for _ in range(PROFILE_TIMED_RUNS):
        interpreter.set_tensor(input_details["index"], x_in)
        interpreter.invoke()
        _ = interpreter.get_tensor(output_details["index"])
    t_end = time.perf_counter()

    current_py_mem, peak_py_mem = tracemalloc.get_traced_memory()
    tracemalloc.stop()
    cpu_times_after = process.cpu_times()
    rss_after = process.memory_info().rss

    elapsed_s = t_end - t_start
    avg_latency_ms = (elapsed_s / PROFILE_TIMED_RUNS) * 1000.0
    cpu_time_s = (cpu_times_after.user - cpu_times_before.user) + (
        cpu_times_after.system - cpu_times_before.system
    )
    cpu_util_pct = (cpu_time_s / elapsed_s) * 100.0 if elapsed_s > 0 else 0.0

    return {
        "file_size_bytes": tflite_path.stat().st_size,
        "file_size_kb": round(tflite_path.stat().st_size / 1024.0, 3),
        "avg_inference_time_ms": round(avg_latency_ms, 5),
        "timed_runs": PROFILE_TIMED_RUNS,
        "process_rss_mb": round(rss_after / (1024.0 * 1024.0), 2),
        "rss_delta_kb": round((rss_after - rss_before) / 1024.0, 2),
        "python_peak_traced_ram_kb": round(peak_py_mem / 1024.0, 2),
        "cpu_utilization_pct_single_core": round(cpu_util_pct, 2),
    }


def profile_models(
    keras_model: tf.keras.Model,
    keras_path: Path,
    tflite_fp32_path: Path,
    tflite_int8_path: Path,
    sample_input: np.ndarray,
    outputs_dir: Path = OUTPUTS_DIR,
) -> Dict[str, object]:
    """Profile parameter count, file sizes, inference latency, RAM, and CPU usage."""
    outputs_dir.mkdir(parents=True, exist_ok=True)

    trainable_params = int(
        np.sum([np.prod(v.shape) for v in keras_model.trainable_weights])
    )
    non_trainable_params = int(
        np.sum([np.prod(v.shape) for v in keras_model.non_trainable_weights])
    )

    profile_report = {
        "parameter_count": {
            "total": int(keras_model.count_params()),
            "trainable": trainable_params,
            "non_trainable": non_trainable_params,
        },
        "keras_model": {
            "file_size_bytes": keras_path.stat().st_size,
            "file_size_kb": round(keras_path.stat().st_size / 1024.0, 3),
        },
        "tflite_float32": _profile_tflite_interpreter(tflite_fp32_path, sample_input),
        "tflite_int8": _profile_tflite_interpreter(tflite_int8_path, sample_input),
    }

    report_path = outputs_dir / "resource_profile.json"
    report_path.write_text(json.dumps(profile_report, indent=2), encoding="utf-8")
    return profile_report
