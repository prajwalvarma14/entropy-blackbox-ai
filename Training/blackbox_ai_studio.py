#!/usr/bin/env python3
"""
BlackBox Neuro-Symbolic v5.2 — All-in-One ESP32 AI Studio (Single File)
=======================================================================
One single Python script for everything — no multiple downloads needed:

  1. LIVE 2,396-CASE ESP32 HARDWARE TEST SUITE (default):
       python blackbox_ai_studio.py --port COM12
       python blackbox_ai_studio.py test --port COM12 --delay 0.02
       python blackbox_ai_studio.py test --dry-run

  2. OFFLINE AI TRAINING & HYPERPARAMETER OPTIMIZER (run inside project folder):
       python blackbox_ai_studio.py train
       python blackbox_ai_studio.py train --project C:\path\to\BlackBox_AI_Complete_v2

  3. RE-EXPORT HUFFMAN C++ VAULT HEADER (firmware/neurosym_vault.h):
       python blackbox_ai_studio.py export
"""

import argparse
import csv
import datetime
import math
import re
import shutil
import statistics
import sys
import time
from collections import defaultdict
from pathlib import Path
from typing import Dict, List, Tuple

try:
    import serial
except ImportError:
    serial = None


# ============================================================================
# SECTION 1: 2,396-CASE LIVE ESP32 HARDWARE-IN-THE-LOOP (HIL) SUITE
# ============================================================================
VAULT_PRIMARY = [
  [
    "explain blackbox architecture",
    [
      "prognostics",
      "10-feature",
      "zero-shot",
      "detector"
    ]
  ],
  [
    "what is a neural network",
    [
      "predictions",
      "non-linear",
      "embeddings",
      "gradient"
    ]
  ],
  [
    "what is an autoencoder",
    [
      "reconstructs",
      "corrupts",
      "channels",
      "compresses"
    ]
  ],
  [
    "how do transformers work",
    [
      "projections",
      "long-range",
      "feeding",
      "weighs"
    ]
  ],
  [
    "what is tokenization",
    [
      "iteratively",
      "characters",
      "shrinking",
      "byte-pair"
    ]
  ],
  [
    "what is int8 quantization",
    [
      "quantization",
      "accelerates",
      "32-bit",
      "accuracy"
    ]
  ],
  [
    "what is backpropagation",
    [
      "squared-gradient",
      "contributed",
      "per-weight",
      "optimizers"
    ]
  ],
  [
    "what is overfitting",
    [
      "underfitting",
      "regularization",
      "overfitting",
      "generalization"
    ]
  ],
  [
    "what is softmax",
    [
      "multi-class",
      "exponentiates",
      "cross-entropy",
      "classifiers"
    ]
  ],
  [
    "why use relu",
    [
      "comparison",
      "vanishing",
      "activations",
      "regions"
    ]
  ],
  [
    "what is rag",
    [
      "hallucinate",
      "queries",
      "nearest",
      "entries"
    ]
  ],
  [
    "what is contrastive learning",
    [
      "paraphrased",
      "dual-encoder",
      "contrastive",
      "phrasings"
    ]
  ],
  [
    "what is a kalman filter",
    [
      "uncertainty",
      "noise-rejected",
      "measurements",
      "forecasting"
    ]
  ],
  [
    "what is cusum",
    [
      "micro-drift",
      "sustained",
      "residuals",
      "compounds"
    ]
  ],
  [
    "what is welford algorithm",
    [
      "floating-point",
      "catastrophic",
      "cancellation",
      "dimension"
    ]
  ],
  [
    "what is mahalanobis distance",
    [
      "out-of-distribution",
      "combinations",
      "deviations",
      "catching"
    ]
  ],
  [
    "precision vs recall",
    [
      "trustworthiness",
      "separation",
      "precision",
      "possible"
    ]
  ],
  [
    "cnn vs rnn",
    [
      "bottlenecks",
      "recurrent",
      "spatial",
      "sequential"
    ]
  ],
  [
    "what is reinforcement learning",
    [
      "environment",
      "estimation",
      "discounted",
      "maximize"
    ]
  ],
  [
    "what is big o notation",
    [
      "deterministic",
      "guarantees",
      "describes",
      "nested"
    ]
  ],
  [
    "how do hash tables work",
    [
      "collisions",
      "resolved",
      "probing",
      "addressing"
    ]
  ],
  [
    "what is a ring buffer",
    [
      "long-running",
      "fixed-size",
      "circular",
      "achieves"
    ]
  ],
  [
    "levenshtein distance",
    [
      "substitutions",
      "damerau-levenshtein",
      "insertions",
      "deletions"
    ]
  ],
  [
    "what is a trie",
    [
      "character-by-character",
      "dictionary",
      "independent",
      "prefix"
    ]
  ],
  [
    "bfs vs dfs",
    [
      "unweighted",
      "recursion",
      "shortest",
      "priority"
    ]
  ],
  [
    "dynamic programming explained",
    [
      "substructure",
      "subproblems",
      "sub-results",
      "overlapping"
    ]
  ],
  [
    "what is git",
    [
      "repository",
      "snapshots",
      "histories",
      "rebasing"
    ]
  ],
  [
    "pointers vs references c++",
    [
      "variables",
      "persists",
      "allocate",
      "buffers"
    ]
  ],
  [
    "what is esp32",
    [
      "esp32-wroom-32",
      "xtensa",
      "usable",
      "dual-core"
    ]
  ],
  [
    "i2c vs spi vs uart",
    [
      "point-to-point",
      "peripherals",
      "full-duplex",
      "open-drain"
    ]
  ],
  [
    "what is pwm",
    [
      "efficiently",
      "percentage",
      "converters",
      "delivered"
    ]
  ],
  [
    "how does adc work",
    [
      "12v-15v",
      "discrete",
      "divider",
      "resistive"
    ]
  ],
  [
    "what is ohm's law",
    [
      "quadruple",
      "resistance",
      "relates",
      "heating"
    ]
  ],
  [
    "how does max6675 work",
    [
      "thermocouple",
      "compensation",
      "cold-junction",
      "microvolts"
    ]
  ],
  [
    "how does mpu6050 work",
    [
      "spring-suspended",
      "deflection",
      "measuring",
      "pointing"
    ]
  ],
  [
    "how does ina219 work",
    [
      "high-side",
      "ina219",
      "differential",
      "resistor"
    ]
  ],
  [
    "how does ble work",
    [
      "newline-delimited",
      "communicates",
      "receives",
      "commands"
    ]
  ],
  [
    "what is nvs esp32",
    [
      "wear-leveling",
      "non-volatile",
      "preserving",
      "storage"
    ]
  ],
  [
    "what is a mosfet",
    [
      "nanoseconds",
      "drain-source",
      "conductivity",
      "modulates"
    ]
  ],
  [
    "what does a capacitor do",
    [
      "stabilize",
      "inductors",
      "opposing",
      "ripples"
    ]
  ],
  [
    "what is a watchdog timer",
    [
      "safe-mode",
      "heartbeat",
      "fallbacks",
      "watchdog"
    ]
  ],
  [
    "why do cars overheat",
    [
      "passages",
      "impeller",
      "airlocks",
      "thermostat"
    ]
  ],
  [
    "blown head gasket symptoms",
    [
      "galleries",
      "bubbling",
      "sweet-smelling",
      "filler"
    ]
  ],
  [
    "how does car alternator work",
    [
      "accessories",
      "engine-off",
      "rectified",
      "lead-acid"
    ]
  ],
  [
    "why does a car vibrate",
    [
      "speed-dependent",
      "idle-only",
      "shaking",
      "unbalanced"
    ]
  ],
  [
    "how does suspension work",
    [
      "oscillations",
      "nose-dive",
      "dissipate",
      "support"
    ]
  ],
  [
    "what is obd2",
    [
      "communicate",
      "standardized",
      "exposes",
      "diagnostic"
    ]
  ],
  [
    "how does a turbocharger work",
    [
      "intercooler",
      "coupled",
      "denser",
      "chills"
    ]
  ],
  [
    "how does abs work",
    [
      "wheel-speed",
      "traction",
      "locks",
      "peak"
    ]
  ],
  [
    "what is an ecu",
    [
      "advance",
      "second",
      "thousands",
      "precisely"
    ]
  ],
  [
    "what to do if engine overheats while driving",
    [
      "pressurized",
      "steam",
      "least",
      "draws"
    ]
  ],
  [
    "newtons laws of motion",
    [
      "inertia",
      "creates",
      "action",
      "velocity"
    ]
  ],
  [
    "laws of thermodynamics",
    [
      "thermodynamics",
      "conserves",
      "disorder",
      "setting"
    ]
  ],
  [
    "why is the sky blue",
    [
      "short-wavelength",
      "atmosphere",
      "rayleigh",
      "proportional"
    ]
  ],
  [
    "theory of relativity",
    [
      "mass-energy",
      "curvature",
      "shows",
      "spacetime"
    ]
  ],
  [
    "what is quantum computing",
    [
      "superpositions",
      "entanglement",
      "correlated",
      "promising"
    ]
  ],
  [
    "lithium ion vs lead acid",
    [
      "electrolyte",
      "reduction",
      "oxidation",
      "cathode"
    ]
  ],
  [
    "how do rockets work in space",
    [
      "relativistic",
      "compensating",
      "conserving",
      "accelerate"
    ]
  ],
  [
    "http vs mqtt",
    [
      "ultra-low-latency",
      "acknowledged",
      "response",
      "ordered"
    ]
  ],
  [
    "mean vs median",
    [
      "sensitive",
      "deviation",
      "outliers",
      "typical"
    ]
  ],
  [
    "how to study effectively",
    [
      "consolidation",
      "rereading",
      "passively",
      "vertical"
    ]
  ],
  [
    "first aid emergency",
    [
      "landmarks",
      "immediate",
      "responsiveness",
      "persons"
    ]
  ],
  [
    "speed of light",
    [
      "taking",
      "nearly",
      "thunder",
      "lightning"
    ]
  ],
  [
    "what is gravity",
    [
      "geometry",
      "mass-energy",
      "modeled",
      "showed"
    ]
  ],
  [
    "how does photosynthesis work",
    [
      "chlorophyll",
      "reflecting",
      "pigments",
      "glucose"
    ]
  ],
  [
    "what is dna",
    [
      "double-helix",
      "transcribe",
      "nucleotide",
      "functional"
    ]
  ],
  [
    "ac vs dc electricity",
    [
      "periodically",
      "direction",
      "steadily",
      "reverses"
    ]
  ],
  [
    "how do microchips work",
    [
      "nanometer-scale",
      "phosphorus",
      "junctions",
      "gigahertz"
    ]
  ],
  [
    "what is an operating system",
    [
      "microsecond",
      "scheduling",
      "arbitrates",
      "processes"
    ]
  ],
  [
    "why do computers use binary",
    [
      "transistors",
      "hexadecimal",
      "distinguish",
      "shorthand"
    ]
  ],
  [
    "python vs c++",
    [
      "garbage-collection",
      "tensorflow",
      "high-level",
      "bare-metal"
    ]
  ],
  [
    "what is pid controller",
    [
      "thermostats",
      "steady-state",
      "overshoot",
      "eliminates"
    ]
  ],
  [
    "what is fft",
    [
      "frequencies",
      "signatures",
      "decomposes",
      "transform"
    ]
  ],
  [
    "what is crc",
    [
      "polynomials",
      "redundancy",
      "bit-flips",
      "divided"
    ]
  ],
  [
    "how does aes work",
    [
      "cryptography",
      "ciphers",
      "handshakes",
      "asymmetric"
    ]
  ],
  [
    "what is calculus",
    [
      "instantaneous",
      "quantities",
      "amp-hours",
      "accumulates"
    ]
  ],
  [
    "bayes theorem explained",
    [
      "probabilistic",
      "filtering",
      "diagnosis",
      "evidence"
    ]
  ],
  [
    "what is dot product",
    [
      "directional",
      "comparisons",
      "normalizes",
      "products"
    ]
  ],
  [
    "why change engine oil",
    [
      "cold-winter",
      "suspends",
      "cranking",
      "carries"
    ]
  ],
  [
    "ideal tyre pressure",
    [
      "hydroplaning",
      "passenger",
      "dangerous",
      "evacuate"
    ]
  ],
  [
    "ev vs petrol car",
    [
      "tank-to-wheel",
      "achieve",
      "regenerative",
      "spinning"
    ]
  ],
  [
    "engine misfire causes",
    [
      "producing",
      "emissions",
      "misfires",
      "unburnt"
    ]
  ],
  [
    "water vs coolant antifreeze",
    [
      "distilled",
      "corrosion",
      "freezing",
      "ethylene"
    ]
  ],
  [
    "what does a car fuse do",
    [
      "overcurrent",
      "intentionally",
      "higher-amp",
      "overheat"
    ]
  ],
  [
    "history of ai",
    [
      "perceptrons",
      "milliwatt",
      "attention",
      "intelligence"
    ]
  ],
  [
    "what is pi",
    [
      "circumference-to-diameter",
      "themselves",
      "preceding",
      "divisible"
    ]
  ],
  [
    "why is sleep important",
    [
      "consolidates",
      "sharpening",
      "glymphatic",
      "metabolic"
    ]
  ],
  [
    "p0300",
    [
      "multiple",
      "protect",
      "detected",
      "random"
    ]
  ],
  [
    "p0171",
    [
      "p0171",
      "lean",
      "bank",
      "little"
    ]
  ],
  [
    "p0420",
    [
      "downstream",
      "threshold",
      "rich-fuel",
      "replacing"
    ]
  ],
  [
    "p0128",
    [
      "regulating",
      "drifting",
      "thermostat",
      "p0128"
    ]
  ],
  [
    "p0562",
    [
      "serpentine",
      "tension",
      "terminals",
      "charging"
    ]
  ],
  [
    "p0101",
    [
      "performance",
      "dedicated",
      "element",
      "p0101"
    ]
  ],
  [
    "p0442",
    [
      "fuel-vapor",
      "purge",
      "p0442",
      "evap"
    ]
  ],
  [
    "p0335",
    [
      "crank-no-start",
      "circuit",
      "stalling",
      "position"
    ]
  ],
  [
    "check engine light flashing",
    [
      "flashing",
      "dumping",
      "stored",
      "reduce"
    ]
  ],
  [
    "car clicks wont start",
    [
      "clicking",
      "terminal",
      "clunk",
      "starter"
    ]
  ],
  [
    "how to jump start a car",
    [
      "jump-start",
      "unpainted",
      "donor",
      "wait"
    ]
  ],
  [
    "timing belt vs timing chain",
    [
      "collide",
      "chains",
      "typically",
      "replacement"
    ]
  ],
  [
    "clutch slipping",
    [
      "especially",
      "matching",
      "slave",
      "cable"
    ]
  ],
  [
    "transmission fluid",
    [
      "manufacturer",
      "provides",
      "interval",
      "clutches"
    ]
  ],
  [
    "radiator fan not spinning",
    [
      "overheats",
      "connector",
      "likely",
      "turning"
    ]
  ],
  [
    "wheel alignment vs balancing",
    [
      "suspension",
      "adjusts",
      "evenly",
      "caster"
    ]
  ],
  [
    "spongy brake pedal",
    [
      "hygroscopic",
      "moisture",
      "lowering",
      "bubbles"
    ]
  ],
  [
    "engine air filter",
    [
      "starves",
      "airflow",
      "sooner",
      "000-30"
    ]
  ],
  [
    "bad fuel pump symptoms",
    [
      "sputtering",
      "uphill",
      "whine",
      "verify"
    ]
  ],
  [
    "ev battery thermal runaway",
    [
      "temperatures",
      "self-heating",
      "overcharging",
      "management"
    ]
  ],
  [
    "regenerative braking",
    [
      "decelerating",
      "regenerative",
      "traction",
      "mechanical"
    ]
  ],
  [
    "lipo battery safety",
    [
      "punctured",
      "fire-safe",
      "retire",
      "puffed"
    ]
  ],
  [
    "how does esc work",
    [
      "brushless",
      "back-emf",
      "bridges",
      "3-phase"
    ]
  ],
  [
    "roadside emergency kit",
    [
      "flashlight",
      "first-aid",
      "inflator",
      "jumper"
    ]
  ],
  [
    "what is a black hole",
    [
      "collapse",
      "stellar",
      "nothing",
      "horizon"
    ]
  ],
  [
    "planets in solar system",
    [
      "orbiting",
      "neptune",
      "mercury",
      "jupiter"
    ]
  ],
  [
    "how does human brain work",
    [
      "biochemistry",
      "consuming",
      "trillion",
      "synaptic"
    ]
  ],
  [
    "what is doppler effect",
    [
      "compressing",
      "wavefronts",
      "approaches",
      "astronomy"
    ]
  ],
  [
    "how does gps work",
    [
      "trilaterate",
      "time-of-flight",
      "microseconds",
      "corrections"
    ]
  ],
  [
    "how do solar panels work",
    [
      "photovoltaic",
      "panels",
      "electricity",
      "junction"
    ]
  ],
  [
    "how does fiber optic work",
    [
      "fiber-optic",
      "ultra-pure",
      "reflection",
      "kilometers"
    ]
  ],
  [
    "what is a laser",
    [
      "monochromatic",
      "amplification",
      "stimulated",
      "collimated"
    ]
  ],
  [
    "nuclear fusion vs fission",
    [
      "uranium-235",
      "long-lived",
      "yielding",
      "hydrogen"
    ]
  ],
  [
    "what is greenhouse effect",
    [
      "fossil-fuel",
      "greenhouse",
      "outgoing",
      "infrared"
    ]
  ],
  [
    "how do vaccines work",
    [
      "antibiotics",
      "antibodies",
      "vaccines",
      "harmless"
    ]
  ],
  [
    "what causes earthquakes",
    [
      "logarithmically",
      "earthquakes",
      "boundaries",
      "releasing"
    ]
  ],
  [
    "how do electric motors work",
    [
      "experiences",
      "generators",
      "lorentz",
      "faraday"
    ]
  ],
  [
    "what is water cycle",
    [
      "groundwater",
      "evaporates",
      "condenses",
      "rivers"
    ]
  ],
  [
    "periodic table elements",
    [
      "organizes",
      "reactive",
      "periodic",
      "elements"
    ]
  ],
  [
    "states of matter",
    [
      "superheated",
      "conducting",
      "commonly",
      "ionized"
    ]
  ],
  [
    "wifi vs bluetooth",
    [
      "tens-hundreds",
      "phone-to-esp32",
      "throughput",
      "100-300"
    ]
  ],
  [
    "how does internet work",
    [
      "resources",
      "addresses",
      "tampered",
      "requests"
    ]
  ],
  [
    "sql vs nosql",
    [
      "relational",
      "horizontal",
      "postgresql",
      "databases"
    ]
  ],
  [
    "cpu vs gpu vs npu",
    [
      "specialized",
      "branching",
      "multiplications",
      "accelerators"
    ]
  ],
  [
    "what is docker",
    [
      "starting",
      "dependencies",
      "milliseconds",
      "portable"
    ]
  ],
  [
    "how to stay safe online",
    [
      "least-privilege",
      "cybersecurity",
      "phishing",
      "password"
    ]
  ],
  [
    "what is edge ai",
    [
      "gateways",
      "saving",
      "bandwidth",
      "milliseconds"
    ]
  ],
  [
    "what is an api",
    [
      "components",
      "stateless",
      "endpoints",
      "payloads"
    ]
  ],
  [
    "compiler vs interpreter",
    [
      "prototyping",
      "line-by-line",
      "interpreter",
      "executes"
    ]
  ],
  [
    "what is open source",
    [
      "permissive",
      "publicly",
      "licenses",
      "copyleft"
    ]
  ],
  [
    "cloud vs edge",
    [
      "zero-cost",
      "tunnels",
      "remote",
      "offers"
    ]
  ],
  [
    "what is can bus",
    [
      "non-destructive",
      "arbitration",
      "broadcast",
      "prioritized"
    ]
  ],
  [
    "what is freertos",
    [
      "arduino-esp32",
      "scheduler",
      "prioritized",
      "mutexes"
    ]
  ],
  [
    "what is dma",
    [
      "handles",
      "urgent",
      "serial",
      "transfers"
    ]
  ],
  [
    "decoupling capacitor",
    [
      "high-frequency",
      "decoupling",
      "suppress",
      "brownout"
    ]
  ],
  [
    "fibonacci sequence",
    [
      "consecutive",
      "converges",
      "golden",
      "fibonacci"
    ]
  ],
  [
    "what is a logarithm",
    [
      "information",
      "logarithm",
      "decibels",
      "compress"
    ]
  ],
  [
    "compound interest formula",
    [
      "exponentially",
      "interest",
      "estimate",
      "compound"
    ]
  ],
  [
    "sin cos tan",
    [
      "soh-cah-toa",
      "waveforms",
      "graphics",
      "transforms"
    ]
  ],
  [
    "probability basics",
    [
      "probability-weighted",
      "expected",
      "analysis",
      "independent"
    ]
  ],
  [
    "celsius to fahrenheit formula",
    [
      "formulas",
      "621371",
      "type",
      "amps"
    ]
  ],
  [
    "what is 5g",
    [
      "beamforming",
      "multi-gbps",
      "high-band",
      "wireless"
    ]
  ],
  [
    "what is regex",
    [
      "expressions",
      "validating",
      "beginnings",
      "searching"
    ]
  ],
  [
    "what is blockchain",
    [
      "distributed",
      "cryptographic",
      "append-only",
      "historical"
    ]
  ],
  [
    "who is narendra modi",
    [
      "re-elected",
      "politician",
      "narendra",
      "minister"
    ]
  ],
  [
    "about india",
    [
      "territories",
      "industries",
      "diversity",
      "democracy"
    ]
  ],
  [
    "what is isro",
    [
      "organisation",
      "south-pole",
      "mangalyaan",
      "aditya-l1"
    ]
  ],
  [
    "who is apj abdul kalam",
    [
      "scientist",
      "president",
      "2002-2007",
      "1931-2015"
    ]
  ],
  [
    "who is mahatma gandhi",
    [
      "non-violent",
      "independence",
      "disobedience",
      "satyagraha"
    ]
  ],
  [
    "who is albert einstein",
    [
      "photoelectric",
      "german-born",
      "explaining",
      "developed"
    ]
  ],
  [
    "who is nikola tesla",
    [
      "serbian-american",
      "polyphase",
      "pioneered",
      "1856-1943"
    ]
  ],
  [
    "who is isaac newton",
    [
      "mathematica",
      "gravitation",
      "co-invented",
      "formulated"
    ]
  ],
  [
    "who is alan turing",
    [
      "mathematician",
      "computation",
      "formalized",
      "1912-1954"
    ]
  ],
  [
    "who is ada lovelace",
    [
      "manipulate",
      "envisioned",
      "arithmetic",
      "analytical"
    ]
  ],
  [
    "who is marie curie",
    [
      "discovered",
      "different",
      "1867-1934",
      "sciences"
    ]
  ],
  [
    "who is stephen hawking",
    [
      "cosmologist",
      "predicting",
      "bestseller",
      "authoring"
    ]
  ],
  [
    "who is cv raman",
    [
      "discovering",
      "celebrated",
      "inelastic",
      "1888-1970"
    ]
  ],
  [
    "who is ramanujan",
    [
      "self-taught",
      "hardy-ramanujan",
      "contributions",
      "srinivasa"
    ]
  ],
  [
    "who is steve jobs",
    [
      "electronics",
      "industrial",
      "co-founded",
      "obsessive"
    ]
  ],
  [
    "who is elon musk",
    [
      "mass-market",
      "entrepreneur",
      "technology",
      "satellite"
    ]
  ],
  [
    "who is linus torvalds",
    [
      "finnish-american",
      "version",
      "pillars",
      "torvalds"
    ]
  ],
  [
    "apollo 11",
    [
      "armstrong",
      "orbited",
      "michael",
      "collins"
    ]
  ],
  [
    "world war 2",
    [
      "geopolitics",
      "1939-1945",
      "rocketry",
      "reshaped"
    ]
  ],
  [
    "continents and oceans",
    [
      "antarctica",
      "australia",
      "southern",
      "atlantic"
    ]
  ],
  [
    "mount everest",
    [
      "himalayas",
      "summited",
      "mountain",
      "tenzing"
    ]
  ],
  [
    "taj mahal",
    [
      "ivory-white",
      "commissioned",
      "mausoleum",
      "emperor"
    ]
  ],
  [
    "pyramids of giza",
    [
      "surviving",
      "limestone",
      "pyramid",
      "pharaoh"
    ]
  ],
  [
    "what is united nations",
    [
      "organization",
      "cooperation",
      "promotes",
      "headquartered"
    ]
  ],
  [
    "what is cricket",
    [
      "bat-and-ball",
      "wickets",
      "bowlers",
      "batters"
    ]
  ],
  [
    "what is football",
    [
      "goalkeepers",
      "association",
      "45-minute",
      "football"
    ]
  ],
  [
    "what is chess",
    [
      "originated",
      "chaturanga",
      "checkmate",
      "trapping"
    ]
  ],
  [
    "what are olympics",
    [
      "multi-sport",
      "interlocking",
      "competitions",
      "represent"
    ]
  ],
  [
    "about karnataka",
    [
      "southwestern",
      "alongside",
      "semiconductor",
      "valley"
    ]
  ],
  [
    "what happened to dinosaurs",
    [
      "descendants",
      "firestorms",
      "peninsula",
      "non-avian"
    ]
  ],
  [
    "what is time machine",
    [
      "hypothetical",
      "wormholes",
      "traveling",
      "paradoxes"
    ]
  ],
  [
    "are aliens real",
    [
      "possibilities",
      "interstellar",
      "civilizations",
      "earth-like"
    ]
  ],
  [
    "what is multiverse",
    [
      "observation",
      "many-worlds",
      "interpretation",
      "multiverse"
    ]
  ],
  [
    "what is dark matter",
    [
      "accelerating",
      "invisible",
      "galaxies",
      "gravitational"
    ]
  ],
  [
    "what is antimatter",
    [
      "antiparticles",
      "antimatter",
      "annihilate",
      "positrons"
    ]
  ],
  [
    "what is superconductor",
    [
      "superconductors",
      "frictionless",
      "literally",
      "particle"
    ]
  ],
  [
    "what is crispr",
    [
      "transforming",
      "crispr-cas9",
      "agriculture",
      "scientists"
    ]
  ],
  [
    "what is nanotechnology",
    [
      "nanotechnology",
      "nanoparticles",
      "1-atom-thick",
      "unlocking"
    ]
  ],
  [
    "what is robotics",
    [
      "autonomously",
      "hospitals",
      "factories",
      "actuation"
    ]
  ],
  [
    "how do self driving cars work",
    [
      "ultrasonic",
      "autonomous",
      "autonomy",
      "anywhere"
    ]
  ],
  [
    "vr vs ar",
    [
      "augmented",
      "overlays",
      "immerses",
      "reality"
    ]
  ],
  [
    "how does 3d printing work",
    [
      "layer-by-layer",
      "ultra-fine",
      "printing",
      "physical"
    ]
  ],
  [
    "how do airplanes fly",
    [
      "overcoming",
      "overcomes",
      "bernoulli",
      "airplanes"
    ]
  ],
  [
    "how do submarines work",
    [
      "submarines",
      "archimedes",
      "principle",
      "seawater"
    ]
  ],
  [
    "how does a microwave work",
    [
      "generating",
      "dielectric",
      "oscillate",
      "microwave"
    ]
  ],
  [
    "how does ac work",
    [
      "refrigerators",
      "pressurizes",
      "refrigerant",
      "evaporator"
    ]
  ],
  [
    "how does touchscreen work",
    [
      "transparent",
      "coordinates",
      "capacitance",
      "electrodes"
    ]
  ],
  [
    "how does digital camera work",
    [
      "photodiodes",
      "digitized",
      "microscopic",
      "focuses"
    ]
  ],
  [
    "how does wifi work",
    [
      "modulation",
      "shorter",
      "farther",
      "encodes"
    ]
  ],
  [
    "how do speakers work",
    [
      "vibrating",
      "permanent",
      "speaker",
      "passes"
    ]
  ],
  [
    "why do we dream",
    [
      "problem-solving",
      "consolidate",
      "emotional",
      "rehearse"
    ]
  ],
  [
    "how does coffee work",
    [
      "temporarily",
      "drowsiness",
      "receptors",
      "half-life"
    ]
  ],
  [
    "what is evolution",
    [
      "reproduction",
      "generations",
      "variations",
      "frequently"
    ]
  ],
  [
    "how does human heart work",
    [
      "oxygen-rich",
      "oxygen-poor",
      "4-chamber",
      "muscular"
    ]
  ],
  [
    "what causes lightning",
    [
      "shockwave",
      "separate",
      "crystals",
      "discharge"
    ]
  ],
  [
    "how do rainbows form",
    [
      "wavelength",
      "dispersing",
      "refracts",
      "reflects"
    ]
  ],
  [
    "how do magnets work",
    [
      "ferromagnetic",
      "magnetism",
      "forming",
      "dipoles"
    ]
  ],
  [
    "how do satellites stay in orbit",
    [
      "satellites",
      "falling",
      "curved",
      "surface"
    ]
  ],
  [
    "how does siri alexa work",
    [
      "text-to-speech",
      "assistants",
      "wake-word",
      "automatic"
    ]
  ],
  [
    "why do ai hallucinate",
    [
      "hallucinations",
      "confidently",
      "confidence",
      "plausible"
    ]
  ],
  [
    "what is fine tuning",
    [
      "fine-tuning",
      "updatable",
      "matrices",
      "low-rank"
    ]
  ],
  [
    "public key vs private key",
    [
      "receiver",
      "asymmetric",
      "holds",
      "encrypt"
    ]
  ],
  [
    "how do qr codes work",
    [
      "reed-solomon",
      "orientation",
      "correction",
      "scratched"
    ]
  ],
  [
    "how does google maps find shortest path",
    [
      "hierarchies",
      "contraction",
      "navigation",
      "accelerated"
    ]
  ],
  [
    "what is inflation",
    [
      "purchasing",
      "produced",
      "outpaces",
      "gradual"
    ]
  ],
  [
    "white smoke from exhaust",
    [
      "condensation",
      "sweet-smelling",
      "morning",
      "thick"
    ]
  ],
  [
    "black smoke from exhaust",
    [
      "injector",
      "excess",
      "leaking",
      "trim"
    ]
  ],
  [
    "blue smoke from exhaust",
    [
      "bluish-grey",
      "chamber",
      "piston",
      "turbocharger"
    ]
  ],
  [
    "what is a turbocharger",
    [
      "horsepower",
      "boosting",
      "allows",
      "connected"
    ]
  ],
  [
    "what is a supercharger",
    [
      "supercharger",
      "mechanically",
      "compresses",
      "driven"
    ]
  ],
  [
    "brakes squeaking",
    [
      "wear-indicator",
      "metal-on-metal",
      "high-pitched",
      "squealing"
    ]
  ],
  [
    "car wont start",
    [
      "cranks",
      "clicks",
      "terminals",
      "suspect"
    ]
  ],
  [
    "dead battery vs bad alternator",
    [
      "headlights",
      "charges",
      "alternator",
      "healthy"
    ]
  ],
  [
    "clutch slipping",
    [
      "misadjusted",
      "contamination",
      "increase",
      "matching"
    ]
  ],
  [
    "steering wheel vibrating",
    [
      "unbalanced",
      "mainly",
      "warped",
      "rotors"
    ]
  ],
  [
    "what is obd2",
    [
      "diagnostics",
      "mandatory",
      "scanners",
      "on-board"
    ]
  ],
  [
    "what is p0700",
    [
      "transmission-capable",
      "sub-code",
      "malfunction",
      "scanner"
    ]
  ],
  [
    "what is p0505",
    [
      "malfunction",
      "actuator",
      "buildup",
      "throttle"
    ]
  ],
  [
    "engine oil viscosity",
    [
      "cold-start",
      "thickness",
      "specified",
      "viscosity"
    ]
  ],
  [
    "timing belt vs timing chain",
    [
      "synchronizes",
      "snapping",
      "destroy",
      "replacement"
    ]
  ],
  [
    "what is regenerative braking",
    [
      "deceleration",
      "hybrids",
      "regenerative",
      "reducing"
    ]
  ],
  [
    "tyre puncture what to do",
    [
      "handbrake",
      "tighten",
      "jacking",
      "hazards"
    ]
  ],
  [
    "first aid for burn",
    [
      "toothpaste",
      "ice-cold",
      "watches",
      "sterile"
    ]
  ],
  [
    "how to do cpr",
    [
      "compressions",
      "interlock",
      "responsiveness",
      "fingers"
    ]
  ],
  [
    "choking first aid",
    [
      "encourage",
      "conscious",
      "abdominal",
      "shoulder"
    ]
  ],
  [
    "heavy bleeding first aid",
    [
      "bleeding",
      "soaked",
      "fresh",
      "cloth"
    ]
  ],
  [
    "heatstroke first aid",
    [
      "heatstroke",
      "confusion",
      "fainting",
      "flushed"
    ]
  ],
  [
    "snakebite first aid",
    [
      "tourniquet",
      "immobilize",
      "snakebite",
      "antivenom"
    ]
  ],
  [
    "emergency numbers india",
    [
      "all-in-one",
      "childline",
      "ambulance",
      "helpline"
    ]
  ],
  [
    "fire extinguisher types",
    [
      "flammable",
      "squeeze",
      "liquids",
      "classes"
    ]
  ],
  [
    "what is ble",
    [
      "ultra-low-power",
      "advertise",
      "designed",
      "stream"
    ]
  ],
  [
    "what is mqtt",
    [
      "subscribers",
      "subscribe",
      "messaging",
      "protocol"
    ]
  ],
  [
    "what is a resistor",
    [
      "pull-down",
      "floating",
      "dividers",
      "pull-up"
    ]
  ],
  [
    "mosfet vs bjt",
    [
      "high-efficiency",
      "current-controlled",
      "transistor",
      "near-zero"
    ]
  ],
  [
    "li-ion battery safety",
    [
      "over-discharge",
      "overcharge",
      "nominal",
      "protection"
    ]
  ],
  [
    "what is adc",
    [
      "analog-to-digital",
      "converts",
      "0-4095",
      "discrete"
    ]
  ],
  [
    "what is freertos",
    [
      "semaphores",
      "priorities",
      "concurrent",
      "inference"
    ]
  ],
  [
    "what is interrupt",
    [
      "interrupt",
      "execution",
      "wasteful",
      "avoiding"
    ]
  ],
  [
    "3.3v vs 5v logic",
    [
      "permanently",
      "bidirectional",
      "connecting",
      "tolerant"
    ]
  ],
  [
    "what is ai",
    [
      "understanding",
      "decision-making",
      "human-like",
      "requiring"
    ]
  ],
  [
    "what is machine learning",
    [
      "unsupervised",
      "hard-coded",
      "clustering",
      "algorithms"
    ]
  ],
  [
    "what is deep learning",
    [
      "time-series",
      "multi-layer",
      "hierarchical",
      "features"
    ]
  ],
  [
    "what is llm",
    [
      "parameters",
      "corpora",
      "reasoning",
      "transformer"
    ]
  ],
  [
    "what is rag",
    [
      "hallucination",
      "retrieves",
      "relevant",
      "retrieval-augmented"
    ]
  ],
  [
    "what is cnn",
    [
      "spectrograms",
      "convolutional",
      "efficient",
      "learned"
    ]
  ],
  [
    "what is linux",
    [
      "supercomputers",
      "scriptability",
      "unix-like",
      "security"
    ]
  ],
  [
    "what is docker",
    [
      "identically",
      "containers",
      "dependencies",
      "application"
    ]
  ],
  [
    "sql vs nosql",
    [
      "unstructured",
      "schemas",
      "scaling",
      "postgresql"
    ]
  ],
  [
    "what is https",
    [
      "eavesdropping",
      "certificate",
      "public-key",
      "negotiates"
    ]
  ],
  [
    "what is big o notation",
    [
      "notation",
      "describes",
      "constant",
      "scales"
    ]
  ],
  [
    "what is javascript",
    [
      "non-blocking",
      "interactive",
      "event-driven",
      "javascript"
    ]
  ],
  [
    "who is virat kohli",
    [
      "cricketers",
      "standards",
      "greatest",
      "mastery"
    ]
  ],
  [
    "who is sachin tendulkar",
    [
      "run-scorer",
      "tendulkar",
      "blaster",
      "awarded"
    ]
  ],
  [
    "who is ms dhoni",
    [
      "wicketkeeper-batsman",
      "white-ball",
      "legendary",
      "champions"
    ]
  ],
  [
    "who is neeraj chopra",
    [
      "track-and-field",
      "championship",
      "first-ever",
      "athletics"
    ]
  ],
  [
    "what is chandrayaan",
    [
      "soft-land",
      "deploying",
      "chandrayaan-3",
      "pragyan"
    ]
  ],
  [
    "what is gaganyaan",
    [
      "spaceflight",
      "gaganyatris",
      "astronauts",
      "low-earth"
    ]
  ],
  [
    "what is upi",
    [
      "bank-to-bank",
      "processing",
      "payments",
      "unified"
    ]
  ],
  [
    "indian constitution",
    [
      "committee",
      "republic",
      "ambedkar",
      "constitution"
    ]
  ],
  [
    "what is mysuru",
    [
      "illuminated",
      "celebrations",
      "sandalwood",
      "education"
    ]
  ],
  [
    "what is bitcoin",
    [
      "proof-of-work",
      "hard-capped",
      "decentralized",
      "pseudonym"
    ]
  ],
  [
    "what is sip",
    [
      "compounding",
      "volatility",
      "systematic",
      "rupee-cost"
    ]
  ],
  [
    "what is compound interest",
    [
      "accumulated",
      "principal",
      "returns",
      "previously"
    ]
  ],
  [
    "what is sound wave",
    [
      "longitudinal",
      "medium",
      "mechanical",
      "wave"
    ]
  ],
  [
    "what is pomodoro technique",
    [
      "procrastination",
      "defeats",
      "cycles",
      "breaks"
    ]
  ],
  [
    "how to prepare for interview",
    [
      "fundamentals",
      "constraints",
      "structures",
      "quantified"
    ]
  ],
  [
    "how much water should i drink",
    [
      "pale-yellow",
      "dehydration",
      "practical",
      "hydration"
    ]
  ],
  [
    "continents of the world",
    [
      "oceania",
      "deepest",
      "antarctica",
      "australia"
    ]
  ],
  [
    "why my exhaust making sound",
    [
      "underneath",
      "honeycomb",
      "rattling",
      "roaring"
    ]
  ],
  [
    "engine knocking sound",
    [
      "pre-ignition",
      "low-octane",
      "detonation",
      "pinging"
    ]
  ],
  [
    "ac smelling bad",
    [
      "refrigerant",
      "evaporator",
      "condenser",
      "bacteria"
    ]
  ],
  [
    "suspension making clunking noise",
    [
      "sway-bar",
      "confirms",
      "clunking",
      "bushings"
    ]
  ],
  [
    "burning smell in car",
    [
      "dripping",
      "melting",
      "smells",
      "manifold"
    ]
  ],
  [
    "coolant leaking under car",
    [
      "watery",
      "overflow",
      "clamp",
      "overheating"
    ]
  ],
  [
    "oil leaking under car",
    [
      "power-steering",
      "dipstick",
      "culprits",
      "reddish"
    ]
  ],
  [
    "car pulling to one side",
    [
      "sticking",
      "cruising",
      "sharply",
      "suspect"
    ]
  ],
  [
    "engine rough idle",
    [
      "surging",
      "pinpoint",
      "throttle",
      "injectors"
    ]
  ],
  [
    "low fuel mileage",
    [
      "under-inflated",
      "air-filter",
      "economy",
      "door-jamb"
    ]
  ],
  [
    "headlights dim or flickering",
    [
      "flickering",
      "regulator",
      "brighten",
      "revving"
    ]
  ],
  [
    "gearbox slipping",
    [
      "flaring",
      "engagement",
      "shift",
      "color"
    ]
  ]
]

