"""
Autonomous Black-Box – TinyML Anomaly Detection
Main pipeline orchestrator:
  1. Generate simulated (synthetic) normal & abnormal sensor datasets
  2. Train lightweight Autoencoder on normal data & calibrate validation threshold
  3. Evaluate on normal + 4 abnormal scenarios (Accuracy, Precision, Recall, FPR)
  4. Convert to TFLite (Float32 & INT8), verify INT8 accuracy, check TFLM ops & ESP32 memory
  5. Profile resource usage (file size, RAM, CPU, latency, parameter count)
"""

import json

from src.config import DATA_DIR, FEATURE_COLUMNS, MODELS_DIR, OUTPUTS_DIR, RANDOM_SEED
from src.data_generator import generate_datasets
from src.esp32_prep import prepare_esp32_artifacts
from src.evaluate import evaluate_model
from src.profiler import profile_models
from src.train import train_and_calibrate


def main() -> None:
    print("=" * 72)
    print("Autonomous Black-Box - TinyML Anomaly Detection Pipeline")
    print("NOTICE: All sensor data used here is SIMULATED (synthetic), NOT real.")
    print("=" * 72)

    # Step 1: Data generation
    print("\n[1/5] Generating simulated sensor datasets...")
    train_df, val_df, test_df, data_paths = generate_datasets(
        seed=RANDOM_SEED, output_dir=DATA_DIR
    )
    print(f"  Train (normal only): {len(train_df)} rows")
    print(f"  Val   (normal only): {len(val_df)} rows")
    print(f"  Test  (mixed):       {len(test_df)} rows")

    # Step 2: Model training & validation threshold calibration
    print("\n[2/5] Training Autoencoder on normal data & calibrating threshold...")
    model, scaler, threshold, train_info = train_and_calibrate(
        train_df, val_df, models_dir=MODELS_DIR, seed=RANDOM_SEED
    )
    print(f"  Epochs trained: {train_info['epochs_trained']}")
    print(f"  Calibrated MSE threshold (99th pct val): {threshold:.6f}")

    # Step 3: Scenario testing & metrics
    print("\n[3/5] Evaluating model against normal and abnormal test scenarios...")
    eval_report = evaluate_model(
        model, scaler, threshold, test_df, outputs_dir=OUTPUTS_DIR
    )
    overall = eval_report["overall_metrics"]
    print(
        f"  Overall -> Accuracy: {overall['accuracy']:.4f}, "
        f"Precision: {overall['precision']:.4f}, "
        f"Recall: {overall['recall']:.4f}, "
        f"FPR: {overall['false_positive_rate']:.4f}"
    )
    print("  Per-scenario breakdown:")
    for scen, stats in eval_report["per_scenario_breakdown"].items():
        print(f"    - {scen}: {stats}")

    # Step 4: TFLite conversion, INT8 quantization, TFLM op & ESP32 memory check
    print("\n[4/5] Converting to TFLite (Float32 & INT8) & checking ESP32 readiness...")
    x_train_scaled = scaler.transform(train_df[FEATURE_COLUMNS].to_numpy())
    esp32_report = prepare_esp32_artifacts(
        model,
        scaler,
        threshold,
        x_train_scaled,
        test_df,
        models_dir=MODELS_DIR,
        outputs_dir=OUTPUTS_DIR,
    )
    int8_metrics = esp32_report["int8_quantized_test_metrics"]
    int8_check = esp32_report["int8_esp32_check"]
    print(
        f"  INT8 TFLite Test -> Accuracy: {int8_metrics['accuracy']:.4f}, "
        f"Precision: {int8_metrics['precision']:.4f}, "
        f"Recall: {int8_metrics['recall']:.4f}, "
        f"FPR: {int8_metrics['false_positive_rate']:.4f}"
    )
    print(f"  INT8 Operators: {int8_check['operators_detected']}")
    print(
        f"  TFLM Ops Statically Compatible: {int8_check['tflm_ops_statically_compatible']} "
        f"(ESP32 Hardware Verified: {int8_check['esp32_hardware_verified']})"
    )
    mem = int8_check["memory_estimates"]
    print(
        f"  ESP32 Estimates (INT8) -> Flash: {mem['model_flash_kb']} KB / {mem['esp32_flash_limit_kb']} KB, "
        f"SRAM: {mem['estimated_total_sram_kb']} KB / {mem['esp32_usable_dram_kb']} KB usable DRAM"
    )

    # Step 5: Resource profiling
    print("\n[5/5] Profiling resource usage (size, RAM, CPU, latency, params)...")
    profile_report = profile_models(
        keras_model=model,
        keras_path=MODELS_DIR / "autoencoder.keras",
        tflite_fp32_path=MODELS_DIR / "autoencoder_fp32.tflite",
        tflite_int8_path=MODELS_DIR / "autoencoder_int8.tflite",
        sample_input=x_train_scaled,
        outputs_dir=OUTPUTS_DIR,
    )
    print(f"  Parameters: {profile_report['parameter_count']}")
    print(f"  Float32 TFLite: {profile_report['tflite_float32']}")
    print(f"  INT8 TFLite:    {profile_report['tflite_int8']}")

    print("\nPipeline complete. Reports saved to:", OUTPUTS_DIR)
    print(json.dumps({"data_paths": data_paths}, indent=2))


if __name__ == "__main__":
    main()
