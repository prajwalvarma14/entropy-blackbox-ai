"""
Synthetic sensor data generator for the 5-Feature Car ECU TinyML Anomaly Detection model.

Feature set (car ECU context):
  [0] temperature_c   — engine/coolant temperature (°C)
  [1] vibration_g     — engine/wheel vibration RMS (g)
  [2] accel_mag_g     — total acceleration magnitude (g)
  [3] voltage_v       — 12V battery / alternator voltage (V)
  [4] current_a       — electrical load current (A)

7 Anomaly Scenarios:
  engine_overheat       — temperature spike (critical car fault)
  wheel_vibration       — severe vibration (wheel/tyre/driveshaft fault)
  battery_low           — voltage drop (alternator / battery fault)
  electrical_overcurrent — current spike (short circuit / relay fault)
  suspension_shock      — accel_mag spike (suspension / road impact)
  multiple_simultaneous — all features anomalous (catastrophic fault)
  gradual_thermal_drift — slow temperature rise (thermostat / coolant leak)

IMPORTANT: All data is SYNTHETIC/SIMULATED — not real vehicle measurements.
"""

import json
from pathlib import Path
from typing import Dict, Tuple

import numpy as np
import pandas as pd

from src.config import (
    ANOMALY_SCENARIOS,
    DATA_DIR,
    FEATURE_COLUMNS,
    NUM_TEST_NORMAL,
    NUM_TEST_PER_ANOMALY_SCENARIO,
    NUM_TRAIN_NORMAL,
    NUM_VAL_NORMAL,
    RANDOM_SEED,
)

DATA_SOURCE_LABEL = "SIMULATED_SYNTHETIC_NOT_REAL_MEASUREMENTS"


def _generate_normal_samples(rng: np.random.Generator, n_samples: int) -> pd.DataFrame:
    """
    Generate simulated normal car operating readings with realistic coupling.

    A latent load factor (representing normal acceleration, cruise, braking) couples
    all 5 sensors so the autoencoder learns joint normal distributions, not independent ranges.

    Normal ranges (car ECU context):
      temperature_c : 70–95°C  (warm engine, normal thermostat)
      vibration_g   : 0.04–0.60g RMS (idle to motorway driving)
      accel_mag_g   : 0.90–1.10g    (near 1g at rest, mild road variation)
      voltage_v     : 13.8–14.4V    (alternator charging correctly)
      current_a     : 2.0–15.0A     (idle accessories to heavy electrical load)
    """
    load = rng.uniform(0.1, 0.9, size=n_samples)   # 0=light cruise, 1=heavy acceleration

    # Engine temperature: rises with load (70°C light → 92°C heavy) + sensor noise
    temperature_c = 70.0 + 22.0 * load + rng.normal(0.0, 1.5, size=n_samples)

    # Vibration RMS: rises with load/speed (0.05g idle → 0.55g hard driving)
    vibration_g = 0.05 + 0.50 * load + rng.normal(0.0, 0.025, size=n_samples)
    vibration_g = np.clip(vibration_g, 0.02, None)

    # Accel magnitude: near 1g at rest, mild variation with road/manoeuvres
    accel_mag_g = 1.0 + 0.08 * (load - 0.5) + rng.normal(0.0, 0.015, size=n_samples)
    accel_mag_g = np.clip(accel_mag_g, 0.80, None)

    # Battery voltage: slight sag under heavy load (alternator output 14.1V light → 13.75V heavy)
    voltage_v = 14.2 - 0.5 * load + rng.normal(0.0, 0.06, size=n_samples)

    # Current draw: rises with electrical load (2A idle → 18A heavy: headlights, A/C, fan)
    current_a = 2.5 + 15.0 * load + rng.normal(0.0, 0.5, size=n_samples)
    current_a = np.clip(current_a, 0.5, None)

    return pd.DataFrame({
        "temperature_c": temperature_c.astype(np.float32),
        "vibration_g":   vibration_g.astype(np.float32),
        "accel_mag_g":   accel_mag_g.astype(np.float32),
        "voltage_v":     voltage_v.astype(np.float32),
        "current_a":     current_a.astype(np.float32),
        "label":         0,
        "scenario":      "normal",
        "data_source":   DATA_SOURCE_LABEL,
    })