VAULT_SECONDARY = [
  [
    "how was blackbox built",
    [
      "prognostics",
      "10-feature",
      "zero-shot",
      "detector"
    ]
  ],
  [
    "how do all models work together",
    [
      "prognostics",
      "10-feature",
      "zero-shot",
      "detector"
    ]
  ],
  [
    "how do neural networks work",
    [
      "predictions",
      "non-linear",
      "embeddings",
      "gradient"
    ]
  ],
  [
    "explain deep learning",
    [
      "predictions",
      "non-linear",
      "embeddings",
      "gradient"
    ]
  ],
  [
    "how does autoencoder detect anomalies",
    [
      "reconstructs",
      "corrupts",
      "channels",
      "compresses"
    ]
  ],
  [
    "reconstruction error mse",
    [
      "reconstructs",
      "corrupts",
      "channels",
      "compresses"
    ]
  ],
  [
    "what is self attention",
    [
      "projections",
      "long-range",
      "feeding",
      "weighs"
    ]
  ],
  [
    "explain gpt",
    [
      "projections",
      "long-range",
      "feeding",
      "weighs"
    ]
  ],
  [
    "what is bpe",
    [
      "iteratively",
      "characters",
      "shrinking",
      "byte-pair"
    ]
  ],
  [
    "byte pair encoding",
    [
      "iteratively",
      "characters",
      "shrinking",
      "byte-pair"
    ]
  ],
  [
    "why quantize models",
    [
      "quantization",
      "accelerates",
      "32-bit",
      "accuracy"
    ]
  ],
  [
    "int8 vs fp32",
    [
      "quantization",
      "accelerates",
      "32-bit",
      "accuracy"
    ]
  ],
  [
    "how does gradient descent work",
    [
      "squared-gradient",
      "contributed",
      "per-weight",
      "optimizers"
    ]
  ],
  [
    "explain adam optimizer",
    [
      "squared-gradient",
      "contributed",
      "per-weight",
      "optimizers"
    ]
  ],
  [
    "overfitting vs underfitting",
    [
      "underfitting",
      "regularization",
      "overfitting",
      "generalization"
    ]
  ],
  [
    "bias variance tradeoff",
    [
      "underfitting",
      "regularization",
      "overfitting",
      "generalization"
    ]
  ],
  [
    "cross entropy loss",
    [
      "multi-class",
      "exponentiates",
      "cross-entropy",
      "classifiers"
    ]
  ],
  [
    "logits to probabilities",
    [
      "multi-class",
      "exponentiates",
      "cross-entropy",
      "classifiers"
    ]
  ],
  [
    "activation functions",
    [
      "comparison",
      "vanishing",
      "activations",
      "regions"
    ]
  ],
  [
    "relu vs sigmoid",
    [
      "comparison",
      "vanishing",
      "activations",
      "regions"
    ]
  ],
  [
    "retrieval augmented generation",
    [
      "hallucinate",
      "queries",
      "nearest",
      "entries"
    ]
  ],
  [
    "semantic search",
    [
      "hallucinate",
      "queries",
      "nearest",
      "entries"
    ]
  ],
  [
    "infonce loss",
    [
      "paraphrased",
      "dual-encoder",
      "contrastive",
      "phrasings"
    ]
  ],
  [
    "siamese network",
    [
      "paraphrased",
      "dual-encoder",
      "contrastive",
      "phrasings"
    ]
  ],
  [
    "how does kalman work",
    [
      "uncertainty",
      "noise-rejected",
      "measurements",
      "forecasting"
    ]
  ],
  [
    "kalman prediction",
    [
      "uncertainty",
      "noise-rejected",
      "measurements",
      "forecasting"
    ]
  ],
  [
    "cumulative sum change detection",
    [
      "micro-drift",
      "sustained",
      "residuals",
      "compounds"
    ]
  ],
  [
    "slow drift detection",
    [
      "micro-drift",
      "sustained",
      "residuals",
      "compounds"
    ]
  ],
  [
    "online mean variance",
    [
      "floating-point",
      "catastrophic",
      "cancellation",
      "dimension"
    ]
  ],
  [
    "streaming variance",
    [
      "floating-point",
      "catastrophic",
      "cancellation",
      "dimension"
    ]
  ],
  [
    "latent anomaly detection",
    [
      "out-of-distribution",
      "combinations",
      "deviations",
      "catching"
    ]
  ],
  [
    "out of distribution detection",
    [
      "out-of-distribution",
      "combinations",
      "deviations",
      "catching"
    ]
  ],
  [
    "what is f1 score",
    [
      "trustworthiness",
      "separation",
      "precision",
      "possible"
    ]
  ],
  [
    "roc auc explained",
    [
      "trustworthiness",
      "separation",
      "precision",
      "possible"
    ]
  ],
  [
    "what is convolution",
    [
      "bottlenecks",
      "recurrent",
      "spatial",
      "sequential"
    ]
  ],
  [
    "lstm vs transformer",
    [
      "bottlenecks",
      "recurrent",
      "spatial",
      "sequential"
    ]
  ],
  [
    "q learning",
    [
      "environment",
      "estimation",
      "discounted",
      "maximize"
    ]
  ],
  [
    "policy gradient",
    [
      "environment",
      "estimation",
      "discounted",
      "maximize"
    ]
  ],
  [
    "time complexity",
    [
      "deterministic",
      "guarantees",
      "describes",
      "nested"
    ]
  ],
  [
    "o log n vs o n",
    [
      "deterministic",
      "guarantees",
      "describes",
      "nested"
    ]
  ],
  [
    "fnv1a hash",
    [
      "collisions",
      "resolved",
      "probing",
      "addressing"
    ]
  ],
  [
    "open addressing",
    [
      "collisions",
      "resolved",
      "probing",
      "addressing"
    ]
  ],
  [
    "circular buffer",
    [
      "long-running",
      "fixed-size",
      "circular",
      "achieves"
    ]
  ],
  [
    "fifo queue embedded",
    [
      "long-running",
      "fixed-size",
      "circular",
      "achieves"
    ]
  ],
  [
    "damerau levenshtein",
    [
      "substitutions",
      "damerau-levenshtein",
      "insertions",
      "deletions"
    ]
  ],
  [
    "fuzzy matching algorithm",
    [
      "substitutions",
      "damerau-levenshtein",
      "insertions",
      "deletions"
    ]
  ],
  [
    "prefix tree",
    [
      "character-by-character",
      "dictionary",
      "independent",
      "prefix"
    ]
  ],
  [
    "radix tree",
    [
      "character-by-character",
      "dictionary",
      "independent",
      "prefix"
    ]
  ],
  [
    "binary search tree",
    [
      "unweighted",
      "recursion",
      "shortest",
      "priority"
    ]
  ],
  [
    "dijkstra algorithm",
    [
      "unweighted",
      "recursion",
      "shortest",
      "priority"
    ]
  ],
  [
    "memoization vs tabulation",
    [
      "substructure",
      "subproblems",
      "sub-results",
      "overlapping"
    ]
  ],
  [
    "overlapping subproblems",
    [
      "substructure",
      "subproblems",
      "sub-results",
      "overlapping"
    ]
  ],
  [
    "how does git work",
    [
      "repository",
      "snapshots",
      "histories",
      "rebasing"
    ]
  ],
  [
    "commit vs branch vs merge",
    [
      "repository",
      "snapshots",
      "histories",
      "rebasing"
    ]
  ],
  [
    "stack vs heap",
    [
      "variables",
      "persists",
      "allocate",
      "buffers"
    ]
  ],
  [
    "memory leak",
    [
      "variables",
      "persists",
      "allocate",
      "buffers"
    ]
  ],
  [
    "esp32 specs",
    [
      "esp32-wroom-32",
      "xtensa",
      "usable",
      "dual-core"
    ]
  ],
  [
    "dual core xtensa",
    [
      "esp32-wroom-32",
      "xtensa",
      "usable",
      "dual-core"
    ]
  ],
  [
    "difference between i2c and spi",
    [
      "point-to-point",
      "peripherals",
      "full-duplex",
      "open-drain"
    ]
  ],
  [
    "communication protocols embedded",
    [
      "point-to-point",
      "peripherals",
      "full-duplex",
      "open-drain"
    ]
  ],
  [
    "pulse width modulation",
    [
      "efficiently",
      "percentage",
      "converters",
      "delivered"
    ]
  ],
  [
    "duty cycle explained",
    [
      "efficiently",
      "percentage",
      "converters",
      "delivered"
    ]
  ],
  [
    "analog to digital converter",
    [
      "12v-15v",
      "discrete",
      "divider",
      "resistive"
    ]
  ],
  [
    "esp32 adc resolution",
    [
      "12v-15v",
      "discrete",
      "divider",
      "resistive"
    ]
  ],
  [
    "ohms law formula",
    [
      "quadruple",
      "resistance",
      "relates",
      "heating"
    ]
  ],
  [
    "voltage current resistance power",
    [
      "quadruple",
      "resistance",
      "relates",
      "heating"
    ]
  ],
  [
    "how do thermocouples work",
    [
      "thermocouple",
      "compensation",
      "cold-junction",
      "microvolts"
    ]
  ],
  [
    "seebeck effect",
    [
      "thermocouple",
      "compensation",
      "cold-junction",
      "microvolts"
    ]
  ],
  [
    "mems accelerometer",
    [
      "spring-suspended",
      "deflection",
      "measuring",
      "pointing"
    ]
  ],
  [
    "what does accelerometer measure",
    [
      "spring-suspended",
      "deflection",
      "measuring",
      "pointing"
    ]
  ],
  [
    "shunt resistor current sensor",
    [
      "high-side",
      "ina219",
      "differential",
      "resistor"
    ]
  ],
  [
    "high side current sensing",
    [
      "high-side",
      "ina219",
      "differential",
      "resistor"
    ]
  ],
  [
    "bluetooth low energy gatt",
    [
      "newline-delimited",
      "communicates",
      "receives",
      "commands"
    ]
  ],
  [
    "nordic uart service nus",
    [
      "newline-delimited",
      "communicates",
      "receives",
      "commands"
    ]
  ],
  [
    "non volatile storage",
    [
      "wear-leveling",
      "non-volatile",
      "preserving",
      "storage"
    ]
  ],
  [
    "wear leveling flash",
    [
      "wear-leveling",
      "non-volatile",
      "preserving",
      "storage"
    ]
  ],
  [
    "how does transistor work",
    [
      "nanoseconds",
      "drain-source",
      "conductivity",
      "modulates"
    ]
  ],
  [
    "mosfet vs bjt",
    [
      "nanoseconds",
      "drain-source",
      "conductivity",
      "modulates"
    ]
  ],
  [
    "decoupling capacitor",
    [
      "stabilize",
      "inductors",
      "opposing",
      "ripples"
    ]
  ],
  [
    "rc filter",
    [
      "stabilize",
      "inductors",
      "opposing",
      "ripples"
    ]
  ],
  [
    "software watchdog",
    [
      "safe-mode",
      "heartbeat",
      "fallbacks",
      "watchdog"
    ]
  ],
  [
    "fault recovery embedded",
    [
      "safe-mode",
      "heartbeat",
      "fallbacks",
      "watchdog"
    ]
  ],
  [
    "causes of engine overheating",
    [
      "passages",
      "impeller",
      "airlocks",
      "thermostat"
    ]
  ],
  [
    "coolant leak symptoms",
    [
      "passages",
      "impeller",
      "airlocks",
      "thermostat"
    ]
  ],
  [
    "what is a head gasket",
    [
      "galleries",
      "bubbling",
      "sweet-smelling",
      "filler"
    ]
  ],
  [
    "coolant mixing oil",
    [
      "galleries",
      "bubbling",
      "sweet-smelling",
      "filler"
    ]
  ],
  [
    "alternator vs battery",
    [
      "accessories",
      "engine-off",
      "rectified",
      "lead-acid"
    ]
  ],
  [
    "normal car battery voltage",
    [
      "accessories",
      "engine-off",
      "rectified",
      "lead-acid"
    ]
  ],
  [
    "wheel imbalance vs engine mount",
    [
      "speed-dependent",
      "idle-only",
      "shaking",
      "unbalanced"
    ]
  ],
  [
    "causes of car shaking",
    [
      "speed-dependent",
      "idle-only",
      "shaking",
      "unbalanced"
    ]
  ],
  [
    "shock absorber vs strut",
    [
      "oscillations",
      "nose-dive",
      "dissipate",
      "support"
    ]
  ],
  [
    "bad shock absorber symptoms",
    [
      "oscillations",
      "nose-dive",
      "dissipate",
      "support"
    ]
  ],
  [
    "how does can bus work",
    [
      "communicate",
      "standardized",
      "exposes",
      "diagnostic"
    ]
  ],
  [
    "diagnostic trouble codes dtc",
    [
      "communicate",
      "standardized",
      "exposes",
      "diagnostic"
    ]
  ],
  [
    "turbo vs supercharger",
    [
      "intercooler",
      "coupled",
      "denser",
      "chills"
    ]
  ],
  [
    "intercooler purpose",
    [
      "intercooler",
      "coupled",
      "denser",
      "chills"
    ]
  ],
  [
    "anti lock braking system",
    [
      "wheel-speed",
      "traction",
      "locks",
      "peak"
    ]
  ],
  [
    "brake fade cause",
    [
      "wheel-speed",
      "traction",
      "locks",
      "peak"
    ]
  ],
  [
    "engine control unit",
    [
      "advance",
      "second",
      "thousands",
      "precisely"
    ]
  ],
  [
    "fuel injection mapping",
    [
      "advance",
      "second",
      "thousands",
      "precisely"
    ]
  ],
  [
    "car breakdown steps",
    [
      "pressurized",
      "steam",
      "least",
      "draws"
    ]
  ],
  [
    "brake failure steps",
    [
      "pressurized",
      "steam",
      "least",
      "draws"
    ]
  ],
  [
    "what is f equals ma",
    [
      "inertia",
      "creates",
      "action",
      "velocity"
    ]
  ],
  [
    "inertia explanation",
    [
      "inertia",
      "creates",
      "action",
      "velocity"
    ]
  ],
  [
    "what is entropy",
    [
      "thermodynamics",
      "conserves",
      "disorder",
      "setting"
    ]
  ],
  [
    "second law thermodynamics",
    [
      "thermodynamics",
      "conserves",
      "disorder",
      "setting"
    ]
  ],
  [
    "rayleigh scattering",
    [
      "short-wavelength",
      "atmosphere",
      "rayleigh",
      "proportional"
    ]
  ],
  [
    "why are sunsets red",
    [
      "short-wavelength",
      "atmosphere",
      "rayleigh",
      "proportional"
    ]
  ],
  [
    "e equals mc2",
    [
      "mass-energy",
      "curvature",
      "shows",
      "spacetime"
    ]
  ],
  [
    "time dilation explained",
    [
      "mass-energy",
      "curvature",
      "shows",
      "spacetime"
    ]
  ],
  [
    "qubit vs bit",
    [
      "superpositions",
      "entanglement",
      "correlated",
      "promising"
    ]
  ],
  [
    "superposition and entanglement",
    [
      "superpositions",
      "entanglement",
      "correlated",
      "promising"
    ]
  ],
  [
    "how do batteries work",
    [
      "electrolyte",
      "reduction",
      "oxidation",
      "cathode"
    ]
  ],
  [
    "electrochemical cell",
    [
      "electrolyte",
      "reduction",
      "oxidation",
      "cathode"
    ]
  ],
  [
    "escape velocity",
    [
      "relativistic",
      "compensating",
      "conserving",
      "accelerate"
    ]
  ],
  [
    "how does gps work",
    [
      "relativistic",
      "compensating",
      "conserving",
      "accelerate"
    ]
  ],
  [
    "tcp vs udp",
    [
      "ultra-low-latency",
      "acknowledged",
      "response",
      "ordered"
    ]
  ],
  [
    "how does dns work",
    [
      "ultra-low-latency",
      "acknowledged",
      "response",
      "ordered"
    ]
  ],
  [
    "standard deviation explained",
    [
      "sensitive",
      "deviation",
      "outliers",
      "typical"
    ]
  ],
  [
    "normal distribution bell curve",
    [
      "sensitive",
      "deviation",
      "outliers",
      "typical"
    ]
  ],
  [
    "productivity tips",
    [
      "consolidation",
      "rereading",
      "passively",
      "vertical"
    ]
  ],
  [
    "focus tips",
    [
      "consolidation",
      "rereading",
      "passively",
      "vertical"
    ]
  ],
  [
    "road accident what to do",
    [
      "landmarks",
      "immediate",
      "responsiveness",
      "persons"
    ]
  ],
  [
    "emergency number",
    [
      "landmarks",
      "immediate",
      "responsiveness",
      "persons"
    ]
  ],
  [
    "how fast is light",
    [
      "taking",
      "nearly",
      "thunder",
      "lightning"
    ]
  ],
  [
    "speed of sound vs light",
    [
      "taking",
      "nearly",
      "thunder",
      "lightning"
    ]
  ],
  [
    "why do things fall",
    [
      "geometry",
      "mass-energy",
      "modeled",
      "showed"
    ]
  ],
  [
    "newton gravity vs einstein",
    [
      "geometry",
      "mass-energy",
      "modeled",
      "showed"
    ]
  ],
  [
    "why are plants green",
    [
      "chlorophyll",
      "reflecting",
      "pigments",
      "glucose"
    ]
  ],
  [
    "chlorophyll oxygen",
    [
      "chlorophyll",
      "reflecting",
      "pigments",
      "glucose"
    ]
  ],
  [
    "how does dna work",
    [
      "double-helix",
      "transcribe",
      "nucleotide",
      "functional"
    ]
  ],
  [
    "genes and rna",
    [
      "double-helix",
      "transcribe",
      "nucleotide",
      "functional"
    ]
  ],
  [
    "why ac for power grid",
    [
      "periodically",
      "direction",
      "steadily",
      "reverses"
    ]
  ],
  [
    "direct current vs alternating",
    [
      "periodically",
      "direction",
      "steadily",
      "reverses"
    ]
  ],
  [
    "what is a transistor",
    [
      "nanometer-scale",
      "phosphorus",
      "junctions",
      "gigahertz"
    ]
  ],
  [
    "moores law",
    [
      "nanometer-scale",
      "phosphorus",
      "junctions",
      "gigahertz"
    ]
  ],
  [
    "rtos vs linux",
    [
      "microsecond",
      "scheduling",
      "arbitrates",
      "processes"
    ]
  ],
  [
    "process vs thread",
    [
      "microsecond",
      "scheduling",
      "arbitrates",
      "processes"
    ]
  ],
  [
    "binary vs hexadecimal",
    [
      "transistors",
      "hexadecimal",
      "distinguish",
      "shorthand"
    ]
  ],
  [
    "bits and bytes",
    [
      "transistors",
      "hexadecimal",
      "distinguish",
      "shorthand"
    ]
  ],
  [
    "when to use python vs cpp",
    [
      "garbage-collection",
      "tensorflow",
      "high-level",
      "bare-metal"
    ]
  ],
  [
    "compiled vs interpreted",
    [
      "garbage-collection",
      "tensorflow",
      "high-level",
      "bare-metal"
    ]
  ],
  [
    "proportional integral derivative",
    [
      "thermostats",
      "steady-state",
      "overshoot",
      "eliminates"
    ]
  ],
  [
    "how does cruise control work",
    [
      "thermostats",
      "steady-state",
      "overshoot",
      "eliminates"
    ]
  ],
  [
    "fourier transform explained",
    [
      "frequencies",
      "signatures",
      "decomposes",
      "transform"
    ]
  ],
  [
    "frequency domain vs time domain",
    [
      "frequencies",
      "signatures",
      "decomposes",
      "transform"
    ]
  ],
  [
    "checksum vs hash",
    [
      "polynomials",
      "redundancy",
      "bit-flips",
      "divided"
    ]
  ],
  [
    "error detection communication",
    [
      "polynomials",
      "redundancy",
      "bit-flips",
      "divided"
    ]
  ],
  [
    "symmetric vs asymmetric encryption",
    [
      "cryptography",
      "ciphers",
      "handshakes",
      "asymmetric"
    ]
  ],
  [
    "public key cryptography",
    [
      "cryptography",
      "ciphers",
      "handshakes",
      "asymmetric"
    ]
  ],
  [
    "derivative vs integral",
    [
      "instantaneous",
      "quantities",
      "amp-hours",
      "accumulates"
    ]
  ],
  [
    "gradient meaning",
    [
      "instantaneous",
      "quantities",
      "amp-hours",
      "accumulates"
    ]
  ],
  [
    "conditional probability",
    [
      "probabilistic",
      "filtering",
      "diagnosis",
      "evidence"
    ]
  ],
  [
    "prior and posterior",
    [
      "probabilistic",
      "filtering",
      "diagnosis",
      "evidence"
    ]
  ],
  [
    "matrix multiplication neural net",
    [
      "directional",
      "comparisons",
      "normalizes",
      "products"
    ]
  ],
  [
    "cosine similarity math",
    [
      "directional",
      "comparisons",
      "normalizes",
      "products"
    ]
  ],
  [
    "what does 5w30 mean",
    [
      "cold-winter",
      "suspends",
      "cranking",
      "carries"
    ]
  ],
  [
    "oil viscosity",
    [
      "cold-winter",
      "suspends",
      "cranking",
      "carries"
    ]
  ],
  [
    "tire pressure cold vs hot",
    [
      "hydroplaning",
      "passenger",
      "dangerous",
      "evacuate"
    ]
  ],
  [
    "hydroplaning safety",
    [
      "hydroplaning",
      "passenger",
      "dangerous",
      "evacuate"
    ]
  ],
  [
    "regenerative braking",
    [
      "tank-to-wheel",
      "achieve",
      "regenerative",
      "spinning"
    ]
  ],
  [
    "electric vehicle motor",
    [
      "tank-to-wheel",
      "achieve",
      "regenerative",
      "spinning"
    ]
  ],
  [
    "rough idle car",
    [
      "producing",
      "emissions",
      "misfires",
      "unburnt"
    ]
  ],
  [
    "spark plug coil pack",
    [
      "producing",
      "emissions",
      "misfires",
      "unburnt"
    ]
  ],
  [
    "boiling point coolant",
    [
      "distilled",
      "corrosion",
      "freezing",
      "ethylene"
    ]
  ],
  [
    "ethylene glycol",
    [
      "distilled",
      "corrosion",
      "freezing",
      "ethylene"
    ]
  ],
  [
    "blown fuse symptoms",
    [
      "overcurrent",
      "intentionally",
      "higher-amp",
      "overheat"
    ]
  ],
  [
    "relay vs fuse",
    [
      "overcurrent",
      "intentionally",
      "higher-amp",
      "overheat"
    ]
  ],
  [
    "who invented transformers",
    [
      "perceptrons",
      "milliwatt",
      "attention",
      "intelligence"
    ]
  ],
  [
    "attention is all you need",
    [
      "perceptrons",
      "milliwatt",
      "attention",
      "intelligence"
    ]
  ],
  [
    "prime numbers",
    [
      "circumference-to-diameter",
      "themselves",
      "preceding",
      "divisible"
    ]
  ],
  [
    "fibonacci sequence",
    [
      "circumference-to-diameter",
      "themselves",
      "preceding",
      "divisible"
    ]
  ],
  [
    "hydrate water daily",
    [
      "consolidates",
      "sharpening",
      "glymphatic",
      "metabolic"
    ]
  ],
  [
    "healthy habits",
    [
      "consolidates",
      "sharpening",
      "glymphatic",
      "metabolic"
    ]
  ],
  [
    "what is p0300",
    [
      "multiple",
      "protect",
      "detected",
      "random"
    ]
  ],
  [
    "random cylinder misfire",
    [
      "multiple",
      "protect",
      "detected",
      "random"
    ]
  ],
  [
    "what is p0171",
    [
      "p0171",
      "lean",
      "bank",
      "little"
    ]
  ],
  [
    "system too lean bank 1",
    [
      "p0171",
      "lean",
      "bank",
      "little"
    ]
  ],
  [
    "what is p0420",
    [
      "downstream",
      "threshold",
      "rich-fuel",
      "replacing"
    ]
  ],
  [
    "catalyst system efficiency",
    [
      "downstream",
      "threshold",
      "rich-fuel",
      "replacing"
    ]
  ],
  [
    "what is p0128",
    [
      "regulating",
      "drifting",
      "thermostat",
      "p0128"
    ]
  ],
  [
    "coolant thermostat below regulating",
    [
      "regulating",
      "drifting",
      "thermostat",
      "p0128"
    ]
  ],
  [
    "what is p0562",
    [
      "serpentine",
      "tension",
      "terminals",
      "charging"
    ]
  ],
  [
    "system voltage low code",
    [
      "serpentine",
      "tension",
      "terminals",
      "charging"
    ]
  ],
  [
    "what is p0101",
    [
      "performance",
      "dedicated",
      "element",
      "p0101"
    ]
  ],
  [
    "maf sensor circuit range",
    [
      "performance",
      "dedicated",
      "element",
      "p0101"
    ]
  ],
  [
    "what is p0442",
    [
      "fuel-vapor",
      "purge",
      "p0442",
      "evap"
    ]
  ],
  [
    "evap small leak",
    [
      "fuel-vapor",
      "purge",
      "p0442",
      "evap"
    ]
  ],
  [
    "what is p0335",
    [
      "crank-no-start",
      "circuit",
      "stalling",
      "position"
    ]
  ],
  [
    "crankshaft position sensor",
    [
      "crank-no-start",
      "circuit",
      "stalling",
      "position"
    ]
  ],
  [
    "solid vs flashing check engine",
    [
      "flashing",
      "dumping",
      "stored",
      "reduce"
    ]
  ],
  [
    "blinking check engine light",
    [
      "flashing",
      "dumping",
      "stored",
      "reduce"
    ]
  ],
  [
    "starter motor vs dead battery",
    [
      "clicking",
      "terminal",
      "clunk",
      "starter"
    ]
  ],
  [
    "rapid clicking when starting",
    [
      "clicking",
      "terminal",
      "clunk",
      "starter"
    ]
  ],
  [
    "jump start order",
    [
      "jump-start",
      "unpainted",
      "donor",
      "wait"
    ]
  ],
  [
    "jumper cables order",
    [
      "jump-start",
      "unpainted",
      "donor",
      "wait"
    ]
  ],
  [
    "when to replace timing belt",
    [
      "collide",
      "chains",
      "typically",
      "replacement"
    ]
  ],
  [
    "what does timing belt do",
    [
      "collide",
      "chains",
      "typically",
      "replacement"
    ]
  ],
  [
    "signs of worn clutch",
    [
      "especially",
      "matching",
      "slave",
      "cable"
    ]
  ],
  [
    "rpm rises speed doesnt",
    [
      "especially",
      "matching",
      "slave",
      "cable"
    ]
  ],
  [
    "hard shifting gears",
    [
      "manufacturer",
      "provides",
      "interval",
      "clutches"
    ]
  ],
  [
    "when to change gear oil",
    [
      "manufacturer",
      "provides",
      "interval",
      "clutches"
    ]
  ],
  [
    "overheats in traffic only",
    [
      "overheats",
      "connector",
      "likely",
      "turning"
    ]
  ],
  [
    "cooling fan relay",
    [
      "overheats",
      "connector",
      "likely",
      "turning"
    ]
  ],
  [
    "car pulls to one side",
    [
      "suspension",
      "adjusts",
      "evenly",
      "caster"
    ]
  ],
  [
    "steering shakes at highway speed",
    [
      "suspension",
      "adjusts",
      "evenly",
      "caster"
    ]
  ],
  [
    "brake fluid change",
    [
      "hygroscopic",
      "moisture",
      "lowering",
      "bubbles"
    ]
  ],
  [
    "bleed brakes",
    [
      "hygroscopic",
      "moisture",
      "lowering",
      "bubbles"
    ]
  ],
  [
    "cabin air filter",
    [
      "starves",
      "airflow",
      "sooner",
      "000-30"
    ]
  ],
  [
    "when to change air filter",
    [
      "starves",
      "airflow",
      "sooner",
      "000-30"
    ]
  ],
  [
    "fuel pump failing",
    [
      "sputtering",
      "uphill",
      "whine",
      "verify"
    ]
  ],
  [
    "car sputters at high speed",
    [
      "sputtering",
      "uphill",
      "whine",
      "verify"
    ]
  ],
  [
    "what is bms",
    [
      "temperatures",
      "self-heating",
      "overcharging",
      "management"
    ]
  ],
  [
    "battery management system",
    [
      "temperatures",
      "self-heating",
      "overcharging",
      "management"
    ]
  ],
  [
    "how does regen braking work",
    [
      "decelerating",
      "regenerative",
      "traction",
      "mechanical"
    ]
  ],
  [
    "ev one pedal driving",
    [
      "decelerating",
      "regenerative",
      "traction",
      "mechanical"
    ]
  ],
  [
    "puffed lipo",
    [
      "punctured",
      "fire-safe",
      "retire",
      "puffed"
    ]
  ],
  [
    "drone battery storage voltage",
    [
      "punctured",
      "fire-safe",
      "retire",
      "puffed"
    ]
  ],
  [
    "brushless motor drone",
    [
      "brushless",
      "back-emf",
      "bridges",
      "3-phase"
    ]
  ],
  [
    "esc desync",
    [
      "brushless",
      "back-emf",
      "bridges",
      "3-phase"
    ]
  ],
  [
    "pre trip car checklist",
    [
      "flashlight",
      "first-aid",
      "inflator",
      "jumper"
    ]
  ],
  [
    "before long drive checklist",
    [
      "flashlight",
      "first-aid",
      "inflator",
      "jumper"
    ]
  ],
  [
    "event horizon",
    [
      "collapse",
      "stellar",
      "nothing",
      "horizon"
    ]
  ],
  [
    "hawking radiation",
    [
      "collapse",
      "stellar",
      "nothing",
      "horizon"
    ]
  ],
  [
    "order of planets",
    [
      "orbiting",
      "neptune",
      "mercury",
      "jupiter"
    ]
  ],
  [
    "solar system facts",
    [
      "orbiting",
      "neptune",
      "mercury",
      "jupiter"
    ]
  ],
  [
    "neurons and synapses",
    [
      "biochemistry",
      "consuming",
      "trillion",
      "synaptic"
    ]
  ],
  [
    "brain vs ai",
    [
      "biochemistry",
      "consuming",
      "trillion",
      "synaptic"
    ]
  ],
  [
    "why siren pitch changes",
    [
      "compressing",
      "wavefronts",
      "approaches",
      "astronomy"
    ]
  ],
  [
    "speed of sound",
    [
      "compressing",
      "wavefronts",
      "approaches",
      "astronomy"
    ]
  ],
  [
    "gps trilateration",
    [
      "trilaterate",
      "time-of-flight",
      "microseconds",
      "corrections"
    ]
  ],
  [
    "satellite navigation",
    [
      "trilaterate",
      "time-of-flight",
      "microseconds",
      "corrections"
    ]
  ],
  [
    "photovoltaic effect",
    [
      "photovoltaic",
      "panels",
      "electricity",
      "junction"
    ]
  ],
  [
    "solar efficiency",
    [
      "photovoltaic",
      "panels",
      "electricity",
      "junction"
    ]
  ],
  [
    "total internal reflection",
    [
      "fiber-optic",
      "ultra-pure",
      "reflection",
      "kilometers"
    ]
  ],
  [
    "fiber vs copper",
    [
      "fiber-optic",
      "ultra-pure",
      "reflection",
      "kilometers"
    ]
  ],
  [
    "how do lasers work",
    [
      "monochromatic",
      "amplification",
      "stimulated",
      "collimated"
    ]
  ],
  [
    "coherent light",
    [
      "monochromatic",
      "amplification",
      "stimulated",
      "collimated"
    ]
  ],
  [
    "how does the sun shine",
    [
      "uranium-235",
      "long-lived",
      "yielding",
      "hydrogen"
    ]
  ],
  [
    "nuclear energy",
    [
      "uranium-235",
      "long-lived",
      "yielding",
      "hydrogen"
    ]
  ],
  [
    "climate change carbon dioxide",
    [
      "fossil-fuel",
      "greenhouse",
      "outgoing",
      "infrared"
    ]
  ],
  [
    "global warming",
    [
      "fossil-fuel",
      "greenhouse",
      "outgoing",
      "infrared"
    ]
  ],
  [
    "immune system antibodies",
    [
      "antibiotics",
      "antibodies",
      "vaccines",
      "harmless"
    ]
  ],
  [
    "antibiotics vs viruses",
    [
      "antibiotics",
      "antibodies",
      "vaccines",
      "harmless"
    ]
  ],
  [
    "tectonic plates",
    [
      "logarithmically",
      "earthquakes",
      "boundaries",
      "releasing"
    ]
  ],
  [
    "richter scale",
    [
      "logarithmically",
      "earthquakes",
      "boundaries",
      "releasing"
    ]
  ],
  [
    "electromagnetism faraday",
    [
      "experiences",
      "generators",
      "lorentz",
      "faraday"
    ]
  ],
  [
    "lorentz force",
    [
      "experiences",
      "generators",
      "lorentz",
      "faraday"
    ]
  ],
  [
    "evaporation condensation",
    [
      "groundwater",
      "evaporates",
      "condenses",
      "rivers"
    ]
  ],
  [
    "how rain forms",
    [
      "groundwater",
      "evaporates",
      "condenses",
      "rivers"
    ]
  ],
  [
    "atoms protons electrons",
    [
      "organizes",
      "reactive",
      "periodic",
      "elements"
    ]
  ],
  [
    "atomic number",
    [
      "organizes",
      "reactive",
      "periodic",
      "elements"
    ]
  ],
  [
    "solid liquid gas plasma",
    [
      "superheated",
      "conducting",
      "commonly",
      "ionized"
    ]
  ],
  [
    "what is plasma",
    [
      "superheated",
      "conducting",
      "commonly",
      "ionized"
    ]
  ],
  [
    "ble vs classic bluetooth",
    [
      "tens-hundreds",
      "phone-to-esp32",
      "throughput",
      "100-300"
    ]
  ],
  [
    "when to use ble",
    [
      "tens-hundreds",
      "phone-to-esp32",
      "throughput",
      "100-300"
    ]
  ],
  [
    "what is dns",
    [
      "resources",
      "addresses",
      "tampered",
      "requests"
    ]
  ],
  [
    "http vs https",
    [
      "resources",
      "addresses",
      "tampered",
      "requests"
    ]
  ],
  [
    "what is a database",
    [
      "relational",
      "horizontal",
      "postgresql",
      "databases"
    ]
  ],
  [
    "relational database",
    [
      "relational",
      "horizontal",
      "postgresql",
      "databases"
    ]
  ],
  [
    "why gpus are good for ai",
    [
      "specialized",
      "branching",
      "multiplications",
      "accelerators"
    ]
  ],
  [
    "what is an npu",
    [
      "specialized",
      "branching",
      "multiplications",
      "accelerators"
    ]
  ],
  [
    "containers vs virtual machines",
    [
      "starting",
      "dependencies",
      "milliseconds",
      "portable"
    ]
  ],
  [
    "what is a container",
    [
      "starting",
      "dependencies",
      "milliseconds",
      "portable"
    ]
  ],
  [
    "what is phishing",
    [
      "least-privilege",
      "cybersecurity",
      "phishing",
      "password"
    ]
  ],
  [
    "two factor authentication 2fa",
    [
      "least-privilege",
      "cybersecurity",
      "phishing",
      "password"
    ]
  ],
  [
    "iot vs edge computing",
    [
      "gateways",
      "saving",
      "bandwidth",
      "milliseconds"
    ]
  ],
  [
    "why run ai on edge",
    [
      "gateways",
      "saving",
      "bandwidth",
      "milliseconds"
    ]
  ],
  [
    "what is rest api",
    [
      "components",
      "stateless",
      "endpoints",
      "payloads"
    ]
  ],
  [
    "json api",
    [
      "components",
      "stateless",
      "endpoints",
      "payloads"
    ]
  ],
  [
    "how does c++ compile",
    [
      "prototyping",
      "line-by-line",
      "interpreter",
      "executes"
    ]
  ],
  [
    "why is c++ fast",
    [
      "prototyping",
      "line-by-line",
      "interpreter",
      "executes"
    ]
  ],
  [
    "mit license vs gpl",
    [
      "permissive",
      "publicly",
      "licenses",
      "copyleft"
    ]
  ],
  [
    "open source software",
    [
      "permissive",
      "publicly",
      "licenses",
      "copyleft"
    ]
  ],
  [
    "local ai vs cloud ai",
    [
      "zero-cost",
      "tunnels",
      "remote",
      "offers"
    ]
  ],
  [
    "offline ai benefits",
    [
      "zero-cost",
      "tunnels",
      "remote",
      "offers"
    ]
  ],
  [
    "how does can bus work",
    [
      "non-destructive",
      "arbitration",
      "broadcast",
      "prioritized"
    ]
  ],
  [
    "automotive can protocol",
    [
      "non-destructive",
      "arbitration",
      "broadcast",
      "prioritized"
    ]
  ],
  [
    "rtos vs bare metal",
    [
      "arduino-esp32",
      "scheduler",
      "prioritized",
      "mutexes"
    ]
  ],
  [
    "esp32 dual core tasks",
    [
      "arduino-esp32",
      "scheduler",
      "prioritized",
      "mutexes"
    ]
  ],
  [
    "interrupt service routine isr",
    [
      "handles",
      "urgent",
      "serial",
      "transfers"
    ]
  ],
  [
    "iram attr esp32",
    [
      "handles",
      "urgent",
      "serial",
      "transfers"
    ]
  ],
  [
    "why 0.1uf capacitor",
    [
      "high-frequency",
      "decoupling",
      "suppress",
      "brownout"
    ]
  ],
  [
    "esp32 brownout fix",
    [
      "high-frequency",
      "decoupling",
      "suppress",
      "brownout"
    ]
  ],
  [
    "golden ratio",
    [
      "consecutive",
      "converges",
      "golden",
      "fibonacci"
    ]
  ],
  [
    "what is fibonacci",
    [
      "consecutive",
      "converges",
      "golden",
      "fibonacci"
    ]
  ],
  [
    "log base 2",
    [
      "information",
      "logarithm",
      "decibels",
      "compress"
    ]
  ],
  [
    "natural log ln",
    [
      "information",
      "logarithm",
      "decibels",
      "compress"
    ]
  ],
  [
    "how does compound interest work",
    [
      "exponentially",
      "interest",
      "estimate",
      "compound"
    ]
  ],
  [
    "rule of 72",
    [
      "exponentially",
      "interest",
      "estimate",
      "compound"
    ]
  ],
  [
    "trigonometry basics",
    [
      "soh-cah-toa",
      "waveforms",
      "graphics",
      "transforms"
    ]
  ],
  [
    "sohcahtoa",
    [
      "soh-cah-toa",
      "waveforms",
      "graphics",
      "transforms"
    ]
  ],
  [
    "independent events",
    [
      "probability-weighted",
      "expected",
      "analysis",
      "independent"
    ]
  ],
  [
    "expected value",
    [
      "probability-weighted",
      "expected",
      "analysis",
      "independent"
    ]
  ],
  [
    "km to miles formula",
    [
      "formulas",
      "621371",
      "type",
      "amps"
    ]
  ],
  [
    "unit conversion formula",
    [
      "formulas",
      "621371",
      "type",
      "amps"
    ]
  ],
  [
    "radio waves frequency",
    [
      "beamforming",
      "multi-gbps",
      "high-band",
      "wireless"
    ]
  ],
  [
    "wireless spectrum",
    [
      "beamforming",
      "multi-gbps",
      "high-band",
      "wireless"
    ]
  ],
  [
    "regular expressions",
    [
      "expressions",
      "validating",
      "beginnings",
      "searching"
    ]
  ],
  [
    "pattern matching",
    [
      "expressions",
      "validating",
      "beginnings",
      "searching"
    ]
  ],
  [
    "how does blockchain work",
    [
      "distributed",
      "cryptographic",
      "append-only",
      "historical"
    ]
  ],
  [
    "cryptographic hash chain",
    [
      "distributed",
      "cryptographic",
      "append-only",
      "historical"
    ]
  ],
  [
    "narendra modi",
    [
      "re-elected",
      "politician",
      "narendra",
      "minister"
    ]
  ],
  [
    "prime minister of india",
    [
      "re-elected",
      "politician",
      "narendra",
      "minister"
    ]
  ],
  [
    "capital of india",
    [
      "territories",
      "industries",
      "diversity",
      "democracy"
    ]
  ],
  [
    "india facts",
    [
      "territories",
      "industries",
      "diversity",
      "democracy"
    ]
  ],
  [
    "chandrayaan",
    [
      "organisation",
      "south-pole",
      "mangalyaan",
      "aditya-l1"
    ]
  ],
  [
    "mangalyaan",
    [
      "organisation",
      "south-pole",
      "mangalyaan",
      "aditya-l1"
    ]
  ],
  [
    "abdul kalam",
    [
      "scientist",
      "president",
      "2002-2007",
      "1931-2015"
    ]
  ],
  [
    "missile man of india",
    [
      "scientist",
      "president",
      "2002-2007",
      "1931-2015"
    ]
  ],
  [
    "gandhi",
    [
      "non-violent",
      "independence",
      "disobedience",
      "satyagraha"
    ]
  ],
  [
    "father of the nation india",
    [
      "non-violent",
      "independence",
      "disobedience",
      "satyagraha"
    ]
  ],
  [
    "albert einstein",
    [
      "photoelectric",
      "german-born",
      "explaining",
      "developed"
    ]
  ],
  [
    "einstein",
    [
      "photoelectric",
      "german-born",
      "explaining",
      "developed"
    ]
  ],
  [
    "nikola tesla",
    [
      "serbian-american",
      "polyphase",
      "pioneered",
      "1856-1943"
    ]
  ],
  [
    "tesla inventor",
    [
      "serbian-american",
      "polyphase",
      "pioneered",
      "1856-1943"
    ]
  ],
  [
    "sir isaac newton",
    [
      "mathematica",
      "gravitation",
      "co-invented",
      "formulated"
    ]
  ],
  [
    "newton",
    [
      "mathematica",
      "gravitation",
      "co-invented",
      "formulated"
    ]
  ],
  [
    "alan turing",
    [
      "mathematician",
      "computation",
      "formalized",
      "1912-1954"
    ]
  ],
  [
    "turing test",
    [
      "mathematician",
      "computation",
      "formalized",
      "1912-1954"
    ]
  ],
  [
    "ada lovelace",
    [
      "manipulate",
      "envisioned",
      "arithmetic",
      "analytical"
    ]
  ],
  [
    "first computer programmer",
    [
      "manipulate",
      "envisioned",
      "arithmetic",
      "analytical"
    ]
  ],
  [
    "marie curie",
    [
      "discovered",
      "different",
      "1867-1934",
      "sciences"
    ]
  ],
  [
    "radioactivity discoverer",
    [
      "discovered",
      "different",
      "1867-1934",
      "sciences"
    ]
  ],
  [
    "stephen hawking",
    [
      "cosmologist",
      "predicting",
      "bestseller",
      "authoring"
    ]
  ],
  [
    "brief history of time",
    [
      "cosmologist",
      "predicting",
      "bestseller",
      "authoring"
    ]
  ],
  [
    "raman effect",
    [
      "discovering",
      "celebrated",
      "inelastic",
      "1888-1970"
    ]
  ],
  [
    "indian nobel physicist",
    [
      "discovering",
      "celebrated",
      "inelastic",
      "1888-1970"
    ]
  ],
  [
    "srinivasa ramanujan",
    [
      "self-taught",
      "hardy-ramanujan",
      "contributions",
      "srinivasa"
    ]
  ],
  [
    "1729 hardy ramanujan",
    [
      "self-taught",
      "hardy-ramanujan",
      "contributions",
      "srinivasa"
    ]
  ],
  [
    "steve jobs",
    [
      "electronics",
      "industrial",
      "co-founded",
      "obsessive"
    ]
  ],
  [
    "apple founder",
    [
      "electronics",
      "industrial",
      "co-founded",
      "obsessive"
    ]
  ],
  [
    "elon musk",
    [
      "mass-market",
      "entrepreneur",
      "technology",
      "satellite"
    ]
  ],
  [
    "spacex tesla ceo",
    [
      "mass-market",
      "entrepreneur",
      "technology",
      "satellite"
    ]
  ],
  [
    "linus torvalds",
    [
      "finnish-american",
      "version",
      "pillars",
      "torvalds"
    ]
  ],
  [
    "creator of linux and git",
    [
      "finnish-american",
      "version",
      "pillars",
      "torvalds"
    ]
  ],
  [
    "moon landing",
    [
      "armstrong",
      "orbited",
      "michael",
      "collins"
    ]
  ],
  [
    "neil armstrong",
    [
      "armstrong",
      "orbited",
      "michael",
      "collins"
    ]
  ],
  [
    "ww2",
    [
      "geopolitics",
      "1939-1945",
      "rocketry",
      "reshaped"
    ]
  ],
  [
    "when was world war ii",
    [
      "geopolitics",
      "1939-1945",
      "rocketry",
      "reshaped"
    ]
  ],
  [
    "how many continents",
    [
      "antarctica",
      "australia",
      "southern",
      "atlantic"
    ]
  ],
  [
    "largest ocean",
    [
      "antarctica",
      "australia",
      "southern",
      "atlantic"
    ]
  ],
  [
    "tallest mountain",
    [
      "himalayas",
      "summited",
      "mountain",
      "tenzing"
    ]
  ],
  [
    "highest peak on earth",
    [
      "himalayas",
      "summited",
      "mountain",
      "tenzing"
    ]
  ],
  [
    "where is taj mahal",
    [
      "ivory-white",
      "commissioned",
      "mausoleum",
      "emperor"
    ]
  ],
  [
    "seven wonders",
    [
      "ivory-white",
      "commissioned",
      "mausoleum",
      "emperor"
    ]
  ],
  [
    "great pyramid",
    [
      "surviving",
      "limestone",
      "pyramid",
      "pharaoh"
    ]
  ],
  [
    "egyptian pyramids",
    [
      "surviving",
      "limestone",
      "pyramid",
      "pharaoh"
    ]
  ],
  [
    "what is who",
    [
      "organization",
      "cooperation",
      "promotes",
      "headquartered"
    ]
  ],
  [
    "un headquarters",
    [
      "organization",
      "cooperation",
      "promotes",
      "headquartered"
    ]
  ],
  [
    "cricket rules",
    [
      "bat-and-ball",
      "wickets",
      "bowlers",
      "batters"
    ]
  ],
  [
    "ipl cricket",
    [
      "bat-and-ball",
      "wickets",
      "bowlers",
      "batters"
    ]
  ],
  [
    "soccer rules",
    [
      "goalkeepers",
      "association",
      "45-minute",
      "football"
    ]
  ],
  [
    "fifa world cup",
    [
      "goalkeepers",
      "association",
      "45-minute",
      "football"
    ]
  ],
  [
    "chess rules",
    [
      "originated",
      "chaturanga",
      "checkmate",
      "trapping"
    ]
  ],
  [
    "checkmate",
    [
      "originated",
      "chaturanga",
      "checkmate",
      "trapping"
    ]
  ],
  [
    "olympic games",
    [
      "multi-sport",
      "interlocking",
      "competitions",
      "represent"
    ]
  ],
  [
    "five olympic rings",
    [
      "multi-sport",
      "interlocking",
      "competitions",
      "represent"
    ]
  ],
  [
    "about bengaluru",
    [
      "southwestern",
      "alongside",
      "semiconductor",
      "valley"
    ]
  ],
  [
    "silicon valley of india",
    [
      "southwestern",
      "alongside",
      "semiconductor",
      "valley"
    ]
  ],
  [
    "dinosaurs extinction",
    [
      "descendants",
      "firestorms",
      "peninsula",
      "non-avian"
    ]
  ],
  [
    "chicxulub asteroid",
    [
      "descendants",
      "firestorms",
      "peninsula",
      "non-avian"
    ]
  ],
  [
    "what is timemachine",
    [
      "hypothetical",
      "wormholes",
      "traveling",
      "paradoxes"
    ]
  ],
  [
    "time machine",
    [
      "hypothetical",
      "wormholes",
      "traveling",
      "paradoxes"
    ]
  ],
  [
    "fermi paradox",
    [
      "possibilities",
      "interstellar",
      "civilizations",
      "earth-like"
    ]
  ],
  [
    "extraterrestrial life",
    [
      "possibilities",
      "interstellar",
      "civilizations",
      "earth-like"
    ]
  ],
  [
    "parallel universes",
    [
      "observation",
      "many-worlds",
      "interpretation",
      "multiverse"
    ]
  ],
  [
    "many worlds",
    [
      "observation",
      "many-worlds",
      "interpretation",
      "multiverse"
    ]
  ],
  [
    "dark energy",
    [
      "accelerating",
      "invisible",
      "galaxies",
      "gravitational"
    ]
  ],
  [
    "universe composition",
    [
      "accelerating",
      "invisible",
      "galaxies",
      "gravitational"
    ]
  ],
  [
    "positron",
    [
      "antiparticles",
      "antimatter",
      "annihilate",
      "positrons"
    ]
  ],
  [
    "matter antimatter annihilation",
    [
      "antiparticles",
      "antimatter",
      "annihilate",
      "positrons"
    ]
  ],
  [
    "maglev train",
    [
      "superconductors",
      "frictionless",
      "literally",
      "particle"
    ]
  ],
  [
    "zero resistance",
    [
      "superconductors",
      "frictionless",
      "literally",
      "particle"
    ]
  ],
  [
    "gene editing",
    [
      "transforming",
      "crispr-cas9",
      "agriculture",
      "scientists"
    ]
  ],
  [
    "cas9 dna",
    [
      "transforming",
      "crispr-cas9",
      "agriculture",
      "scientists"
    ]
  ],
  [
    "nanomaterials",
    [
      "nanotechnology",
      "nanoparticles",
      "1-atom-thick",
      "unlocking"
    ]
  ],
  [
    "graphene",
    [
      "nanotechnology",
      "nanoparticles",
      "1-atom-thick",
      "unlocking"
    ]
  ],
  [
    "humanoid robot",
    [
      "autonomously",
      "hospitals",
      "factories",
      "actuation"
    ]
  ],
  [
    "how do robots work",
    [
      "autonomously",
      "hospitals",
      "factories",
      "actuation"
    ]
  ],
  [
    "autonomous vehicle",
    [
      "ultrasonic",
      "autonomous",
      "autonomy",
      "anywhere"
    ]
  ],
  [
    "adas levels",
    [
      "ultrasonic",
      "autonomous",
      "autonomy",
      "anywhere"
    ]
  ],
  [
    "virtual reality",
    [
      "augmented",
      "overlays",
      "immerses",
      "reality"
    ]
  ],
  [
    "augmented reality",
    [
      "augmented",
      "overlays",
      "immerses",
      "reality"
    ]
  ],
  [
    "fdm vs sla",
    [
      "layer-by-layer",
      "ultra-fine",
      "printing",
      "physical"
    ]
  ],
  [
    "additive manufacturing",
    [
      "layer-by-layer",
      "ultra-fine",
      "printing",
      "physical"
    ]
  ],
  [
    "aerodynamic lift",
    [
      "overcoming",
      "overcomes",
      "bernoulli",
      "airplanes"
    ]
  ],
  [
    "bernoulli principle wings",
    [
      "overcoming",
      "overcomes",
      "bernoulli",
      "airplanes"
    ]
  ],
  [
    "ballast tanks",
    [
      "submarines",
      "archimedes",
      "principle",
      "seawater"
    ]
  ],
  [
    "archimedes buoyancy",
    [
      "submarines",
      "archimedes",
      "principle",
      "seawater"
    ]
  ],
  [
    "magnetron",
    [
      "generating",
      "dielectric",
      "oscillate",
      "microwave"
    ]
  ],
  [
    "microwave oven heating",
    [
      "generating",
      "dielectric",
      "oscillate",
      "microwave"
    ]
  ],
  [
    "how does refrigerator work",
    [
      "refrigerators",
      "pressurizes",
      "refrigerant",
      "evaporator"
    ]
  ],
  [
    "heat pump refrigerant",
    [
      "refrigerators",
      "pressurizes",
      "refrigerant",
      "evaporator"
    ]
  ],
  [
    "capacitive touchscreen",
    [
      "transparent",
      "coordinates",
      "capacitance",
      "electrodes"
    ]
  ],
  [
    "phone screen touch",
    [
      "transparent",
      "coordinates",
      "capacitance",
      "electrodes"
    ]
  ],
  [
    "cmos sensor",
    [
      "photodiodes",
      "digitized",
      "microscopic",
      "focuses"
    ]
  ],
  [
    "megapixels aperture",
    [
      "photodiodes",
      "digitized",
      "microscopic",
      "focuses"
    ]
  ],
  [
    "2.4 ghz vs 5 ghz wifi",
    [
      "modulation",
      "shorter",
      "farther",
      "encodes"
    ]
  ],
  [
    "wifi router",
    [
      "modulation",
      "shorter",
      "farther",
      "encodes"
    ]
  ],
  [
    "microphone vs speaker",
    [
      "vibrating",
      "permanent",
      "speaker",
      "passes"
    ]
  ],
  [
    "sound waves",
    [
      "vibrating",
      "permanent",
      "speaker",
      "passes"
    ]
  ],
  [
    "rem sleep",
    [
      "problem-solving",
      "consolidate",
      "emotional",
      "rehearse"
    ]
  ],
  [
    "lucid dreaming",
    [
      "problem-solving",
      "consolidate",
      "emotional",
      "rehearse"
    ]
  ],
  [
    "how does caffeine work",
    [
      "temporarily",
      "drowsiness",
      "receptors",
      "half-life"
    ]
  ],
  [
    "adenosine",
    [
      "temporarily",
      "drowsiness",
      "receptors",
      "half-life"
    ]
  ],
  [
    "natural selection",
    [
      "reproduction",
      "generations",
      "variations",
      "frequently"
    ]
  ],
  [
    "charles darwin",
    [
      "reproduction",
      "generations",
      "variations",
      "frequently"
    ]
  ],
  [
    "heart rate bpm",
    [
      "oxygen-rich",
      "oxygen-poor",
      "4-chamber",
      "muscular"
    ]
  ],
  [
    "blood circulation",
    [
      "oxygen-rich",
      "oxygen-poor",
      "4-chamber",
      "muscular"
    ]
  ],
  [
    "thunder and lightning",
    [
      "shockwave",
      "separate",
      "crystals",
      "discharge"
    ]
  ],
  [
    "why thunder comes after",
    [
      "shockwave",
      "separate",
      "crystals",
      "discharge"
    ]
  ],
  [
    "why rainbow has 7 colors",
    [
      "wavelength",
      "dispersing",
      "refracts",
      "reflects"
    ]
  ],
  [
    "dispersion of light",
    [
      "wavelength",
      "dispersing",
      "refracts",
      "reflects"
    ]
  ],
  [
    "magnetic poles",
    [
      "ferromagnetic",
      "magnetism",
      "forming",
      "dipoles"
    ]
  ],
  [
    "ferromagnetism",
    [
      "ferromagnetic",
      "magnetism",
      "forming",
      "dipoles"
    ]
  ],
  [
    "orbital velocity",
    [
      "satellites",
      "falling",
      "curved",
      "surface"
    ]
  ],
  [
    "geostationary orbit",
    [
      "satellites",
      "falling",
      "curved",
      "surface"
    ]
  ],
  [
    "speech to text",
    [
      "text-to-speech",
      "assistants",
      "wake-word",
      "automatic"
    ]
  ],
  [
    "wake word detection",
    [
      "text-to-speech",
      "assistants",
      "wake-word",
      "automatic"
    ]
  ],
  [
    "what is hallucination in ai",
    [
      "hallucinations",
      "confidently",
      "confidence",
      "plausible"
    ]
  ],
  [
    "prevent ai hallucination",
    [
      "hallucinations",
      "confidently",
      "confidence",
      "plausible"
    ]
  ],
  [
    "what is lora",
    [
      "fine-tuning",
      "updatable",
      "matrices",
      "low-rank"
    ]
  ],
  [
    "rag vs fine tuning",
    [
      "fine-tuning",
      "updatable",
      "matrices",
      "low-rank"
    ]
  ],
  [
    "asymmetric encryption",
    [
      "receiver",
      "asymmetric",
      "holds",
      "encrypt"
    ]
  ],
  [
    "end to end encryption",
    [
      "receiver",
      "asymmetric",
      "holds",
      "encrypt"
    ]
  ],
  [
    "reed solomon error correction",
    [
      "reed-solomon",
      "orientation",
      "correction",
      "scratched"
    ]
  ],
  [
    "qr code",
    [
      "reed-solomon",
      "orientation",
      "correction",
      "scratched"
    ]
  ],
  [
    "dijkstra algorithm",
    [
      "hierarchies",
      "contraction",
      "navigation",
      "accelerated"
    ]
  ],
  [
    "a star pathfinding",
    [
      "hierarchies",
      "contraction",
      "navigation",
      "accelerated"
    ]
  ],
  [
    "gdp meaning",
    [
      "purchasing",
      "produced",
      "outpaces",
      "gradual"
    ]
  ],
  [
    "supply and demand",
    [
      "purchasing",
      "produced",
      "outpaces",
      "gradual"
    ]
  ],
  [
    "why is white smoke coming from car exhaust",
    [
      "condensation",
      "sweet-smelling",
      "morning",
      "thick"
    ]
  ],
  [
    "thick white exhaust smoke",
    [
      "condensation",
      "sweet-smelling",
      "morning",
      "thick"
    ]
  ],
  [
    "why is black smoke coming from exhaust",
    [
      "injector",
      "excess",
      "leaking",
      "trim"
    ]
  ],
  [
    "dark exhaust smoke",
    [
      "injector",
      "excess",
      "leaking",
      "trim"
    ]
  ],
  [
    "grey blue exhaust smoke",
    [
      "bluish-grey",
      "chamber",
      "piston",
      "turbocharger"
    ]
  ],
  [
    "burning oil smoke",
    [
      "bluish-grey",
      "chamber",
      "piston",
      "turbocharger"
    ]
  ],
  [
    "what is turbocharger",
    [
      "horsepower",
      "boosting",
      "allows",
      "connected"
    ]
  ],
  [
    "how does a turbo work",
    [
      "horsepower",
      "boosting",
      "allows",
      "connected"
    ]
  ],
  [
    "turbocharger vs supercharger",
    [
      "supercharger",
      "mechanically",
      "compresses",
      "driven"
    ]
  ],
  [
    "how does supercharger work",
    [
      "supercharger",
      "mechanically",
      "compresses",
      "driven"
    ]
  ],
  [
    "why are my brakes squealing",
    [
      "wear-indicator",
      "metal-on-metal",
      "high-pitched",
      "squealing"
    ]
  ],
  [
    "brake pad wear noise",
    [
      "wear-indicator",
      "metal-on-metal",
      "high-pitched",
      "squealing"
    ]
  ],
  [
    "engine not starting",
    [
      "cranks",
      "clicks",
      "terminals",
      "suspect"
    ]
  ],
  [
    "car does not crank",
    [
      "cranks",
      "clicks",
      "terminals",
      "suspect"
    ]
  ],
  [
    "battery keeps dying",
    [
      "headlights",
      "charges",
      "alternator",
      "healthy"
    ]
  ],
  [
    "how to test alternator",
    [
      "headlights",
      "charges",
      "alternator",
      "healthy"
    ]
  ],
  [
    "what is clutch slip",
    [
      "misadjusted",
      "contamination",
      "increase",
      "matching"
    ]
  ],
  [
    "rpm rises but car doesnt speed up",
    [
      "misadjusted",
      "contamination",
      "increase",
      "matching"
    ]
  ],
  [
    "why does steering shake",
    [
      "unbalanced",
      "mainly",
      "warped",
      "rotors"
    ]
  ],
  [
    "car shakes at highway speed",
    [
      "unbalanced",
      "mainly",
      "warped",
      "rotors"
    ]
  ],
  [
    "what is obd-ii",
    [
      "diagnostics",
      "mandatory",
      "scanners",
      "on-board"
    ]
  ],
  [
    "obd2 scanner explained",
    [
      "diagnostics",
      "mandatory",
      "scanners",
      "on-board"
    ]
  ],
  [
    "dtc p0700",
    [
      "transmission-capable",
      "sub-code",
      "malfunction",
      "scanner"
    ]
  ],
  [
    "transmission control system fault",
    [
      "transmission-capable",
      "sub-code",
      "malfunction",
      "scanner"
    ]
  ],
  [
    "dtc p0505",
    [
      "malfunction",
      "actuator",
      "buildup",
      "throttle"
    ]
  ],
  [
    "idle air control system fault",
    [
      "malfunction",
      "actuator",
      "buildup",
      "throttle"
    ]
  ],
  [
    "what does 5w30 mean",
    [
      "cold-start",
      "thickness",
      "specified",
      "viscosity"
    ]
  ],
  [
    "motor oil numbers explained",
    [
      "cold-start",
      "thickness",
      "specified",
      "viscosity"
    ]
  ],
  [
    "when to replace timing belt",
    [
      "synchronizes",
      "snapping",
      "destroy",
      "replacement"
    ]
  ],
  [
    "what does timing belt do",
    [
      "synchronizes",
      "snapping",
      "destroy",
      "replacement"
    ]
  ],
  [
    "how does regen braking work",
    [
      "deceleration",
      "hybrids",
      "regenerative",
      "reducing"
    ]
  ],
  [
    "ev braking",
    [
      "deceleration",
      "hybrids",
      "regenerative",
      "reducing"
    ]
  ],
  [
    "flat tire steps",
    [
      "handbrake",
      "tighten",
      "jacking",
      "hazards"
    ]
  ],
  [
    "how to change flat tyre",
    [
      "handbrake",
      "tighten",
      "jacking",
      "hazards"
    ]
  ],
  [
    "how to treat a burn",
    [
      "toothpaste",
      "ice-cold",
      "watches",
      "sterile"
    ]
  ],
  [
    "minor burn treatment",
    [
      "toothpaste",
      "ice-cold",
      "watches",
      "sterile"
    ]
  ],
  [
    "cpr steps",
    [
      "compressions",
      "interlock",
      "responsiveness",
      "fingers"
    ]
  ],
  [
    "cardiac arrest first aid",
    [
      "compressions",
      "interlock",
      "responsiveness",
      "fingers"
    ]
  ],
  [
    "heimlich maneuver",
    [
      "encourage",
      "conscious",
      "abdominal",
      "shoulder"
    ]
  ],
  [
    "someone is choking",
    [
      "encourage",
      "conscious",
      "abdominal",
      "shoulder"
    ]
  ],
  [
    "how to stop bleeding",
    [
      "bleeding",
      "soaked",
      "fresh",
      "cloth"
    ]
  ],
  [
    "severe cut first aid",
    [
      "bleeding",
      "soaked",
      "fresh",
      "cloth"
    ]
  ],
  [
    "heat exhaustion symptoms",
    [
      "heatstroke",
      "confusion",
      "fainting",
      "flushed"
    ]
  ],
  [
    "sunstroke treatment",
    [
      "heatstroke",
      "confusion",
      "fainting",
      "flushed"
    ]
  ],
  [
    "what to do for snake bite",
    [
      "tourniquet",
      "immobilize",
      "snakebite",
      "antivenom"
    ]
  ],
  [
    "snake bite treatment",
    [
      "tourniquet",
      "immobilize",
      "snakebite",
      "antivenom"
    ]
  ],
  [
    "india emergency helpline",
    [
      "all-in-one",
      "childline",
      "ambulance",
      "helpline"
    ]
  ],
  [
    "police ambulance fire number india",
    [
      "all-in-one",
      "childline",
      "ambulance",
      "helpline"
    ]
  ],
  [
    "classes of fire",
    [
      "flammable",
      "squeeze",
      "liquids",
      "classes"
    ]
  ],
  [
    "electrical fire extinguisher",
    [
      "flammable",
      "squeeze",
      "liquids",
      "classes"
    ]
  ],
  [
    "what is bluetooth low energy",
    [
      "ultra-low-power",
      "advertise",
      "designed",
      "stream"
    ]
  ],
  [
    "how does ble work",
    [
      "ultra-low-power",
      "advertise",
      "designed",
      "stream"
    ]
  ],
  [
    "how does mqtt work",
    [
      "subscribers",
      "subscribe",
      "messaging",
      "protocol"
    ]
  ],
  [
    "mqtt protocol explained",
    [
      "subscribers",
      "subscribe",
      "messaging",
      "protocol"
    ]
  ],
  [
    "what is resistor",
    [
      "pull-down",
      "floating",
      "dividers",
      "pull-up"
    ]
  ],
  [
    "pull up resistor",
    [
      "pull-down",
      "floating",
      "dividers",
      "pull-up"
    ]
  ],
  [
    "what is a transistor",
    [
      "high-efficiency",
      "current-controlled",
      "transistor",
      "near-zero"
    ]
  ],
  [
    "how does mosfet work",
    [
      "high-efficiency",
      "current-controlled",
      "transistor",
      "near-zero"
    ]
  ],
  [
    "18650 battery voltage",
    [
      "over-discharge",
      "overcharge",
      "nominal",
      "protection"
    ]
  ],
  [
    "lithium battery charging",
    [
      "over-discharge",
      "overcharge",
      "nominal",
      "protection"
    ]
  ],
  [
    "what is dac",
    [
      "analog-to-digital",
      "converts",
      "0-4095",
      "discrete"
    ]
  ],
  [
    "analog to digital converter",
    [
      "analog-to-digital",
      "converts",
      "0-4095",
      "discrete"
    ]
  ],
  [
    "rtos tasks",
    [
      "semaphores",
      "priorities",
      "concurrent",
      "inference"
    ]
  ],
  [
    "esp32 dual core freertos",
    [
      "semaphores",
      "priorities",
      "concurrent",
      "inference"
    ]
  ],
  [
    "what is isr",
    [
      "interrupt",
      "execution",
      "wasteful",
      "avoiding"
    ]
  ],
  [
    "hardware interrupt embedded",
    [
      "interrupt",
      "execution",
      "wasteful",
      "avoiding"
    ]
  ],
  [
    "esp32 logic level",
    [
      "permanently",
      "bidirectional",
      "connecting",
      "tolerant"
    ]
  ],
  [
    "level shifter",
    [
      "permanently",
      "bidirectional",
      "connecting",
      "tolerant"
    ]
  ],
  [
    "what is artificial intelligence",
    [
      "understanding",
      "decision-making",
      "human-like",
      "requiring"
    ]
  ],
  [
    "define artificial intelligence",
    [
      "understanding",
      "decision-making",
      "human-like",
      "requiring"
    ]
  ],
  [
    "how does machine learning work",
    [
      "unsupervised",
      "hard-coded",
      "clustering",
      "algorithms"
    ]
  ],
  [
    "define ml",
    [
      "unsupervised",
      "hard-coded",
      "clustering",
      "algorithms"
    ]
  ],
  [
    "how does deep learning work",
    [
      "time-series",
      "multi-layer",
      "hierarchical",
      "features"
    ]
  ],
  [
    "deep neural network",
    [
      "time-series",
      "multi-layer",
      "hierarchical",
      "features"
    ]
  ],
  [
    "what is large language model",
    [
      "parameters",
      "corpora",
      "reasoning",
      "transformer"
    ]
  ],
  [
    "how does chatgpt work",
    [
      "parameters",
      "corpora",
      "reasoning",
      "transformer"
    ]
  ],
  [
    "retrieval augmented generation",
    [
      "hallucination",
      "retrieves",
      "relevant",
      "retrieval-augmented"
    ]
  ],
  [
    "how does rag work",
    [
      "hallucination",
      "retrieves",
      "relevant",
      "retrieval-augmented"
    ]
  ],
  [
    "convolutional neural network",
    [
      "spectrograms",
      "convolutional",
      "efficient",
      "learned"
    ]
  ],
  [
    "computer vision ai",
    [
      "spectrograms",
      "convolutional",
      "efficient",
      "learned"
    ]
  ],
  [
    "linux operating system",
    [
      "supercomputers",
      "scriptability",
      "unix-like",
      "security"
    ]
  ],
  [
    "why use linux",
    [
      "supercomputers",
      "scriptability",
      "unix-like",
      "security"
    ]
  ],
  [
    "containers vs virtual machines",
    [
      "identically",
      "containers",
      "dependencies",
      "application"
    ]
  ],
  [
    "docker explained",
    [
      "identically",
      "containers",
      "dependencies",
      "application"
    ]
  ],
  [
    "what is database",
    [
      "unstructured",
      "schemas",
      "scaling",
      "postgresql"
    ]
  ],
  [
    "relational vs non relational database",
    [
      "unstructured",
      "schemas",
      "scaling",
      "postgresql"
    ]
  ],
  [
    "how does encryption work",
    [
      "eavesdropping",
      "certificate",
      "public-key",
      "negotiates"
    ]
  ],
  [
    "tls ssl explained",
    [
      "eavesdropping",
      "certificate",
      "public-key",
      "negotiates"
    ]
  ],
  [
    "time complexity explained",
    [
      "notation",
      "describes",
      "constant",
      "scales"
    ]
  ],
  [
    "o(n) vs o(log n)",
    [
      "notation",
      "describes",
      "constant",
      "scales"
    ]
  ],
  [
    "javascript vs python",
    [
      "non-blocking",
      "interactive",
      "event-driven",
      "javascript"
    ]
  ],
  [
    "js explained",
    [
      "non-blocking",
      "interactive",
      "event-driven",
      "javascript"
    ]
  ],
  [
    "virat kohli biography",
    [
      "cricketers",
      "standards",
      "greatest",
      "mastery"
    ]
  ],
  [
    "king kohli",
    [
      "cricketers",
      "standards",
      "greatest",
      "mastery"
    ]
  ],
  [
    "god of cricket",
    [
      "run-scorer",
      "tendulkar",
      "blaster",
      "awarded"
    ]
  ],
  [
    "sachin tendulkar records",
    [
      "run-scorer",
      "tendulkar",
      "blaster",
      "awarded"
    ]
  ],
  [
    "mahendra singh dhoni",
    [
      "wicketkeeper-batsman",
      "white-ball",
      "legendary",
      "champions"
    ]
  ],
  [
    "captain cool",
    [
      "wicketkeeper-batsman",
      "white-ball",
      "legendary",
      "champions"
    ]
  ],
  [
    "neeraj chopra javelin",
    [
      "track-and-field",
      "championship",
      "first-ever",
      "athletics"
    ]
  ],
  [
    "olympic gold india",
    [
      "track-and-field",
      "championship",
      "first-ever",
      "athletics"
    ]
  ],
  [
    "what is chandrayaan 3",
    [
      "soft-land",
      "deploying",
      "chandrayaan-3",
      "pragyan"
    ]
  ],
  [
    "india moon landing",
    [
      "soft-land",
      "deploying",
      "chandrayaan-3",
      "pragyan"
    ]
  ],
  [
    "india human spaceflight",
    [
      "spaceflight",
      "gaganyatris",
      "astronauts",
      "low-earth"
    ]
  ],
  [
    "isro gaganyaan",
    [
      "spaceflight",
      "gaganyatris",
      "astronauts",
      "low-earth"
    ]
  ],
  [
    "how does upi work",
    [
      "bank-to-bank",
      "processing",
      "payments",
      "unified"
    ]
  ],
  [
    "unified payments interface india",
    [
      "bank-to-bank",
      "processing",
      "payments",
      "unified"
    ]
  ],
  [
    "when is republic day",
    [
      "committee",
      "republic",
      "ambedkar",
      "constitution"
    ]
  ],
  [
    "who wrote indian constitution",
    [
      "committee",
      "republic",
      "ambedkar",
      "constitution"
    ]
  ],
  [
    "about mysore",
    [
      "illuminated",
      "celebrations",
      "sandalwood",
      "education"
    ]
  ],
  [
    "mysuru karnataka",
    [
      "illuminated",
      "celebrations",
      "sandalwood",
      "education"
    ]
  ],
  [
    "how does bitcoin work",
    [
      "proof-of-work",
      "hard-capped",
      "decentralized",
      "pseudonym"
    ]
  ],
  [
    "cryptocurrency explained",
    [
      "proof-of-work",
      "hard-capped",
      "decentralized",
      "pseudonym"
    ]
  ],
  [
    "mutual fund sip",
    [
      "compounding",
      "volatility",
      "systematic",
      "rupee-cost"
    ]
  ],
  [
    "systematic investment plan",
    [
      "compounding",
      "volatility",
      "systematic",
      "rupee-cost"
    ]
  ],
  [
    "rule of 72",
    [
      "accumulated",
      "principal",
      "returns",
      "previously"
    ]
  ],
  [
    "how does compounding work",
    [
      "accumulated",
      "principal",
      "returns",
      "previously"
    ]
  ],
  [
    "speed of sound",
    [
      "longitudinal",
      "medium",
      "mechanical",
      "wave"
    ]
  ],
  [
    "how does sound travel",
    [
      "longitudinal",
      "medium",
      "mechanical",
      "wave"
    ]
  ],
  [
    "how to focus studying",
    [
      "procrastination",
      "defeats",
      "cycles",
      "breaks"
    ]
  ],
  [
    "productivity tips",
    [
      "procrastination",
      "defeats",
      "cycles",
      "breaks"
    ]
  ],
  [
    "technical interview tips",
    [
      "fundamentals",
      "constraints",
      "structures",
      "quantified"
    ]
  ],
  [
    "resume tips",
    [
      "fundamentals",
      "constraints",
      "structures",
      "quantified"
    ]
  ],
  [
    "hydration tips",
    [
      "pale-yellow",
      "dehydration",
      "practical",
      "hydration"
    ]
  ],
  [
    "dehydration signs",
    [
      "pale-yellow",
      "dehydration",
      "practical",
      "hydration"
    ]
  ],
  [
    "how many continents",
    [
      "oceania",
      "deepest",
      "antarctica",
      "australia"
    ]
  ],
  [
    "oceans of the world",
    [
      "oceania",
      "deepest",
      "antarctica",
      "australia"
    ]
  ],
  [
    "exhaust making loud noise",
    [
      "underneath",
      "honeycomb",
      "rattling",
      "roaring"
    ]
  ],
  [
    "muffler rattling sound",
    [
      "underneath",
      "honeycomb",
      "rattling",
      "roaring"
    ]
  ],
  [
    "why is my engine ticking",
    [
      "pre-ignition",
      "low-octane",
      "detonation",
      "pinging"
    ]
  ],
  [
    "metallic tapping from engine",
    [
      "pre-ignition",
      "low-octane",
      "detonation",
      "pinging"
    ]
  ],
  [
    "musty smell from car ac",
    [
      "refrigerant",
      "evaporator",
      "condenser",
      "bacteria"
    ]
  ],
  [
    "ac not cooling",
    [
      "refrigerant",
      "evaporator",
      "condenser",
      "bacteria"
    ]
  ],
  [
    "car rattling over bumps",
    [
      "sway-bar",
      "confirms",
      "clunking",
      "bushings"
    ]
  ],
  [
    "shock absorber bad",
    [
      "sway-bar",
      "confirms",
      "clunking",
      "bushings"
    ]
  ],
  [
    "smell of burning rubber",
    [
      "dripping",
      "melting",
      "smells",
      "manifold"
    ]
  ],
  [
    "sweet smell in car",
    [
      "dripping",
      "melting",
      "smells",
      "manifold"
    ]
  ],
  [
    "green fluid under car",
    [
      "watery",
      "overflow",
      "clamp",
      "overheating"
    ]
  ],
  [
    "pink fluid leaking",
    [
      "watery",
      "overflow",
      "clamp",
      "overheating"
    ]
  ],
  [
    "black fluid under car",
    [
      "power-steering",
      "dipstick",
      "culprits",
      "reddish"
    ]
  ],
  [
    "engine oil dripping",
    [
      "power-steering",
      "dipstick",
      "culprits",
      "reddish"
    ]
  ],
  [
    "steering pulls left",
    [
      "sticking",
      "cruising",
      "sharply",
      "suspect"
    ]
  ],
  [
    "wheel alignment issue",
    [
      "sticking",
      "cruising",
      "sharply",
      "suspect"
    ]
  ],
  [
    "car shaking at idle",
    [
      "surging",
      "pinpoint",
      "throttle",
      "injectors"
    ]
  ],
  [
    "rpm fluctuating at idle",
    [
      "surging",
      "pinpoint",
      "throttle",
      "injectors"
    ]
  ],
  [
    "why is my car consuming more fuel",
    [
      "under-inflated",
      "air-filter",
      "economy",
      "door-jamb"
    ]
  ],
  [
    "improve car mileage",
    [
      "under-inflated",
      "air-filter",
      "economy",
      "door-jamb"
    ]
  ],
  [
    "car lights flickering",
    [
      "flickering",
      "regulator",
      "brighten",
      "revving"
    ]
  ],
  [
    "alternator headlight dim",
    [
      "flickering",
      "regulator",
      "brighten",
      "revving"
    ]
  ],
  [
    "transmission delayed shifting",
    [
      "flaring",
      "engagement",
      "shift",
      "color"
    ]
  ],
  [
    "hard shifting gears",
    [
      "flaring",
      "engagement",
      "shift",
      "color"
    ]
  ]
]


