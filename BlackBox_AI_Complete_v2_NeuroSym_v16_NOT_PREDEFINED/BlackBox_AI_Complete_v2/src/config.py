"""
Configuration constants for the Autonomous Black-Box TinyML Anomaly Detection pipeline.

5-Feature Car ECU Model — Feature set:
  [0] temperature_c   — engine/coolant temperature
  [1] vibration_g     — engine/wheel vibration RMS
  [2] accel_mag_g     — total acceleration magnitude (road shock / suspension)
  [3] voltage_v       — 12V battery / alternator output
  [4] current_a       — electrical load / alternator current

Architecture upgraded to: 5 → 16 → 4 → 16 → 5 (wider, deeper bottleneck)
"""

from pathlib import Path

# ---------------------------------------------------------------------------
# Reproducibility
# ---------------------------------------------------------------------------
RANDOM_SEED: int = 42

# ---------------------------------------------------------------------------
# Directory Paths
# ---------------------------------------------------------------------------
PROJECT_ROOT: Path = Path(__file__).resolve().parent.parent
DATA_DIR: Path     = PROJECT_ROOT / "data"
MODELS_DIR: Path   = PROJECT_ROOT / "models"
OUTPUTS_DIR: Path  = PROJECT_ROOT / "outputs"

# ---------------------------------------------------------------------------
# Sensor Feature Definitions (5-FEATURE MODEL — car ECU context)
# ---------------------------------------------------------------------------
FEATURE_COLUMNS = [
    "temperature_c",   # engine/coolant temperature (°C)
    "vibration_g",     # vibration RMS magnitude (g)
    "accel_mag_g",     # total acceleration magnitude (g) — suspension / road
    "voltage_v",       # battery / alternator voltage (V)
    "current_a",       # electrical load current (A)
]
NUM_FEATURES: int = len(FEATURE_COLUMNS)

# Normal car operating ranges (used for validity checks and plot axes)
FEATURE_NORMAL_MIN = [60.0,  0.00, 0.85, 12.6,  0.5]
FEATURE_NORMAL_MAX = [100.0, 0.70, 1.15, 14.8, 20.0]
FEATURE_UNITS      = ["°C", "g", "g", "V", "A"]

# Dataset sizes — increased for better calibration
NUM_TRAIN_NORMAL: int = 10000   # doubled for more robust scaler
NUM_VAL_NORMAL:   int = 2000
NUM_TEST_NORMAL:  int = 1000
NUM_TEST_PER_ANOMALY_SCENARIO: int = 300  # increased per scenario

# Anomaly detection threshold: 99.5th percentile (tighter false-positive rate)
THRESHOLD_PERCENTILE: float = 99.5

# ---------------------------------------------------------------------------
# Model 1: Masked Denoising Autoencoder — 5 → 24 → 8 → 24 → 5 (Unsupervised)
# ---------------------------------------------------------------------------
ENCODER_HIDDEN_UNITS: int = 24
BOTTLENECK_UNITS:     int = 8
DECODER_HIDDEN_UNITS: int = 24

# ---------------------------------------------------------------------------
# Model 2: Supervised Temporal Fault Classifier — 10 → 32 → 20 → 8 (INT8)
# ---------------------------------------------------------------------------
CLF_NUM_FEATURES:    int   = 10
CLF_HIDDEN_1_UNITS:  int   = 32
CLF_HIDDEN_2_UNITS:  int   = 20
CLF_EPOCHS:          int   = 70
CLF_BATCH_SIZE:      int   = 128
CLF_LEARNING_RATE:   float = 1.5e-3
FAULT_CLASS_NAMES = [
    "normal",
    "engine_overheat",
    "wheel_vibration",
    "battery_low",
    "electrical_overcurrent",
    "suspension_shock",
    "multiple_simultaneous",
    "gradual_thermal_drift",
]
NUM_FAULT_CLASSES: int = len(FAULT_CLASS_NAMES)

# L2 regularization strength (prevents overfitting on correlated sensors)
L2_REG: float = 1e-4

# ---------------------------------------------------------------------------
# Training Hyperparameters
# ---------------------------------------------------------------------------
EPOCHS:         int   = 120      # more epochs for wider model
BATCH_SIZE:     int   = 64       # larger batch for stable gradients
LEARNING_RATE:  float = 8e-4     # slightly lower for wider model stability
LR_PATIENCE:    int   = 10       # ReduceLROnPlateau patience
LR_FACTOR:      float = 0.5      # LR reduction factor
ES_PATIENCE:    int   = 15       # EarlyStopping patience
ES_MIN_DELTA:   float = 1e-6     # minimum improvement to count

# ---------------------------------------------------------------------------
# Resource Profiling Settings
# ---------------------------------------------------------------------------
PROFILE_WARMUP_RUNS: int = 500
PROFILE_TIMED_RUNS:  int = 50000

# ---------------------------------------------------------------------------
# ESP32-WROOM-32 Hardware Reference Limits
# ---------------------------------------------------------------------------
ESP32_TOTAL_SRAM_BYTES:      int = 520 * 1024
ESP32_USABLE_DRAM_BYTES:     int = 320 * 1024
ESP32_FLASH_BYTES:           int = 4 * 1024 * 1024
TFLM_RUNTIME_OVERHEAD_BYTES: int = 28 * 1024

# ---------------------------------------------------------------------------
# Anomaly Scenario Definitions (used by data_generator and evaluate)
# ---------------------------------------------------------------------------
ANOMALY_SCENARIOS = [
    "engine_overheat",          # temperature spike (critical car fault)
    "wheel_vibration",          # severe vibration (wheel/tyre/driveshaft fault)
    "battery_low",              # voltage drop (alternator / battery fault)
    "electrical_overcurrent",   # current spike (short circuit / relay fault)
    "suspension_shock",         # accel_mag spike (suspension / road impact fault)
    "multiple_simultaneous",    # all features anomalous (catastrophic fault)
    "gradual_thermal_drift",    # slow temperature rise (thermostat / coolant leak)
]