def _generate_anomaly_scenario(
    rng: np.random.Generator, n_samples: int, scenario: str
) -> pd.DataFrame:
    """
    Generate simulated abnormal sensor readings for a specific car fault scenario.
    Starts from a normal baseline to preserve realistic background sensor coupling.
    """
    df = _generate_normal_samples(rng, n_samples).copy()

    if scenario == "engine_overheat":
        # Engine/coolant temperature exceeds safe limit (+25 to +55°C spike)
        # Vibration slightly elevated (engine struggles under heat), voltage slightly drops
        df["temperature_c"] += rng.uniform(25.0, 55.0, size=n_samples)
        df["vibration_g"]   += rng.uniform(0.05, 0.15, size=n_samples)
        df["voltage_v"]     -= rng.uniform(0.0, 0.3,  size=n_samples)

    elif scenario == "wheel_vibration":
        # Severe wheel/tyre/driveshaft vibration (+0.5 to +2.0g)
        # Accel mag also elevated (road force), slight voltage and current variation
        df["vibration_g"]  += rng.uniform(0.50, 2.00, size=n_samples)
        df["accel_mag_g"]  += rng.uniform(0.10, 0.60, size=n_samples)
        df["current_a"]    += rng.uniform(0.0,  2.0,  size=n_samples)   # fan compensates

    elif scenario == "battery_low":
        # Alternator fault or dead battery: voltage drops below 12V
        # Current also drops (less power being delivered)
        df["voltage_v"]  -= rng.uniform(2.0, 5.0, size=n_samples)
        df["current_a"]  -= rng.uniform(1.0, 8.0, size=n_samples)
        df["current_a"]   = np.clip(df["current_a"].to_numpy(), 0.1, None)

    elif scenario == "electrical_overcurrent":
        # Short circuit or relay fault: abnormally high current draw (+15 to +40A)
        # Voltage sags under the load
        df["current_a"] += rng.uniform(15.0, 40.0, size=n_samples)
        df["voltage_v"] -= rng.uniform(0.5,  3.0,  size=n_samples)
        df["voltage_v"]  = np.clip(df["voltage_v"].to_numpy(), 8.0, None)

    elif scenario == "suspension_shock":
        # Road impact / blown shock absorber: accel_mag spikes, vibration also elevated
        df["accel_mag_g"] += rng.uniform(0.30, 1.50, size=n_samples)
        df["vibration_g"] += rng.uniform(0.10, 0.50, size=n_samples)

    elif scenario == "multiple_simultaneous":
        # Catastrophic failure: multiple sensors simultaneously anomalous
        # Split: half pure multi-fault, half unusual cross-sensor combination
        half = n_samples // 2
        rest = n_samples - half

        # First half: strong simultaneous deviations
        df.loc[:half-1, "temperature_c"] += rng.uniform(20.0, 50.0, size=half)
        df.loc[:half-1, "vibration_g"]   += rng.uniform(0.40, 1.80, size=half)
        df.loc[:half-1, "voltage_v"]     -= rng.uniform(1.5,  4.5,  size=half)
        df.loc[:half-1, "current_a"]     += rng.uniform(10.0, 30.0, size=half)
        df.loc[:half-1, "accel_mag_g"]   += rng.uniform(0.20, 0.80, size=half)

        # Second half: unusual cross-sensor combination (cold + high current + low voltage)
        df.loc[half:, "temperature_c"]  = rng.uniform(35.0, 60.0, size=rest)   # cold engine
        df.loc[half:, "vibration_g"]    = rng.uniform(0.60, 1.50, size=rest)   # high vib
        df.loc[half:, "voltage_v"]      = rng.uniform(10.0, 11.5, size=rest)   # low battery
        df.loc[half:, "current_a"]      = rng.uniform(25.0, 45.0, size=rest)   # high draw
        df.loc[half:, "accel_mag_g"]    = rng.uniform(1.20, 2.00, size=rest)   # hard impact

    elif scenario == "gradual_thermal_drift":
        # Slow thermostat failure / coolant leak: temperature creeps up over time
        # Other sensors show mild sympathetic drift
        drift = np.linspace(5.0, 40.0, n_samples)
        df["temperature_c"] += drift + rng.normal(0.0, 1.0, size=n_samples)
        df["vibration_g"]   += np.linspace(0.0, 0.10, n_samples)   # engine struggles slightly
        df["voltage_v"]     -= np.linspace(0.0, 0.40, n_samples)   # fan load increases

    else:
        raise ValueError(f"Unknown anomaly scenario: '{scenario}'. "
                         f"Valid scenarios: {ANOMALY_SCENARIOS}")

    df["label"]    = 1
    df["scenario"] = scenario
    df["data_source"] = DATA_SOURCE_LABEL
    return df


def generate_datasets(
    seed: int = RANDOM_SEED,
    output_dir: Path = DATA_DIR,
) -> Tuple[pd.DataFrame, pd.DataFrame, pd.DataFrame, Dict[str, str]]:
    """
    Generate train (normal only), validation (normal only), and test
    (normal + 7 car-fault anomaly scenarios) datasets.
    Saves CSVs and metadata JSON to output_dir.
    """
    output_dir.mkdir(parents=True, exist_ok=True)
    rng = np.random.default_rng(seed)

    train_df = _generate_normal_samples(rng, NUM_TRAIN_NORMAL)
    val_df   = _generate_normal_samples(rng, NUM_VAL_NORMAL)

    test_parts = [_generate_normal_samples(rng, NUM_TEST_NORMAL)]
    for scenario in ANOMALY_SCENARIOS:
        test_parts.append(
            _generate_anomaly_scenario(rng, NUM_TEST_PER_ANOMALY_SCENARIO, scenario)
        )

    test_df = pd.concat(test_parts, ignore_index=True)

    train_path = output_dir / "simulated_train_normal.csv"
    val_path   = output_dir / "simulated_val_normal.csv"
    test_path  = output_dir / "simulated_test_mixed.csv"
    meta_path  = output_dir / "dataset_metadata.json"

    train_df.to_csv(train_path, index=False)
    val_df.to_csv(val_path,     index=False)
    test_df.to_csv(test_path,   index=False)

    metadata = {
        "warning": "ALL DATA IS SYNTHETIC / SIMULATED, NOT REAL VEHICLE MEASUREMENTS.",
        "data_source": DATA_SOURCE_LABEL,
        "random_seed": seed,
        "features": FEATURE_COLUMNS,
        "num_features": len(FEATURE_COLUMNS),
        "anomaly_scenarios": ANOMALY_SCENARIOS,
        "train_normal_rows": len(train_df),
        "val_normal_rows": len(val_df),
        "test_total_rows": len(test_df),
        "test_scenario_counts": test_df["scenario"].value_counts().to_dict(),
        "normal_operating_ranges": {
            feat: {"min": FEATURE_COLUMNS.index(feat), "unit": feat}
            for feat in FEATURE_COLUMNS
        },
    }
    meta_path.write_text(json.dumps(metadata, indent=2), encoding="utf-8")

    return train_df, val_df, test_df, {
        "train_csv":     str(train_path),
        "val_csv":       str(val_path),
        "test_csv":      str(test_path),
        "metadata_json": str(meta_path),
    }