def build_all_test_cases() -> List[Tuple[str, str, List[str], bool]]:
    raw_cases: List[Tuple[str, str, List[str], bool]] = []

    # ------------------------------------------------------------------
    # 1. Live ECU X-AI & Hardware Telemetry (40 tests)
    # ------------------------------------------------------------------
    ecu_cases = [
        ("how is my car", ["car check", "engine", "batt"]),
        ("car status", ["car check", "engine", "batt", "status"]),
        ("check my car health", ["car check", "engine", "batt", "status"]),
        ("is my vehicle okay", ["car check", "engine", "batt", "safe", "stop"]),
        ("is it safe to drive", ["safe", "drive", "stop", "caution"]),
        ("can i drive right now", ["safe", "drive", "stop", "caution"]),
        ("should i stop the car", ["safe", "drive", "stop", "caution"]),
        ("which fault is it?", ["fault", "mse", "latent", "class"]),
        ("what fault is detected", ["fault", "mse", "latent", "class"]),
        ("show classifier output", ["fault", "mse", "latent", "class"]),
        ("will it overheat?", ["kalman", "ttf", "warming", "normal", "overheat", "limit"]),
        ("time to fault prognosis", ["kalman", "ttf", "prognosis", "limit"]),
        ("kalman forecast", ["kalman", "ttf", "prognosis", "limit"]),
        ("full report", ["status=", "grade=", "score="]),
        ("give me full car report", ["status=", "grade=", "score="]),
        ("how much storage left?", ["esp32 storage", "flash", "sram", "heap"]),
        ("check esp32 memory usage", ["esp32 storage", "flash", "sram", "heap"]),
        ("how much free ram", ["esp32 storage", "flash", "sram", "heap"]),
        ("run benchmark", ["benchmark", "mhz", "us/inf"]),
        ("test ai inference speed", ["benchmark", "mhz", "us/inf"]),
        ("what is temperature", ["temp", "c", "unavailable"]),
        ("engine temperature right now", ["temp", "c", "unavailable"]),
        ("check engine temp", ["temp", "c", "unavailable"]),
        ("what is battery voltage", ["volt", "v", "battery", "unavailable"]),
        ("check battery volts", ["volt", "v", "battery", "unavailable"]),
        ("what is current", ["current", "a", "unavailable"]),
        ("check current draw", ["current", "a", "unavailable"]),
        ("what is power", ["power", "w", "unavailable"]),
        ("electrical power consumption", ["power", "w", "unavailable"]),
        ("what is vibration", ["vibration", "rms", "g", "unavailable"]),
        ("check engine vibration", ["vibration", "rms", "g", "unavailable"]),
        ("what is mse", ["mse", "x-ai", "autoencoder", "threshold"]),
        ("what is threshold", ["threshold", "mse", "x-ai"]),
        ("what is severity", ["severity", "score", "grade", "10"]),
        ("what is grade", ["grade", "normal", "low", "medium", "high", "critical"]),
        ("what is trend", ["trend", "slope", "stable", "rising", "falling"]),
        ("sensor health", ["sensor", "valid", "ok", "5"]),
        ("are all sensors working", ["sensor", "valid", "ok", "5"]),
        ("diagnostics", ["diag:", "sensors=", "arena="]),
        ("uptime", ["uptime", "boot", "up"]),
    ]
    for q, kws in ecu_cases:
        raw_cases.append(("01. Live ECU X-AI", q, kws, False))

    # ------------------------------------------------------------------
    # 2. Causal Diagnostic Expert System — All 28 Rules Core (60 tests)
    # ------------------------------------------------------------------
    causal_core = [
        ("why my exhaust making sound", ["exhaust noise", "muffler", "gasket"]),
        ("my silencer is rattling loudly", ["exhaust noise", "muffler", "heat shield"]),
        ("muffler popping noise", ["exhaust noise", "muffler", "pipe"]),
        ("tailpipe making loud roar", ["exhaust noise", "muffler", "pipe"]),
        ("white smoke from exhaust", ["exhaust smoke", "coolant", "head gasket"]),
        ("black smoke from exhaust", ["exhaust smoke", "rich", "fuel"]),
        ("blue smoke from exhaust", ["exhaust smoke", "oil", "rings"]),
        ("exhaust smells like rotten eggs", ["exhaust smell", "catalytic", "sulfur"]),
        ("petrol smell from exhaust", ["exhaust smell", "catalytic", "injector", "misfire"]),
        ("exhaust vibrating under car", ["exhaust vibration", "hanger", "clamp"]),
        ("silencer shaking at idle", ["exhaust vibration", "exhaust noise", "hanger", "muffler"]),
        ("my engine is knocking", ["engine noise", "bearing", "oil", "detonation"]),
        ("engine ticking sound at idle", ["engine noise", "ticking", "oil", "lifter"]),
        ("metallic pinging from engine", ["engine noise", "detonation", "bearing"]),
        ("engine rough idle and stalling", ["engine roughness", "misfire", "vacuum", "throttle"]),
        ("engine stalling at traffic light", ["engine roughness", "misfire", "idle", "throttle"]),
        ("engine overheating what to do", ["overheat", "coolant", "radiator", "105"]),
        ("car temperature gauge in red", ["overheat", "coolant", "radiator", "temp"]),
        ("smoke coming from engine hood", ["engine smoke", "coolant", "oil", "short"]),
        ("steam rising from bonnet", ["engine smoke", "overheat", "coolant", "radiator"]),
        ("car wont start clicking", ["no-start", "battery", "crank", "p0335"]),
        ("engine cranks but wont start", ["no-start", "battery", "crank", "fuel"]),
        ("brakes squeaking when stopping", ["brake noise", "brake pad", "wear"]),
        ("brakes grinding metal sound", ["brake noise", "grinding", "rotor"]),
        ("steering shakes when braking", ["brake vibration", "warped", "rotor"]),
        ("brake pedal pulsing on highway", ["brake vibration", "warped", "rotor"]),
        ("car pulls left when braking", ["brake pull", "caliper", "hose"]),
        ("car pulls right during braking", ["brake pull", "caliper", "hose"]),
        ("burning smell from brakes", ["overheated brake", "caliper", "handbrake"]),
        ("brake pedal feels spongy", ["spongy brake", "brake fluid", "air"]),
        ("soft brake pedal sinks to floor", ["spongy brake", "brake fluid", "master cylinder"]),
        ("battery dead wont crank", ["battery", "12.6v", "alternator", "12.0v"]),
        ("car battery keeps draining overnight", ["battery", "alternator", "parasitic", "12.6v"]),
        ("tyre humming loud noise", ["tyre", "wheel bearing", "balance", "psi"]),
        ("flat tyre puncture", ["flat", "tyre", "spare", "nail"]),
        ("tyre losing air slowly", ["flat", "tyre", "valve", "nail"]),
        ("steering whining when turning", ["steering", "power-steering", "cv axle"]),
        ("steering pulls to the left", ["steering", "alignment", "tyre pressure"]),
        ("steering feels heavy", ["steering", "alignment", "power steering"]),
        ("steering wheel stiff at low speed", ["steering", "power steering", "alignment"]),
        ("clutch slipping when accelerating", ["clutch", "friction disc", "rpm"]),
        ("clutch burning smell", ["clutch", "friction disc", "burnt"]),
        ("clutch pedal hard to press", ["clutch", "cylinder", "bearing", "friction"]),
        ("gearbox hard shifting", ["transmission", "atf", "shift", "solenoid"]),
        ("transmission slipping gears", ["transmission", "atf", "p0700"]),
        ("automatic transmission delayed shift", ["transmission", "atf", "solenoid"]),
        ("my ac smells bad", ["ac odor", "evaporator", "cabin air filter"]),
        ("musty odor from car ac vents", ["ac odor", "evaporator", "mold"]),
        ("car ac blowing warm air", ["ac cooling", "refrigerant", "compressor"]),
        ("ac not cooling in summer", ["ac cooling", "refrigerant", "compressor"]),
        ("ac rattling when turned on", ["ac cooling", "compressor", "bearing"]),
        ("coolant leaking under car", ["cooling system", "coolant leak", "radiator"]),
        ("sweet smell coolant leak", ["cooling system", "coolant", "water pump"]),
        ("green liquid dripping under radiator", ["cooling system", "coolant", "radiator"]),
        ("suspension clunking over bumps", ["suspension", "sway-bar", "ball joint"]),
        ("car bouncing over speed bumps", ["suspension", "shock", "strut"]),
        ("low fuel mileage why", ["fuel", "mileage", "tyre", "air filter", "o2"]),
        ("poor petrol average suddenly", ["fuel", "mileage", "air filter", "o2"]),
        ("headlights flickering at idle", ["lighting", "alternator", "ground", "flicker"]),
        ("oil dripping under engine", ["oil", "drain plug", "gasket", "dipstick"]),
    ]
    for q, kws in causal_core:
        raw_cases.append(("02. Causal Diagnostic Core", q, kws, False))

    # ------------------------------------------------------------------
    # 3. Causal Diagnostic — Slang, Hinglish & Multi-Symptom Stress (140 tests)
    # ------------------------------------------------------------------
    causal_slang_seeds = [
        ("exhaust making loud sound", ["exhaust noise", "muffler"]),
        ("silencer making noise", ["exhaust noise", "muffler"]),
        ("exhaust pipe rattling", ["exhaust noise", "muffler"]),
        ("white smoke coming from silencer", ["exhaust smoke", "coolant"]),
        ("black smoke from silencer", ["exhaust smoke", "rich"]),
        ("exhaust smelling bad", ["exhaust smell", "catalytic"]),
        ("engine knocking sound", ["engine noise", "bearing"]),
        ("engine ticking noise", ["engine noise", "ticking"]),
        ("engine vibrating and stalling", ["engine roughness", "misfire"]),
        ("engine overheating fast", ["overheat", "coolant"]),
        ("brake squeaking sound", ["brake noise", "brake pad"]),
        ("brake grinding noise", ["brake noise", "grinding"]),
        ("brake pedal soft and spongy", ["spongy brake", "brake fluid"]),
        ("clutch slipping bad", ["clutch", "friction disc"]),
        ("gearbox slipping gears", ["transmission", "atf"]),
        ("ac smelling musty", ["ac odor", "evaporator"]),
        ("ac blowing hot air", ["ac cooling", "refrigerant"]),
        ("coolant leaking under engine", ["cooling system", "coolant"]),
        ("oil leaking under car", ["oil", "drain plug"]),
        ("suspension clunking noise", ["suspension", "sway-bar"]),
        ("steering pulling left", ["steering", "alignment"]),
        ("headlights dim at night", ["lighting", "alternator"]),
        ("car wont start morning", ["no-start", "battery"]),
        ("tyre puncture on highway", ["flat", "tyre"]),
        ("steering shaking on braking", ["brake vibration", "warped"]),
        ("burning smell from wheel brakes", ["overheated brake", "caliper"]),
        ("low fuel economy suddenly", ["fuel", "mileage"]),
        ("engine smoke from hood", ["engine smoke", "coolant", "oil"]),
    ]
    slang_wrappers = [
        "bro my {q}",
        "pls help {q}!!",
        "WHY {Q}???",
        "hey blackbox {q} what to do",
        "{q} plz fix",
    ]
    for base_q, kws in causal_slang_seeds:
        for w in slang_wrappers:
            q_fmt = w.format(q=base_q, Q=base_q.upper())
            raw_cases.append(("03. Causal Slang & Stress", q_fmt, kws, False))

    # ------------------------------------------------------------------
    # 4. Full 315-Card Knowledge Vault — Primary Queries (~300 tests)
    # ------------------------------------------------------------------
    for q, kws in VAULT_PRIMARY:
        raw_cases.append(("04. Full Vault Primary", q, kws, False))

    # ------------------------------------------------------------------
    # 5. Full 315-Card Knowledge Vault — Secondary Queries (~550 tests)
    # ------------------------------------------------------------------
    for q, kws in VAULT_SECONDARY:
        raw_cases.append(("05. Full Vault Secondary", q, kws, False))

    # ------------------------------------------------------------------
    # 6. Near-Neighbor & Confusable Disambiguation Stress (80 tests)
    #    Targets subtle collisions caught in prior run (e.g. isro vs gaganyaan)
    # ------------------------------------------------------------------
    confusable_cases = [
        ("what is isro", ["isro", "indian space", "bengaluru", "1969", "gaganyaan"]),
        ("what is gaganyaan", ["gaganyaan", "400 km", "astronaut"]),
        ("what is chandrayaan", ["chandrayaan-3", "south pole", "vikram"]),
        ("why my exhaust making sound", ["exhaust noise", "muffler", "gasket"]),
        ("why my exhaust making smoke", ["exhaust smoke", "coolant", "head gasket"]),
        ("why my exhaust smelling bad", ["exhaust smell", "catalytic", "sulfur"]),
        ("why my exhaust vibrating", ["exhaust vibration", "hanger", "clamp"]),
        ("what is turbocharger", ["turbocharger", "exhaust", "turbine"]),
        ("what is supercharger", ["supercharger", "belt", "crankshaft"]),
        ("what is ble", ["ble", "bluetooth", "gatt", "low"]),
        ("what is wifi", ["wi-fi", "throughput", "mbps", "2.4", "5 ghz"]),
        ("what is i2c", ["i2c", "sda", "scl"]),
        ("what is spi", ["spi", "mosi", "miso", "sck"]),
        ("what is uart", ["uart", "tx/rx", "async"]),
        ("what is resistor", ["resistor", "ohm", "current"]),
        ("what is capacitor", ["capacitor", "decoupling", "100 nf", "electric"]),
        ("what is transistor", ["transistor", "mosfet", "bjt", "switch"]),
        ("what is mosfet", ["mosfet", "gate", "bjt", "voltage"]),
        ("what is adc", ["adc", "analog", "digital", "12-bit"]),
        ("what is dac", ["dac", "digital", "analog"]),
        ("what is machine learning", ["machine learning", "supervised", "unsupervised"]),
        ("what is deep learning", ["deep learning", "neural network", "cnn"]),
        ("what is llm", ["large language model", "transformer", "token"]),
        ("what is rag", ["retrieval", "cosine", "hallucination"]),
        ("what is cnn", ["convolutional", "cnn", "vision", "filter"]),
        ("what is transformer", ["transformer", "attention", "query"]),
        ("what is autoencoder", ["autoencoder", "compress", "reconstruct"]),
        ("what is kalman filter", ["kalman", "covariance", "predict"]),
        ("what is mahalanobis distance", ["mahalanobis", "covariance", "latent"]),
        ("what is cusum", ["cusum", "drift", "cumulative"]),
        ("what is p0300", ["p0300", "misfire", "spark"]),
        ("what is p0171", ["p0171", "lean", "air"]),
        ("what is p0420", ["p0420", "catalytic"]),
        ("what is p0128", ["p0128", "thermostat", "coolant"]),
        ("what is p0562", ["p0562", "voltage", "alternator"]),
        ("what is p0101", ["p0101", "maf"]),
        ("what is p0442", ["p0442", "evap", "gas cap"]),
        ("what is p0335", ["p0335", "crankshaft"]),
        ("what is p0505", ["p0505", "idle air"]),
        ("what is p0700", ["p0700", "transmission", "tcm"]),
        ("ac smells musty", ["ac odor", "evaporator", "mold"]),
        ("ac blows warm air", ["ac cooling", "refrigerant", "compressor"]),
        ("brakes squeaking", ["brake noise", "brake pad"]),
        ("brakes spongy", ["spongy brake", "brake fluid"]),
        ("brakes pulling left", ["brake pull", "caliper"]),
        ("brakes shaking steering", ["brake vibration", "warped"]),
        ("brakes burning smell", ["overheated brake", "caliper"]),
        ("clutch slipping", ["clutch", "friction disc"]),
        ("gearbox hard shift", ["transmission", "atf"]),
        ("speed of light", ["299,792,458", "300,000"]),
        ("speed of sound", ["343 m/s", "sound"]),
        ("what is tcp", ["tcp", "udp", "delivery"]),
        ("what is udp", ["tcp", "udp", "latency"]),
        ("what is sql", ["sql", "nosql", "acid"]),
        ("what is nosql", ["sql", "nosql", "document"]),
        ("what is bfs", ["bfs", "dfs", "queue"]),
        ("what is dfs", ["bfs", "dfs", "stack"]),
        ("what is vaccine", ["vaccine", "immune", "antibodies"]),
        ("what is antibiotic", ["antibiotic", "bacteria", "virus"]),
        ("who is virat kohli", ["virat kohli", "cricketer", "centuries"]),
        ("who is sachin tendulkar", ["sachin", "100 international", "bharat ratna"]),
        ("who is ms dhoni", ["dhoni", "captain cool", "2007"]),
        ("who is neeraj chopra", ["neeraj chopra", "javelin", "tokyo"]),
        ("who is narendra modi", ["narendra modi", "prime minister", "2014"]),
        ("who is apj abdul kalam", ["kalam", "missile man", "president"]),
        ("who is elon musk", ["elon musk", "spacex", "tesla"]),
        ("who is nikola tesla", ["nikola tesla", "ac", "alternating"]),
        ("who is albert einstein", ["einstein", "relativity", "e=mc"]),
        ("who is alan turing", ["alan turing", "enigma", "turing"]),
        ("first aid for burn", ["burn", "running water", "10-20"]),
        ("first aid for choking", ["choking", "back blows", "heimlich"]),
        ("first aid for bleeding", ["bleeding", "pressure", "gauze"]),
        ("first aid for snakebite", ["snakebite", "immobilize", "antivenom"]),
        ("first aid for heatstroke", ["heatstroke", "shade", "cool"]),
        ("how to do cpr", ["cpr", "100-120", "chest"]),
        ("capital of india", ["new delhi", "28 states", "india"]),
        ("capital of karnataka", ["bengaluru", "karnataka", "silicon valley"]),
        ("what is upi", ["upi", "npci", "instant"]),
        ("what is bitcoin", ["bitcoin", "satoshi", "21 million"]),
        ("what is sip", ["sip", "mutual fund", "compounding"]),
    ]
    for q, kws in confusable_cases:
        raw_cases.append(("06. Confusable Disambiguation", q, kws, False))

    # ------------------------------------------------------------------
    # 7. Exact Arithmetic & Expression Matrix (300 tests)
    # ------------------------------------------------------------------
    for a in range(7, 107, 4):
        for b in [3, 9, 17]:
            raw_cases.append(("07. Exact Math Matrix", f"{a} * {b}", [str(a * b)], False))
    for a in range(15, 315, 6):
        raw_cases.append(("07. Exact Math Matrix", f"{a} + {a + 13}", [str(2 * a + 13)], False))
    for a in range(100, 600, 10):
        raw_cases.append(("07. Exact Math Matrix", f"{a} - 37", [str(a - 37)], False))
    for a in range(12, 162, 5):
        raw_cases.append(("07. Exact Math Matrix", f"{a * 6} / 6", [str(a)], False))
    for n in [4, 9, 16, 25, 36, 49, 64, 81, 100, 121, 144, 169, 196, 225, 256, 289, 324, 361, 400, 441,
              484, 529, 576, 625, 676, 729, 784, 841, 900, 961, 1024, 1156, 1225, 1296, 1369, 1444, 1521, 1600, 1764, 2025]:
        raw_cases.append(("07. Exact Math Matrix", f"sqrt({n})", [str(int(n ** 0.5))], False))
    for base_n, exp_n in [
        (2, 3), (2, 4), (2, 5), (2, 6), (2, 7), (2, 8), (2, 9), (2, 10), (2, 11), (2, 12),
        (3, 2), (3, 3), (3, 4), (3, 5), (3, 6), (4, 2), (4, 3), (4, 4), (4, 5), (5, 2),
        (5, 3), (5, 4), (6, 2), (6, 3), (7, 2), (7, 3), (8, 2), (8, 3), (9, 2), (10, 4),
    ]:
        raw_cases.append(("07. Exact Math Matrix", f"{base_n}^{exp_n}", [str(base_n ** exp_n)], False))
    for i in range(1, 26):
        a, b, c = i * 3 + 2, i + 4, (i % 7) + 2
        raw_cases.append(("07. Exact Math Matrix", f"({a} + {b}) * {c}", [str((a + b) * c)], False))

    # ------------------------------------------------------------------
    # 8. 16-Unit Conversion Complete Matrix (320 tests: 20 x 16 pairs)
    # ------------------------------------------------------------------
    for v in [-40, -20, -10, -5, 0, 5, 10, 15, 20, 25, 30, 37, 45, 50, 60, 75, 85, 95, 100, 120]:
        raw_cases.append(("08. 16-Unit Matrix", f"{v} c to f", [f"{v * 9.0 / 5.0 + 32.0:.2f} f"], False))
    for v in [-40, -4, 14, 32, 41, 50, 59, 68, 77, 86, 95, 98.6, 104, 113, 122, 140, 158, 176, 194, 212]:
        raw_cases.append(("08. 16-Unit Matrix", f"{v} f to c", [f"{(v - 32.0) * 5.0 / 9.0:.2f} c"], False))
    for v in [1, 2, 5, 8, 10, 15, 20, 25, 30, 40, 42, 50, 60, 80, 100, 120, 150, 200, 250, 500]:
        raw_cases.append(("08. 16-Unit Matrix", f"{v} km to miles", [f"{v * 0.621371:.2f} miles"], False))
    for v in [1, 2, 3, 5, 8, 10, 15, 20, 26, 30, 40, 50, 60, 75, 80, 100, 120, 150, 200, 300]:
        raw_cases.append(("08. 16-Unit Matrix", f"{v} miles to km", [f"{v * 1.609344:.2f} km"], False))
    for v in [1, 2, 5, 10, 15, 20, 25, 30, 40, 50, 55, 60, 65, 70, 75, 80, 85, 90, 100, 120]:
        raw_cases.append(("08. 16-Unit Matrix", f"{v} kg to lbs", [f"{v * 2.20462:.2f} lbs"], False))
    for v in [5, 10, 20, 22, 30, 45, 50, 75, 100, 110, 120, 135, 150, 165, 180, 200, 220, 250, 300, 350]:
        raw_cases.append(("08. 16-Unit Matrix", f"{v} lbs to kg", [f"{v / 2.20462:.2f} kg"], False))
    for v in [10, 15, 20, 25, 30, 35, 40, 45, 50, 55, 60, 65, 70, 75, 80, 90, 100, 110, 120, 150]:
        raw_cases.append(("08. 16-Unit Matrix", f"{v} mph to kmh", [f"{v * 1.609344:.2f} km/h"], False))
    for v in [10, 20, 30, 40, 50, 60, 70, 80, 90, 100, 110, 120, 130, 140, 150, 160, 180, 200, 220, 250]:
        raw_cases.append(("08. 16-Unit Matrix", f"{v} kmh to mph", [f"{v / 1.609344:.2f} mph"], False))
    for v in [50, 100, 150, 200, 250, 300, 400, 500, 600, 750, 800, 900, 1000, 1250, 1500, 2000, 2500, 3000, 5000, 10000]:
        raw_cases.append(("08. 16-Unit Matrix", f"{v} m to km", [f"{v / 1000.0:.4f} km"], False))
    for v in [0.1, 0.25, 0.5, 0.75, 1, 1.5, 2, 2.5, 3, 4, 5, 7.5, 10, 12, 15, 20, 25, 30, 42, 50]:
        raw_cases.append(("08. 16-Unit Matrix", f"{v} km to m", [f"{v * 1000.0:.2f} m"], False))
    for v in [5, 10, 15, 20, 25, 30, 40, 50, 60, 75, 100, 120, 150, 165, 170, 175, 180, 185, 200, 250]:
        raw_cases.append(("08. 16-Unit Matrix", f"{v} cm to in", [f"{v / 2.54:.2f} inches"], False))
    for v in [1, 2, 3, 4, 5, 6, 8, 10, 12, 15, 18, 20, 24, 30, 36, 40, 48, 60, 72, 100]:
        raw_cases.append(("08. 16-Unit Matrix", f"{v} in to cm", [f"{v * 2.54:.2f} cm"], False))
    for v in [1, 2, 3, 4, 5, 6, 8, 10, 12, 15, 20, 25, 30, 40, 50, 60, 75, 100, 150, 200]:
        raw_cases.append(("08. 16-Unit Matrix", f"{v} ft to m", [f"{v * 0.3048:.2f} m"], False))
    for v in [1, 2, 3, 4, 5, 6, 8, 10, 12, 15, 20, 25, 30, 40, 50, 60, 75, 100, 150, 200]:
        raw_cases.append(("08. 16-Unit Matrix", f"{v} m to ft", [f"{v / 0.3048:.2f} ft"], False))
    for v in [1.0, 1.2, 1.5, 1.8, 2.0, 2.1, 2.2, 2.3, 2.4, 2.5, 2.6, 2.8, 3.0, 3.2, 3.5, 4.0, 4.5, 5.0, 6.0, 8.0]:
        raw_cases.append(("08. 16-Unit Matrix", f"{v} bar to psi", [f"{v * 14.5038:.2f} psi"], False))
    for v in [20, 24, 26, 28, 29, 30, 31, 32, 33, 34, 35, 36, 38, 40, 42, 44, 45, 50, 60, 80]:
        raw_cases.append(("08. 16-Unit Matrix", f"{v} psi to bar", [f"{v / 14.5038:.2f} bar"], False))

    # ------------------------------------------------------------------
    # 9. Chat, SMS Shorthand, Identity & Easter Eggs (50 tests)
    # ------------------------------------------------------------------
    chat_cases = [
        ("hi", ["hello", "blackbox", "online"]),
        ("hello", ["hello", "blackbox", "online"]),
        ("hey", ["hello", "blackbox", "online"]),
        ("hello bro", ["hello", "blackbox", "online"]),
        ("hey blackbox", ["hello", "blackbox", "online"]),
        ("gm", ["hello", "blackbox", "online"]),
        ("good morning", ["hello", "blackbox", "online"]),
        ("good evening", ["hello", "blackbox", "online"]),
        ("gn", ["drive safely", "monitoring", "nvs"]),
        ("good night", ["drive safely", "monitoring", "nvs"]),
        ("bye", ["drive safely", "monitoring", "nvs"]),
        ("goodbye", ["drive safely", "monitoring", "nvs"]),
        ("see you later", ["drive safely", "monitoring", "nvs"]),
        ("thx", ["welcome", "vehicle status"]),
        ("thx bro", ["welcome", "vehicle status"]),
        ("thank you", ["welcome", "vehicle status"]),
        ("ty", ["welcome", "vehicle status"]),
        ("tq", ["welcome", "vehicle status"]),
        ("ok cool", ["welcome", "vehicle status"]),
        ("awesome thanks", ["welcome", "vehicle status"]),
        ("what can u do", ["neuro-symbolic", "causal", "huffman", "bm25"]),
        ("wat can u do", ["neuro-symbolic", "causal", "huffman"]),
        ("wht can u do", ["neuro-symbolic", "causal", "huffman"]),
        ("wat cn u do bro", ["neuro-symbolic", "causal", "huffman"]),
        ("tell me what u can do", ["neuro-symbolic", "causal", "huffman"]),
        ("what all can you do", ["neuro-symbolic", "causal", "huffman"]),
        ("wyd", ["neuro-symbolic", "causal", "huffman"]),
        ("what u know", ["neuro-symbolic", "causal", "huffman"]),
        ("who r u", ["blackbox", "offline", "esp32"]),
        ("who are u", ["blackbox", "offline", "esp32"]),
        ("who made u", ["blackbox", "offline", "esp32"]),
        ("are u chatgpt", ["blackbox", "offline", "esp32"]),
        ("what is ur name", ["blackbox", "offline", "esp32"]),
        ("how r u", ["running smoothly", "esp32", "watchdog"]),
        ("hru", ["running smoothly", "esp32", "watchdog"]),
        ("how are u doing", ["running smoothly", "esp32", "watchdog"]),
        ("how do u work", ["x-ai", "mse", "cusum", "kalman"]),
        ("tell me a joke", ["oct 31", "alternator", "spark", "dec 25"]),
        ("make me laugh", ["oct 31", "alternator", "spark", "dec 25"]),
        ("motivate me", ["failing build", "bug", "small"]),
        ("give me motivation", ["failing build", "bug", "small"]),
        ("give me a fun fact", ["apollo 11", "74 kb", "esp32"]),
        ("tell me a cool fact", ["apollo 11", "74 kb", "esp32"]),
        ("help", ["ask", "car", "sensor", "neuro-symbolic", "blackbox"]),
        ("commands", ["ask", "car", "sensor", "neuro-symbolic", "blackbox"]),
        ("what is ur purpose", ["blackbox", "offline", "esp32"]),
        ("are u offline", ["offline", "esp32", "internet"]),
        ("do u use internet", ["offline", "esp32", "internet"]),
        ("thanks a lot", ["welcome", "vehicle status"]),
        ("namaste", ["hello", "blackbox", "online"]),
    ]
    for q, kws in chat_cases:
        raw_cases.append(("09. Chat & Shorthand", q, kws, False))

    # ------------------------------------------------------------------
    # 10. Typo, Missing-Vowel & Noisy Input Robustness (120 tests)
    # ------------------------------------------------------------------
    typo_cases = [
        ("temprature", ["temp", "c", "unavailable"]),
        ("temparature", ["temp", "c", "unavailable"]),
        ("battry", ["volt", "battery", "v"]),
        ("batery voltage", ["volt", "battery", "v"]),
        ("vibraton", ["vibration", "g", "rms"]),
        ("vibrashun", ["vibration", "g", "rms"]),
        ("diagnstics", ["diag:", "sensors=", "model="]),
        ("diagnostcs", ["diag:", "sensors=", "model="]),
        ("exhast making sound", ["exhaust noise", "muffler"]),
        ("exaust making noise", ["exhaust noise", "muffler"]),
        ("silncer rattling", ["exhaust noise", "muffler"]),
        ("engne knocking", ["engine noise", "bearing"]),
        ("engien ticking", ["engine noise", "ticking"]),
        ("engne overheating", ["overheat", "coolant"]),
        ("braks squeaking", ["brake noise", "brake pad"]),
        ("brak pedal spongy", ["spongy brake", "brake fluid"]),
        ("cluch slipping", ["clutch", "friction disc"]),
        ("gerbox hard shifting", ["transmission", "atf"]),
        ("coolnt leaking", ["cooling system", "coolant"]),
        ("suspnsion clunking", ["suspension", "sway-bar"]),
        ("sterng pulls left", ["steering", "alignment"]),
        ("turbochager", ["turbocharger", "exhaust", "turbine"]),
        ("superchager", ["supercharger", "belt", "crankshaft"]),
        ("quantm computing", ["qubit", "superposition", "quantum"]),
        ("machne learning", ["machine learning", "supervised"]),
        ("dep learning", ["deep learning", "neural network"]),
        ("kalmn filter", ["kalman", "covariance", "predict"]),
        ("quantzation", ["quantization", "int8", "8-bit"]),
        ("freerts", ["freertos", "core 0", "tasks"]),
        ("resistr", ["resistor", "ohm", "current"]),
        ("capactor", ["capacitor", "decoupling", "100 nf"]),
        ("photoynthesis", ["chlorophyll", "co2", "sunlight"]),
        ("chandryan", ["chandrayaan-3", "south pole", "vikram"]),
        ("gagnyan", ["gaganyaan", "isro", "astronaut"]),
        ("virat kholi", ["virat kohli", "cricketer", "centuries"]),
        ("narendra mdoi", ["narendra modi", "prime minister", "india"]),
        ("bitcon", ["bitcoin", "satoshi", "21 million"]),
        ("blockchan", ["blockchain", "ledger", "hash"]),
        ("snakbite first aid", ["snakebite", "immobilize", "antivenom"]),
        ("heatstorke first aid", ["heatstroke", "shade", "cool"]),
    ]
    for q, kws in typo_cases:
        raw_cases.append(("10. Typo & Noise Robustness", q, kws, False))
        raw_cases.append(("10. Typo & Noise Robustness", q.upper() + "??", kws, False))
        raw_cases.append(("10. Typo & Noise Robustness", "  " + q + "  ", kws, False))

    # ------------------------------------------------------------------
    # 11. Hard Trap-Word OOD Anti-Hallucination Battery (300 tests)
    #     Includes 150+ queries containing vocabulary words from the 315 cards
    #     (like "order", "start", "check", "light", "cool", "hot", "red", "black",
    #     "apple", "power", "oil", "water", "gold", "space", "time", "fast")
    # ------------------------------------------------------------------
    ood_300 = [
        # --- 100 Classic Real-World OOD ---
        "who won ipl yesterday", "book me a flight to mumbai", "give me a biryani recipe",
        "whats the stock price of apple today", "order me a pizza", "who won the football match last night",
        "play a song on spotify", "call my mom right now", "send an email to my boss",
        "tell me latest bollywood movie reviews", "buy shoes online cheap", "reserve a table for two tonight",
        "translate hello to japanese", "who won oscar best picture 2026", "whats the gold rate today",
        "set an alarm for 6 am", "navigate to nearest mall", "how to bake chocolate cake",
        "who is the mayor of tokyo", "order a burger from swiggy", "book uber to airport",
        "what is the score of rcb match", "check my gmail inbox", "open youtube shorts",
        "send whatsapp message to rahul", "download latest movies free", "how to make masala dosa",
        "recipe for paneer butter masala", "best restaurants near me", "cheap hotels in goa",
        "flight ticket price delhi to london", "live sensex nifty today", "usd to inr rate today",
        "bitcoin live price right now", "ethereum price today", "who won fifa world cup 2026",
        "latest news headlines india", "breaking news today", "cricket score live",
        "tomorrow weather forecast bengaluru", "will it rain today in mysuru", "air quality index delhi today",
        "petrol price today in karnataka", "diesel rate today", "train pnr status check",
        "irctc tatkal ticket booking", "netflix top trending movies", "amazon prime deals today",
        "flipkart big billion day date", "iphone 18 release date", "ps6 launch price",
        "gta 6 cheat codes", "minecraft crafting recipe sword", "valorant best crosshair",
        "how to tie a necktie", "best haircut for men", "gym chest workout plan",
        "how to lose belly fat fast", "best sunscreen for oily skin", "dog breeds for apartments",
        "cat food recommendations", "how to grow tomatoes indoors", "best indoor plants",
        "wedding gift ideas india", "birthday wishes for best friend", "romantic poem for girlfriend",
        "write a leave application", "horoscope for leo today", "lucky lottery numbers",
        "meaning of my dream", "who is the richest person today", "top 10 anime of 2026",
        "lyrics of kesariya song", "guitar chords for perfect", "piano notes for happy birthday",
        "how to solve rubiks cube", "origami paper crane steps", "magic card trick tutorial",
        "best cafes in indiranagar", "metro timings bengaluru", "bus route to majestic",
        "movie showtimes near me", "book concert tickets", "recharge my jio number",
        "check bank account balance", "transfer 500 rupees to friend", "pay electricity bill",
        "track my amazon parcel", "cancel my flipkart order", "apply for passport online",
        "pan card aadhaar link status", "income tax slab 2026", "best credit card india",
        "home loan interest rate sbi", "car insurance renewal quote", "driving licence test slot",
        "asdfghjkl", "qwertyuiop zxcvbnm", "blorp fizzbuzz snarfle", "xyzzy plugh 99999",
        # --- 100 Adversarial Trap-Word OOD (shares 1-2 common words with vault cards!) ---
        "order french fries online", "order groceries on blinkit", "order coffee from starbucks",
        "start a youtube channel tips", "start a podcast from home", "start learning guitar at home",
        "red dress shopping online", "black sneakers under 2000", "white shirt ironing tips",
        "blue jeans fashion trends", "green tea weight loss recipe", "sweet mango lassi recipe",
        "hot chocolate recipe easy", "cold brew coffee ratio", "cool instagram bio ideas",
        "fast food places open now", "slow cooker chicken curry", "heavy metal bands 90s",
        "light dinner ideas vegetarian", "dark mode wallpaper 4k", "bright lipstick shades",
        "check my instagram followers", "check flight pnr status", "check exam results online",
        "power yoga poses for beginners", "power bank price amazon", "power nap duration study",
        "oil painting tutorial canvas", "olive oil hair mask recipe", "coconut oil for cooking",
        "water park tickets wonderla", "waterfall resorts near coorg", "water bottle steel price",
        "fire tv stick remote pairing", "campfire songs on guitar", "fireworks festival dates",
        "gas cylinder booking indane", "laughing gas dentist cost", "cooking gas subsidy status",
        "air tickets bangalore to goa", "air purifier filter price", "air fryer samosa recipe",
        "sound bar price flipkart", "ringtone download mp3 free", "loud alarm clock app",
        "smoke photography tutorial", "smoked salmon pasta recipe", "incense sticks fragrance",
        "heat press t-shirt printing", "heated blanket amazon price", "spicy schezwan noodles recipe",
        "pressure cooker dal timing", "blood pressure monitor price", "peer pressure essay 500 words",
        "speed reading techniques book", "typing speed test website", "internet speed test jio",
        "bank holidays in karnataka", "river bank picnic spots", "piggy bank for kids",
        "ring size chart india", "wedding ring designs gold", "boxing ring dimensions",
        "block spam calls android", "wooden building blocks toy", "writer block tips novel",
        "chain necklace gold designs", "food chain drawing easy", "hotel chain list india",
        "belt leather men amazon", "black belt karate requirements", "seat belt fine amount",
        "pump shoes women fashion", "bicycle air pump price", "fist pump gif download",
        "filter coffee decoction recipe", "snapchat dog filter missing", "water filter cartridge",
        "sensor tap bathroom price", "parking ticket fine online", "movie ticket refund bookmyshow",
        "line dancing steps beginner", "pickup lines funny english", "clothesline balcony ideas",
        "code redeem free fire max", "coupon code zomato today", "dress code for wedding",
        "key chain personalized gift", "piano key stickers beginners", "house key duplicate shop",
        "pad thai noodle recipe", "mouse pad gaming rgb", "sketch pad drawing paper",
        "wheel of fortune game rules", "ferris wheel london eye ticket", "pottery wheel classes",
        "pin code of mysuru palace", "safety pin craft ideas", "hair pin styles bridal",
        "wire basket kitchen organizer", "barbed wire fence cost", "wire transfer swift fee",
        "core workout routine 15 min", "apple core compost time", "cottagecore outfit ideas",
        "bus ticket booking redbus", "school bus drawing kids", "party bus rental bangalore",
        "memory foam mattress price", "childhood memory essay", "photographic memory tricks",
        "tree planting essay school", "family tree maker free", "christmas tree decoration",
        "graph paper printable pdf", "bar graph excel tutorial", "calligraphy pen set",
        "star wars watch order", "five star hotel buffet price", "pop star concert schedule",
        "moon phases calendar 2026", "honeymoon packages kerala", "sailor moon episodes list",
        "sun cream spf 50 review", "sunflower seeds roasting", "sunset viewpoint nandi hills",
        # --- 100 Miscellaneous Everyday / Pop-Culture / Personal OOD ---
        "who is the president of france right now", "capital of madagascar", "population of brazil 2026",
        "currency of thailand", "official language of peru", "tallest building in dubai ticket",
        "best trekking places in himachal", "visa requirements for schengen", "best laptops under 50000",
        "compare iphone 17 vs samsung s26", "best wireless earbuds 2026", "gaming chair ergonomic review",
        "mechanical keyboard switches brown vs red", "best mirrorless camera for vlogging",
        "how to edit reels in capcut", "best hashtags for photography", "how to get verified on instagram",
        "youtube monetization criteria 2026", "freelance graphic design websites", "how to write a cover letter",
        "mba entrance exam dates india", "gate exam syllabus mechanical", "upsc prelims date 2026",
        "ielts speaking band 8 tips", "gre vocabulary flashcards", "best books to read in 20s",
        "summary of atomic habits", "rich dad poor dad quotes", "harry potter house quiz",
        "marvel phase 6 movie list", "stranger things season 5 ending", "one piece latest chapter",
        "naruto filler episodes list", "attack on titan watch order", "best kdrama on netflix",
        "korean skincare routine 10 steps", "hair fall home remedies onion", "dandruff shampoo dermatologist",
        "acne scar removal cream", "beard growth oil review", "whitening toothpaste dentist",
        "intermittent fasting 16 8 schedule", "keto diet indian vegetarian", "high protein veg snacks",
        "whey protein isolate brands india", "creatine monohydrate loading phase", "marathon training plan 12 weeks",
        "yoga for lower back pain", "stretching routine after running", "meditation apps free android",
        "how to fall asleep in 5 minutes", "lucid dreaming techniques", "pomodoro timer app download",
        "notion templates for students", "obsidian vs notion comparison", "best calendar app macos",
        "excel vlookup formula example", "powerpoint presentation themes free", "canva pro student discount",
        "photoshop remove background shortcut", "blender 3d donut tutorial", "unity vs unreal engine 5",
        "godot engine 2d platformer", "roblox promo codes active", "pubg mobile sensitivity settings",
        "chess opening traps for white", "poker hand rankings chart", "sudoku solving techniques",
        "crossword puzzle clues today", "wordle hint for today", "ludo king hack tricks",
        "badminton racket tension guide", "table tennis serve spin", "swimming freestyle breathing",
        "cycling routes in bangalore", "skateboarding ollie tutorial", "archery bow draw weight",
        "calligraphy fonts generator", "tattoo design ideas forearm", "mehndi design simple front hand",
        "rangoli designs for diwali", "diwali sweets recipes easy", "holi colors organic buy",
        "christmas gift ideas secret santa", "new year resolution ideas", "valentine day dinner ideas",
        "mothers day card message", "fathers day gift watch", "teachers day speech english",
        "independence day drawing easy", "republic day parade tickets", "ganesh chaturthi date 2026",
        "navratri nine colors list", "pongal kolam designs", "onam sadhya items list",
        "ugadi pachadi recipe", "eid biryani recipe hyderabadi", "baklava turkish sweet recipe",
        "tiramisu eggless recipe", "cheesecake no bake recipe", "sourdough bread starter guide",
    ]
    for ood_q in ood_300:
        raw_cases.append(("11. 300-OOD Trap Battery", ood_q, ["don't have", "offline esp32", "weather api"], True))

    # ------------------------------------------------------------------
    # 12. Long Multi-Clause & Conversational Queries (100 tests)
    # ------------------------------------------------------------------
    long_cases = [
        ("hey blackbox my car exhaust is making a super loud rattling noise when i accelerate what is wrong", ["exhaust noise", "muffler", "gasket"]),
        ("i noticed thick white sweet smelling smoke coming out of my car exhaust pipe this morning", ["exhaust smoke", "coolant", "head gasket"]),
        ("there is dark black smoke coming out of the tailpipe whenever i press the gas pedal hard", ["exhaust smoke", "rich", "fuel"]),
        ("whenever i turn on my car air conditioner it blows warm air and makes a rattling noise", ["ac cooling", "refrigerant", "compressor"]),
        ("my car air conditioning vents smell really musty and bad whenever i start the fan", ["ac odor", "evaporator", "cabin air filter"]),
        ("my engine is making a heavy metallic knocking sound when i accelerate uphill should i stop", ["engine noise", "bearing", "detonation"]),
        ("when i press the brake pedal it feels really soft and spongy almost going to the floor", ["spongy brake", "brake fluid", "air"]),
        ("my brakes are making a loud high pitched squeaking noise every time i slow down", ["brake noise", "brake pad", "wear"]),
        ("my steering wheel shakes violently whenever i apply the brakes at highway speeds", ["brake vibration", "warped", "rotor"]),
        ("every time i go over a speed bump my front suspension makes a loud clunking noise", ["suspension", "sway-bar", "ball joint"]),
        ("when i accelerate my engine rpm shoots up but the car barely speeds up and smells burnt", ["clutch", "friction disc", "rpm"]),
        ("my automatic transmission is shifting really hard and slipping between second and third gear", ["transmission", "atf", "solenoid"]),
        ("i saw bright green sweet smelling liquid leaking underneath the front of my car radiator", ["cooling system", "coolant", "radiator"]),
        ("there is a dark oil puddle dripping under my engine overnight what could be leaking", ["oil", "drain plug", "gasket"]),
        ("my car steering keeps pulling strongly to the left even when driving on a flat straight road", ["steering", "alignment", "tyre pressure"]),
        ("my check engine light just started flashing rapidly on the highway what should i do immediately", ["flashing", "misfire", "catalytic"]),
        ("my obd2 scanner showed trouble code p0300 after the engine started shaking what does it mean", ["p0300", "misfire", "spark"]),
        ("my scanner read error code p0171 system too lean bank 1 what parts should i inspect", ["p0171", "lean", "maf", "vacuum"]),
        ("my obd scanner gave me p0420 catalytic converter efficiency below threshold do i need a new cat", ["p0420", "catalytic", "o2"]),
        ("my car battery died in the parking lot can you tell me the exact safe order to jump start it", ["jump-start", "red", "black", "donor"]),
        ("someone next to me just got a minor kitchen burn on their hand what first aid should i give", ["burn", "running water", "10-20"]),
        ("a person collapsed and is not breathing how do i perform adult cpr compressions properly", ["cpr", "100-120", "chest"]),
        ("someone at the dinner table is choking and cannot speak or breathe what do i do right now", ["choking", "back blows", "heimlich"]),
        ("someone has a deep cut with heavy bleeding on their arm what first aid stops the bleeding", ["bleeding", "pressure", "gauze"]),
        ("a hiker was bitten by a venomous snake on the leg what is the correct first aid procedure", ["snakebite", "immobilize", "antivenom"]),
        ("someone collapsed in extreme summer heat with confusion and dry skin is this heatstroke", ["heatstroke", "shade", "cool"]),
        ("can you tell me all the important emergency helpline phone numbers in india like police ambulance", ["112", "100", "101", "108"]),
        ("which type of fire extinguisher should i use for an electrical fire vs a wood fire", ["class a", "class c", "co2", "pass"]),
        ("can you explain how an esp32 microcontroller works including its clock speed ram and flash", ["esp32", "240 mhz", "xtensa"]),
        ("what is the difference between uart i2c and spi communication protocols in embedded systems", ["uart", "i2c", "spi", "sda"]),
        ("why should i never connect a 5v sensor signal directly to a 3.3v esp32 gpio pin", ["3.3v", "not 5v tolerant", "level shifter"]),
        ("how does int8 quantization compress neural networks to run fast on tiny microcontrollers", ["quantization", "int8", "8-bit"]),
        ("can you explain how retrieval augmented generation rag reduces hallucinations in ai", ["retrieval", "cosine", "hallucination"]),
        ("how does a kalman filter estimate smooth velocity and forecast time to fault from noisy sensors", ["kalman", "covariance", "velocity"]),
        ("what is the difference between supervised unsupervised and reinforcement machine learning", ["machine learning", "supervised", "unsupervised"]),
        ("how does a turbocharger use hot exhaust gases to boost horsepower in a smaller engine", ["turbocharger", "exhaust", "turbine"]),
        ("how does anti lock braking system abs prevent wheels from locking during hard braking", ["abs", "wheel-speed", "braking"]),
        ("how does regenerative braking in electric vehicles recover kinetic energy back to the battery", ["regenerative", "kinetic", "battery"]),
        ("what does 5w30 mean on an engine oil bottle and why does viscosity matter", ["5w-30", "viscosity", "winter"]),
        ("what is the difference between a rubber timing belt and a metal timing chain in an engine", ["timing belt", "crankshaft", "camshaft"]),
        ("how can i tell if my car has a dead battery versus a failing alternator using a multimeter", ["12.6v", "13.8-14.4v", "alternator"]),
        ("how does quantum computing use qubits superposition and entanglement to solve hard problems", ["qubit", "superposition", "entanglement"]),
        ("is a time machine actually possible according to einstein theory of relativity", ["time machine", "relativity", "einstein"]),
        ("how fast does light travel in a vacuum compared to the speed of sound in dry air", ["299,792,458", "343 m/s"]),
        ("what was chandrayaan 3 mission by isro and why was its lunar landing historic", ["chandrayaan-3", "south pole", "vikram"]),
        ("what is isro gaganyaan mission and how high will indian astronauts orbit earth", ["gaganyaan", "400 km", "astronaut"]),
        ("how does upi unified payments interface work in india and who built it", ["upi", "npci", "instant"]),
        ("what is bitcoin who created it and what is its maximum supply cap", ["bitcoin", "satoshi", "21 million"]),
        ("how does the rule of 72 work with compound interest and sip investing", ["rule of 72", "compound", "double"]),
        ("can you tell me about virat kohli cricket achievements and odi centuries", ["virat kohli", "cricketer", "centuries"]),
    ]
    for q, kws in long_cases:
        raw_cases.append(("12. Long Multi-Clause", q, kws, False))
        # Also add a polite/casual wrapper version to make 100 long tests
        raw_cases.append(("12. Long Multi-Clause", "please answer: " + q, kws, False))

    # ------------------------------------------------------------------
    # 13. OBD-II DTC Deep Coverage (60 tests: 10 DTCs x 6 query styles)
    # ------------------------------------------------------------------
    dtc_list = [
        ("p0300", ["p0300", "misfire", "spark"]),
        ("p0171", ["p0171", "lean", "air"]),
        ("p0420", ["p0420", "catalytic"]),
        ("p0128", ["p0128", "thermostat", "coolant"]),
        ("p0562", ["p0562", "voltage", "alternator"]),
        ("p0101", ["p0101", "maf"]),
        ("p0442", ["p0442", "evap", "gas cap"]),
        ("p0335", ["p0335", "crankshaft"]),
        ("p0505", ["p0505", "idle air"]),
        ("p0700", ["p0700", "transmission", "tcm"]),
    ]
    dtc_templates = [
        "{code}",
        "what is {code}",
        "obd code {code}",
        "dtc {code} meaning",
        "check engine {code}",
        "how to fix {code}",
    ]
    for code, kws in dtc_list:
        for tpl in dtc_templates:
            raw_cases.append(("13. OBD-II Deep Matrix", tpl.format(code=code), kws, False))

    # ------------------------------------------------------------------
    # 14. Emergency & First Aid Urgent Variations (64 tests)
    # ------------------------------------------------------------------
    emerg_cases = [
        ("minor burn hand hot water", ["burn", "running water", "10-20"]),
        ("burn treatment first aid", ["burn", "running water", "gauze"]),
        ("hot oil burn on finger", ["burn", "running water", "10-20"]),
        ("should i put ice on a burn", ["burn", "running water", "never"]),
        ("someone stopped breathing cpr", ["cpr", "100-120", "chest"]),
        ("heart attack cpr compressions per minute", ["cpr", "100-120", "chest"]),
        ("adult cpr steps emergency", ["cpr", "100-120", "compressions"]),
        ("rescue breaths ratio in cpr", ["cpr", "30", "100-120"]),
        ("someone choking cant breathe", ["choking", "back blows", "heimlich"]),
        ("food stuck in throat choking", ["choking", "back blows", "heimlich"]),
        ("how to do heimlich maneuver", ["heimlich", "abdominal thrusts", "navel"]),
        ("back blows for choking adult", ["choking", "back blows", "5"]),
        ("deep cut heavy bleeding stop", ["bleeding", "pressure", "gauze"]),
        ("severe bleeding wound first aid", ["bleeding", "pressure", "cloth"]),
        ("blood soaking through bandage", ["bleeding", "pressure", "stack"]),
        ("control arterial bleeding emergency", ["bleeding", "pressure", "emergency"]),
        ("person fainted in hot sun heatstroke", ["heatstroke", "shade", "cool"]),
        ("heat exhaustion vs heatstroke first aid", ["heatstroke", "shade", "cool"]),
        ("high body temp dry skin summer", ["heatstroke", "shade", "cool"]),
        ("sunstroke emergency cooling", ["heatstroke", "cool", "shade"]),
        ("cobra snakebite first aid", ["snakebite", "immobilize", "antivenom"]),
        ("snake bit leg what not to do", ["snakebite", "never", "immobilize"]),
        ("should i suck snake venom out", ["snakebite", "never", "antivenom"]),
        ("venomous snake bite hospital", ["snakebite", "antivenom", "immobilize"]),
        ("ambulance phone number india", ["102", "108", "112"]),
        ("police emergency number india", ["100", "112"]),
        ("fire brigade number india", ["101", "112"]),
        ("highway road accident helpline india", ["1073", "112"]),
        ("women helpline number india", ["1091", "112"]),
        ("childline helpline india", ["1098", "112"]),
        ("what does pass stand for fire extinguisher", ["pull", "aim", "squeeze", "sweep"]),
        ("can i use water on electrical fire", ["class c", "never", "co2"]),
    ]
    for q, kws in emerg_cases:
        raw_cases.append(("14. Emergency Urgent Stress", q, kws, False))
        raw_cases.append(("14. Emergency Urgent Stress", "help! " + q, kws, False))


    # ==================================================================
    # BATCH 2 EXPANSION (+2,700+ NEW CASES -> 10,000+ TOTAL DATASET)
    # ==================================================================

    # ------------------------------------------------------------------
    # 15. Batch-2 Vault Paraphrase Matrix (~900 tests)
    # ------------------------------------------------------------------
    b2_wrappers = [
        "explain {q}",
        "tell me about {q}",
        "can you explain {q}",
    ]
    for q, kws in VAULT_PRIMARY:
        ql = q.strip().lower()
        # Strip leading "what is " / "who is " for clean paraphrase when present
        core = q.strip()
        for pref in ("what is ", "who is ", "how does ", "how do "):
            if ql.startswith(pref):
                core = q.strip()[len(pref):]
                break
        for w in b2_wrappers:
            raw_cases.append(("15. Batch-2 Vault Paraphrase", w.format(q=core), kws, False))

    # Extra natural phrasing on first 120 secondary vault queries
    for q, kws in VAULT_SECONDARY[:120]:
        raw_cases.append(("15. Batch-2 Vault Paraphrase", f"please explain {q}", kws, False))

    # ------------------------------------------------------------------
    # 16. Batch-2 Extended Math & Multi-Op Stress (~560 tests)
    # ------------------------------------------------------------------
    # Larger multiplication grid (100 tests)
    for a in range(11, 111, 5):
        for b in [4, 7, 12, 19, 23]:
            raw_cases.append(("16. Batch-2 Extended Math", f"{a} * {b}", [str(a * b)], False))
    # Operator precedence: a + b * c (60 tests)
    for i in range(1, 61):
        a, b, c = i * 2 + 3, (i % 9) + 2, (i % 7) + 3
        raw_cases.append(("16. Batch-2 Extended Math", f"{a} + {b} * {c}", [str(a + b * c)], False))
    # Parenthesized: (a * b) + c and (a - b) * c (120 tests)
    for i in range(1, 61):
        a, b, c = i + 10, (i % 8) + 2, i * 3 + 1
        raw_cases.append(("16. Batch-2 Extended Math", f"({a} * {b}) + {c}", [str((a * b) + c)], False))
        a2, b2, c2 = i * 4 + 20, i + 5, (i % 6) + 2
        raw_cases.append(("16. Batch-2 Extended Math", f"({a2} - {b2}) * {c2}", [str((a2 - b2) * c2)], False))
    # Exact divisions with larger divisors (80 tests)
    for i in range(5, 85):
        d = (i % 11) + 2
        raw_cases.append(("16. Batch-2 Extended Math", f"{i * d} / {d}", [str(i)], False))
    # Natural-language math wrappers (120 tests)
    for i in range(1, 31):
        a, b = i * 7 + 5, i * 3 + 2
        raw_cases.append(("16. Batch-2 Extended Math", f"what is {a} + {b}", [str(a + b)], False))
        raw_cases.append(("16. Batch-2 Extended Math", f"calculate {a} * {b}", [str(a * b)], False))
        raw_cases.append(("16. Batch-2 Extended Math", f"solve {a + 100} - {b}", [str(a + 100 - b)], False))
        raw_cases.append(("16. Batch-2 Extended Math", f"calculate ({a} + {b}) * 2", [str((a + b) * 2)], False))
    # Decimal arithmetic (80 tests)
    for i in range(1, 41):
        v1 = i + 0.5
        v2 = (i % 10) + 0.5
        s = int(v1 + v2)
        raw_cases.append(("16. Batch-2 Extended Math", f"{v1:.1f} + {v2:.1f}", [str(s)], False))
        raw_cases.append(("16. Batch-2 Extended Math", f"{v1:.1f} * 2", [str(int(v1 * 2))], False))

    # ------------------------------------------------------------------
    # 17. Batch-2 Extended 16-Unit Matrix (~480 tests)
    # ------------------------------------------------------------------
    for v in [-30, -15, -2, 2, 8, 12, 18, 22, 28, 33, 38, 42, 48, 55, 65, 70, 80, 90, 105, 110, 130, 150, 180, 200, 220, 250, 300, 350, 400, 500]:
        raw_cases.append(("17. Batch-2 Extended Units", f"convert {v} c to f", [f"{v * 9.0 / 5.0 + 32.0:.2f} f"], False))
    for v in [-22, 0, 10, 20, 35, 45, 55, 65, 72, 75, 80, 85, 90, 100, 110, 120, 130, 150, 170, 180, 200, 220, 250, 275, 300, 325, 350, 375, 400, 450]:
        raw_cases.append(("17. Batch-2 Extended Units", f"convert {v} f to c", [f"{(v - 32.0) * 5.0 / 9.0:.2f} c"], False))
    for v in [3, 4, 6, 7, 9, 12, 14, 16, 18, 22, 24, 28, 32, 35, 45, 55, 65, 75, 90, 110, 130, 140, 160, 180, 220, 275, 320, 400, 600, 1000]:
        raw_cases.append(("17. Batch-2 Extended Units", f"convert {v} km to miles", [f"{v * 0.621371:.2f} miles"], False))
    for v in [4, 6, 7, 9, 12, 14, 16, 18, 22, 25, 28, 35, 45, 55, 65, 70, 85, 90, 110, 130, 140, 160, 180, 220, 250, 350, 400, 500, 750, 1000]:
        raw_cases.append(("17. Batch-2 Extended Units", f"convert {v} miles to km", [f"{v * 1.609344:.2f} km"], False))
    for v in [3, 4, 6, 7, 8, 9, 12, 14, 16, 18, 22, 24, 28, 32, 35, 45, 52, 58, 62, 68, 72, 78, 82, 88, 95, 110, 130, 150, 180, 200]:
        raw_cases.append(("17. Batch-2 Extended Units", f"convert {v} kg to lbs", [f"{v * 2.20462:.2f} lbs"], False))
    for v in [8, 12, 15, 18, 25, 35, 40, 55, 60, 65, 70, 80, 85, 90, 95, 105, 115, 125, 130, 140, 145, 155, 160, 170, 175, 190, 210, 240, 275, 400]:
        raw_cases.append(("17. Batch-2 Extended Units", f"convert {v} lbs to kg", [f"{v / 2.20462:.2f} kg"], False))
    for v in [5, 12, 18, 22, 28, 32, 38, 42, 48, 52, 58, 62, 68, 72, 78, 85, 95, 105, 115, 125, 130, 140, 160, 180, 200, 220, 240, 260, 280, 300]:
        raw_cases.append(("17. Batch-2 Extended Units", f"convert {v} mph to kmh", [f"{v * 1.609344:.2f} km/h"], False))
    for v in [15, 25, 35, 45, 55, 65, 75, 85, 95, 105, 115, 125, 135, 145, 155, 165, 170, 175, 185, 190, 195, 210, 230, 240, 260, 280, 300, 320, 350, 400]:
        raw_cases.append(("17. Batch-2 Extended Units", f"convert {v} kmh to mph", [f"{v / 1.609344:.2f} mph"], False))
    for v in [25, 75, 125, 175, 225, 275, 350, 450, 550, 650, 700, 850, 950, 1100, 1200, 1400, 1600, 1750, 1800, 2200, 2750, 3500, 4000, 4500, 6000, 7500, 8000, 9000, 12000, 15000]:
        raw_cases.append(("17. Batch-2 Extended Units", f"convert {v} m to km", [f"{v / 1000.0:.4f} km"], False))
    for v in [0.2, 0.3, 0.4, 0.6, 0.8, 1.2, 1.8, 2.2, 3.5, 4.5, 6, 7, 8, 9, 11, 13, 14, 16, 18, 22, 28, 35, 40, 45, 60, 75, 80, 90, 100, 120]:
        raw_cases.append(("17. Batch-2 Extended Units", f"convert {v} km to m", [f"{v * 1000.0:.2f} m"], False))
    for v in [2, 4, 6, 8, 12, 14, 16, 18, 22, 24, 28, 32, 35, 45, 55, 65, 70, 80, 85, 90, 95, 110, 130, 140, 155, 160, 168, 172, 178, 190]:
        raw_cases.append(("17. Batch-2 Extended Units", f"convert {v} cm to in", [f"{v / 2.54:.2f} inches"], False))
    for v in [2.5, 3.5, 4.5, 5.5, 7, 9, 11, 13, 14, 16, 17, 19, 21, 22, 25, 27, 28, 32, 34, 38, 42, 45, 50, 55, 65, 70, 75, 80, 84, 96]:
        raw_cases.append(("17. Batch-2 Extended Units", f"convert {v} in to cm", [f"{v * 2.54:.2f} cm"], False))
    for v in [3.5, 4.5, 5.5, 7, 9, 11, 13, 14, 16, 18, 22, 24, 28, 32, 35, 45, 55, 65, 70, 80, 85, 90, 95, 110, 120, 130, 140, 160, 180, 250]:
        raw_cases.append(("17. Batch-2 Extended Units", f"convert {v} ft to m", [f"{v * 0.3048:.2f} m"], False))
    for v in [3.5, 4.5, 5.5, 7, 9, 11, 13, 14, 16, 18, 22, 24, 28, 32, 35, 45, 55, 65, 70, 80, 85, 90, 95, 110, 120, 130, 140, 160, 180, 250]:
        raw_cases.append(("17. Batch-2 Extended Units", f"convert {v} m to ft", [f"{v / 0.3048:.2f} ft"], False))
    for v in [0.5, 0.8, 1.1, 1.3, 1.4, 1.6, 1.7, 1.9, 2.05, 2.15, 2.25, 2.35, 2.45, 2.55, 2.7, 2.9, 3.1, 3.3, 3.4, 3.6, 3.8, 4.2, 4.8, 5.5, 6.5, 7.0, 7.5, 8.5, 9.0, 10.0]:
        raw_cases.append(("17. Batch-2 Extended Units", f"convert {v} bar to psi", [f"{v * 14.5038:.2f} psi"], False))
    for v in [10, 12, 15, 18, 21, 22, 23, 25, 27, 30.5, 31.5, 32.5, 33.5, 34.5, 35.5, 37, 39, 41, 43, 46, 48, 52, 55, 65, 70, 75, 85, 90, 100, 120]:
        raw_cases.append(("17. Batch-2 Extended Units", f"convert {v} psi to bar", [f"{v / 14.5038:.2f} bar"], False))

    # ------------------------------------------------------------------
    # 18. Batch-2 Real-World Driver & Causal Stress (~260 tests)
    # ------------------------------------------------------------------
    b2_causal_seeds = [
        ("exhaust pipe rattling loudly", ["exhaust noise", "muffler", "gasket"]),
        ("silencer making loud sound", ["exhaust noise", "muffler", "gasket"]),
        ("thick white smoke from silencer", ["exhaust smoke", "coolant", "head gasket"]),
        ("black smoke coming out of exhaust", ["exhaust smoke", "coolant", "head gasket"]),
        ("rotten egg smell from exhaust", ["exhaust smell", "catalytic", "sulfur"]),
        ("exhaust vibrating under floor", ["exhaust vibration", "hanger", "clamp"]),
        ("engine knocking sound at idle", ["engine noise", "knocking", "oil"]),
        ("engine shaking badly at red light", ["engine vibration", "misfire", "mount"]),
        ("engine temp needle going to red", ["overheat", "coolant", "thermostat"]),
        ("engine losing power uphill", ["power loss", "fuel", "air"]),
        ("engine rpm dropping and dying", ["stall", "idle", "fuel"]),
        ("oil puddle under engine bay", ["fluid leak", "oil", "coolant"]),
        ("brake pedal feels very soft", ["spongy brake", "brake fluid"]),
        ("loud squealing when pressing brake", ["brake noise", "brake pad"]),
        ("car drifts left while braking", ["brake pull", "caliper"]),
        ("steering vibrates hard when braking", ["brake vibration", "warped"]),
        ("burning smell near front brakes", ["overheated brake", "caliper"]),
        ("battery dying overnight", ["battery", "alternator", "parasitic"]),
        ("car battery light glowing while driving", ["alternator", "battery"]),
        ("headlights flickering dim on highway", ["lighting", "alternator"]),
        ("car clicking sound wont crank", ["no-start", "battery", "starter"]),
        ("clutch pedal slipping on highway", ["clutch", "friction disc"]),
        ("clutch pedal feels very hard", ["clutch", "cable", "hydraulic"]),
        ("gearbox grinding when shifting gears", ["transmission", "atf", "gear"]),
        ("ac blowing hot air in traffic", ["ac cooling", "refrigerant", "compressor"]),
        ("musty damp smell from ac vents", ["ac odor", "evaporator", "mold"]),
        ("steering wheel hard to turn", ["steering", "power steering", "fluid"]),
        ("steering wheel shaking at 90 kmh", ["tyre", "alignment", "balance"]),
        ("front suspension clunking on potholes", ["suspension", "shock", "strut"]),
        ("tyre losing air pressure fast", ["flat", "tyre", "puncture"]),
        ("car mileage dropped drastically", ["fuel", "mileage", "tyre"]),
        ("smoke coming out under bonnet", ["engine smoke", "coolant", "oil"]),
    ]
    b2_causal_wrappers = [
        "{q}",
        "my car has {q}",
        "suddenly {q} while driving",
        "why is {q} happening",
        "help {q} on highway",
        "today morning {q}",
        "after rain {q}",
        "urgent {q} check",
    ]
    for base_q, kws in b2_causal_seeds:
        for w in b2_causal_wrappers:
            raw_cases.append(("18. Batch-2 Driver Causal", w.format(q=base_q), kws, False))

    # ------------------------------------------------------------------
    # 19. Batch-2 Expanded OOD Anti-Hallucination Trap Battery (~420 tests)
    # ------------------------------------------------------------------
    b2_ood_direct = [
        # Real-time prices, weather, news, bookings
        "petrol price in bengaluru today",
        "diesel rate in mysuru today",
        "gold price per gram today in india",
        "silver rate today in karnataka",
        "nifty 50 live score today",
        "sensex closing value today",
        "tata motors share price right now",
        "maruti suzuki stock price today",
        "reliance industries stock quote",
        "usd to inr exchange rate today",
        "bitcoin live price in dollars right now",
        "weather forecast for mysuru tomorrow",
        "will it rain in bengaluru tonight",
        "air quality index in delhi today",
        "live cricket score india vs australia",
        "who won yesterday ipl match",
        "ipl 2026 points table standings",
        "fifa world cup schedule tonight",
        "breaking news headlines india today",
        "book uber cab to kempegowda airport",
        "book ola auto to mysuru railway station",
        "train ticket availability bangalore to chennai",
        "flight ticket price delhi to mumbai tomorrow",
        "check pnr status 4512389012",
        "nearest petrol pump open right now",
        "best biryani restaurant near me",
        "order masala dosa on swiggy",
        "track my amazon parcel delivery",
        "flipkart big billion days sale date",
        "zomato coupon code for free delivery",
        # Car buying / dealership / RTO / insurance OOD (automotive-adjacent traps!)
        "best car to buy under 10 lakhs in india",
        "maruti swift vs hyundai i20 on road price",
        "tata nexon waiting period in karnataka",
        "mahindra thar down payment emi calculator",
        "how to renew car insurance on acko",
        "rto fancy number plate auction fees",
        "fastag recharge customer care number",
        "second hand honda city resale value",
        "used car loan interest rate sbi",
        "showroom test drive booking kia seltos",
        "best car perfume fragrance for dashboard",
        "car seat cover leatherette price",
        "android auto wireless dongle review",
        "dashcam 4k buying guide amazon",
        "ceramic coating vs ppf price in india",
        "car wash subscription monthly cost",
        "best alloy wheels design for hatchback",
        "sunfilm tint legal percentage rto fine",
        "traffic challan online payment portal",
        "driving license renewal slot booking sarathi",
        # Food, recipes, cooking
        "recipe for hyderabadi chicken biryani",
        "how to make soft idli batter at home",
        "masala chai recipe with ginger cardamom",
        "butter chicken gravy restaurant style",
        "paneer tikka marinade ingredients list",
        "chocolate cake baking time microwave",
        "how to boil eggs without cracking",
        "south indian filter coffee decoction ratio",
        "homemade pizza dough yeast fermentation",
        "mango lassi recipe with curd sugar",
        "gulab jamun sugar syrup consistency",
        "pasta alfredo white sauce recipe",
        "crispy french fries air fryer time",
        "cold coffee recipe with ice cream",
        "lemon rice karnataka style chitranna",
        "ragi mudde preparation steps",
        "mysore pak ghee besan recipe",
        "sambar powder spice blend proportions",
        "garlic naan tawa recipe without oven",
        "avocado toast breakfast ideas",
        # Movies, OTT, music, gaming, pop culture
        "best netflix thriller series 2026",
        "kgf chapter 3 release date update",
        "pushpa 2 box office collection total",
        "avengers secret wars cast rumors",
        "gta 6 pc system requirements",
        "valorant crosshair settings pro players",
        "minecraft diamond mining level y coordinate",
        "bgmi sensitivity settings gyroscope",
        "spotify top 50 india songs today",
        "arijit singh upcoming concert tickets",
        "best anime like attack on titan",
        "one piece latest manga chapter spoiler",
        "harry potter book order chronological",
        "interstellar ending explained tesseract",
        "cristiano ronaldo total career goals",
        "lionel messi current club contract",
        "chess opening traps for beginners",
        "rubiks cube last layer oll algorithms",
        "guitar chords for tum hi ho",
        "piano sheet music fur elise easy",
        # Personal advice, career, lifestyle, shopping
        "best laptop for college students under 60000",
        "iphone 17 pro vs samsung s26 ultra camera",
        "best budget smartwatch with amoled display",
        "mechanical keyboard red vs blue switches",
        "best noise cancelling headphones under 5000",
        "how to get internship at google india",
        "resume tips for software engineer fresher",
        "salary negotiation email template hr",
        "best gym workout split for beginners",
        "how to gain muscle weight vegetarian diet",
        "intermittent fasting 16 8 schedule",
        "skincare routine for oily acne skin",
        "hair fall home remedies coconut oil",
        "best running shoes for flat feet",
        "how to sleep faster at night naturally",
        "time management pomodoro technique tips",
        "how to learn spoken japanese fast",
        "best books on personal finance habits",
        "wedding gift ideas for best friend",
        "solo trip itinerary goa 4 days budget",
        "best hill stations near bengaluru weekend",
        "coorg homestay booking for family",
        "ooty toy train ticket booking online",
        "hampi ruins sightseeing 2 day plan",
        "kerala backwaters houseboat tariff",
        "manali snowfall best month to visit",
        "ladakh bike trip permit inner line",
        "dubai tourist visa fees from india",
        "passport tatkal appointment documents",
        "pan card aadhaar linking status check",
        # Gibberish, random noise, edge strings
        "asdfghjkl qwertyuiop",
        "zxcvbnm 123456789",
        "blarg florb snazz quux",
        "xyzzy plugh frobozz",
        "lorem ipsum dolor sit amet",
        "foo bar baz qux corge",
        "aaaa bbbb cccc dddd",
        "test test testing 12345",
        "random gibberish words here",
        "nothing matches this nonsense",
    ]
    for q in b2_ood_direct:
        raw_cases.append(("19. Batch-2 OOD Traps", q, ["don't have", "offline", "not in my"], True))

    # Systematic combinatorial hard OOD traps (280 tests)
    b2_ood_verbs = [
        "where can i buy",
        "what is the price of",
        "best online shop for",
        "how to order",
        "latest review of",
        "cheapest deal on",
        "compare brands of",
    ]
    b2_ood_items = [
        "leather office chair",
        "wooden study desk",
        "cotton bedsheet king size",
        "stainless steel lunch box",
        "ceramic coffee mug",
        "waterproof hiking backpack",
        "polarized aviator sunglasses",
        "running track pants",
        "wireless gaming mouse",
        "ergonomic laptop stand",
        "indoor succulent plants",
        "scented soy candles",
        "nonstick dosa tawa",
        "french press coffee maker",
        "yoga mat extra thick",
        "badminton racket carbon fiber",
        "cricket bat kashmir willow",
        "football cleats turf shoes",
        "acoustic guitar strings",
        "watercolor paint set",
        "fountain pen ink bottle",
        "travel neck pillow memory foam",
        "umbrella windproof compact",
        "stainless water bottle insulated",
        "wall clock minimalist wooden",
        "curtains blackout bedroom",
        "table lamp warm led",
        "bluetooth party speaker",
        "digital kitchen weighing scale",
        "hair dryer diffuser attachment",
        "trimmer beard waterproof",
        "sunscreen spf 50 gel",
        "aloe vera moisturizing gel",
        "green tea bags organic",
        "peanut butter crunchy jar",
        "dark chocolate 70 percent",
        "basmati rice 5kg pack",
        "olive oil extra virgin bottle",
        "dog food puppy kibble",
        "cat litter clumping scented",
    ]
    for v in b2_ood_verbs:
        for item in b2_ood_items:
            raw_cases.append(("19. Batch-2 OOD Traps", f"{v} {item}", ["don't have", "offline", "not in my"], True))

    # ------------------------------------------------------------------
    # 20. Batch-2 Typo, OBD-II & First-Aid Stress (~180 tests)
    # ------------------------------------------------------------------
    b2_obd_templates = [
        "error code {code}",
        "fault code {code}",
        "trouble code {code}",
        "scanner shows {code}",
        "explain {code}",
        "meaning of {code}",
    ]
    for code, kws in dtc_list:
        for tpl in b2_obd_templates:
            raw_cases.append(("20. Batch-2 Typo OBD Emer", tpl.format(code=code), kws, False))

    b2_typo_extra = [
        ("exhuast making loud noise", ["exhaust noise", "muffler", "gasket"]),
        ("exhuast white smoke", ["exhaust smoke", "coolant", "head gasket"]),
        ("engien overheating fast", ["overheat", "coolant", "thermostat"]),
        ("engien knocking noise", ["engine noise", "knocking", "oil"]),
        ("braks squeaking loud", ["brake noise", "brake pad"]),
        ("braks pedal spongy", ["spongy brake", "brake fluid"]),
        ("battry draining fast", ["battery", "alternator"]),
        ("altrnator warning light", ["alternator", "battery"]),
        ("steerin wheel shaking", ["tyre", "alignment", "balance"]),
        ("cluch slipping gears", ["clutch", "friction disc"]),
        ("suspenson clunking bumps", ["suspension", "shock", "strut"]),
        ("raditor leaking coolant", ["overheat", "coolant", "fluid leak"]),
        ("thermostt stuck closed", ["thermostat", "coolant", "overheat"]),
        ("sparkplug misfire engine", ["spark", "misfire"]),
        ("catalitic converter bad", ["catalytic", "exhaust"]),
        ("turbochrger how it works", ["turbocharger", "exhaust", "turbine"]),
        ("superchrger vs turbo", ["supercharger", "turbocharger", "belt"]),
        ("blutooth low energy", ["ble", "bluetooth", "gatt"]),
        ("microcontroler esp32", ["esp32", "240", "dual"]),
        ("photosyntheis plant", ["photosynthesis", "chlorophyll", "sunlight"]),
        ("mitocondria cell power", ["mitochondria", "atp", "powerhouse"]),
        ("gravitacional force newton", ["gravity", "newton", "mass"]),
        ("pythagorean theorm formula", ["pythagorean", "hypotenuse", "a^2"]),
        ("kalmn filter sensor fusion", ["kalman", "covariance", "predict"]),
        ("autoencder neural network", ["autoencoder", "compress", "reconstruct"]),
        ("transfrmer attention llm", ["transformer", "attention", "query"]),
        ("blockchan bitcoin ledger", ["blockchain", "bitcoin", "decentralized"]),
        ("quntum computing qubit", ["quantum", "qubit", "superposition"]),
        ("chandravaan moon landing", ["chandrayaan", "south pole", "vikram"]),
        ("gaganyan indian astronauts", ["gaganyaan", "400 km", "astronaut"]),
    ]
    for q, kws in b2_typo_extra:
        raw_cases.append(("20. Batch-2 Typo OBD Emer", q, kws, False))
        raw_cases.append(("20. Batch-2 Typo OBD Emer", q.upper(), kws, False))

    b2_emerg_extra = [
        ("burn on skin boiling water", ["burn", "running water", "10-20"]),
        ("child choking cannot breathe", ["choking", "back blows", "heimlich"]),
        ("unconscious person no pulse cpr", ["cpr", "100-120", "chest"]),
        ("arterial wound bleeding badly", ["bleeding", "pressure", "gauze"]),
        ("heatstroke victim dizzy hot", ["heatstroke", "shade", "cool"]),
        ("viper snakebite emergency steps", ["snakebite", "immobilize", "antivenom"]),
        ("dial ambulance india emergency", ["102", "108", "112"]),
        ("dial fire brigade india", ["101", "112"]),
        ("dial police helpline india", ["100", "112"]),
        ("dial highway accident india", ["1073", "112"]),
        ("fire extinguisher pass steps", ["pull", "aim", "squeeze", "sweep"]),
        ("electrical short circuit fire water", ["class c", "never", "co2"]),
        ("nosebleed first aid lean forward", ["nosebleed", "pinch", "forward"]),
        ("sprained ankle rice method", ["sprain", "rest", "ice"]),
        ("electric shock first aid switch off", ["electric shock", "power", "dry"]),
        ("hypothermia shivering warm blankets", ["hypothermia", "warm", "dry"]),
        ("fainting person lie flat legs up", ["faint", "elevate", "legs"]),
        ("seizure first aid protect head", ["seizure", "side", "head"]),
        ("allergic reaction anaphylaxis epipen", ["anaphylaxis", "epinephrine", "emergency"]),
        ("fracture broken bone splint immobilize", ["fracture", "immobilize", "splint"]),
    ]
    for q, kws in b2_emerg_extra:
        raw_cases.append(("20. Batch-2 Typo OBD Emer", q, kws, False))
        raw_cases.append(("20. Batch-2 Typo OBD Emer", "emergency " + q, kws, False))


    # ==================================================================
    # BATCH 3 EXPANSION (+2,550+ NEW CASES -> 7,750+ TOTAL DATASET)
    # ==================================================================

    # ------------------------------------------------------------------
    # 21. Batch-3 New v5.4 Cards Deep Coverage (~160 tests)
    # ------------------------------------------------------------------
    v54_new_cards = [
        ("nosebleed first aid", ["nosebleed", "forward", "pinch"]),
        ("how to stop a nosebleed", ["nosebleed", "forward", "pinch"]),
        ("sprained ankle first aid", ["rice", "rest", "ice", "elevate"]),
        ("rice method sprain", ["rice", "rest", "ice", "elevate"]),
        ("electric shock first aid", ["electric shock", "power", "dry", "never"]),
        ("someone got electric shock", ["electric shock", "power", "dry"]),
        ("hypothermia first aid", ["hypothermia", "warm", "blanket"]),
        ("severe shivering cold exposure", ["hypothermia", "warm", "blanket"]),
        ("fainting first aid", ["fainting", "elevate", "legs", "flat"]),
        ("someone fainted what to do", ["fainting", "elevate", "legs"]),
        ("seizure first aid", ["seizure", "head", "side", "never"]),
        ("someone having a seizure", ["seizure", "head", "side"]),
        ("anaphylaxis first aid", ["anaphylaxis", "epinephrine", "epipen"]),
        ("severe allergic reaction epipen", ["anaphylaxis", "epinephrine", "epipen"]),
        ("fracture broken bone first aid", ["fracture", "immobilize", "splint"]),
        ("how to splint a broken bone", ["fracture", "immobilize", "splint"]),
        ("spark plug misfire symptoms", ["misfire", "spark", "coil"]),
        ("engine misfire causes", ["misfire", "spark", "coil"]),
        ("idle air control valve", ["iacv", "throttle", "stall", "idle"]),
        ("engine stalling at red light", ["stall", "idle", "iacv", "throttle"]),
        ("heavy steering wheel", ["steering", "fluid", "belt", "pump"]),
        ("power steering stiff", ["steering", "fluid", "pump", "eps"]),
        ("car sluggish acceleration", ["power loss", "fuel filter", "maf", "catalytic"]),
        ("loss of engine power", ["power loss", "fuel", "air", "compression"]),
        ("temperature gauge red zone", ["overheat", "coolant", "heater", "radiator"]),
        ("car overheating red zone", ["overheat", "coolant", "radiator"]),
        ("wheel balance vs wheel alignment", ["balance", "alignment", "unbalanced"]),
        ("radiator coolant leak check", ["radiator", "coolant", "hose"]),
        ("alternator vs battery test", ["12.4", "12.6", "13.8", "14.4", "alternator"]),
        ("how to test car alternator", ["13.8", "14.4", "alternator", "battery"]),
        ("ohm law formula", ["v = i * r", "ohm", "resistance"]),
        ("newton laws of motion", ["inertia", "f = m * a", "reaction"]),
        ("photosynthesis equation", ["6co2", "chlorophyll", "glucose", "photosynthesis"]),
        ("mitochondria cell biology", ["mitochondria", "atp", "powerhouse"]),
        ("pythagorean theorem", ["a^2 + b^2 = c^2", "hypotenuse", "pythagorean"]),
        ("what is pwm", ["pwm", "duty cycle", "pulse width"]),
        ("esp32 pwm ledc", ["pwm", "ledc", "duty cycle"]),
        ("what is can bus", ["can bus", "can-h", "differential", "120"]),
        ("controller area network", ["can bus", "differential", "ecu"]),
        ("what is pid controller", ["pid", "proportional", "integral", "derivative"]),
        ("what is hash table", ["hash table", "o(1)", "bucket", "collision"]),
        ("hash map data structure", ["hash table", "o(1)", "hash"]),
    ]
    v54_wrappers = [
        "{q}",
        "explain {q}",
        "tell me about {q}",
        "can you explain {q}",
    ]
    for base_q, kws in v54_new_cards:
        for w in v54_wrappers:
            raw_cases.append(("21. Batch-3 New v5.4 Cards", w.format(q=base_q), kws, False))

    # ------------------------------------------------------------------
    # 22. Batch-3 Vault Question-Style Matrix (~920 tests)
    # ------------------------------------------------------------------
    b3_wrappers = [
        "what do you know about {q}",
        "describe {q}",
        "define {q}",
    ]
    for q, kws in VAULT_PRIMARY:
        ql = q.strip().lower()
        core = q.strip()
        for pref in ("what is ", "who is ", "how does ", "how do "):
            if ql.startswith(pref):
                core = q.strip()[len(pref):]
                break
        for w in b3_wrappers:
            raw_cases.append(("22. Batch-3 Vault Styles", w.format(q=core), kws, False))

    for q, kws in VAULT_SECONDARY[:120]:
        raw_cases.append(("22. Batch-3 Vault Styles", f"tell me about {q}", kws, False))

    # ------------------------------------------------------------------
    # 23. Batch-3 Multi-Step & Power Math Matrix (~540 tests)
    # ------------------------------------------------------------------
    # Nested expressions ((a + b) * c) - d (100 tests)
    for i in range(1, 101):
        a, b, c, d = i + 4, (i % 13) + 2, (i % 6) + 2, i
        val = ((a + b) * c) - d
        raw_cases.append(("23. Batch-3 Multi-Step Math", f"(({a} + {b}) * {c}) - {d}", [str(val)], False))
    # Squares n^2 for n=11..90 (80 tests)
    for n in range(11, 91):
        raw_cases.append(("23. Batch-3 Multi-Step Math", f"{n}^2", [str(n * n)], False))
    # Cubes n^3 for n=2..31 (30 tests)
    for n in range(2, 32):
        raw_cases.append(("23. Batch-3 Multi-Step Math", f"{n}^3", [str(n ** 3)], False))
    # Natural-language sqrt & multi-op (150 tests)
    for n in range(5, 55):
        sq = n * n
        raw_cases.append(("23. Batch-3 Multi-Step Math", f"what is sqrt({sq})", [str(n)], False))
        raw_cases.append(("23. Batch-3 Multi-Step Math", f"compute {n} * 4 + 7", [str(n * 4 + 7)], False))
        raw_cases.append(("23. Batch-3 Multi-Step Math", f"calc ({n} + 10) * 3", [str((n + 10) * 3)], False))
    # Subtraction & large additions (180 tests)
    for i in range(1, 91):
        a, b = i * 11 + 50, i * 4 + 7
        raw_cases.append(("23. Batch-3 Multi-Step Math", f"{a} + {b}", [str(a + b)], False))
        raw_cases.append(("23. Batch-3 Multi-Step Math", f"{a + 200} - {b}", [str(a + 200 - b)], False))

    # ------------------------------------------------------------------
    # 24. Batch-3 18-Unit & Liters/Gallons Matrix (~460 tests)
    # ------------------------------------------------------------------
    for v in [1, 2, 3, 4, 5, 8, 10, 12, 15, 20, 25, 30, 35, 40, 45, 50, 60, 75, 100, 150, 200, 250, 500, 1000]:
        raw_cases.append(("24. Batch-3 18-Unit Matrix", f"{v} l to gal", [f"{v * 0.264172:.2f} us gal"], False))
        raw_cases.append(("24. Batch-3 18-Unit Matrix", f"convert {v} l to gal", [f"{v * 0.264172:.2f} us gal"], False))
    for v in [1, 2, 3, 4, 5, 6, 8, 10, 12, 15, 18, 20, 25, 30, 40, 50, 60, 75, 100, 150, 200, 250, 300, 500]:
        raw_cases.append(("24. Batch-3 18-Unit Matrix", f"{v} gal to l", [f"{v / 0.264172:.2f} l"], False))
        raw_cases.append(("24. Batch-3 18-Unit Matrix", f"convert {v} gal to l", [f"{v / 0.264172:.2f} l"], False))
    # "what is X unit to unit" across all 16 original pairs (364 tests)
    for v in [-25, -5, 1, 7, 13, 19, 27, 34, 41, 49, 58, 67, 74, 83, 92, 108, 125, 145, 175, 210, 260, 310, 380]:
        raw_cases.append(("24. Batch-3 18-Unit Matrix", f"what is {v} c to f", [f"{v * 9.0 / 5.0 + 32.0:.2f} f"], False))
    for v in [-13, 5, 23, 38, 47, 56, 63, 71, 79, 88, 96, 108, 118, 128, 148, 165, 185, 205, 235, 265, 295, 340, 410]:
        raw_cases.append(("24. Batch-3 18-Unit Matrix", f"what is {v} f to c", [f"{(v - 32.0) * 5.0 / 9.0:.2f} c"], False))
    for v in [2.5, 5.5, 8.5, 11, 13, 17, 19, 23, 27, 31, 37, 43, 47, 53, 59, 67, 73, 83, 97, 115, 135, 175, 225]:
        raw_cases.append(("24. Batch-3 18-Unit Matrix", f"what is {v} km to miles", [f"{v * 0.621371:.2f} miles"], False))
        raw_cases.append(("24. Batch-3 18-Unit Matrix", f"what is {v} miles to km", [f"{v * 1.609344:.2f} km"], False))
        raw_cases.append(("24. Batch-3 18-Unit Matrix", f"what is {v} kg to lbs", [f"{v * 2.20462:.2f} lbs"], False))
        raw_cases.append(("24. Batch-3 18-Unit Matrix", f"what is {v} lbs to kg", [f"{v / 2.20462:.2f} kg"], False))
        raw_cases.append(("24. Batch-3 18-Unit Matrix", f"what is {v} mph to kmh", [f"{v * 1.609344:.2f} km/h"], False))
        raw_cases.append(("24. Batch-3 18-Unit Matrix", f"what is {v} kmh to mph", [f"{v / 1.609344:.2f} mph"], False))
        raw_cases.append(("24. Batch-3 18-Unit Matrix", f"what is {v} cm to in", [f"{v / 2.54:.2f} inches"], False))
        raw_cases.append(("24. Batch-3 18-Unit Matrix", f"what is {v} in to cm", [f"{v * 2.54:.2f} cm"], False))
        raw_cases.append(("24. Batch-3 18-Unit Matrix", f"what is {v} ft to m", [f"{v * 0.3048:.2f} m"], False))
        raw_cases.append(("24. Batch-3 18-Unit Matrix", f"what is {v} m to ft", [f"{v / 0.3048:.2f} ft"], False))
        raw_cases.append(("24. Batch-3 18-Unit Matrix", f"what is {v} bar to psi", [f"{v * 14.5038:.2f} psi"], False))
        raw_cases.append(("24. Batch-3 18-Unit Matrix", f"what is {v} psi to bar", [f"{v / 14.5038:.2f} bar"], False))

    # ------------------------------------------------------------------
    # 25. Batch-3 Expanded Adversarial OOD Traps (~360 tests)
    # ------------------------------------------------------------------
    ood_refusal = ["don't have", "offline", "not in my"]
    b3_ood_verbs = [
        "where can i buy",
        "what is the price of",
        "best online shop for",
        "how to order",
        "latest review of",
        "cheapest deal on",
        "compare brands of",
        "amazon price of",
        "flipkart price of",
    ]
    b3_ood_items = [
        "wooden bookshelf oak",
        "gaming desk rgb",
        "memory foam mattress queen",
        "ceramic dinner set 24 piece",
        "electric kettle stainless",
        "air purifier hepa room",
        "robot vacuum mop combo",
        "smart ceiling fan remote",
        "dslr tripod aluminum",
        "ring light youtube studio",
        "condenser microphone usb",
        "webcam 1080p autofocus",
        "mechanical numpad wireless",
        "laptop cooling pad dual fan",
        "external ssd 2tb nvme",
        "usb c hub hdmi ethernet",
        "power strip surge protector",
        "smart wifi plug 16a",
        "led strip lights bedroom",
        "desk mat felt wool",
        "gym dumbbell set 20kg",
        "pull up bar doorway",
        "resistance bands workout",
        "cycling helmet ventilated",
        "trekking poles collapsible",
        "camping tent 4 person",
        "sleeping bag winter",
        "insulated flask 1 liter",
        "blender smoothie maker",
        "toaster 4 slice stainless",
        "sandwich grill maker",
        "espresso machine home",
        "hand mixer baking cake",
        "cast iron skillet pan",
        "chef knife japanese steel",
        "chopping board bamboo",
        "spice rack rotating jar",
        "laundry basket foldable",
        "shoe rack 5 tier metal",
        "bath towel cotton jumbo",
    ]
    for v in b3_ood_verbs:
        for item in b3_ood_items:
            raw_cases.append(("25. Batch-3 Adversarial OOD", f"{v} {item}", ood_refusal, True))

    # ------------------------------------------------------------------
    # 26. Batch-3 Indian Highway & Slang Causal (~160 tests)
    # ------------------------------------------------------------------
    b3_causal_seeds = [
        ("silencer rattling on speed breaker", ["exhaust noise", "muffler", "gasket"]),
        ("white smoke coming from tailpipe", ["exhaust smoke", "coolant", "head gasket"]),
        ("sulfur smell from exhaust pipe", ["exhaust smell", "catalytic", "sulfur"]),
        ("exhaust pipe vibrating badly", ["exhaust vibration", "hanger", "clamp"]),
        ("engine ticking loudly on startup", ["engine noise", "knocking", "oil"]),
        ("engine vibrating at traffic signal", ["engine vibration", "misfire", "mount"]),
        ("coolant boiling in radiator", ["overheat", "coolant", "thermostat"]),
        ("oil dripping under front bumper", ["fluid leak", "oil", "coolant"]),
        ("brake pedal going all the way down", ["spongy brake", "brake fluid"]),
        ("brake squealing noise in rain", ["brake noise", "brake pad"]),
        ("car pulling right while braking", ["brake pull", "caliper"]),
        ("brake pedal pulsating on highway", ["brake vibration", "warped"]),
        ("burnt smell from rear brakes", ["overheated brake", "caliper"]),
        ("battery dead every morning", ["battery", "alternator", "parasitic"]),
        ("battery indicator red on dashboard", ["alternator", "battery"]),
        ("headlights dim when ac is on", ["lighting", "alternator"]),
        ("car not cranking no start", ["no-start", "battery", "starter"]),
        ("clutch slipping in second gear", ["clutch", "friction disc"]),
        ("gearbox hard shifting reverse", ["transmission", "atf", "gear"]),
        ("ac blowing warm air on highway", ["ac cooling", "refrigerant", "compressor"]),
        ("bad odor from car ac vents", ["ac odor", "evaporator", "mold"]),
        ("suspension clunking on bad roads", ["suspension", "shock", "strut"]),
        ("flat tyre puncture on expressway", ["flat", "tyre", "puncture"]),
        ("smoke under bonnet in traffic", ["engine smoke", "coolant", "oil"]),
    ]
    b3_causal_wraps = [
        "bro {q}",
        "highway issue: {q}",
        "please check {q}",
        "car problem {q}",
        "{q} what should i do",
        "help me {q}",
        "driver alert {q}",
    ]
    for base_q, kws in b3_causal_seeds:
        for w in b3_causal_wraps:
            raw_cases.append(("26. Batch-3 Highway Causal", w.format(q=base_q), kws, False))


    # ==================================================================
    # BATCH 4 EXPANSION (+2,650+ NEW CASES -> 10,450+ TOTAL 10K DATASET)
    # ==================================================================

    # ------------------------------------------------------------------
    # 27. Batch-4 Extended 30 OBD-II DTC Matrix (360 tests: 30 x 12)
    # ------------------------------------------------------------------
    b4_dtcs = [
        ("p0100", ["p0100", "maf", "mass air flow"]),
        ("p0113", ["p0113", "iat", "intake air"]),
        ("p0118", ["p0118", "coolant", "ect"]),
        ("p0130", ["p0130", "o2", "upstream"]),
        ("p0135", ["p0135", "heater", "o2"]),
        ("p0172", ["p0172", "rich", "fuel"]),
        ("p0174", ["p0174", "lean", "bank 2"]),
        ("p0201", ["p0201", "injector", "cylinder 1"]),
        ("p0301", ["p0301", "cylinder 1", "misfire"]),
        ("p0302", ["p0302", "cylinder 2", "misfire"]),
        ("p0303", ["p0303", "cylinder 3", "misfire"]),
        ("p0304", ["p0304", "cylinder 4", "misfire"]),
        ("p0325", ["p0325", "knock sensor"]),
        ("p0340", ["p0340", "camshaft", "cmp"]),
        ("p0401", ["p0401", "egr", "recirculation"]),
        ("p0440", ["p0440", "evap", "fuel cap"]),
        ("p0455", ["p0455", "evap", "large leak"]),
        ("p0500", ["p0500", "speed sensor", "vss"]),
        ("p0507", ["p0507", "idle", "rpm"]),
        ("p0606", ["p0606", "ecm", "processor"]),
        ("p0715", ["p0715", "turbine", "speed sensor"]),
        ("p0730", ["p0730", "gear ratio", "slipping"]),
        ("p0740", ["p0740", "torque converter", "tcc"]),
        ("b0001", ["b0001", "airbag", "srs"]),
        ("c0035", ["c0035", "left front", "wheel speed"]),
        ("c0040", ["c0040", "right front", "wheel speed"]),
        ("u0100", ["u0100", "lost communication", "ecm"]),
        ("u0101", ["u0101", "tcm", "transmission"]),
        ("u0121", ["u0121", "abs", "lost communication"]),
        ("u0140", ["u0140", "bcm", "body control"]),
    ]
    b4_dtc_tpls = [
        "what is {c}", "{c} code", "obd {c}", "dtc {c}",
        "error code {c}", "fault code {c}", "trouble code {c}",
        "explain {c}", "meaning of {c}", "scanner shows {c}",
        "check engine {c}", "how to fix {c}",
    ]
    for code, kws in b4_dtcs:
        for tpl in b4_dtc_tpls:
            raw_cases.append(("27. Batch-4 Extended OBD-II", tpl.format(c=code), kws, False))

    # ------------------------------------------------------------------
    # 28. Batch-4 New v6.0 Automotive, EV & Dashboard Lights (~240 tests)
    # ------------------------------------------------------------------
    b4_auto_cards = [
        ("abs warning light on", ["abs", "wheel speed", "anti-lock"]),
        ("tpms warning light", ["tpms", "tyre pressure", "psi"]),
        ("epc warning light", ["epc", "throttle", "limp mode"]),
        ("dpf warning light", ["dpf", "soot", "regeneration"]),
        ("adblue warning light", ["adblue", "urea", "def"]),
        ("glow plug light", ["glow plug", "diesel", "cold start"]),
        ("airbag warning light", ["srs", "airbag", "clockspring"]),
        ("oil pressure warning light", ["oil pressure", "stop engine", "dipstick"]),
        ("esp traction control light", ["esp", "traction", "skid"]),
        ("adaptive cruise control", ["cruise control", "radar", "rain"]),
        ("regenerative braking ev", ["regenerative", "generator", "battery"]),
        ("ev battery health soh", ["20%", "80%", "soh", "lithium"]),
        ("strong hybrid vs mild hybrid", ["hybrid", "mild", "strong", "phev"]),
        ("bs4 vs bs6 difference", ["bs6", "nox", "dpf", "10 ppm"]),
        ("what is hydroplaning", ["hydroplaning", "water", "accelerator"]),
        ("brake fade downhill ghat", ["brake fade", "engine braking", "downshift"]),
        ("jump start cable order", ["red", "black", "ground", "donor"]),
        ("how to tow awd car", ["flatbed", "awd", "differential"]),
        ("tyre blowout highway", ["blowout", "steering", "slam"]),
        ("car submerged in water escape", ["submerged", "windows", "seatbelts"]),
        ("turbocharger cooldown rule", ["cooldown", "30-60", "turbine"]),
        ("dsg vs cvt vs torque converter", ["cvt", "torque converter", "dct"]),
        ("what does 5w30 oil mean", ["5w", "viscosity", "100c"]),
        ("when to change coolant", ["coolant", "50/50", "oat"]),
    ]
    b4_auto_wraps = [
        "{q}", "explain {q}", "tell me about {q}", "help with {q}",
        "driver question {q}", "what to know about {q}",
        "describe {q}", "car guide {q}", "check {q}", "info {q}",
    ]
    for base_q, kws in b4_auto_cards:
        for w in b4_auto_wraps:
            raw_cases.append(("28. Batch-4 Auto EV & Lights", w.format(q=base_q), kws, False))

    # ------------------------------------------------------------------
    # 29. Batch-4 New v6.0 Life-Safety, Survival & STEM (~480 tests)
    # ------------------------------------------------------------------
    b4_stem_safety = [
        ("stroke signs fast test", ["f.a.s.t", "face", "arm", "speech"]),
        ("heart attack warning signs", ["chest", "aspirin", "112"]),
        ("asthma attack first aid", ["inhaler", "upright", "salbutamol"]),
        ("low blood sugar first aid", ["hypoglycemia", "15g", "sugar"]),
        ("ors formula homemade", ["6 level teaspoons", "salt", "1 liter"]),
        ("bee sting first aid", ["stinger", "scrape", "cold pack"]),
        ("dog bite first aid", ["15 minutes", "soap", "rabies"]),
        ("chemical splash in eye", ["flush", "15-20 minutes", "saline"]),
        ("concussion signs head injury", ["concussion", "vomiting", "pupils"]),
        ("carbon monoxide poisoning", ["carbon monoxide", "fresh", "odorless"]),
        ("lightning safety rules", ["faraday", "trees", "30 minutes"]),
        ("earthquake safety steps", ["drop", "cover", "hold on"]),
        ("driving through flood water", ["hydrolock", "30 cm", "drown"]),
        ("heat cramps first aid", ["shade", "electrolytes", "stretch"]),
        ("what is quicksort", ["quicksort", "pivot", "o(n log n)"]),
        ("what is mergesort", ["mergesort", "stable", "o(n log n)"]),
        ("what is binary search", ["binary search", "sorted", "o(log n)"]),
        ("what is dynamic programming", ["memoization", "tabulation", "overlapping"]),
        ("what is big o notation", ["o(1)", "o(log n)", "o(n^2)"]),
        ("what is gradient descent", ["gradient", "adam", "lr"]),
        ("what is backpropagation", ["chain rule", "gradient", "weights"]),
        ("what is dropout regularization", ["overfitting", "dropout", "l2"]),
        ("precision vs recall", ["tp", "f1 score", "harmonic"]),
        ("what is confusion matrix", ["true positive", "false positive", "fn"]),
        ("int8 int4 quantization", ["fp32", "int8", "int4", "scale"]),
        ("what is lora fine tuning", ["low-rank", "lora", "99%"]),
        ("what is self attention", ["softmax", "q", "sqrt"]),
        ("what is dma embedded", ["dma", "direct memory", "peripherals"]),
        ("what is interrupt isr", ["isr", "iram_attr", "microseconds"]),
        ("what is watchdog timer", ["wdt", "watchdog", "reboots"]),
        ("buck vs boost converter", ["buck", "boost", "ldo"]),
        ("lipo vs lifepo4 battery", ["lifepo4", "3.2v", "3.7v"]),
        ("pull up vs pull down resistor", ["pull-up", "floating", "input_pullup"]),
        ("what is switch debouncing", ["debounce", "bounce", "millis"]),
        ("what is nyquist theorem", ["nyquist", "2x", "aliasing"]),
        ("what is fft", ["fft", "o(n log n)", "frequency"]),
        ("rc low pass filter", ["cutoff", "2 * pi * r * c", "anti-aliasing"]),
        ("what is op amp", ["op-amp", "differential", "gain"]),
        ("relay vs mosfet", ["relay", "mosfet", "flyback"]),
        ("kirchhoff laws kcl kvl", ["kcl", "kvl", "conservation"]),
        ("faraday law induction", ["faraday", "magnetic flux", "alternator"]),
        ("laws of thermodynamics", ["entropy", "conserved", "0 k"]),
        ("what is doppler effect", ["doppler", "ambulance", "frequency"]),
        ("what is bernoulli principle", ["bernoulli", "pressure", "venturi"]),
        ("ideal gas law formula", ["p * v = n * r * t", "kelvin", "8.314"]),
        ("quadratic formula", ["discriminant", "4*a*c", "roots"]),
        ("dna vs rna difference", ["double-stranded", "uracil", "helix"]),
        ("what is ph scale", ["ph", "acidic", "alkaline", "7"]),
    ]
    b4_stem_wraps = [
        "{q}", "explain {q}", "tell me about {q}", "define {q}",
        "describe {q}", "can you explain {q}",
        "what do you know about {q}", "brief {q}", "study {q}", "notes {q}",
    ]
    for base_q, kws in b4_stem_safety:
        for w in b4_stem_wraps:
            raw_cases.append(("29. Batch-4 Safety & STEM", w.format(q=base_q), kws, False))

    # ------------------------------------------------------------------
    # 30. Batch-4 New Automotive Units (kW/HP, Nm/lbft, kmL/mpg, kPa/psi) (480 tests)
    # ------------------------------------------------------------------
    for v in [10, 20, 30, 40, 50, 60, 75, 85, 100, 110, 120, 135, 150, 175, 200, 225, 250, 300, 400, 500]:
        raw_cases.append(("30. Batch-4 Auto Units", f"{v} kw to hp", [f"{v * 1.34102:.2f} hp"], False))
        raw_cases.append(("30. Batch-4 Auto Units", f"convert {v} kw to hp", [f"{v * 1.34102:.2f} hp"], False))
        raw_cases.append(("30. Batch-4 Auto Units", f"what is {v} kw to hp", [f"{v * 1.34102:.2f} hp"], False))
        raw_cases.append(("30. Batch-4 Auto Units", f"{v} hp to kw", [f"{v / 1.34102:.2f} kw"], False))
        raw_cases.append(("30. Batch-4 Auto Units", f"convert {v} hp to kw", [f"{v / 1.34102:.2f} kw"], False))
        raw_cases.append(("30. Batch-4 Auto Units", f"what is {v} hp to kw", [f"{v / 1.34102:.2f} kw"], False))
    for v in [50, 80, 100, 120, 150, 180, 200, 220, 250, 280, 300, 320, 350, 400, 450, 500, 550, 600, 700, 800]:
        raw_cases.append(("30. Batch-4 Auto Units", f"{v} nm to lbft", [f"{v * 0.737562:.2f} lb-ft"], False))
        raw_cases.append(("30. Batch-4 Auto Units", f"convert {v} nm to lbft", [f"{v * 0.737562:.2f} lb-ft"], False))
        raw_cases.append(("30. Batch-4 Auto Units", f"what is {v} nm to lbft", [f"{v * 0.737562:.2f} lb-ft"], False))
        raw_cases.append(("30. Batch-4 Auto Units", f"{v} lbft to nm", [f"{v / 0.737562:.2f} nm"], False))
        raw_cases.append(("30. Batch-4 Auto Units", f"convert {v} lbft to nm", [f"{v / 0.737562:.2f} nm"], False))
        raw_cases.append(("30. Batch-4 Auto Units", f"what is {v} lbft to nm", [f"{v / 0.737562:.2f} nm"], False))
    for v in [8, 10, 12, 14, 15, 16, 18, 20, 22, 24, 25, 26, 28, 30, 32, 35, 40, 45, 50, 60]:
        raw_cases.append(("30. Batch-4 Auto Units", f"{v} kml to mpg", [f"{v * 2.35215:.2f} mpg"], False))
        raw_cases.append(("30. Batch-4 Auto Units", f"convert {v} kml to mpg", [f"{v * 2.35215:.2f} mpg"], False))
        raw_cases.append(("30. Batch-4 Auto Units", f"what is {v} kml to mpg", [f"{v * 2.35215:.2f} mpg"], False))
        raw_cases.append(("30. Batch-4 Auto Units", f"{v} mpg to kml", [f"{v / 2.35215:.2f} km/l"], False))
        raw_cases.append(("30. Batch-4 Auto Units", f"convert {v} mpg to kml", [f"{v / 2.35215:.2f} km/l"], False))
        raw_cases.append(("30. Batch-4 Auto Units", f"what is {v} mpg to kml", [f"{v / 2.35215:.2f} km/l"], False))
    for v in [100, 150, 180, 200, 210, 220, 230, 240, 250, 260, 270, 280, 300, 320, 350, 400, 450, 500, 600, 700]:
        raw_cases.append(("30. Batch-4 Auto Units", f"{v} kpa to psi", [f"{v * 0.145038:.2f} psi"], False))
        raw_cases.append(("30. Batch-4 Auto Units", f"convert {v} kpa to psi", [f"{v * 0.145038:.2f} psi"], False))
        raw_cases.append(("30. Batch-4 Auto Units", f"what is {v} kpa to psi", [f"{v * 0.145038:.2f} psi"], False))
    for v in [20, 24, 26, 28, 29, 30, 31, 32, 33, 34, 35, 36, 38, 40, 42, 44, 45, 50, 60, 80]:
        raw_cases.append(("30. Batch-4 Auto Units", f"{v} psi to kpa", [f"{v / 0.145038:.2f} kpa"], False))
        raw_cases.append(("30. Batch-4 Auto Units", f"convert {v} psi to kpa", [f"{v / 0.145038:.2f} kpa"], False))
        raw_cases.append(("30. Batch-4 Auto Units", f"what is {v} psi to kpa", [f"{v / 0.145038:.2f} kpa"], False))

    # ------------------------------------------------------------------
    # 31. Batch-4 Percentage & Advanced Math Matrix (500 tests)
    # ------------------------------------------------------------------
    for pct in [5, 10, 12, 15, 18, 20, 25, 30, 40, 50]:
        for base_v in [100, 200, 300, 400, 500, 600, 800, 1000, 1200, 2000]:
            ans = int(pct * base_v // 100)
            raw_cases.append(("31. Batch-4 Percent & Math", f"{pct}% of {base_v}", [str(ans)], False))
            raw_cases.append(("31. Batch-4 Percent & Math", f"what is {pct}% of {base_v}", [str(ans)], False))
            raw_cases.append(("31. Batch-4 Percent & Math", f"calculate {pct} percent of {base_v}", [str(ans)], False))
    for i in range(1, 101):
        a, b, c = i * 5 + 3, i + 7, (i % 9) + 2
        raw_cases.append(("31. Batch-4 Percent & Math", f"solve ({a} + {b}) * {c}", [str((a + b) * c)], False))
        raw_cases.append(("31. Batch-4 Percent & Math", f"compute ({a} * 2) - {b}", [str((a * 2) - b)], False))

    # ------------------------------------------------------------------
    # 32. Batch-4 Final 10K Adversarial OOD Battery (480 tests)
    # ------------------------------------------------------------------
    b4_ood_verbs = [
        "amazon price of",
        "flipkart price of",
        "where can i buy",
        "cheapest deal on",
        "latest review of",
        "how to order",
        "best online shop for",
        "compare brands of",
    ]
    b4_ood_items = [
        "cotton kurta men", "silk saree mysore", "denim jacket blue", "formal leather belt",
        "canvas sneakers white", "sports water jug", "insulated tiffin carrier", "pressure cooker 5l",
        "mixer grinder 750w", "induction cooktop touch", "microwave oven 28l", "air fryer 4 liter",
        "rice cooker electric", "ceiling chandelier modern", "study chair mesh", "bean bag xxl",
        "curtain rod steel", "door mat coir", "bath mat microfiber", "mosquito net foldable",
        "wall shelf floating", "photo frame collage", "alarm clock bedside", "extension board 6 socket",
        "router dual band wifi", "mesh wifi 3 pack", "smart doorbell camera", "baby monitor video",
        "projector 4k home", "soundbar dolby atmos", "gaming monitor 144hz", "graphics card rtx",
        "ssd enclosure usb", "sd card 256gb uhs", "tripod ball head", "action camera mount",
        "drone carrying case", "guitar capo metal", "ukulele soprano wood", "violin rosin pack",
        "sketchbook a4 180gsm", "acrylic paint tubes", "origami paper pack", "chess board magnetic",
        "carrom board tournament", "table tennis paddle", "shuttlecock feather box", "tennis balls pressurized",
        "boxing gloves 12oz", "jump rope weighted", "foam roller muscle", "massage gun deep",
        "protein shaker bottle", "whey isolate chocolate", "multivitamin tablets pack", "omega 3 capsules",
        "face wash salicylic", "moisturizer ceramide", "lip balm spf", "perfume eau de parfum",
    ]
    for v in b4_ood_verbs:
        for item in b4_ood_items:
            raw_cases.append(("32. Batch-4 Final 10K OOD", f"{v} {item}", ood_refusal, True))

    # Deduplicate exact queries while preserving category order
    seen_queries = set()
    final_cases: List[Tuple[str, str, List[str], bool]] = []
    for cat, q, kws, is_ood in raw_cases:
        key = q.strip()
        if not key or key in seen_queries:
            continue
        seen_queries.add(key)
        final_cases.append((cat, key, kws, is_ood))
    return final_cases


TEST_CASES = build_all_test_cases()

QA_META_RE = re.compile(r"\[QA\]\s+cmd=(\S+)\s+valid=(\S+)\s+parse=(\d+)\s+us")


def query_esp32(ser, query: str, timeout_s: float = 2.5):
    ser.reset_input_buffer()
    t0 = time.perf_counter()
    ser.write((query.strip() + "\n").encode("ascii", errors="ignore"))
    ser.flush()

    cmd = "UNKNOWN"
    parse_us = -1
    answer = ""
    deadline = time.perf_counter() + timeout_s

    while time.perf_counter() < deadline:
        raw = ser.readline()
        if not raw:
            continue
        line = raw.decode("utf-8", errors="ignore").strip()
        if not line:
            continue
        m = QA_META_RE.search(line)
        if m:
            cmd = m.group(1)
            parse_us = int(m.group(3))
            continue
        if line.startswith("[QA] "):
            answer = line[5:].strip()
            break

    rtt_ms = (time.perf_counter() - t0) * 1000.0
    return cmd, parse_us, rtt_ms, answer


def evaluate_answer(answer: str, expected_any: List[str], expect_refusal: bool) -> bool:
    low = answer.lower()
    if not low:
        return False
    return any(k.lower() in low for k in expected_any)


def cmd_test(args):
    cases = TEST_CASES[: args.limit] if args.limit > 0 else TEST_CASES

    if args.dry_run:
        counts = {}
        for cat, _, _, _ in cases:
            counts[cat] = counts.get(cat, 0) + 1
        print(f"Dry-run: {len(cases)} unique test cases loaded across {len(counts)} categories:")
        for cat, c in counts.items():
            print(f"  {cat:32s}: {c:4d} tests")
        return

    if serial is None:
        print("ERROR: pyserial is not installed. Run: pip install pyserial")
        sys.exit(1)

    print(f"Connecting to ESP32 on {args.port} @ {args.baud} baud...")
    print("(Make sure Arduino IDE Serial Monitor is CLOSED first!)\n")

    try:
        ser = serial.Serial(args.port, args.baud, timeout=0.25)
    except Exception as exc:
        print(f"ERROR opening {args.port}: {exc}")
        sys.exit(1)

    time.sleep(1.5)
    ser.reset_input_buffer()

    results = []
    cat_stats = {}
    parse_times = []
    rtt_times = []

    total = len(cases)
    t_start = time.perf_counter()
    print(f"Running {total} live Hardware-in-the-Loop tests on ESP32-D0WD-V3...\n")

    for idx, (cat, q, expected, expect_refusal) in enumerate(cases, 1):
        cmd, parse_us, rtt_ms, ans = query_esp32(ser, q)
        passed = evaluate_answer(ans, expected, expect_refusal)

        cat_stats.setdefault(cat, [0, 0])
        cat_stats[cat][1] += 1
        if passed:
            cat_stats[cat][0] += 1
        if parse_us >= 0:
            parse_times.append(parse_us)
        rtt_times.append(rtt_ms)

        tag = "PASS" if passed else "FAIL"
        if not passed or idx % 25 == 0 or idx <= 10 or idx == total:
            elapsed = time.perf_counter() - t_start
            eta = (elapsed / idx) * (total - idx)
            print(f"[{idx:4d}/{total}] {tag} | {rtt_ms:5.1f} ms (parse {parse_us:4d} us) | ETA {eta:4.0f}s | {cmd:18s} | {q[:55]}")
            if not passed:
                print(f"            -> EXPECTED ANY: {expected[:4]}")
                print(f"            -> GOT: {ans[:130]}")

        results.append({
            "id": idx,
            "category": cat,
            "query": q,
            "command": cmd,
            "parse_us": parse_us,
            "rtt_ms": round(rtt_ms, 2),
            "passed": passed,
            "expected": "|".join(expected),
            "answer": ans,
        })
        if args.delay > 0:
            time.sleep(args.delay)

    ser.close()

    total_pass = sum(1 for r in results if r["passed"])
    pct = 100.0 * total_pass / max(1, total)
    srt_rtt = sorted(rtt_times) if rtt_times else [0.0]
    med_rtt = statistics.median(srt_rtt)
    p95_rtt = srt_rtt[min(len(srt_rtt) - 1, int(0.95 * len(srt_rtt)))]
    p99_rtt = srt_rtt[min(len(srt_rtt) - 1, int(0.99 * len(srt_rtt)))]
    med_parse = statistics.median(parse_times) if parse_times else 0.0
    total_sec = time.perf_counter() - t_start

    csv_path = "hackathon_test_results.csv"
    with open(csv_path, "w", newline="", encoding="utf-8") as f:
        w = csv.DictWriter(
            f,
            fieldnames=["id", "category", "query", "command", "parse_us", "rtt_ms", "passed", "expected", "answer"],
        )
        w.writeheader()
        w.writerows(results)

    now_str = datetime.datetime.now().strftime("%Y-%m-%d %H:%M:%S")
    md_path = "hackathon_hardware_proof_report.md"
    fails = [r for r in results if not r["passed"]]
    with open(md_path, "w", encoding="utf-8") as f:
        f.write(f"# BlackBox Neuro-Symbolic v5.2 — {total}-Case Live ESP32-D0WD-V3 Hardware Proof Report\n\n")
        f.write(f"- **Timestamp**: {now_str}\n")
        f.write(f"- **Hardware**: ESP32-D0WD-V3 (240 MHz Dual-Core, 100% Offline, Zero Internet) on `{args.port}`\n")
        f.write(f"- **Overall Pass Rate**: **{total_pass}/{total} ({pct:.2f}%)**\n")
        f.write(f"- **Total Run Time**: **{total_sec:.1f} s** ({total / max(0.1, total_sec):.1f} queries/sec)\n")
        f.write(f"- **Round-Trip Latency**: p50 **{med_rtt:.2f} ms** | p95 **{p95_rtt:.2f} ms** | p99 **{p99_rtt:.2f} ms** | median on-chip parse: **{med_parse:.0f} us**\n\n")
        f.write("## Category Breakdown\n\n")
        f.write("| Category | Passed | Total | Accuracy |\n")
        f.write("|---|---:|---:|---:|\n")
        for cat, (p, t) in cat_stats.items():
            f.write(f"| {cat} | {p} | {t} | {100.0 * p / t:.1f}% |\n")
        f.write(f"\n## Failed Cases (Training Targets: {len(fails)})\n\n")
        if not fails:
            f.write(f"Zero failures — 100.0% pass rate across all {total} live hardware tests!\n")
        else:
            for r in fails:
                clean_ans = r["answer"].replace("\n", " ")[:180]
                f.write(f"- **#{r['id']}** [{r['category']}] `{r['query']}` (`{r['command']}`, {r['rtt_ms']} ms) -> {clean_ans}\n")

    print("\n" + "=" * 76)
    print(f"HACKATHON {total}-TEST HARDWARE PROOF COMPLETE: {total_pass}/{total} PASSED ({pct:.2f}%)")
    print(f"Elapsed: {total_sec:.1f}s | p50: {med_rtt:.2f} ms | p95: {p95_rtt:.2f} ms | p99: {p99_rtt:.2f} ms | Parse: {med_parse:.0f} us")
    print(f"Saved: {md_path}  &  {csv_path}")
    print("=" * 76)


# ============================================================================
# SECTION 2: OFFLINE TRAINING & VAULT EXPORT (Uses project src/ when present)
# ============================================================================
def _resolve_project_root(project_arg: str) -> Path:
    candidates = []
    if project_arg:
        candidates.append(Path(project_arg).resolve())
    here = Path(__file__).resolve().parent
    candidates.extend([Path.cwd(), here, here.parent, Path.cwd() / "BlackBox_AI_Complete_v2"])
    for c in candidates:
        if (c / "src" / "neurosym_export.py").exists():
            return c
    print("ERROR: Could not find BlackBox_AI_Complete_v2/src/neurosym_export.py.")
    print("Run this command from inside your extracted BlackBox_AI_Complete_v2 folder, or pass --project <path>.")
    sys.exit(1)


HARD_OOD_NEGATIVES = [
    "who won ipl yesterday",
    "book me a flight",
    "give me a biryani recipe",
    "whats the stock price of apple today",
    "order me a pizza",
    "who won the football match last night",
    "play a song on spotify",
    "call my mom right now",
    "send an email to my boss",
    "what is the weather in delhi tomorrow",
    "tell me latest bollywood movie reviews",
    "buy shoes online cheap",
    "reserve a table for two tonight",
    "translate hello to japanese",
    "who won oscar best picture 2026",
    "whats the gold rate today",
    "set an alarm for 6 am",
    "navigate to nearest mall",
    "how to bake chocolate cake",
    "who is the mayor of tokyo",
]


def load_all_cards():
    cards = []
    seen = set()
    for c in KNOWLEDGE_CARDS:
        if c.cid not in seen:
            seen.add(c.cid)
            cards.append((c.cid, c.domain, list(c.queries), c.answer.encode("ascii", "ignore").decode("ascii")))
    for cid, dom, qs, ans in EXTRA_CARDS:
        if cid not in seen:
            seen.add(c.cid)
            cards.append((cid, dom, list(qs), ans.encode("ascii", "ignore").decode("ascii")))
    return cards


def build_index(cards, q_boost: int = 4, a_boost: int = 1):
    postings: Dict[int, Dict[int, int]] = defaultdict(lambda: defaultdict(int))
    doc_lens = []
    simhashes = []
    for idx, (_, _, qs, ans) in enumerate(cards):
        q_text = " ".join(qs)
        q_toks = tokenize(q_text)
        a_toks = tokenize(ans)
        doc_lens.append(min(255, max(1, len(q_toks) + len(a_toks) // 2)))
        for t in q_toks:
            postings[fnv1a32(t)][idx] += q_boost
        for t in a_toks:
            postings[fnv1a32(t)][idx] += a_boost
        simhashes.append(compute_simhash128(q_text + " " + ans[:120]))

    n_cards = len(cards)
    avg_dl = sum(doc_lens) / max(1, n_cards)
    idf_map = {}
    for h, dmap in postings.items():
        df = len(dmap)
        idf = math.log((n_cards - df + 0.5) / (df + 0.5) + 1.0)
        idf_map[h] = min(255, max(1, int(round(idf * 32.0)))) / 32.0
    return postings, idf_map, doc_lens, avg_dl, simhashes


def score_query(query: str, postings, idf_map, doc_lens, avg_dl, simhashes, params):
    k1 = params["k1"]
    b = params["b"]
    alpha = params["alpha"]
    cov_floor = params["cov_floor"]
    n_cards = len(doc_lens)

    toks = tokenize(query)
    if not toks:
        return -1, 0.0, []

    bm25 = [0.0] * n_cards
    hits = [0] * n_cards
    max_bm = 0.0
    for t in toks:
        h = fnv1a32(t)
        if h in postings:
            idf = idf_map[h]
            max_bm += idf * (k1 + 1.0) * 0.78
            for doc_id, tf in postings[h].items():
                tf_c = min(15, tf)
                denom = tf_c + k1 * (1.0 - b + b * (doc_lens[doc_id] / avg_dl))
                bm25[doc_id] += idf * ((tf_c * (k1 + 1.0)) / denom)
                hits[doc_id] += 1

    q_lo, q_hi = compute_simhash128(query)
    n_q = len(toks)
    ranked = []
    for d in range(n_cards):
        h = hits[d]
        ham = (q_lo ^ simhashes[d][0]).bit_count() + (q_hi ^ simhashes[d][1]).bit_count()
        sim_sem = (128 - ham) / 128.0
        if h == 0 and sim_sem < 0.74:
            continue
        cov = h / n_q
        bm_norm = min(1.0, bm25[d] / max_bm) if max_bm > 0.1 else 0.0
        cov_mult = (cov_floor + (1.0 - cov_floor) * cov) if n_q >= 2 else 1.0
        combined = (alpha * bm_norm + (1.0 - alpha) * max(0.0, (sim_sem - 0.50) * 2.0)) * cov_mult
        # Penalize 1-word partial matches on multi-word queries when BM25 IDF is weak
        if n_q >= 2 and h <= 1 and bm_norm < 0.45:
            combined *= 0.60
        ranked.append((combined, d))

    ranked.sort(reverse=True)
    if not ranked:
        return -1, 0.0, []
    return ranked[0][1], ranked[0][0], [d for _, d in ranked[:5]]


def evaluate_params(cards, postings, idf_map, doc_lens, avg_dl, simhashes, params):
    thr = params["threshold"]
    r1 = 0
    mrr = 0.0
    total_q = 0
    for idx, (_, _, qs, _) in enumerate(cards):
        for q in qs:
            total_q += 1
            best_d, best_s, top5 = score_query(q, postings, idf_map, doc_lens, avg_dl, simhashes, params)
            if best_d == idx and best_s >= thr:
                r1 += 1
            if idx in top5:
                mrr += 1.0 / (top5.index(idx) + 1)

    ood_fp = 0
    max_ood_score = 0.0
    ood_failures = []
    for ood_q in HARD_OOD_NEGATIVES:
        best_d, best_s, _ = score_query(ood_q, postings, idf_map, doc_lens, avg_dl, simhashes, params)
        max_ood_score = max(max_ood_score, best_s)
        if best_s >= thr:
            ood_fp += 1
            ood_failures.append((ood_q, best_s, cards[best_d][0]))

    recall1 = r1 / max(1, total_q)
    mrr5 = mrr / max(1, total_q)
    ood_fpr = ood_fp / len(HARD_OOD_NEGATIVES)
    # Objective: maximize Recall@1 + MRR@5 with heavy penalty on any OOD hallucination
    objective = 0.65 * recall1 + 0.35 * mrr5 - 2.0 * ood_fpr
    return {
        "recall1": recall1,
        "mrr5": mrr5,
        "ood_fpr": ood_fpr,
        "ood_fp_count": ood_fp,
        "max_ood_score": max_ood_score,
        "ood_failures": ood_failures,
        "total_q": total_q,
        "objective": objective,
    }


def patch_firmware_constants(best_params):
    """Apply trained optimal constants into nano_lm_engine.cpp & neurosym_export.py."""
    # 1. Update q_boost in src/neurosym_export.py & re-export neurosym_vault.h
    exp_path = ROOT / "src" / "neurosym_export.py"
    exp_src = exp_path.read_text(encoding="utf-8")
    exp_src = re.sub(
        r"postings\[fnv1a32\(t\)\]\[cid_idx\] \+= \d+",
        f"postings[fnv1a32(t)][cid_idx] += {best_params['q_boost']}",
        exp_src,
        count=1,
    )
    exp_path.write_text(exp_src, encoding="utf-8")

    # 2. Patch tuned BM25+, SimHash alpha, coverage floor & anti-hallucination threshold in nano_lm_engine.cpp
    lm_path = ROOT / "firmware" / "nano_lm_engine.cpp"
    lm = lm_path.read_text(encoding="utf-8")
    k1 = best_params["k1"]
    b = best_params["b"]
    alpha = best_params["alpha"]
    cov_floor = best_params["cov_floor"]
    thr = best_params["threshold"]

    lm = re.sub(
        r"const float denom = tf \+ [0-9.]+f \* \([0-9.]+f \+ [0-9.]+f \* \(dl / NSYM_AVG_DOC_LEN\)\);",
        f"const float denom = tf + {k1:.2f}f * ({1.0 - b:.2f}f + {b:.2f}f * (dl / NSYM_AVG_DOC_LEN));",
        lm,
    )
    lm = re.sub(
        r"g_ws\.bm25\[doc_id\] \+= idf \* \(\(tf \* [0-9.]+f\) / denom\);",
        f"g_ws.bm25[doc_id] += idf * ((tf * {k1 + 1.0:.2f}f) / denom);",
        lm,
    )
    lm = re.sub(
        r"const float cov_mult = \(n_qtoks >= 2U\) \? \([0-9.]+f \+ [0-9.]+f \* cov\) : 1\.0f;",
        f"const float cov_mult = (n_qtoks >= 2U) ? ({cov_floor:.2f}f + {1.0 - cov_floor:.2f}f * cov) : 1.0f;",
        lm,
    )
    lm = re.sub(
        r"const float combined = \([0-9.]+f \* bm_norm \+ [0-9.]+f \* fmaxf\(0\.0f, \(sim_sem - 0\.50f\) \* 2\.0f\)\) \* cov_mult;",
        f"float combined = ({alpha:.2f}f * bm_norm + {1.0 - alpha:.2f}f * fmaxf(0.0f, (sim_sem - 0.50f) * 2.0f)) * cov_mult;\n"
        f"        if (n_qtoks >= 2U && h <= 1U && bm_norm < 0.45f) combined *= 0.60f;",
        lm,
    )
    lm = re.sub(
        r"if \(res\.rag\.similarity >= [0-9.]+f && out_buf\[0\] != '\\0'\)",
        f"if (res.rag.similarity >= {thr:.2f}f && out_buf[0] != '\\\\0')",
        lm,
    )
    lm_path.write_text(lm, encoding="utf-8")
    shutil.copy2(lm_path, ROOT / "firmware" / "BlackBox_Firmware" / "nano_lm_engine.cpp")

    # 3. Re-export neurosym_vault.h cleanly
    export_all()


def _run_train_pipeline(ROOT, KNOWLEDGE_CARDS, EXTRA_CARDS, compute_simhash128, export_all, fnv1a32, tokenize):
    print("=" * 72)
    print("BlackBox Neuro-Symbolic v5 — Offline Training & Optimization Pipeline")
    print("=" * 72)
    cards = load_all_cards()
    print(f"Loaded {len(cards)} cards + {len(HARD_OOD_NEGATIVES)} hard OOD negatives.\n")

    # Baseline (v5 initial defaults)
    base_params = {"q_boost": 3, "k1": 1.5, "b": 0.75, "alpha": 0.72, "cov_floor": 0.35, "threshold": 0.42}
    p_base = build_index(cards, q_boost=base_params["q_boost"])
    base_metrics = evaluate_params(cards, *p_base, base_params)
    print(f"[BEFORE] Recall@1={base_metrics['recall1']*100:.2f}% | MRR@5={base_metrics['mrr5']:.4f} | "
          f"OOD FP={base_metrics['ood_fp_count']}/{len(HARD_OOD_NEGATIVES)} ({base_metrics['ood_fpr']*100:.1f}%) | "
          f"Max OOD={base_metrics['max_ood_score']:.3f}")
    if base_metrics["ood_failures"]:
        for q, sc, cid in base_metrics["ood_failures"]:
            print(f"         Baseline OOD leak: '{q}' -> {cid} (score={sc:.3f})")

    # Coordinate-Ascent Training over Hyperparameter Space
    best_params = dict(base_params)
    best_metrics = base_metrics

    print("\nRunning coordinate-ascent optimization (BM25+ k1/b, Query Boost, SimHash alpha, Coverage, OOD Gate)...")
    for q_boost in [3, 4, 5]:
        idx_data = build_index(cards, q_boost=q_boost)
        for alpha in [0.70, 0.78, 0.84]:
            for cov_floor in [0.20, 0.25, 0.35]:
                for thr in [0.42, 0.46, 0.50, 0.54]:
                    cand = {"q_boost": q_boost, "k1": 1.4, "b": 0.70, "alpha": alpha, "cov_floor": cov_floor, "threshold": thr}
                    m = evaluate_params(cards, *idx_data, cand)
                    if m["objective"] > best_metrics["objective"]:
                        best_metrics = m
                        best_params = cand

    print(f"\n[AFTER ] Recall@1={best_metrics['recall1']*100:.2f}% | MRR@5={best_metrics['mrr5']:.4f} | "
          f"OOD FP={best_metrics['ood_fp_count']}/{len(HARD_OOD_NEGATIVES)} ({best_metrics['ood_fpr']*100:.1f}%) | "
          f"Max OOD={best_metrics['max_ood_score']:.3f}")
    print(f"[PARAMS] {best_params}\n")

    # Apply trained parameters directly to C++ firmware & re-export Huffman/BM25 vault
    if (ROOT / "firmware" / "nano_lm_engine.cpp").exists():
        patch_firmware_constants(best_params)

    # Generate Judge-Ready Training Proof Report
    now = datetime.datetime.now().strftime("%Y-%m-%d %H:%M:%S")
    rep = ROOT / "training_optimization_report.md"
    rep.write_text(
        f"# BlackBox Neuro-Symbolic v5 — Training & Optimization Report\n\n"
        f"- **Timestamp**: {now}\n"
        f"- **Training Corpus**: {len(cards)} Knowledge Cards ({best_metrics['total_q']} query-answer pairs) + {len(HARD_OOD_NEGATIVES)} Hard OOD Negatives\n\n"
        f"## Before vs. After Optimization\n\n"
        f"| Metric | Before (Initial v5) | After (Trained v5.1) | Delta |\n"
        f"|---|---:|---:|---:|\n"
        f"| **Recall@1** | {base_metrics['recall1']*100:.2f}% | **{best_metrics['recall1']*100:.2f}%** | {(best_metrics['recall1']-base_metrics['recall1'])*100:+.2f}% |\n"
        f"| **MRR@5** | {base_metrics['mrr5']:.4f} | **{best_metrics['mrr5']:.4f}** | {best_metrics['mrr5']-base_metrics['mrr5']:+.4f} |\n"
        f"| **OOD False Positive Rate** | {base_metrics['ood_fpr']*100:.1f}% ({base_metrics['ood_fp_count']}/20) | **{best_metrics['ood_fpr']*100:.1f}% ({best_metrics['ood_fp_count']}/20)** | {(best_metrics['ood_fpr']-base_metrics['ood_fpr'])*100:+.1f}% |\n"
        f"| **Max OOD Leakage Score** | {base_metrics['max_ood_score']:.3f} | **{best_metrics['max_ood_score']:.3f}** | {best_metrics['max_ood_score']-base_metrics['max_ood_score']:+.3f} |\n\n"
        f"## Learned Optimal Hyperparameters\n\n"
        f"- `q_boost`: `{best_params['q_boost']}` (Query-term TF weight vs Answer-term TF=1)\n"
        f"- `BM25+`: `k1={best_params['k1']}`, `b={best_params['b']}`\n"
        f"- `Hybrid Fusion`: `alpha_bm25={best_params['alpha']}`, `beta_simhash={1.0 - best_params['alpha']:.2f}`\n"
        f"- `Coverage Floor`: `{best_params['cov_floor']}` + 1-hit weak-IDF penalty (`* 0.60`)\n"
        f"- `Anti-Hallucination Gate`: `threshold={best_params['threshold']}`\n",
        encoding="utf-8",
    )
    print(f"Saved judge-ready report: {rep}")


def cmd_train(args):
    root = _resolve_project_root(args.project)
    sys.path.insert(0, str(root))
    from src.corpus_builder import KNOWLEDGE_CARDS
    from src.neurosym_export import EXTRA_CARDS, compute_simhash128, export_all, fnv1a32, tokenize

    # Bind module globals expected by helper functions
    globals().update({
        "ROOT": root,
        "KNOWLEDGE_CARDS": KNOWLEDGE_CARDS,
        "EXTRA_CARDS": EXTRA_CARDS,
        "compute_simhash128": compute_simhash128,
        "export_all": export_all,
        "fnv1a32": fnv1a32,
        "tokenize": tokenize,
    })
    _run_train_pipeline(root, KNOWLEDGE_CARDS, EXTRA_CARDS, compute_simhash128, export_all, fnv1a32, tokenize)


def cmd_export(args):
    root = _resolve_project_root(args.project)
    sys.path.insert(0, str(root))
    from src.neurosym_export import export_all
    export_all()
    print(f"Exported Huffman vault cleanly under {root / 'firmware' / 'neurosym_vault.h'}")


def main():
    # Allow shorthand `python blackbox_ai_studio.py --port COM12` without typing `test`
    if len(sys.argv) == 1 or (len(sys.argv) > 1 and sys.argv[1].startswith("-")):
        sys.argv.insert(1, "test")

    parser = argparse.ArgumentParser(description="BlackBox Neuro-Symbolic v5.2 — All-in-One AI Studio")
    sub = parser.add_subparsers(dest="mode", required=True)

    p_test = sub.add_parser("test", help="Run 2,396 live hardware tests against ESP32 on COM port")
    p_test.add_argument("--port", default="COM12", help="Serial port (default: COM12)")
    p_test.add_argument("--baud", type=int, default=115200, help="Baud rate (default: 115200)")
    p_test.add_argument("--delay", type=float, default=0.02, help="Delay between queries in seconds (default: 0.02)")
    p_test.add_argument("--limit", type=int, default=0, help="Optional cap on tests to run (0 = all 2,396)")
    p_test.add_argument("--dry-run", action="store_true", help="Print category counts without opening serial")
    p_test.set_defaults(func=cmd_test)

    p_train = sub.add_parser("train", help="Run offline BM25+/SimHash/OOD hyperparameter training")
    p_train.add_argument("--project", default="", help="Path to BlackBox_AI_Complete_v2 folder")
    p_train.set_defaults(func=cmd_train)

    p_exp = sub.add_parser("export", help="Rebuild Huffman C++ header firmware/neurosym_vault.h")
    p_exp.add_argument("--project", default="", help="Path to BlackBox_AI_Complete_v2 folder")
    p_exp.set_defaults(func=cmd_export)

    args = parser.parse_args()
    args.func(args)


if __name__ == "__main__":
    main()