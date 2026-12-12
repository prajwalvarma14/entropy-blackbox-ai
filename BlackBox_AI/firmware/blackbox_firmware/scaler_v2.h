#ifndef BLACKBOX_SCALER_V2_H_
#define BLACKBOX_SCALER_V2_H_

// Auto-generated MinMax scaler constants for v2_wider_12_2_12
// Source  : models/v2/scaler_v2.json
// Fit on  : data/simulated_v2_train_normal.csv (8000 normal samples)
// Features: [temperature_c (degC), vibration_g (g RMS), voltage_v (V)]
// DO NOT EDIT — regenerate from experiment5d.py

// Normalization formula (applied sample-by-sample before inference):
//   x_scaled[i] = (x_raw[i] - kScalerDataMin[i]) / kScalerDataRange[i]
// Values outside training range are NOT clipped — out-of-range inputs
// produce scaled values < 0 or > 1, which intentionally drives higher
// reconstruction error (the anomaly signal).

#define BLACKBOX_NUM_FEATURES 3

// data_min — per-feature minimum observed in normal training data
const float kScalerDataMin[BLACKBOX_NUM_FEATURES] = {
  28.2744483948f,  // temperature_c  min = 28.27444839 degC
  0.0396572910f,  // vibration_g    min = 0.03965729 g RMS
  14.5950727463f   // voltage_v      min = 14.59507275 V
};

// data_range — per-feature range (max - min) observed in normal training data
const float kScalerDataRange[BLACKBOX_NUM_FEATURES] = {
  30.8483390808f,  // temperature_c  range = 30.84833908 degC
  0.7008897066f,  // vibration_g    range = 0.70088971 g RMS
  2.0264310837f   // voltage_v      range = 2.02643108 V
};

#endif  // BLACKBOX_SCALER_V2_H_
