"""
Self-contained open-source Knowledge & Conversational Corpus for BlackBox-NanoLM.

Generates zero-download, zero-dependency datasets for both:
  1. NanoEmbed-RAG (Dense Contrastive Semantic Retriever + Compressed Vault)
  2. NanoGPT (Quantized Causal Transformer Autoregressive Generator)

Domains covered (~220+ cards, ~1,500+ paraphrase pairs):
  - BlackBox X-AI & Telemetry Concepts
  - Automotive Mechanical & Electrical Engineering
  - Embedded Systems, ESP32 & Electronics
  - Machine Learning, Deep Learning, Math & Data Structures
  - Physics, Chemistry, Space, Computing & Networking
  - Everyday General Knowledge, Conversation, Coding & Humor
"""

from __future__ import annotations

from dataclasses import dataclass
from typing import List, Sequence, Tuple


@dataclass(frozen=True)
class KnowledgeCard:
    cid: str
    domain: str
    queries: Tuple[str, ...]
    answer: str


KNOWLEDGE_CARDS: Tuple[KnowledgeCard, ...] = (
    # =========================================================================
    # 1. BLACKBOX X-AI, CONVERSATION & PROJECT CAPABILITIES
    # =========================================================================
    KnowledgeCard(
        "bb_capabilities", "ai",
        ("what can you do", "tell me all things you can do", "what are your features",
         "how can you help me", "what do you support", "capabilities"),
        "I am BlackBox X-AI running completely offline on ESP32: 1) Monitor 5 vehicle sensors in real time, 2) Fuse an INT8 Autoencoder + 8-Class Temporal Classifier + 8D Latent Mahalanobis + CUSUM drift + Kalman Time-To-Fault, 3) Learn hardware baselines in NVS ('calibrate start'), and 4) Answer both car & general science/tech questions via NanoLM!"
    ),
    KnowledgeCard(
        "bb_architecture", "ai",
        ("explain blackbox architecture", "how was blackbox built", "how do all models work together",
         "explain your pipeline", "what is x-ai"),
        "BlackBox X-AI fuses 5 lightweight on-chip engines in 2.7 KB weights: (1) Masked INT8 Autoencoder for zero-shot anomaly MSE, (2) 8D Bottleneck Mahalanobis Distance, (3) 10-feature Supervised 8-Class Classifier, (4) CUSUM sequential drift detector, and (5) 2-State Kalman Prognostics, backed by NanoLM for offline Q&A."
    ),
    KnowledgeCard(
        "bb_creator_chat", "chat",
        ("do you need internet", "are you offline", "do you use cloud", "how do you run without wifi"),
        "I run 100% offline inside the ESP32-WROOM-32 chip without Wi-Fi or cloud APIs. Every neural network weight, BPE subword table, semantic knowledge embedding, and Kalman filter runs directly on the ESP32 dual-core MCU with sub-millisecond sensor telemetry."
    ),
    KnowledgeCard(
        "chat_meaning_life", "chat",
        ("what is the meaning of life", "meaning of life", "why are we here", "purpose of life"),
        "Philosophically, meaning comes from curiosity, building useful things, helping others, and learning continuously. Mathematically, Douglas Adams suggested 42 - though in embedded engineering it's having zero compiler warnings and 75% Flash still free!"
    ),
    KnowledgeCard(
        "chat_feeling", "chat",
        ("how do you feel", "do you have feelings", "are you conscious", "are you sentient"),
        "I don't have biological emotions - just INT8 matrix multiplications, Kalman covariances, and BLE packets running at 240 MHz! Still, everything checks out smoothly and I am ready whenever you want to diagnose a car or explore science."
    ),
    KnowledgeCard(
        "chat_joke_1", "chat",
        ("tell me a joke", "make me laugh", "funny joke", "say something funny", "joke"),
        "Why do embedded engineers mix up Halloween and Christmas? Because Oct 31 == Dec 25! And why did the neural network go to therapy? Because it had too many unresolved gradients!"
    ),
    KnowledgeCard(
        "chat_joke_2", "chat",
        ("another joke", "car joke", "tell a car joke", "hardware joke"),
        "What did the 12V car battery say to the alternator? 'Stop stressing me out - without my spark you're just spinning your wheels!' If your real battery dips below 12V, though, ask 'check battery'!"
    ),
    KnowledgeCard(
        "chat_motivate", "chat",
        ("motivate me", "i feel tired", "give me motivation", "encourage me", "inspire me"),
        "Every great project started as a failing build or a blank screen. Focus on one small bug or concept right now - ship one clean step at a time, test it, and momentum takes care of the rest. You already put an offline neural engine on a microcontroller!"
    ),
    KnowledgeCard(
        "chat_poem", "chat",
        ("write a poem", "poem about ai", "say a haiku", "haiku"),
        "Silicon awake, / Eight-bit thoughts on tiny wire, / Guarding every mile."
    ),
    KnowledgeCard(
        "chat_story", "chat",
        ("tell me a story", "short story", "sci fi story"),
        "Deep inside a midnight highway tunnel, a silent ESP32 noticed a 0.08C/s coolant climb ten minutes before any dashboard light blinked. Its Kalman predictor warned the driver early - turning a potential breakdown into a calm roadside stop."
    ),
    KnowledgeCard(
        "chat_love_music_food", "chat",
        ("what is your favorite food", "do you sleep", "what do you like", "favorite color"),
        "My diet consists purely of 3.3V regulated DC, quantized INT8 integers, and clean UART timestamps. No sleep needed - just low-power interrupts and steady sensor polling!"
    ),

    # =========================================================================
    # 2. MACHINE LEARNING, DEEP LEARNING & TRANSFORMERS
    # =========================================================================
    KnowledgeCard(
        "ml_neural_net", "ml",
        ("what is a neural network", "how do neural networks work", "explain deep learning", "artificial neuron"),
        "An artificial neural network stacks layers of linear matrix weights (W*x + b) followed by non-linear activations like ReLU or GELU. Training uses backpropagation and gradient descent to adjust weights so the network maps inputs to accurate predictions or embeddings."
    ),
    KnowledgeCard(
        "ml_autoencoder", "ml",
        ("what is an autoencoder", "how does autoencoder detect anomalies", "reconstruction error mse", "masked autoencoder"),
        "An autoencoder compresses inputs through a narrow bottleneck and reconstructs them. Trained on normal data, it reconstructs healthy states with tiny MSE, while unseen faults cause large error spikes. Masked training corrupts single channels so the fault doesn't leak onto unrelated sensors."
    ),
    KnowledgeCard(
        "ml_transformer", "ml",
        ("how do transformers work", "what is self attention", "explain gpt", "how does chatgpt work", "attention mechanism"),
        "Transformers compute Query, Key, and Value projections for every token. Self-attention weighs how strongly each past token relates to the current token via softmax(Q*K^T / sqrt(d)), letting the model model long-range context in parallel before feeding FFN layers."
    ),
    KnowledgeCard(
        "ml_bpe", "ml",
        ("what is tokenization", "what is bpe", "byte pair encoding", "how do llms read text"),
        "Byte-Pair Encoding (BPE) starts with raw bytes or characters and iteratively merges the most frequent adjacent pairs into subword tokens. This eliminates unknown words while shrinking sequence lengths so small neural LMs fit in microcontroller Flash."
    ),
    KnowledgeCard(
        "ml_quantization", "ml",
        ("what is int8 quantization", "why quantize models", "int8 vs fp32", "tinyml quantization"),
        "INT8 quantization maps 32-bit floats to 8-bit integers using q = round(x / scale) + zero_point. It cuts Flash and RAM by 4x and accelerates integer MAC loops on microcontrollers like ESP32 while keeping ~99% of FP32 accuracy."
    ),
    KnowledgeCard(
        "ml_backprop", "ml",
        ("what is backpropagation", "how does gradient descent work", "explain adam optimizer", "chain rule ml"),
        "Backpropagation applies the calculus chain rule backward from the loss function to compute how much each weight contributed to error. Optimizers like Adam adapt per-weight learning rates using momentum and squared-gradient estimates."
    ),
    KnowledgeCard(
        "ml_overfitting", "ml",
        ("what is overfitting", "overfitting vs underfitting", "bias variance tradeoff", "l2 regularization", "dropout"),
        "Overfitting happens when a model memorizes training noise and fails on unseen data (low bias, high variance). Underfitting means too little capacity. L2 regularization, dropout, data augmentation, and early stopping keep generalization sharp."
    ),
    KnowledgeCard(
        "ml_softmax", "ml",
        ("what is softmax", "cross entropy loss", "logits to probabilities"),
        "Softmax exponentiates raw logits and divides by their sum (shifted by max logit for numerical stability) so outputs form a probability distribution summing to 1.0. Paired with cross-entropy loss, it trains multi-class classifiers cleanly."
    ),
    KnowledgeCard(
        "ml_relu", "ml",
        ("why use relu", "activation functions", "relu vs sigmoid", "vanishing gradient"),
        "ReLU(x) = max(0, x) prevents vanishing gradients in positive regions, computes in one integer comparison on microcontrollers, and induces sparse activations - making it ideal for quantized Edge AI models."
    ),
    KnowledgeCard(
        "ml_rag", "ml",
        ("what is rag", "retrieval augmented generation", "semantic search", "vector database", "cosine similarity"),
        "Retrieval-Augmented Generation (RAG) embeds queries into dense vectors, finds nearest verified knowledge entries via cosine similarity (dot(a,b)/(|a||b|)), and grounds answers in real facts instead of letting small models hallucinate."
    ),
    KnowledgeCard(
        "ml_contrastive", "ml",
        ("what is contrastive learning", "infonce loss", "siamese network", "bi encoder"),
        "Contrastive learning (InfoNCE) trains a dual-encoder so paraphrased questions pull together in embedding space while unrelated topics push apart - letting a tiny 64D INT8 encoder retrieve knowledge across unseen phrasings."
    ),
    KnowledgeCard(
        "ml_kalman", "ml",
        ("what is a kalman filter", "how does kalman work", "kalman prediction", "state estimation"),
        "A Kalman filter fuses noisy measurements with a motion/physics model using optimal covariance-weighted gain K. At each step it predicts next state + velocity and corrects uncertainty, giving smooth noise-rejected derivatives for Time-To-Fault forecasting."
    ),
    KnowledgeCard(
        "ml_cusum", "ml",
        ("what is cusum", "cumulative sum change detection", "slow drift detection"),
        "CUSUM (Cumulative Sum) accumulates small positive residuals S_t = max(0, S_{t-1} + r_t - slack). Even if each reading sits below a hard alarm limit, sustained micro-drift compounds until S_t crosses the drift alarm early."
    ),
    KnowledgeCard(
        "ml_welford", "ml",
        ("what is welford algorithm", "online mean variance", "streaming variance"),
        "Welford's algorithm computes running mean and variance in one streaming pass using only 2 floats per dimension (no array of past samples needed) and avoids catastrophic floating-point cancellation - ideal for on-device ESP32 learning."
    ),
    KnowledgeCard(
        "ml_mahalanobis", "ml",
        ("what is mahalanobis distance", "latent anomaly detection", "out of distribution detection"),
        "Mahalanobis distance D^2 = sum((x_i - mu_i)^2 / var_i) measures how many standard deviations a latent vector sits from normal data, catching out-of-distribution combinations even when single raw sensors look modest."
    ),
    KnowledgeCard(
        "ml_metrics", "ml",
        ("precision vs recall", "what is f1 score", "roc auc explained", "confusion matrix"),
        "Precision = TP/(TP+FP) measures alarm trustworthiness; Recall = TP/(TP+FN) measures fault catch rate. F1 is their harmonic mean. ROC-AUC measures ranking separation across all possible thresholds from 0 to 1."
    ),
    KnowledgeCard(
        "ml_cnn_rnn", "ml",
        ("cnn vs rnn", "what is convolution", "lstm vs transformer", "gru vs transformer"),
        "CNNs slide local kernels to detect spatial/frequency motifs; RNNs/GRUs maintain recurrent hidden state across sequences; Transformers use parallel self-attention across context without sequential bottlenecks."
    ),
    KnowledgeCard(
        "ml_rl", "ml",
        ("what is reinforcement learning", "q learning", "policy gradient", "reward signal"),
        "Reinforcement learning trains an agent to take actions in an environment to maximize cumulative discounted reward using trial, value estimation (Bellman equation), and policy optimization."
    ),

    # =========================================================================
    # 3. DATA STRUCTURES, ALGORITHMS & COMPUTER SCIENCE
    # =========================================================================
    KnowledgeCard(
        "cs_bigo", "cs",
        ("what is big o notation", "time complexity", "o log n vs o n", "asymptotic complexity"),
        "Big-O describes how runtime or memory grows with input size N: O(1) hash lookup, O(log N) binary search, O(N) linear scan, O(N log N) merge/quick sort, O(N^2) nested loops. Keeping embedded loops O(1) guarantees deterministic real-time latency."
    ),
    KnowledgeCard(
        "cs_hash", "cs",
        ("how do hash tables work", "fnv1a hash", "open addressing", "hash collision"),
        "A hash table maps keys via a deterministic hash function like FNV-1a into bucket indices for O(1) average lookup. Collisions can be resolved via linear probing (open addressing) in one flat static array with zero malloc calls."
    ),
    KnowledgeCard(
        "cs_ring_buffer", "cs",
        ("what is a ring buffer", "circular buffer", "fifo queue embedded"),
        "A circular ring buffer stores fixed-size telemetry history using head/tail modulo indices (head = (head + 1) % CAP). It achieves O(1) push/pop with zero heap fragmentation - critical for long-running microcontroller black boxes."
    ),
    KnowledgeCard(
        "cs_edit_dist", "cs",
        ("levenshtein distance", "damerau levenshtein", "fuzzy matching algorithm", "typo correction"),
        "Damerau-Levenshtein computes the minimum insertions, deletions, substitutions, and adjacent swaps between two strings via dynamic programming. Using 3 rolling 1D rows instead of an M*N table shrinks stack usage from KB to tens of bytes."
    ),
    KnowledgeCard(
        "cs_trie", "cs",
        ("what is a trie", "prefix tree", "radix tree", "autocomplete data structure"),
        "A Trie (prefix tree) stores words character-by-character along shared branches so prefix search runs in O(L) where L is word length, independent of dictionary size."
    ),
    KnowledgeCard(
        "cs_trees_graphs", "cs",
        ("bfs vs dfs", "binary search tree", "dijkstra algorithm", "shortest path"),
        "BFS explores layer by layer using a queue (finding unweighted shortest paths), while DFS dives deep via a stack/recursion. Dijkstra uses a min-heap priority queue to find shortest weighted paths in O((V+E) log V)."
    ),
    KnowledgeCard(
        "cs_dp", "cs",
        ("dynamic programming explained", "memoization vs tabulation", "overlapping subproblems"),
        "Dynamic programming solves problems with optimal substructure and overlapping subproblems once and caches sub-results - either top-down (memoization) or bottom-up (tabulation)."
    ),
    KnowledgeCard(
        "cs_git", "cs",
        ("what is git", "how does git work", "commit vs branch vs merge", "github basics"),
        "Git tracks repository snapshots as a DAG of commits. Branches are lightweight movable pointers to commits, while merging or rebasing integrates parallel feature histories before pushing to GitHub."
    ),
    KnowledgeCard(
        "cs_pointers", "cs",
        ("pointers vs references c++", "stack vs heap", "memory leak", "segmentation fault"),
        "Stack variables allocate automatically in LIFO frames (fast, deterministic), whereas heap memory ('new'/'malloc') persists until freed and risks fragmentation/leaks on MCUs. Always prefer fixed stack/static buffers on ESP32."
    ),

    # =========================================================================
    # 4. EMBEDDED SYSTEMS, ESP32, ELECTRONICS & SENSORS
    # =========================================================================
    KnowledgeCard(
        "emb_esp32", "embedded",
        ("what is esp32", "esp32 specs", "dual core xtensa", "esp32 wroom 32"),
        "The ESP32-WROOM-32 houses a dual-core Xtensa LX6 MCU at 240 MHz, 520 KB SRAM (~320 KB usable DRAM), 4 MB SPI Flash, Wi-Fi, BLE, 12-bit ADCs, hardware I2C/SPI/UART/PWM, and an NVS flash key-value store."
    ),
    KnowledgeCard(
        "emb_i2c_spi_uart", "embedded",
        ("i2c vs spi vs uart", "difference between i2c and spi", "communication protocols embedded"),
        "UART uses 2 async TX/RX wires point-to-point. I2C uses 2 open-drain wires (SDA/SCL) with 7-bit addressing for many slow devices (~100-400 kHz). SPI uses 4 push-pull wires (MOSI/MISO/SCK/CS) for high-speed MHz full-duplex peripherals."
    ),
    KnowledgeCard(
        "emb_pwm", "embedded",
        ("what is pwm", "pulse width modulation", "duty cycle explained"),
        "PWM switches a digital pin on and off rapidly at a fixed frequency; varying the duty cycle (on-time percentage) controls average power delivered to motors, LEDs, cooling fans, or buck converters efficiently."
    ),
    KnowledgeCard(
        "emb_adc", "embedded",
        ("how does adc work", "analog to digital converter", "esp32 adc resolution", "voltage divider"),
        "An ADC samples continuous analog voltage into discrete codes (e.g., 12-bit 0..4095 for 0..3.3V on ESP32). To safely read 12V-15V car batteries, a resistive divider Vout = Vin * R2/(R1+R2) scales voltage below 3.3V."
    ),
    KnowledgeCard(
        "emb_ohms_law", "electronics",
        ("what is ohm's law", "ohms law formula", "voltage current resistance power"),
        "Ohm's Law relates Voltage V, Current I, and Resistance R: V = I * R. Electrical Power is P = V * I = I^2 * R = V^2 / R. Doubles in fault current quadruple resistive heating (I^2*R)!"
    ),
    KnowledgeCard(
        "emb_thermocouple", "embedded",
        ("how does max6675 work", "how do thermocouples work", "seebeck effect", "type k thermocouple"),
        "A Type-K thermocouple generates microvolts proportional to junction temperature difference via the Seebeck effect. MAX6675 digitizes this with cold-junction compensation over SPI in 0.25C steps up to 1024C."
    ),
    KnowledgeCard(
        "emb_mpu6050", "embedded",
        ("how does mpu6050 work", "mems accelerometer", "what does accelerometer measure", "1g gravity at rest"),
        "MPU6050 uses microscopic spring-suspended silicon proof masses measuring capacitive deflection on X/Y/Z axes. At rest it reads ~1.0g pointing upward due to Earth's gravitational reaction force; AC variance around 1g measures vibration RMS."
    ),
    KnowledgeCard(
        "emb_ina219", "embedded",
        ("how does ina219 work", "shunt resistor current sensor", "high side current sensing"),
        "INA219 measures bus voltage and tiny differential voltage V_shunt across a 0.1-ohm sense resistor on the high-side rail over I2C, computing current via Ohm's law (I = V_shunt / R_shunt)."
    ),
    KnowledgeCard(
        "emb_ble", "embedded",
        ("how does ble work", "bluetooth low energy gatt", "nordic uart service nus", "ble mtu"),
        "BLE communicates via GATT services and characteristics. BlackBox uses Nordic UART Service (NUS) with MTU 247: Phone writes newline-delimited commands to RX and receives JSON/text notifications on TX."
    ),
    KnowledgeCard(
        "emb_nvs", "embedded",
        ("what is nvs esp32", "non volatile storage", "wear leveling flash", "eeprom vs flash"),
        "ESP32 NVS (Non-Volatile Storage) stores key-value pairs in Flash with built-in wear-leveling and CRC protection, preserving boot counts, calibrated thresholds, TinyOL offsets, and Welford latent stats across reboots."
    ),
    KnowledgeCard(
        "emb_mosfet", "electronics",
        ("what is a mosfet", "how does transistor work", "mosfet vs bjt", "relay vs mosfet"),
        "A MOSFET is a voltage-controlled semiconductor switch where gate electric field modulates drain-source conductivity. Unlike relays, MOSFETs switch silently in nanoseconds with zero contact wear."
    ),
    KnowledgeCard(
        "emb_capacitor", "electronics",
        ("what does a capacitor do", "decoupling capacitor", "rc filter", "inductor vs capacitor"),
        "Capacitors store energy in electric fields (I = C * dV/dt), opposing sudden voltage changes to filter ripples and stabilize chip rails. Inductors store energy in magnetic fields (V = L * dI/dt), opposing sudden current spikes."
    ),
    KnowledgeCard(
        "emb_watchdog", "embedded",
        ("what is a watchdog timer", "software watchdog", "fault recovery embedded"),
        "A hardware or AI watchdog monitors heartbeat liveness, stuck states, NaNs, or frozen outputs, automatically triggering recovery or safe-mode fallbacks before a silent lockup can cause harm."
    ),

    # =========================================================================
    # 5. AUTOMOTIVE & CAR ENGINEERING
    # =========================================================================
    KnowledgeCard(
        "car_overheat_causes", "automotive",
        ("why do cars overheat", "causes of engine overheating", "coolant leak symptoms", "thermostat stuck closed"),
        "Common engine overheating causes: low coolant from hose/radiator leak, thermostat stuck closed, failed radiator cooling fan/relay, worn water pump impeller, airlocks in coolant passages, or blown head gasket."
    ),
    KnowledgeCard(
        "car_head_gasket", "automotive",
        ("blown head gasket symptoms", "what is a head gasket", "coolant mixing oil"),
        "The head gasket seals combustion cylinders from coolant and oil galleries. Failure causes overheating, white sweet-smelling exhaust smoke, milky oil under the filler cap, and bubbling coolant overflow."
    ),
    KnowledgeCard(
        "car_alternator_batt", "automotive",
        ("how does car alternator work", "alternator vs battery", "normal car battery voltage", "12v charging voltage"),
        "A healthy resting 12V lead-acid battery reads ~12.6V engine-off. When running, the alternator generates AC rectified to 13.7-14.4V DC to power accessories and recharge the battery; below 13.0V running indicates charging failure."
    ),
    KnowledgeCard(
        "car_vibration_causes", "automotive",
        ("why does a car vibrate", "wheel imbalance vs engine mount", "causes of car shaking"),
        "Speed-dependent steering/chassis shake usually indicates unbalanced wheels, bent rims, warped brake rotors, or worn CV joints. Idle-only shaking at rest points to worn engine mounts or cylinder misfire."
    ),
    KnowledgeCard(
        "car_suspension", "automotive",
        ("how does suspension work", "shock absorber vs strut", "bad shock absorber symptoms"),
        "Springs support vehicle weight and absorb bumps, while shock absorbers/dampers dissipate kinetic oscillations as heat. Worn shocks cause excessive bouncing after bumps, nose-dive under braking, and uneven tyre cupping."
    ),
    KnowledgeCard(
        "car_obd2", "automotive",
        ("what is obd2", "how does can bus work", "diagnostic trouble codes dtc"),
        "Modern cars communicate across a differential 2-wire CAN bus (CAN-H/CAN-L) immune to ignition noise. OBD-II exposes standardized PIDs (coolant temp, RPM, voltage) and fault Diagnostic Trouble Codes (DTCs)."
    ),
    KnowledgeCard(
        "car_turbo", "automotive",
        ("how does a turbocharger work", "turbo vs supercharger", "intercooler purpose"),
        "A turbocharger uses hot exhaust gas to spin a turbine coupled to an intake compressor, forcing denser air into cylinders for higher power. An intercooler chills compressed air to boost oxygen density and prevent knock."
    ),
    KnowledgeCard(
        "car_brake_abs", "automotive",
        ("how does abs work", "anti lock braking system", "brake fade cause"),
        "ABS monitors wheel-speed sensors; if a wheel locks under hard braking, solenoid valves pulse hydraulic pressure rapidly so tyres stay near peak static traction and keep steering control."
    ),
    KnowledgeCard(
        "car_ecu", "automotive",
        ("what is an ecu", "engine control unit", "fuel injection mapping"),
        "An ECU (Engine Control Unit) reads crank position, MAF, oxygen, coolant temp, and throttle sensors thousands of times per second to precisely schedule fuel injector pulse width and spark ignition advance."
    ),
    KnowledgeCard(
        "car_emergency_stop", "automotive",
        ("what to do if engine overheats while driving", "car breakdown steps", "brake failure steps"),
        "If overheating while driving: turn AC OFF, blast cabin heater HOT (draws heat from coolant), pull over safely, shut engine OFF, and NEVER open a hot radiator cap for at least 30 minutes due to pressurized steam."
    ),

    # =========================================================================
    # 6. GENERAL SCIENCE, PHYSICS, SPACE, NETWORKING & DAILY UTILITY
    # =========================================================================
    KnowledgeCard(
        "sci_newton", "science",
        ("newtons laws of motion", "what is f equals ma", "inertia explanation"),
        "Newton's 3 laws: 1) Inertia - objects keep constant velocity unless acted on by net force; 2) F = m*a (acceleration equals net force over mass); 3) Every action force creates an equal and opposite reaction force."
    ),
    KnowledgeCard(
        "sci_thermodynamics", "science",
        ("laws of thermodynamics", "what is entropy", "second law thermodynamics"),
        "Thermodynamics: 1st law conserves total energy (dU = Q - W); 2nd law states total entropy (disorder) of an isolated system increases over time - setting the Carnot efficiency limit for all heat engines."
    ),
    KnowledgeCard(
        "sci_sky_blue", "science",
        ("why is the sky blue", "rayleigh scattering", "why are sunsets red"),
        "Air molecules scatter short-wavelength blue sunlight much more strongly than red light (Rayleigh scattering, proportional to 1/lambda^4). At sunset, sunlight travels through far more atmosphere, leaving warm red/orange hues."
    ),
    KnowledgeCard(
        "sci_relativity", "science",
        ("theory of relativity", "e equals mc2", "time dilation explained", "gravity bends light"),
        "Special relativity shows light speed c is constant and mass-energy obey E = m*c^2, with moving clocks running slower. General relativity describes gravity not as a pull, but curvature of spacetime around mass and energy."
    ),
    KnowledgeCard(
        "sci_quantum", "science",
        ("what is quantum computing", "qubit vs bit", "superposition and entanglement"),
        "Quantum computers use qubits that exist in linear superpositions of |0> and |1> and become correlated through entanglement. Quantum interference amplifies correct solution paths - promising speedups for chemistry and optimization."
    ),
    KnowledgeCard(
        "sci_battery_chem", "science",
        ("lithium ion vs lead acid", "how do batteries work", "electrochemical cell"),
        "Batteries store chemical energy and release electrons via oxidation at the anode and reduction at the cathode while ions cross an electrolyte. Li-ion packs offer ~5x higher energy density than lead-acid starter batteries."
    ),
    KnowledgeCard(
        "sci_space", "science",
        ("how do rockets work in space", "escape velocity", "how does gps work", "black hole explained"),
        "Rockets accelerate in vacuum by conserving momentum (Newton's 3rd law), expelling exhaust high-speed backward. GPS satellites carry atomic clocks compensating for both special and general relativistic time shifts!"
    ),
    KnowledgeCard(
        "net_protocols", "cs",
        ("http vs mqtt", "tcp vs udp", "how does dns work", "what is encryption"),
        "TCP guarantees ordered, acknowledged delivery; UDP skips handshakes for ultra-low-latency streaming. HTTP follows request/response over TCP, whereas MQTT uses tiny pub/sub packets ideal for IoT and automotive telemetry."
    ),
    KnowledgeCard(
        "math_pythag_stats", "math",
        ("mean vs median", "standard deviation explained", "normal distribution bell curve"),
        "Mean averages all values (sensitive to outliers), while Median picks the middle value (robust to spikes). Standard deviation sigma measures typical spread around the mean; variance is sigma^2."
    ),
    KnowledgeCard(
        "life_time_mgmt", "chat",
        ("how to study effectively", "productivity tips", "focus tips", "pomodoro technique"),
        "Try Pomodoro intervals (25 min deep focus + 5 min break), test yourself actively instead of passively rereading, break projects into vertical testable milestones, and sleep well so memory consolidation works."
    ),
    KnowledgeCard(
        "life_first_aid", "chat",
        ("first aid emergency", "road accident what to do", "emergency number"),
        "In a road emergency: ensure scene safety and hazard lights first, check responsiveness/breathing, call local emergency services (112 / 911 / 108) with exact landmarks, and do not move injured persons unless there is immediate fire risk."
    ),

    # =========================================================================
    # 7. EXPANDED GENERAL KNOWLEDGE: MATH, PHYSICS, CODING, BIO, TECH & LIFE
    # =========================================================================
    KnowledgeCard(
        "sci_speed_of_light", "science",
        ("speed of light", "how fast is light", "speed of sound vs light"),
        "Light travels in vacuum at 299,792,458 m/s (~300,000 km/s), taking ~8 minutes 20 seconds from the Sun to Earth. Sound travels ~343 m/s in dry air - nearly a million times slower, which is why thunder lags lightning."
    ),
    KnowledgeCard(
        "sci_gravity", "science",
        ("what is gravity", "why do things fall", "newton gravity vs einstein"),
        "Newton modeled gravity as F = G*m1*m2/r^2 between masses. Einstein showed gravity is spacetime curvature caused by mass-energy - Earth pulls you down because mass curves the geometry of space and time around it."
    ),
    KnowledgeCard(
        "sci_photosynthesis", "science",
        ("how does photosynthesis work", "why are plants green", "chlorophyll oxygen"),
        "Plants capture sunlight in chlorophyll pigments (reflecting green light) to convert CO2 and water into glucose and release O2: 6CO2 + 6H2O + light -> C6H12O6 + 6O2."
    ),
    KnowledgeCard(
        "sci_dna", "science",
        ("what is dna", "how does dna work", "genes and rna"),
        "DNA is a double-helix polymer built from 4 nucleotide bases (A-T, C-G) encoding genetic instructions. Cells transcribe DNA into mRNA and translate mRNA on ribosomes into functional proteins."
    ),
    KnowledgeCard(
        "sci_electricity_ac_dc", "electronics",
        ("ac vs dc electricity", "why ac for power grid", "direct current vs alternating"),
        "DC flows steadily in one direction (batteries, microcontrollers, car 12V rails). AC reverses periodically (50/60 Hz mains) so transformers can step voltage up easily to minimize I^2*R transmission losses across cities."
    ),
    KnowledgeCard(
        "sci_semiconductor", "electronics",
        ("how do microchips work", "what is a transistor", "moores law", "silicon semiconductor"),
        "Pure silicon doped with phosphorus (N-type) or boron (P-type) forms PN junctions and billions of nanometer-scale MOSFET switches per chip - executing binary Boolean logic at gigahertz or 240 MHz speeds."
    ),
    KnowledgeCard(
        "cs_os_kernel", "cs",
        ("what is an operating system", "rtos vs linux", "process vs thread", "freertos task"),
        "An OS kernel arbitrates CPU scheduling, memory, and hardware I/O. Processes have isolated address spaces while threads share memory. An RTOS like FreeRTOS (running inside ESP32) guarantees bounded microsecond task deadlines."
    ),
    KnowledgeCard(
        "cs_binary_hex", "cs",
        ("why do computers use binary", "binary vs hexadecimal", "bits and bytes"),
        "Digital transistors reliably distinguish two states: ON (1) and OFF (0). 8 bits form 1 byte (0..255), and hexadecimal uses base-16 (0..9, A..F) as compact shorthand where 1 hex digit equals exactly 4 bits."
    ),
    KnowledgeCard(
        "cs_python_vs_cpp", "cs",
        ("python vs c++", "when to use python vs cpp", "compiled vs interpreted"),
        "Python excels at rapid ML training (TensorFlow/NumPy) using clean high-level syntax, while compiled C++ yields bare-metal machine code with zero garbage-collection pauses - ideal for real-time ESP32 firmware."
    ),
    KnowledgeCard(
        "cs_pid_control", "cs",
        ("what is pid controller", "proportional integral derivative", "how does cruise control work"),
        "A PID controller computes control output u(t) = Kp*e + Ki*integral(e) + Kd*de/dt: P reacts to current error, I eliminates steady-state offset, and D damps overshoot - used in cruise control, drones, and thermostats."
    ),
    KnowledgeCard(
        "cs_fft", "cs",
        ("what is fft", "fourier transform explained", "frequency domain vs time domain"),
        "The Fast Fourier Transform (FFT) decomposes any time signal into sine-wave frequencies in O(N log N) time - revealing bearing whine, gear mesh harmonics, or engine misfire RPM signatures cleanly."
    ),
    KnowledgeCard(
        "cs_crc_checksum", "cs",
        ("what is crc", "checksum vs hash", "error detection communication"),
        "A CRC (Cyclic Redundancy Check) treats data bits as polynomials divided by a fixed generator to catch burst transmission bit-flips in UART, SPI, CAN bus, and MAX6675 hardware frames."
    ),
    KnowledgeCard(
        "cs_encryption", "cs",
        ("how does aes work", "symmetric vs asymmetric encryption", "public key cryptography", "https tls"),
        "Symmetric ciphers (AES) encrypt fast using one shared secret key. Asymmetric cryptography (RSA/ECC) uses a public/private key pair for TLS handshakes so devices exchange session keys safely over open air."
    ),
    KnowledgeCard(
        "math_calculus", "math",
        ("what is calculus", "derivative vs integral", "gradient meaning"),
        "A derivative measures instantaneous rate of change (slope, like dT/dt in our Kalman filter), while an integral accumulates continuous quantities (area, like total amp-hours drawn or CUSUM error sum)."
    ),
    KnowledgeCard(
        "math_bayes", "math",
        ("bayes theorem explained", "conditional probability", "prior and posterior"),
        "Bayes' Theorem updates belief P(H|E) = P(E|H)*P(H)/P(E) from prior probability and new sensor evidence - the mathematical foundation behind Kalman filtering and probabilistic fault diagnosis."
    ),
    KnowledgeCard(
        "math_linear_alg", "math",
        ("what is dot product", "matrix multiplication neural net", "cosine similarity math", "eigenvalues"),
        "Matrix multiplication transforms vectors linearly via stacked dot products a.b = sum(a_i*b_i) = |a||b|cos(theta). Cosine similarity normalizes lengths so semantic embedding comparisons only measure directional alignment."
    ),
    KnowledgeCard(
        "car_oil", "automotive",
        ("why change engine oil", "what does 5w30 mean", "oil viscosity"),
        "Engine oil lubricates metal bearings, carries heat away, and suspends combustion soot. In '5W-30', '5W' is cold-winter cranking flow rating and '30' is hot operating viscosity (~100C)."
    ),
    KnowledgeCard(
        "car_tyres", "automotive",
        ("ideal tyre pressure", "tire pressure cold vs hot", "hydroplaning safety"),
        "Check tyre PSI when cold against your door-jamb sticker (~30-35 PSI for passenger cars); driving warms air +3 to +5 PSI. Worn tread (< 1.6-3 mm) cannot evacuate water, causing dangerous hydroplaning."
    ),
    KnowledgeCard(
        "car_ev_vs_ice", "automotive",
        ("ev vs petrol car", "regenerative braking", "electric vehicle motor"),
        "EVs achieve >85-90% tank-to-wheel motor efficiency and recover energy via regenerative braking (spinning the motor as a generator), whereas internal combustion engines convert ~25-35% of fuel heat to mechanical work."
    ),
    KnowledgeCard(
        "car_spark_misfire", "automotive",
        ("engine misfire causes", "rough idle car", "spark plug coil pack"),
        "Engine misfires happen when a cylinder misses ignition - caused by worn spark plugs, failed ignition coil packs, vacuum leaks, or clogged fuel injectors - producing rough chassis vibration and higher unburnt emissions."
    ),
    KnowledgeCard(
        "car_coolant", "automotive",
        ("water vs coolant antifreeze", "boiling point coolant", "ethylene glycol"),
        "50/50 coolant (ethylene glycol + distilled water) plus a pressurized radiator cap (~15 PSI) lifts boiling point from 100C to ~129C while preventing winter freezing and internal corrosion."
    ),
    KnowledgeCard(
        "car_fuse", "automotive",
        ("what does a car fuse do", "blown fuse symptoms", "relay vs fuse"),
        "A fuse contains a calibrated thin metal strip that melts open intentionally during short circuits or overcurrent before wiring harnesses overheat and catch fire. Never replace a blown fuse with a higher-amp rating!"
    ),
    KnowledgeCard(
        "sci_ai_history", "ml",
        ("history of ai", "who invented transformers", "attention is all you need", "tinyml future"),
        "Modern AI jumped from perceptrons and 1986 backpropagation to AlexNet CNNs (2012) and the 2017 'Attention Is All You Need' Transformer paper - while TinyML shrinks neural intelligence down to milliwatt microcontrollers like ESP32."
    ),
    KnowledgeCard(
        "math_pi_primes", "math",
        ("what is pi", "prime numbers", "fibonacci sequence", "golden ratio"),
        "Pi (~3.14159265) is a circle's circumference-to-diameter ratio. Primes are integers >1 divisible only by 1 and themselves (crucial for RSA encryption). Fibonacci numbers sum the two preceding terms (1,1,2,3,5,8,13...)."
    ),
    KnowledgeCard(
        "life_sleep_health", "chat",
        ("why is sleep important", "hydrate water daily", "healthy habits"),
        "Quality sleep (7-9 hours) clears metabolic waste via the brain's glymphatic system and consolidates neural memory synapses, sharpening reaction time behind the wheel and coding focus alike."
    ),
    KnowledgeCard(
        "chat_greeting_help", "chat",
        ("can we talk", "lets chat", "ask you anything", "tell me more about yourself"),
        "Absolutely! I am an open-source offline AI built inside this BlackBox repo - combining a 5-engine vehicle anomaly/Kalman X-AI with NanoLM (Semantic Bi-Encoder RAG + INT8 MQA NanoGPT) in <2 MB Flash. Ask any car, physics, ML, coding, or chat question!"
    ),
    KnowledgeCard(
        "chat_weather_time", "chat",
        ("what is the weather", "what time is it", "date today", "news today"),
        "I run completely offline on the ESP32 with no internet, clock RTC, or weather API, so I can't check live news or outside weather - but I monitor live engine/chip telemetry every 500 ms and answer science, engineering, and car questions offline!"
    ),
    # =========================================================================
    # 7. OBD-II DTC MANUAL, PRACTICAL CAR / EV / DRONE REPAIR (24 CARDS)
    # =========================================================================
    KnowledgeCard(
        "obd_p0300", "automotive",
        ("p0300", "what is p0300", "random cylinder misfire", "code p0300"),
        "OBD-II P0300 means random or multiple cylinder misfire detected. Common causes: worn spark plugs, failing ignition coils, vacuum leaks, clogged fuel injectors, or low fuel pressure. Avoid hard acceleration to protect the catalytic converter."
    ),
    KnowledgeCard(
        "obd_p0171", "automotive",
        ("p0171", "what is p0171", "system too lean bank 1", "lean air fuel code"),
        "OBD-II P0171 means System Too Lean (Bank 1): too much air or too little fuel. Check for cracked intake hoses/vacuum leaks, dirty MAF sensor, weak fuel pump, or faulty O2 sensor."
    ),
    KnowledgeCard(
        "obd_p0420", "automotive",
        ("p0420", "what is p0420", "catalyst system efficiency", "catalytic converter code"),
        "OBD-II P0420 indicates Catalytic Converter efficiency below threshold. Before replacing the cat, inspect downstream O2 sensors, exhaust leaks ahead of the sensor, and any misfire or rich-fuel issues."
    ),
    KnowledgeCard(
        "obd_p0128", "automotive",
        ("p0128", "what is p0128", "coolant thermostat below regulating", "engine takes long to warm up"),
        "OBD-II P0128 means coolant temperature stays below thermostat regulating temperature. Usually caused by a thermostat stuck open, low coolant level, or a drifting coolant temperature sensor."
    ),
    KnowledgeCard(
        "obd_p0562", "automotive",
        ("p0562", "what is p0562", "system voltage low code", "obd low voltage"),
        "OBD-II P0562 flags System Voltage Low (< ~11.5V while running). Test battery resting voltage (12.6V), alternator charging output (13.8-14.4V), serpentine belt tension, and corroded battery terminals."
    ),
    KnowledgeCard(
        "obd_p0101", "automotive",
        ("p0101", "what is p0101", "maf sensor circuit range", "mass air flow code"),
        "OBD-II P0101 points to Mass Air Flow (MAF) sensor range/performance issues. Clean the MAF element with dedicated MAF cleaner, check for torn intake boots, and inspect the air filter."
    ),
    KnowledgeCard(
        "obd_p0442", "automotive",
        ("p0442", "what is p0442", "evap small leak", "evaporative emission leak"),
        "OBD-II P0442 means a small leak in the EVAP fuel-vapor system. The #1 cause is a loose or cracked gas cap; next check purge solenoid valves and cracked rubber EVAP hoses."
    ),
    KnowledgeCard(
        "obd_p0335", "automotive",
        ("p0335", "what is p0335", "crankshaft position sensor", "car stalls suddenly"),
        "OBD-II P0335 flags a Crankshaft Position Sensor circuit fault. Without RPM timing pulses, the ECU cannot fire spark or injectors, causing sudden stalling or crank-no-start."
    ),
    KnowledgeCard(
        "car_cel_flashing", "automotive",
        ("check engine light flashing", "solid vs flashing check engine", "blinking check engine light"),
        "A solid Check Engine Light means a stored fault you should scan soon. A FLASHING Check Engine Light signals a severe active misfire dumping raw fuel into the catalytic converter - reduce speed and pull over safely."
    ),
    KnowledgeCard(
        "car_starter_vs_batt", "automotive",
        ("car clicks wont start", "starter motor vs dead battery", "rapid clicking when starting"),
        "Rapid clicking with dim dash lights usually means a weak/dead 12V battery or corroded terminal. A single loud clunk with bright lights points to a failing starter solenoid or starter motor."
    ),
    KnowledgeCard(
        "car_jump_start", "automotive",
        ("how to jump start a car", "jump start order", "jumper cables order"),
        "Jump-start safely: 1) Red (+) to dead battery (+), 2) Red (+) to donor (+), 3) Black (-) to donor (-), 4) Black (-) to unpainted metal ground on dead car's engine block (away from battery). Start donor, wait 2 min, then start dead car."
    ),
    KnowledgeCard(
        "car_timing_belt", "automotive",
        ("timing belt vs timing chain", "when to replace timing belt", "what does timing belt do"),
        "The timing belt/chain syncs crankshaft and camshaft rotation so valves never collide with pistons. Rubber timing belts typically need replacement every 60,000-100,000 miles; metal chains last longer if oil changes stay on schedule."
    ),
    KnowledgeCard(
        "car_clutch_slip", "automotive",
        ("clutch slipping", "signs of worn clutch", "rpm rises speed doesnt"),
        "A slipping clutch causes engine RPM to climb without matching road speed, especially uphill or in high gears, often with a burnt friction smell. Inspect clutch disc wear, cable/hydraulic slave cylinder, and oil leaks."
    ),
    KnowledgeCard(
        "car_transmission_fluid", "automotive",
        ("transmission fluid", "hard shifting gears", "when to change gear oil"),
        "Transmission fluid lubricates gears, cools clutches, and provides hydraulic pressure. Dark burnt fluid or low level causes delayed engagement and harsh shifts - inspect and change per manufacturer interval (typically 40k-60k miles)."
    ),
    KnowledgeCard(
        "car_radiator_fan", "automotive",
        ("radiator fan not spinning", "overheats in traffic only", "cooling fan relay"),
        "If an engine stays cool on the highway but overheats in slow traffic, the radiator cooling fan is likely not turning on. Check the fan fuse, relay, coolant temp switch, and fan motor connector."
    ),
    KnowledgeCard(
        "car_wheel_alignment", "automotive",
        ("wheel alignment vs balancing", "car pulls to one side", "steering shakes at highway speed"),
        "Wheel alignment adjusts suspension angles (camber, caster, toe) so the car tracks straight and tires wear evenly. Wheel balancing adds tiny rim weights to stop steering wheel vibration at 80-110 km/h."
    ),
    KnowledgeCard(
        "car_brake_fluid", "automotive",
        ("spongy brake pedal", "brake fluid change", "bleed brakes"),
        "Brake fluid is hygroscopic (absorbs moisture over time), lowering its boiling point and causing spongy pedals or vapor lock. Flush DOT3/DOT4 fluid every 2-3 years and bleed any air bubbles from lines."
    ),
    KnowledgeCard(
        "car_air_filter", "automotive",
        ("engine air filter", "cabin air filter", "when to change air filter"),
        "A clogged engine air filter starves airflow and hurts acceleration; replace every 15,000-30,000 km (sooner on dusty roads). Replace the cabin filter annually to keep AC airflow strong and clean."
    ),
    KnowledgeCard(
        "car_fuel_pump", "automotive",
        ("bad fuel pump symptoms", "fuel pump failing", "car sputters at high speed"),
        "A failing fuel pump causes sputtering under load, hard starts, power loss uphill, or a loud whine from the fuel tank. Verify fuel rail pressure and check the fuel pump relay and filter first."
    ),
    KnowledgeCard(
        "car_ev_thermal", "automotive",
        ("ev battery thermal runaway", "what is bms", "battery management system"),
        "An EV Battery Management System (BMS) monitors cell voltages, pack current, and temperatures to prevent overcharging and thermal runaway - a self-heating chain reaction triggered by internal shorts or over-temp."
    ),
    KnowledgeCard(
        "car_ev_regen", "automotive",
        ("regenerative braking", "how does regen braking work", "ev one pedal driving"),
        "Regenerative braking runs the EV traction motor in reverse as a generator when decelerating, converting kinetic energy back into battery charge and cutting mechanical brake pad wear by 50%+."
    ),
    KnowledgeCard(
        "drone_lipo_safety", "embedded",
        ("lipo battery safety", "puffed lipo", "drone battery storage voltage"),
        "Store LiPo batteries at 3.80-3.85V per cell (never full or empty for weeks), charge inside a fire-safe bag, never discharge below 3.3V/cell under load, and safely retire any puffed or punctured pack."
    ),
    KnowledgeCard(
        "drone_esc_motor", "embedded",
        ("how does esc work", "brushless motor drone", "esc desync"),
        "An Electronic Speed Controller (ESC) switches 3-phase MOSFET bridges in timed sequence to spin a brushless DC motor using back-EMF sensing. Vibration noise or bad timing causes ESC desync and sudden thrust loss."
    ),
    KnowledgeCard(
        "car_roadside_kit", "automotive",
        ("roadside emergency kit", "pre trip car checklist", "before long drive checklist"),
        "Before a long drive check: tire pressure + spare, engine oil, coolant level, brake lights, and wiper fluid. Carry jumper cables, warning triangle, flashlight, tire inflator, basic tools, water, and a first-aid kit."
    ),

    # =========================================================================
    # 8. EVERYDAY SCIENCE, SPACE, BIOLOGY & PHYSICS (16 CARDS)
    # =========================================================================
    KnowledgeCard(
        "sci_black_hole", "science",
        ("what is a black hole", "event horizon", "hawking radiation"),
        "A black hole is a region of spacetime where gravity is so strong that nothing - not even light - can escape past its event horizon. Stellar black holes form when massive stars collapse at the end of their life."
    ),
    KnowledgeCard(
        "sci_solar_system", "science",
        ("planets in solar system", "order of planets", "solar system facts"),
        "Our Solar System has 8 planets orbiting the Sun: Mercury, Venus, Earth, Mars (rocky inner worlds), followed by Jupiter, Saturn (gas giants), and Uranus, Neptune (ice giants)."
    ),
    KnowledgeCard(
        "sci_human_brain", "science",
        ("how does human brain work", "neurons and synapses", "brain vs ai"),
        "The human brain contains ~86 billion neurons connected by ~100 trillion synapses, consuming only ~20 watts of power. Artificial neural networks are loosely inspired by synaptic weights, but run on matrix algebra instead of spiking biochemistry."
    ),
    KnowledgeCard(
        "sci_doppler_sound", "science",
        ("what is doppler effect", "why siren pitch changes", "speed of sound"),
        "Sound travels ~343 m/s in dry air at 20C. The Doppler effect shifts frequency higher as a source approaches (compressing wavefronts) and lower as it moves away - used in police radar, weather Doppler, and astronomy."
    ),
    KnowledgeCard(
        "sci_gps_satellites", "science",
        ("how does gps work", "gps trilateration", "satellite navigation"),
        "GPS receivers measure nanosecond time-of-flight delays from 4+ atomic-clock satellites to trilaterate 3D position and clock offset. General and special relativity corrections (~38 microseconds/day) are required to stay accurate."
    ),
    KnowledgeCard(
        "sci_solar_panel", "science",
        ("how do solar panels work", "photovoltaic effect", "solar efficiency"),
        "Solar panels use the photovoltaic effect: photons hit a silicon p-n junction, knocking electrons loose into an electric field to produce DC current. Modern commercial panels convert ~20-23% of sunlight into electricity."
    ),
    KnowledgeCard(
        "sci_fiber_optics", "science",
        ("how does fiber optic work", "total internal reflection", "fiber vs copper"),
        "Fiber-optic cables transmit data as laser light pulses bouncing down ultra-pure glass via total internal reflection, achieving terabit bandwidth over kilometers with zero electromagnetic interference."
    ),
    KnowledgeCard(
        "sci_laser", "science",
        ("what is a laser", "how do lasers work", "coherent light"),
        "LASER stands for Light Amplification by Stimulated Emission of Radiation. Unlike ordinary bulbs, lasers emit coherent, monochromatic, tightly collimated light used in LiDAR, fiber networks, surgery, and cutting."
    ),
    KnowledgeCard(
        "sci_fusion_fission", "science",
        ("nuclear fusion vs fission", "how does the sun shine", "nuclear energy"),
        "Nuclear fission splits heavy atoms (like Uranium-235) to release energy in power plants. Nuclear fusion merges light hydrogen nuclei into helium (powering the Sun), yielding immense clean energy with minimal long-lived waste."
    ),
    KnowledgeCard(
        "sci_greenhouse", "science",
        ("what is greenhouse effect", "climate change carbon dioxide", "global warming"),
        "Greenhouse gases (CO2, methane, water vapor) let incoming sunlight pass through but trap outgoing infrared heat. A natural greenhouse effect keeps Earth livable, while excess fossil-fuel CO2 accelerates global warming."
    ),
    KnowledgeCard(
        "sci_immune_vaccine", "science",
        ("how do vaccines work", "immune system antibodies", "antibiotics vs viruses"),
        "Vaccines train your immune system safely with harmless antigens so memory B/T-cells produce rapid antibodies on real exposure. Note: antibiotics kill bacteria, not viruses like the flu or common cold."
    ),
    KnowledgeCard(
        "sci_earthquakes", "science",
        ("what causes earthquakes", "tectonic plates", "richter scale"),
        "Earthquakes occur when stress built up along sliding or colliding tectonic plate boundaries suddenly snaps along a fault line, releasing seismic P-waves and S-waves measured logarithmically on the moment magnitude scale."
    ),
    KnowledgeCard(
        "sci_magnetism_motor", "science",
        ("how do electric motors work", "electromagnetism faraday", "lorentz force"),
        "Electric motors use the Lorentz force: current flowing through coils inside a magnetic field experiences torque that spins a rotor. Generators run the same physics in reverse via Faraday's law of induction."
    ),
    KnowledgeCard(
        "sci_water_cycle", "science",
        ("what is water cycle", "evaporation condensation", "how rain forms"),
        "Solar heat evaporates ocean and land water into vapor; rising air cools and condenses vapor around dust nuclei into clouds, falling as rain or snow and flowing back through rivers and groundwater."
    ),
    KnowledgeCard(
        "sci_periodic_table", "science",
        ("periodic table elements", "atoms protons electrons", "atomic number"),
        "The periodic table organizes elements by atomic number (proton count). Columns (groups) share outer valence electron counts, giving elements similar chemical bonding behavior - from reactive alkali metals to inert noble gases."
    ),
    KnowledgeCard(
        "sci_states_matter", "science",
        ("states of matter", "solid liquid gas plasma", "what is plasma"),
        "Matter commonly exists as solid (fixed shape/volume), liquid (flows, fixed volume), gas (fills container), and plasma (superheated ionized gas conducting electricity - found in lightning, neon signs, and stars)."
    ),

    # =========================================================================
    # 9. COMPUTING, NETWORKING, EMBEDDED & MATH (20 CARDS)
    # =========================================================================
    KnowledgeCard(
        "tech_wifi_vs_ble", "cs",
        ("wifi vs bluetooth", "ble vs classic bluetooth", "when to use ble"),
        "Wi-Fi delivers high throughput (tens-hundreds of Mbps) at higher power (~100-300 mA). Bluetooth Low Energy (BLE) trades speed for ultra-low power (~5-15 mA), ideal for phone-to-ESP32 telemetry via GATT characteristics."
    ),
    KnowledgeCard(
        "tech_http_dns", "cs",
        ("how does internet work", "what is dns", "http vs https"),
        "DNS translates human domain names into IP addresses. HTTP fetches web resources via GET/POST requests, while HTTPS wraps HTTP in TLS encryption so passwords and data cannot be read or tampered with in transit."
    ),
    KnowledgeCard(
        "tech_sql_nosql", "cs",
        ("sql vs nosql", "what is a database", "relational database"),
        "SQL databases (PostgreSQL, SQLite) store structured rows in strict relational tables with ACID transactions. NoSQL databases (MongoDB, Redis) store flexible JSON documents or key-value pairs for horizontal scale."
    ),
    KnowledgeCard(
        "tech_cpu_gpu_npu", "cs",
        ("cpu vs gpu vs npu", "why gpus are good for ai", "what is an npu"),
        "CPUs have a few fast cores for complex branching logic. GPUs pack thousands of parallel ALU cores ideal for matrix multiplications in deep learning. NPUs/TPUs are specialized silicon accelerators built purely for low-power tensor math."
    ),
    KnowledgeCard(
        "tech_docker", "cs",
        ("what is docker", "containers vs virtual machines", "what is a container"),
        "Docker packages an app and all its dependencies into a lightweight portable container sharing the host OS kernel - starting in milliseconds without the heavy RAM overhead of a full Virtual Machine."
    ),
    KnowledgeCard(
        "tech_cybersecurity", "cs",
        ("how to stay safe online", "what is phishing", "two factor authentication 2fa"),
        "Strong cybersecurity basics: use unique passwords with a password manager, enable 2FA/passkeys, verify sender domains against phishing links, keep OS/firmware patched, and follow least-privilege access."
    ),
    KnowledgeCard(
        "tech_iot_edge", "cs",
        ("what is edge ai", "iot vs edge computing", "why run ai on edge"),
        "Edge AI runs machine learning directly on local microcontrollers or gateways instead of the cloud - cutting latency to milliseconds, saving bandwidth, working offline, and keeping raw sensor data private."
    ),
    KnowledgeCard(
        "tech_rest_api", "cs",
        ("what is an api", "what is rest api", "json api"),
        "An API (Application Programming Interface) defines structured rules for software components to talk. REST APIs exchange JSON payloads over HTTP verbs (GET, POST, PUT, DELETE) with stateless endpoints."
    ),
    KnowledgeCard(
        "tech_compiler_interp", "cs",
        ("compiler vs interpreter", "how does c++ compile", "why is c++ fast"),
        "A compiler (like GCC/Clang) translates C++ directly into native machine instructions ahead of time for maximum speed on ESP32. An interpreter (like Python) executes bytecode line-by-line for rapid prototyping."
    ),
    KnowledgeCard(
        "tech_open_source", "cs",
        ("what is open source", "mit license vs gpl", "open source software"),
        "Open-source software shares its source code publicly so anyone can inspect, modify, and improve it. Permissive licenses (MIT, Apache-2.0) allow commercial reuse; copyleft licenses (GPL) require derivative works to stay open."
    ),
    KnowledgeCard(
        "tech_cloud_vs_edge", "cs",
        ("cloud vs edge", "local ai vs cloud ai", "offline ai benefits"),
        "Cloud AI offers massive 100B+ models but needs internet, costs per token, and adds network delay. Local Edge AI (like BlackBox-NanoLM) runs zero-cost, private, and instant on-device - even inside tunnels or remote roads."
    ),
    KnowledgeCard(
        "emb_can_bus", "embedded",
        ("what is can bus", "how does can bus work", "automotive can protocol"),
        "CAN (Controller Area Network) is a differential 2-wire (CANH/CANL) automotive bus built for noisy engine bays. ECUs broadcast prioritized message IDs with hardware CRC error checking and non-destructive arbitration."
    ),
    KnowledgeCard(
        "emb_rtos_freertos", "embedded",
        ("what is freertos", "rtos vs bare metal", "esp32 dual core tasks"),
        "FreeRTOS is a real-time OS scheduler built into ESP-IDF/Arduino-ESP32. It runs prioritized tasks across Core 0 (BLE/Wi-Fi radio) and Core 1 (user loop/AI) using queues, mutexes, and hardware tick timers."
    ),
    KnowledgeCard(
        "emb_dma_isr", "embedded",
        ("what is dma", "interrupt service routine isr", "iram attr esp32"),
        "An ISR handles urgent hardware events immediately - keep it short and never call Serial/malloc inside it. DMA transfers sensor or SPI/I2C data straight to RAM without stalling the CPU."
    ),
    KnowledgeCard(
        "emb_pcb_decoupling", "embedded",
        ("decoupling capacitor", "why 0.1uf capacitor", "esp32 brownout fix"),
        "Place 100 nF ceramic decoupling capacitors right next to IC VCC/GND pins to suppress high-frequency switching noise, plus a 10-47 uF bulk cap near ESP32 power rails to prevent brownout resets during BLE/Wi-Fi bursts."
    ),
    KnowledgeCard(
        "math_fibonacci", "math",
        ("fibonacci sequence", "golden ratio", "what is fibonacci"),
        "The Fibonacci sequence starts 0, 1, 1, 2, 3, 5, 8, 13, 21... where each number is the sum of the two before it. The ratio of consecutive terms converges to the Golden Ratio phi ~ 1.61803."
    ),
    KnowledgeCard(
        "math_logarithms", "math",
        ("what is a logarithm", "log base 2", "natural log ln"),
        "A logarithm asks: what power turns base b into x? Since 2^10 = 1024, log2(1024) = 10. Logs turn multiplication into addition, measure bits of information, and compress huge dynamic ranges like decibels."
    ),
    KnowledgeCard(
        "math_compound_int", "math",
        ("compound interest formula", "how does compound interest work", "rule of 72"),
        "Compound interest grows exponentially: A = P * (1 + r/n)^(n*t). Quick mental trick - the Rule of 72: divide 72 by the annual interest rate (%) to estimate how many years it takes to double your money."
    ),
    KnowledgeCard(
        "math_trigonometry", "math",
        ("sin cos tan", "trigonometry basics", "sohcahtoa"),
        "In a right triangle, SOH-CAH-TOA gives sin = Opp/Hyp, cos = Adj/Hyp, tan = Opp/Adj. Trig powers 3D graphics, IMU tilt angles (atan2), AC waveforms, and Fourier transforms."
    ),
    KnowledgeCard(
        "math_probability", "math",
        ("probability basics", "independent events", "expected value"),
        "Probability P(A) lies in [0, 1]. For independent events, P(A and B) = P(A) * P(B). Expected value E[X] is the probability-weighted average outcome - central to risk analysis and ML loss functions."
    ),

    # =========================================================================
    # 10. CONVERSATIONAL, HACKATHON, DEBUGGING & PRODUCTIVITY (16 CARDS)
    # =========================================================================
    KnowledgeCard(
        "chat_are_you_chatgpt", "chat",
        ("are you chatgpt", "chatgpt vs you", "are you better than chatgpt"),
        "I am BlackBox-NanoLM - a custom open-source 501K-param Transformer + 175-card semantic RAG running 100% offline on your ESP32! Cloud ChatGPT knows way more world trivia, but I read real car sensors live with zero internet!"
    ),
    KnowledgeCard(
        "chat_fun_fact", "chat",
        ("fun fact", "tell me a fact", "interesting fact", "random fact"),
        "Fun fact: The Apollo 11 guidance computer had 74 KB of ROM and 4 KB of RAM at 2 MHz. Your tiny ESP32 running BlackBox-NanoLM has ~100x more RAM, 120x faster clock, and runs neural networks live!"
    ),
    KnowledgeCard(
        "chat_riddle", "chat",
        ("tell me a riddle", "give me a riddle", "brain teaser"),
        "Riddle: I have cities but no houses, forests but no trees, and water but no fish. What am I? ... A map! Want another challenge? Try asking me a math calculation like '384 * 29'!"
    ),
    KnowledgeCard(
        "chat_quote", "chat",
        ("quote of the day", "inspirational quote", "famous quote"),
        "Quote: 'Simplicity is prerequisite for reliability.'  -  Edsger W. Dijkstra. Clean architecture and small, verified steps beat bloated complexity every single time."
    ),
    KnowledgeCard(
        "chat_bored", "chat",
        ("i am bored", "bored", "entertain me", "what should i do"),
        "Let's test the hardware! Try 'ai benchmark' to race my 5-Engine X-AI + NanoLM, ask 'gpt tell me a joke', throw a math problem like '(13.8 * 6.5) + 12', or trigger a sensor check with 'full report'!"
    ),
    KnowledgeCard(
        "chat_study_tips", "chat",
        ("study tips", "how to study effectively", "exam preparation tips"),
        "Top evidence-backed study habits: active recall (quiz yourself without looking), spaced repetition across days, teaching concepts aloud in simple words (Feynman technique), and 25-minute focused Pomodoro blocks."
    ),
    KnowledgeCard(
        "chat_hackathon_tips", "chat",
        ("hackathon tips", "how to win a hackathon", "pitching tips"),
        "Winning hackathon formula: 1) Lead with the real-world problem in 15 seconds, 2) Show a live working hardware/software demo early, 3) Share hard measured numbers (latency, Flash, accuracy), and 4) Explain why offline edge matters."
    ),
    KnowledgeCard(
        "chat_debug_tips", "chat",
        ("debugging tips", "how to debug code", "fix bugs faster"),
        "Debug systematically: reproduce the bug reliably, read the exact first error line, bisect by isolating one module at a time, print/log inputs and invariants, and verify assumptions instead of guessing."
    ),
    KnowledgeCard(
        "chat_code_quality", "chat",
        ("clean code tips", "coding best practices", "good programming habits"),
        "Write clear names, keep functions short with one responsibility, avoid magic numbers, handle edge cases (NaN, null, buffer bounds), avoid heap fragmentation on MCUs, and test changes right away."
    ),
    KnowledgeCard(
        "chat_focus_tips", "chat",
        ("how to focus", "stop procrastination", "productivity tips"),
        "Beat procrastination with the 5-minute rule: commit to working for just 5 minutes on the smallest concrete sub-task, silence phone notifications, and keep one tab/editor open until that milestone ships."
    ),
    KnowledgeCard(
        "chat_career_ai", "chat",
        ("how to learn ai", "edge ai roadmap", "tinyml career"),
        "Great Edge AI roadmap: master Python + NumPy linear algebra, learn C/C++ memory discipline, build real sensor projects on ESP32/STM32, study quantization (INT8/INT4) & ONNX/TFLM, and document measured benchmarks on GitHub."
    ),
    KnowledgeCard(
        "chat_math_help", "chat",
        ("can you do math", "calculator", "calculate", "math converter"),
        "Yes! I have a built-in exact C++ calculator & unit converter - no AI guessing! Try '384 * 29', '(12.5 + 3.5) * 4', 'sqrt(144)', '2^10', '100 c to f', '212 f to c', or '100 km to miles'."
    ),
    KnowledgeCard(
        "math_unit_conv", "math",
        ("celsius to fahrenheit formula", "km to miles formula", "unit conversion formula"),
        "Quick formulas: F = C * 9/5 + 32, C = (F - 32) * 5/9, miles = km * 0.621371, Watts = Volts * Amps. You can also type '100 c to f' or '100 km to miles' and I will compute it live!"
    ),
    KnowledgeCard(
        "tech_5g_radio", "cs",
        ("what is 5g", "radio waves frequency", "wireless spectrum"),
        "5G combines low-band (wide coverage), mid-band (balanced speed/range), and mmWave high-band (multi-Gbps short range) using massive MIMO antennas and beamforming for ultra-low wireless latency."
    ),
    KnowledgeCard(
        "tech_regex", "cs",
        ("what is regex", "regular expressions", "pattern matching"),
        "Regular expressions (regex) are concise pattern strings for searching and validating text - like \d+ for digits or ^start for line beginnings. Great on PCs; on ESP32 prefer lightweight manual parsers to save Flash/RAM."
    ),
    KnowledgeCard(
        "tech_blockchain", "cs",
        ("what is blockchain", "how does blockchain work", "cryptographic hash chain"),
        "A blockchain is an append-only ledger where each block stores transactions plus the cryptographic hash (e.g. SHA-256) of the previous block, making historical tampering immediately detectable across distributed nodes."
    ),

    # =========================================================================
    # 11. WORLD & INDIA GENERAL KNOWLEDGE, LEADERS & PIONEERS (30 CARDS)
    # =========================================================================
    KnowledgeCard(
        "gk_narendra_modi", "gk",
        ("who is narendra modi", "narendra modi", "prime minister of india", "pm modi"),
        "Narendra Modi is an Indian politician who has served as the Prime Minister of India since May 2014 (re-elected in 2019 and 2024). Previously he served as Chief Minister of Gujarat from 2001 to 2014."
    ),
    KnowledgeCard(
        "gk_india_facts", "gk",
        ("about india", "capital of india", "india facts", "indian constitution"),
        "India is the world's most populous democracy with 28 states and 8 union territories; its capital is New Delhi. Known for its rich cultural diversity, IT & space industries, and the world's longest written constitution (adopted 1950)."
    ),
    KnowledgeCard(
        "gk_isro", "gk",
        ("what is isro", "chandrayaan", "mangalyaan", "indian space agency"),
        "ISRO (Indian Space Research Organisation), founded in 1969 and headquartered in Bengaluru, is India's national space agency. Famous milestones include Mars Orbiter Mission (Mangalyaan), Chandrayaan-3's historic lunar south-pole landing, and Aditya-L1."
    ),
    KnowledgeCard(
        "gk_apj_kalam", "gk",
        ("who is apj abdul kalam", "abdul kalam", "missile man of india"),
        "Dr. A. P. J. Abdul Kalam (1931-2015) was an Indian aerospace scientist known as the 'Missile Man of India' for his work at DRDO and ISRO, and served as the 11th President of India (2002-2007), inspiring millions of students."
    ),
    KnowledgeCard(
        "gk_mahatma_gandhi", "gk",
        ("who is mahatma gandhi", "gandhi", "father of the nation india"),
        "Mahatma Gandhi (1869-1948) led India's independence movement against British rule through non-violent civil disobedience (Satyagraha), inspiring civil rights leaders worldwide including Martin Luther King Jr. and Nelson Mandela."
    ),
    KnowledgeCard(
        "gk_einstein", "gk",
        ("who is albert einstein", "albert einstein", "einstein"),
        "Albert Einstein (1879-1955) was a German-born theoretical physicist who developed special and general relativity (E = mc^2) and won the 1921 Nobel Prize in Physics for explaining the photoelectric effect."
    ),
    KnowledgeCard(
        "gk_nikola_tesla", "gk",
        ("who is nikola tesla", "nikola tesla", "tesla inventor"),
        "Nikola Tesla (1856-1943) was a Serbian-American electrical engineer and inventor who pioneered alternating current (AC) induction motors, polyphase power distribution, and the Tesla coil."
    ),
    KnowledgeCard(
        "gk_isaac_newton", "gk",
        ("who is isaac newton", "sir isaac newton", "newton"),
        "Sir Isaac Newton (1643-1727) formulated the three laws of motion, universal gravitation, and co-invented calculus in his landmark 1687 book Principia Mathematica, laying the foundation of classical physics."
    ),
    KnowledgeCard(
        "gk_alan_turing", "gk",
        ("who is alan turing", "alan turing", "turing test", "turing machine"),
        "Alan Turing (1912-1954) was a British mathematician and father of theoretical computer science and AI. He formalized computation (Turing machine), helped crack the Enigma code in WWII, and proposed the Turing Test."
    ),
    KnowledgeCard(
        "gk_ada_lovelace", "gk",
        ("who is ada lovelace", "ada lovelace", "first computer programmer"),
        "Ada Lovelace (1815-1852) wrote the first published algorithm intended for Charles Babbage's Analytical Engine and envisioned that computers could go beyond arithmetic to compose music and manipulate symbols."
    ),
    KnowledgeCard(
        "gk_marie_curie", "gk",
        ("who is marie curie", "marie curie", "radioactivity discoverer"),
        "Marie Curie (1867-1934) was a physicist and chemist who discovered polonium and radium and remains the only person to win Nobel Prizes in two different sciences (Physics 1903, Chemistry 1911)."
    ),
    KnowledgeCard(
        "gk_stephen_hawking", "gk",
        ("who is stephen hawking", "stephen hawking", "brief history of time"),
        "Stephen Hawking (1942-2018) was a British theoretical cosmologist renowned for predicting Hawking radiation from black holes and authoring the bestseller 'A Brief History of Time' while living with ALS."
    ),
    KnowledgeCard(
        "gk_cv_raman", "gk",
        ("who is cv raman", "raman effect", "indian nobel physicist"),
        "Sir C. V. Raman (1888-1970) was an Indian physicist who won the 1930 Nobel Prize in Physics for discovering the Raman Effect (inelastic scattering of light by molecules), celebrated annually on National Science Day (Feb 28)."
    ),
    KnowledgeCard(
        "gk_ramanujan", "gk",
        ("who is ramanujan", "srinivasa ramanujan", "1729 hardy ramanujan"),
        "Srinivasa Ramanujan (1887-1920) was a self-taught Indian mathematical genius who made extraordinary contributions to number theory, infinite series, and partition functions. 1729 is the famous Hardy-Ramanujan taxicab number."
    ),
    KnowledgeCard(
        "gk_steve_jobs", "gk",
        ("who is steve jobs", "steve jobs", "apple founder"),
        "Steve Jobs (1955-2011) co-founded Apple Inc. and Pixar, driving iconic consumer electronics including the Macintosh, iPod, iPhone, and iPad through obsessive focus on industrial design and simplicity."
    ),
    KnowledgeCard(
        "gk_elon_musk", "gk",
        ("who is elon musk", "elon musk", "spacex tesla ceo"),
        "Elon Musk is a technology entrepreneur and CEO of SpaceX and Tesla, known for commercial reusable rockets (Falcon 9, Starship), mass-market electric vehicles, Starlink satellite internet, and Neuralink."
    ),
    KnowledgeCard(
        "gk_linus_torvalds", "gk",
        ("who is linus torvalds", "linus torvalds", "creator of linux and git"),
        "Linus Torvalds is a Finnish-American software engineer who created both the Linux operating system kernel (1991) and the Git version control system (2005) - two pillars of modern computing."
    ),
    KnowledgeCard(
        "gk_apollo_11", "gk",
        ("apollo 11", "moon landing", "neil armstrong", "first man on moon"),
        "On July 20, 1969, NASA's Apollo 11 mission landed Neil Armstrong and Buzz Aldrin on the Moon while Michael Collins orbited above - guided by a 74 KB ROM Apollo Guidance Computer."
    ),
    KnowledgeCard(
        "gk_world_war_2", "gk",
        ("world war 2", "ww2", "when was world war ii"),
        "World War II (1939-1945) was a global conflict between the Allies and Axis powers that reshaped world geopolitics, accelerated radar, rocketry, and early computing, and led to the creation of the United Nations."
    ),
    KnowledgeCard(
        "gk_continents_oceans", "gk",
        ("continents and oceans", "how many continents", "largest ocean"),
        "Earth has 7 continents (Asia, Africa, North America, South America, Antarctica, Europe, Australia) and 5 oceans (Pacific - the largest, Atlantic, Indian, Southern, and Arctic)."
    ),
    KnowledgeCard(
        "gk_mount_everest", "gk",
        ("mount everest", "tallest mountain", "highest peak on earth"),
        "Mount Everest in the Himalayas (Nepal/Tibet border) is Earth's highest mountain above sea level at 8,848.86 meters (29,031.7 ft), first summited by Edmund Hillary and Tenzing Norgay in 1953."
    ),
    KnowledgeCard(
        "gk_taj_mahal", "gk",
        ("taj mahal", "where is taj mahal", "seven wonders"),
        "The Taj Mahal is an ivory-white marble mausoleum in Agra, India, commissioned in 1632 by Mughal Emperor Shah Jahan in memory of Mumtaz Mahal, and is a UNESCO World Heritage Site and New Seven Wonder."
    ),
    KnowledgeCard(
        "gk_pyramids", "gk",
        ("pyramids of giza", "great pyramid", "egyptian pyramids"),
        "The Great Pyramid of Giza in Egypt, built around 2570 BCE for Pharaoh Khufu using ~2.3 million limestone blocks, is the oldest and only surviving Wonder of the Ancient World."
    ),
    KnowledgeCard(
        "gk_un_who", "gk",
        ("what is united nations", "what is who", "un headquarters"),
        "The United Nations (UN), founded in 1945 and headquartered in New York, promotes international peace and cooperation across 193 member states; WHO (World Health Organization) leads global public health from Geneva."
    ),
    KnowledgeCard(
        "gk_cricket", "gk",
        ("what is cricket", "cricket rules", "ipl cricket", "world cup cricket"),
        "Cricket is a bat-and-ball sport played between two 11-player teams across Tests (5 days), ODIs (50 overs), and T20s (20 overs). Batters score runs while bowlers aim to take 10 wickets."
    ),
    KnowledgeCard(
        "gk_football", "gk",
        ("what is football", "soccer rules", "fifa world cup"),
        "Association football (soccer) is the world's most popular sport: two 11-player teams play two 45-minute halves trying to score goals without using hands (except goalkeepers inside the penalty box)."
    ),
    KnowledgeCard(
        "gk_chess", "gk",
        ("what is chess", "chess rules", "checkmate", "grandmaster"),
        "Chess is an 8x8 strategy board game with 16 pieces per side (king, queen, rooks, bishops, knights, pawns). The goal is checkmate - trapping the opponent's king with no legal escape. Originated from ancient Indian Chaturanga!"
    ),
    KnowledgeCard(
        "gk_olympics", "gk",
        ("what are olympics", "olympic games", "five olympic rings"),
        "The Olympic Games are international multi-sport competitions held every 4 years (alternating Summer and Winter every 2 years). The five interlocking rings represent the five inhabited continents united by sport."
    ),
    KnowledgeCard(
        "gk_karnataka_bengaluru", "gk",
        ("about karnataka", "about bengaluru", "silicon valley of india"),
        "Karnataka is a state in southwestern India whose capital, Bengaluru, is known as the 'Silicon Valley of India' for its global software, AI, aerospace, and semiconductor ecosystem, alongside historic heritage like Mysuru and Hampi."
    ),
    KnowledgeCard(
        "gk_dinosaurs", "gk",
        ("what happened to dinosaurs", "dinosaurs extinction", "chicxulub asteroid"),
        "Non-avian dinosaurs ruled Earth for ~165 million years until ~66 million years ago, when the ~10 km Chicxulub asteroid struck Mexico's Yucatan Peninsula, triggering global firestorms and an impact winter. Birds are their living descendants!"
    ),

    # =========================================================================
    # 12. SCI-FI, POP SCIENCE & EVERYDAY "HOW THINGS WORK" (35 CARDS)
    # =========================================================================
    KnowledgeCard(
        "scifi_time_machine", "science",
        ("what is time machine", "what is timemachine", "time machine", "is time travel possible", "time travel"),
        "A time machine is a hypothetical device for traveling through time. Forward time travel is real via Einstein's relativity (moving near light speed or near massive gravity slows your clock), while backward time travel via wormholes remains purely theoretical and faces paradoxes."
    ),
    KnowledgeCard(
        "scifi_aliens_fermi", "science",
        ("are aliens real", "fermi paradox", "extraterrestrial life"),
        "The Fermi Paradox asks: with billions of Earth-like planets in our galaxy, why haven't we detected alien civilizations yet? Possibilities include vast interstellar distances, rare complex life, or signals we don't yet know how to read."
    ),
    KnowledgeCard(
        "scifi_multiverse", "science",
        ("what is multiverse", "parallel universes", "many worlds"),
        "The multiverse hypothesis proposes our universe may be one of many universes - arising in cosmic inflation models or quantum mechanics' Many-Worlds interpretation. It remains untested and outside current direct observation."
    ),
    KnowledgeCard(
        "scifi_dark_matter", "science",
        ("what is dark matter", "dark energy", "universe composition"),
        "Visible normal matter makes up only ~5% of the universe. ~27% is invisible Dark Matter (detected by its gravitational pull holding galaxies together) and ~68% is Dark Energy driving the universe's accelerating expansion."
    ),
    KnowledgeCard(
        "scifi_antimatter", "science",
        ("what is antimatter", "positron", "matter antimatter annihilation"),
        "Antimatter consists of antiparticles with opposite electric charge (e.g. positrons vs electrons). When matter meets antimatter, they annihilate completely into pure gamma-ray energy via E = mc^2 - used safely in medical PET scans."
    ),
    KnowledgeCard(
        "scifi_superconductor", "science",
        ("what is superconductor", "maglev train", "zero resistance"),
        "Superconductors conduct electricity with literally zero electrical resistance below a critical temperature and expel magnetic fields (Meissner effect), enabling MRI magnets, particle accelerators, and frictionless maglev trains."
    ),
    KnowledgeCard(
        "scifi_crispr", "science",
        ("what is crispr", "gene editing", "cas9 dna"),
        "CRISPR-Cas9 is a molecular 'genetic scissors' adapted from bacterial immunity that lets scientists precisely cut, repair, or edit specific DNA sequences - transforming medicine, agriculture, and genetic disease research."
    ),
    KnowledgeCard(
        "scifi_nanotech", "science",
        ("what is nanotechnology", "nanomaterials", "graphene"),
        "Nanotechnology engineers matter at the 1-100 nanometer scale (a human hair is ~80,000 nm wide), unlocking extraordinary materials like 1-atom-thick graphene, targeted drug delivery nanoparticles, and 3nm computer chips."
    ),
    KnowledgeCard(
        "scifi_robotics", "tech",
        ("what is robotics", "humanoid robot", "how do robots work"),
        "Robotics integrates sensing (cameras, LiDAR, IMUs), real-time AI planning/control, and actuation (motors, servos) so machines can perceive and act autonomously in factories, hospitals, space rovers, and homes."
    ),
    KnowledgeCard(
        "scifi_self_driving", "automotive",
        ("how do self driving cars work", "autonomous vehicle", "adas levels"),
        "Autonomous vehicles fuse cameras, radar, LiDAR, and ultrasonic sensors to build a 3D map, predict nearby road users, and control steering/braking via SAE Levels 0-5 (Level 2 = lane+cruise assist; Level 5 = full autonomy anywhere)."
    ),
    KnowledgeCard(
        "scifi_vr_ar", "tech",
        ("vr vs ar", "virtual reality", "augmented reality", "metaverse"),
        "Virtual Reality (VR) immerses you in a fully digital 3D world via a headset, while Augmented Reality (AR) overlays digital info onto the real world through glasses or phone cameras."
    ),
    KnowledgeCard(
        "scifi_3d_printing", "tech",
        ("how does 3d printing work", "fdm vs sla", "additive manufacturing"),
        "3D printing builds physical objects layer-by-layer from a digital STL/G-code model. FDM melts plastic filament (PLA/PETG) through a heated nozzle; SLA cures liquid resin with UV light for ultra-fine detail."
    ),
    KnowledgeCard(
        "how_airplanes_fly", "science",
        ("how do airplanes fly", "aerodynamic lift", "bernoulli principle wings"),
        "Airplanes fly by balancing four forces: Thrust (engines) overcomes Drag, while curved/angled wings deflect air downward (Newton's 3rd law + Bernoulli pressure difference) to generate upward Lift overcoming Weight."
    ),
    KnowledgeCard(
        "how_submarines_work", "science",
        ("how do submarines work", "ballast tanks", "archimedes buoyancy"),
        "Submarines dive and surface using ballast tanks: flooding tanks with seawater increases density to sink, while blowing compressed air forces water out to restore buoyancy (Archimedes' principle)."
    ),
    KnowledgeCard(
        "how_microwave_works", "science",
        ("how does a microwave work", "magnetron", "microwave oven heating"),
        "A microwave oven's magnetron emits 2.45 GHz electromagnetic waves that cause polar water molecules inside food to oscillate rapidly, generating heat directly inside the food via dielectric friction."
    ),
    KnowledgeCard(
        "how_fridge_ac_works", "science",
        ("how does ac work", "how does refrigerator work", "heat pump refrigerant"),
        "Refrigerators and ACs move heat from inside to outside using a refrigerant cycle: a compressor pressurizes gas, condenser coils release heat outside, an expansion valve drops pressure, and evaporator coils absorb indoor heat."
    ),
    KnowledgeCard(
        "how_touchscreen_works", "tech",
        ("how does touchscreen work", "capacitive touchscreen", "phone screen touch"),
        "Modern phone screens use a transparent grid of capacitive electrodes (ITO). Because your finger conducts tiny electrical charge, touching the glass locally changes capacitance, letting the controller pinpoint X/Y coordinates."
    ),
    KnowledgeCard(
        "how_camera_works", "tech",
        ("how does digital camera work", "cmos sensor", "megapixels aperture"),
        "A camera lens focuses light onto a CMOS image sensor made of millions of microscopic photodiodes with red/green/blue Bayer filters, converting photons into electrical voltages digitized into RGB pixel arrays."
    ),
    KnowledgeCard(
        "how_wifi_router_works", "tech",
        ("how does wifi work", "2.4 ghz vs 5 ghz wifi", "wifi router"),
        "Wi-Fi encodes digital packets onto 2.4 GHz or 5/6 GHz radio waves using OFDM modulation. 2.4 GHz travels farther through walls; 5 GHz delivers higher speeds with less interference over shorter range."
    ),
    KnowledgeCard(
        "how_speakers_work", "science",
        ("how do speakers work", "microphone vs speaker", "sound waves"),
        "A speaker passes varying audio current through a voice coil inside a permanent magnet, vibrating a paper/polymer cone back and forth to push air pressure waves that your ears hear as sound."
    ),
    KnowledgeCard(
        "how_dreams_work", "science",
        ("why do we dream", "rem sleep", "lucid dreaming"),
        "Most vivid dreams happen during REM (Rapid Eye Movement) sleep when the brain's visual and emotional circuits stay highly active while muscles relax - helping consolidate memories, process emotions, and rehearse problem-solving."
    ),
    KnowledgeCard(
        "how_caffeine_works", "science",
        ("how does coffee work", "how does caffeine work", "adenosine"),
        "Caffeine doesn't create energy - it temporarily blocks adenosine receptors in your brain that normally signal drowsiness. Its half-life is ~5 hours, so late-day coffee can disrupt deep sleep."
    ),
    KnowledgeCard(
        "how_evolution_works", "science",
        ("what is evolution", "natural selection", "charles darwin"),
        "Charles Darwin's theory of evolution by natural selection explains how species change over generations: random genetic variations that improve survival and reproduction get passed down more frequently."
    ),
    KnowledgeCard(
        "how_human_heart", "science",
        ("how does human heart work", "heart rate bpm", "blood circulation"),
        "The human heart is a 4-chamber muscular pump beating ~60-100 times per minute (~100,000 times/day), pumping oxygen-poor blood to the lungs and oxygen-rich blood through arteries to the entire body."
    ),
    KnowledgeCard(
        "how_lightning_works", "science",
        ("what causes lightning", "thunder and lightning", "why thunder comes after"),
        "Ice crystals colliding inside storm clouds separate electrical charges until millions of volts discharge as lightning, heating air to ~30,000C to create a shockwave (thunder). Count seconds between flash and thunder / 3 = distance in km!"
    ),
    KnowledgeCard(
        "how_rainbow_works", "science",
        ("how do rainbows form", "why rainbow has 7 colors", "dispersion of light"),
        "Rainbows form when sunlight enters raindrop spheres, refracts (bends), reflects off the back inner surface, and exits - dispersing white light by wavelength into Violet through Red (ROYGBIV)."
    ),
    KnowledgeCard(
        "how_magnets_work", "science",
        ("how do magnets work", "magnetic poles", "ferromagnetism"),
        "Magnetism arises from aligned electron spins inside ferromagnetic atoms (iron, nickel, cobalt) forming magnetic domains. Opposite poles (N-S) attract, like poles repel, and cutting a magnet always yields two smaller dipoles."
    ),
    KnowledgeCard(
        "how_satellites_orbit", "science",
        ("how do satellites stay in orbit", "orbital velocity", "geostationary orbit"),
        "Satellites stay in orbit by falling around Earth so fast (~7.8 km/s in Low Earth Orbit) that Earth's curved surface drops away at the exact same rate gravity pulls them down!"
    ),
    KnowledgeCard(
        "how_voice_assistants", "ai",
        ("how does siri alexa work", "speech to text", "wake word detection"),
        "Voice assistants use a tiny on-device wake-word neural net ('Hey Google/Siri'), then run Automatic Speech Recognition (ASR) to convert audio to text, an LLM/NLP intent engine, and Text-To-Speech (TTS) to reply."
    ),
    KnowledgeCard(
        "how_llm_hallucination", "ai",
        ("why do ai hallucinate", "what is hallucination in ai", "prevent ai hallucination"),
        "LLMs predict the most plausible next token rather than checking a truth database, so when asked about unknown facts they can confidently invent answers. Retrieval-Augmented Generation (RAG) + confidence thresholds prevent hallucinations!"
    ),
    KnowledgeCard(
        "how_fine_tuning_lora", "ai",
        ("what is fine tuning", "what is lora", "rag vs fine tuning"),
        "Fine-tuning updates model weights on domain data; LoRA freezes base weights and trains tiny low-rank adapter matrices to save VRAM. Use RAG for updatable facts (like BlackBox's vault) and fine-tuning for style/skills."
    ),
    KnowledgeCard(
        "how_encryption_https", "cs",
        ("public key vs private key", "asymmetric encryption", "end to end encryption"),
        "Asymmetric encryption (RSA/ECC) uses a public key anyone can encrypt with and a secret private key only the receiver holds. HTTPS uses it to safely exchange a fast symmetric AES session key."
    ),
    KnowledgeCard(
        "how_qr_code_works", "tech",
        ("how do qr codes work", "reed solomon error correction", "qr code"),
        "QR codes encode URLs or text as 2D binary modules with three corner finder squares for orientation and Reed-Solomon error correction - so they still scan cleanly even if up to 30% of the code is scratched or dirty."
    ),
    KnowledgeCard(
        "how_gps_maps_route", "cs",
        ("how does google maps find shortest path", "dijkstra algorithm", "a star pathfinding"),
        "Navigation apps model roads as weighted graphs (travel time = edge weight) and run A* or Contraction Hierarchies (accelerated Dijkstra's algorithm) with live traffic speeds to compute optimal routes in milliseconds."
    ),
    KnowledgeCard(
        "how_money_inflation", "gk",
        ("what is inflation", "gdp meaning", "supply and demand"),
        "Inflation is the gradual rise in general prices (reducing each unit of currency's purchasing power) when money supply or demand outpaces goods supply. GDP measures the total value of goods and services produced by a country."
    ),


    # --- v4 High-Value Offline Knowledge Expansion ---
    KnowledgeCard(
        'auto_white_smoke', 'auto',
        ('white smoke from exhaust', 'why is white smoke coming from car exhaust', 'thick white exhaust smoke'),
        'Thin white vapor on a cold morning is normal condensation. Thick, sweet-smelling white smoke means coolant is burning inside the cylinders - usually a blown head gasket, cracked cylinder head, or cracked engine block. Stop driving to prevent severe engine damage.'
    ),
    KnowledgeCard(
        'auto_black_smoke', 'auto',
        ('black smoke from exhaust', 'why is black smoke coming from exhaust', 'dark exhaust smoke'),
        'Black exhaust smoke means the engine is running too rich (burning excess fuel). Common causes: clogged air filter, leaking fuel injector, faulty MAF or O2 sensor, or high fuel pressure. Check air filter first and scan OBD-II fuel trim codes.'
    ),
    KnowledgeCard(
        'auto_blue_smoke', 'auto',
        ('blue smoke from exhaust', 'grey blue exhaust smoke', 'burning oil smoke'),
        'Blue or bluish-grey exhaust smoke means engine oil is leaking into the combustion chamber and burning. Common causes: worn piston rings, worn valve stem seals, or a failing turbocharger oil seal. Check your oil level immediately.'
    ),
    KnowledgeCard(
        'auto_turbocharger', 'auto',
        ('what is a turbocharger', 'what is turbocharger', 'how does a turbo work', 'turbocharger explained'),
        'A turbocharger uses hot exhaust gases to spin a turbine connected to an intake compressor, forcing dense compressed air into the cylinders. More air allows more fuel, boosting horsepower and torque from a smaller engine.'
    ),
    KnowledgeCard(
        'auto_supercharger', 'auto',
        ('what is a supercharger', 'turbocharger vs supercharger', 'how does supercharger work'),
        'A supercharger compresses intake air like a turbocharger, but is driven mechanically by a belt from the crankshaft instead of exhaust gas. It gives instant boost with zero turbo lag, at the cost of slightly lower fuel efficiency.'
    ),
    KnowledgeCard(
        'auto_brakes_squeaking', 'auto',
        ('brakes squeaking', 'why are my brakes squealing', 'brake pad wear noise'),
        'High-pitched brake squealing usually comes from the metal wear-indicator tab warning that brake pads are thin and need replacement. Grinding metal-on-metal means pads are completely worn and damaging the rotor - inspect immediately.'
    ),
    KnowledgeCard(
        'auto_car_wont_start', 'auto',
        ('car wont start', 'engine not starting', 'car does not crank', 'why wont my car start'),
        "If the car clicks or won't crank, check battery voltage (<12.0V = weak/dead) and corroded terminals first. If it cranks strongly but won't fire, suspect fuel pump/empty tank, faulty spark plugs/coils, or a bad crankshaft sensor (P0335)."
    ),
    KnowledgeCard(
        'auto_battery_vs_alternator', 'auto',
        ('dead battery vs bad alternator', 'battery keeps dying', 'how to test alternator'),
        'With the engine off, a healthy 12V battery reads ~12.6V. With the engine running, a healthy alternator charges at 13.8-14.4V. If voltage stays below 13.2V while running (or drops when headlights turn on), the alternator is failing.'
    ),
    KnowledgeCard(
        'auto_clutch_slip', 'auto',
        ('clutch slipping', 'what is clutch slip', 'rpm rises but car doesnt speed up'),
        'Clutch slipping happens when engine RPM rises during acceleration without a matching increase in speed, often with a burning smell. It is caused by a worn clutch friction disc, oil contamination, or a misadjusted clutch actuator.'
    ),
    KnowledgeCard(
        'auto_steering_vib', 'auto',
        ('steering wheel vibrating', 'why does steering shake', 'car shakes at highway speed'),
        'Steering wheel vibration at 80-110 km/h is usually unbalanced front wheels or uneven tire wear. Vibration mainly while braking points to warped front brake rotors. Vibration at idle often indicates worn engine mounts.'
    ),
    KnowledgeCard(
        'auto_obd2_overview', 'auto',
        ('what is obd2', 'what is obd-ii', 'obd2 scanner explained', 'obd port'),
        'OBD-II (On-Board Diagnostics II) is a standardized 16-pin vehicle diagnostic port (mandatory since 1996) that lets scanners read live sensor PIDs (RPM, coolant temp, fuel trim) and Diagnostic Trouble Codes (DTCs like P0300 or P0420).'
    ),
    KnowledgeCard(
        'auto_dtc_p0700', 'auto',
        ('what is p0700', 'dtc p0700', 'transmission control system fault'),
        'OBD-II P0700 indicates a Transmission Control Module (TCM) malfunction request, turning on the Check Engine Light. It is a general alert - use a transmission-capable scanner to read the specific sub-code (solenoid or fluid pressure fault).'
    ),
    KnowledgeCard(
        'auto_dtc_p0505', 'auto',
        ('what is p0505', 'dtc p0505', 'idle air control system fault'),
        'OBD-II P0505 means Idle Air Control (IAC) System Malfunction, causing rough, high, or stalling idle. Common causes: carbon buildup in the throttle body or IAC valve, vacuum leaks, or a failing IAC actuator.'
    ),
    KnowledgeCard(
        'auto_oil_viscosity', 'auto',
        ('engine oil viscosity', 'what does 5w30 mean', 'motor oil numbers explained'),
        "In 5W-30 oil, '5W' is the cold-start winter viscosity (lower flows faster when cold) and '30' is the thickness at 100C operating temperature. Always use the viscosity grade specified in your car's owner manual."
    ),
    KnowledgeCard(
        'auto_timing_belt', 'auto',
        ('timing belt vs timing chain', 'when to replace timing belt', 'what does timing belt do'),
        'The timing belt or chain synchronizes crankshaft and camshaft rotation so valves open at the exact right moment. Rubber timing belts need replacement every 60,000-100,000 km; snapping one in an interference engine can destroy valves and pistons.'
    ),
    KnowledgeCard(
        'auto_regen_braking', 'auto',
        ('what is regenerative braking', 'how does regen braking work', 'ev braking'),
        'Regenerative braking in EVs and hybrids runs the electric drive motor in reverse as a generator during deceleration, converting kinetic energy back into electrical energy to recharge the battery while reducing brake pad wear.'
    ),
    KnowledgeCard(
        'auto_tyre_puncture', 'auto',
        ('tyre puncture what to do', 'flat tire steps', 'how to change flat tyre'),
        'For a flat tyre: pull safely off the road, engage hazards and handbrake, chock the opposite wheel, loosen lug nuts slightly before jacking up at the pinch weld, swap to the spare, tighten nuts in a star pattern, and check spare PSI.'
    ),
    KnowledgeCard(
        'aid_burn', 'first_aid',
        ('first aid for burn', 'how to treat a burn', 'minor burn treatment'),
        'For a minor burn: cool under cool (not ice-cold) running water for 10-20 minutes, remove tight jewelry/watches near the area, cover loosely with clean cling film or sterile gauze. NEVER apply ice, butter, or toothpaste; seek medical help for large or facial burns.'
    ),
    KnowledgeCard(
        'aid_cpr', 'first_aid',
        ('how to do cpr', 'cpr steps', 'cardiac arrest first aid'),
        'Adult CPR: 1) Check responsiveness & breathing, call emergency (112/108). 2) Place heel of hand on center of chest, interlock fingers. 3) Push hard and fast (5-6 cm deep) at 100-120 compressions/min. 4) Give 2 rescue breaths per 30 compressions if trained; keep going until help arrives.'
    ),
    KnowledgeCard(
        'aid_choking', 'first_aid',
        ('choking first aid', 'heimlich maneuver', 'someone is choking'),
        'For a conscious choking adult: encourage coughing first. If they cannot breathe or speak, give 5 firm back blows between the shoulder blades, then 5 abdominal thrusts (Heimlich: fist above navel, pull inward and upward). Repeat and call emergency services.'
    ),
    KnowledgeCard(
        'aid_bleeding', 'first_aid',
        ('heavy bleeding first aid', 'how to stop bleeding', 'severe cut first aid'),
        'To control heavy bleeding: apply firm, direct, continuous pressure over the wound using clean cloth or gauze. Do not remove soaked pads - stack fresh ones on top. Keep the person warm and call emergency services immediately.'
    ),
    KnowledgeCard(
        'aid_heatstroke', 'first_aid',
        ('heatstroke first aid', 'heat exhaustion symptoms', 'sunstroke treatment'),
        'Heatstroke signs: high body temp, confusion, dry/flushed skin, or fainting. Move the person to shade/AC immediately, loosen clothing, cool rapidly with wet cloths or mist + fan, and call emergency services. Give sips of water only if fully alert.'
    ),
    KnowledgeCard(
        'aid_snakebite', 'first_aid',
        ('snakebite first aid', 'what to do for snake bite', 'snake bite treatment'),
        'For a snakebite: keep the person calm and still, immobilize the bitten limb below heart level, remove rings/tight clothing, and get to a hospital with antivenom urgently. NEVER cut the wound, suck out venom, or tie a tight tourniquet.'
    ),
    KnowledgeCard(
        'aid_india_emergency', 'first_aid',
        ('emergency numbers india', 'india emergency helpline', 'police ambulance fire number india'),
        'Key India emergency numbers: 112 (National All-in-One Emergency), 100 (Police), 101 (Fire), 102 / 108 (Ambulance), 1091 (Women Helpline), 1098 (Childline), and 1073 (Road Accident / Highway Emergency).'
    ),
    KnowledgeCard(
        'aid_fire_extinguisher', 'first_aid',
        ('fire extinguisher types', 'classes of fire', 'electrical fire extinguisher'),
        'Fire classes: Class A (wood/paper - water/foam), Class B (flammable liquids - foam/CO2/dry powder), Class C (gases/electrical - CO2 or ABC dry powder; NEVER use water on electrical or grease fires). Use PASS: Pull, Aim, Squeeze, Sweep.'
    ),
    KnowledgeCard(
        'emb_ble_explained', 'embedded',
        ('what is ble', 'what is bluetooth low energy', 'how does ble work', 'ble vs classic bluetooth'),
        'BLE (Bluetooth Low Energy, 2.4 GHz) is designed for ultra-low-power IoT telemetry. Devices advertise and expose GATT Services & Characteristics (read/write/notify), letting an ESP32 stream live sensor packets to a phone app like Entropy with minimal battery draw.'
    ),
    KnowledgeCard(
        'emb_mqtt', 'embedded',
        ('what is mqtt', 'how does mqtt work', 'mqtt protocol explained'),
        'MQTT is a lightweight publish/subscribe messaging protocol built on TCP/IP for IoT devices. Clients publish messages to named topics on a Broker, and subscribers receive updates in real time with tiny packet overhead and QoS 0/1/2 reliability.'
    ),
    KnowledgeCard(
        'emb_resistor', 'embedded',
        ('what is a resistor', 'what is resistor', 'pull up resistor', 'led resistor'),
        'A resistor opposes electric current flow (R = V/I, measured in Ohms), used to limit LED current, form voltage dividers, and pull floating digital GPIO pins to a defined HIGH (pull-up) or LOW (pull-down) state.'
    ),
    KnowledgeCard(
        'emb_mosfet_bjt', 'embedded',
        ('mosfet vs bjt', 'what is a transistor', 'how does mosfet work'),
        'A transistor acts as an electronic switch or amplifier. BJTs (NPN/PNP) are current-controlled via base current, while MOSFETs are voltage-controlled via an insulated gate with near-zero gate current, making MOSFETs ideal for high-efficiency power switching.'
    ),
    KnowledgeCard(
        'emb_liion_safety', 'embedded',
        ('li-ion battery safety', '18650 battery voltage', 'lithium battery charging'),
        'A single Li-ion/18650 cell has 3.7V nominal, 4.2V full charge, and ~3.0V safe cutoff. Always use a BMS/protection circuit to prevent overcharge (>4.25V), over-discharge (<2.8V), or short circuits, which can cause thermal runaway.'
    ),
    KnowledgeCard(
        'emb_adc_dac', 'embedded',
        ('what is adc', 'what is dac', 'analog to digital converter'),
        'An ADC (Analog-to-Digital Converter) samples continuous analog voltage into discrete digital numbers (e.g., ESP32 has a 12-bit ADC: 0-4095 steps). A DAC converts digital values back into smooth analog voltage.'
    ),
    KnowledgeCard(
        'emb_freertos', 'embedded',
        ('what is freertos', 'rtos tasks', 'esp32 dual core freertos'),
        'FreeRTOS is a real-time operating system built into ESP-IDF/Arduino ESP32. It runs concurrent tasks with priorities, queues, and semaphores across Core 0 (Wi-Fi/BLE stack) and Core 1 (user loop & AI inference).'
    ),
    KnowledgeCard(
        'emb_interrupt_isr', 'embedded',
        ('what is interrupt', 'what is isr', 'hardware interrupt embedded'),
        'An interrupt pauses normal CPU execution immediately when a hardware event occurs (button press, timer tick, sensor data ready) to run a short Interrupt Service Routine (ISR), avoiding wasteful polling loops.'
    ),
    KnowledgeCard(
        'emb_logic_levels', 'embedded',
        ('3.3v vs 5v logic', 'esp32 logic level', 'level shifter'),
        'ESP32 GPIO pins use 3.3V logic and are NOT 5V tolerant. Connecting a 5V sensor output directly to an ESP32 pin can permanently damage it - use a bidirectional logic level shifter or resistive voltage divider.'
    ),
    KnowledgeCard(
        'ai_definition', 'ai',
        ('what is ai', 'what is artificial intelligence', 'define artificial intelligence'),
        'Artificial Intelligence (AI) is the field of building computer systems that perform tasks requiring human-like intelligence - such as pattern recognition, anomaly detection, language understanding, reasoning, and decision-making.'
    ),
    KnowledgeCard(
        'ai_ml_definition', 'ai',
        ('what is machine learning', 'how does machine learning work', 'define ml'),
        'Machine Learning (ML) is a branch of AI where algorithms learn patterns directly from data instead of hard-coded rules. Main paradigms: Supervised (labeled data), Unsupervised (clustering/anomaly detection), and Reinforcement Learning (rewards).'
    ),
    KnowledgeCard(
        'ai_dl_definition', 'ai',
        ('what is deep learning', 'how does deep learning work', 'deep neural network'),
        'Deep Learning is a subset of Machine Learning using multi-layer neural networks (CNNs, RNNs, Transformers) to automatically learn hierarchical features from raw inputs like images, audio, text, and time-series sensor streams.'
    ),
    KnowledgeCard(
        'ai_llm_definition', 'ai',
        ('what is llm', 'what is large language model', 'how does chatgpt work'),
        'A Large Language Model (LLM) is a Transformer neural network trained on massive text corpora to predict the next token. Using self-attention across billions of parameters, it generates coherent answers, code, and reasoning.'
    ),
    KnowledgeCard(
        'ai_rag_definition', 'ai',
        ('what is rag', 'retrieval augmented generation', 'how does rag work'),
        'RAG (Retrieval-Augmented Generation) embeds a user query into a vector, retrieves the most relevant verified documents from a knowledge base via cosine similarity, and grounds the answer in those facts to prevent hallucination.'
    ),
    KnowledgeCard(
        'ai_cnn_definition', 'ai',
        ('what is cnn', 'convolutional neural network', 'computer vision ai'),
        'A Convolutional Neural Network (CNN) slides learned small filters (kernels) across images or signals to detect edges, shapes, and objects while sharing weights, making it efficient for computer vision and sensor spectrograms.'
    ),
    KnowledgeCard(
        'cs_linux_os', 'cs',
        ('what is linux', 'linux operating system', 'why use linux'),
        'Linux is a free, open-source Unix-like operating system kernel created by Linus Torvalds in 1991. It powers most cloud servers, supercomputers, Android phones, and embedded IoT boards due to its stability, security, and scriptability.'
    ),
    KnowledgeCard(
        'cs_docker', 'cs',
        ('what is docker', 'containers vs virtual machines', 'docker explained'),
        'Docker packages an application and all its dependencies into a lightweight, portable container that shares the host OS kernel. Unlike full virtual machines, containers start in seconds and run identically across laptops and cloud servers.'
    ),
    KnowledgeCard(
        'cs_sql_nosql', 'cs',
        ('sql vs nosql', 'what is database', 'relational vs non relational database'),
        'SQL databases (PostgreSQL, MySQL, SQLite) store structured data in tables with strict schemas and ACID transactions. NoSQL databases (MongoDB, Redis) store flexible documents or key-value pairs for rapid scaling and unstructured data.'
    ),
    KnowledgeCard(
        'cs_https_tls', 'cs',
        ('what is https', 'how does encryption work', 'tls ssl explained'),
        "HTTPS wraps HTTP traffic in TLS encryption. A public-key handshake verifies the server's certificate and negotiates a fast symmetric session key (like AES-256), preventing eavesdropping or tampering in transit."
    ),
    KnowledgeCard(
        'cs_big_o', 'cs',
        ('what is big o notation', 'time complexity explained', 'o(n) vs o(log n)'),
        "Big-O notation describes how an algorithm's runtime or memory scales with input size n: O(1) constant (hash lookup), O(log n) binary search, O(n) linear scan, O(n log n) merge/quick sort, and O(n^2) nested loops."
    ),
    KnowledgeCard(
        'cs_javascript', 'cs',
        ('what is javascript', 'javascript vs python', 'js explained'),
        'JavaScript is the universal programming language of web browsers (and servers via Node.js), powering interactive UIs, async API calls, and full-stack web apps using an event-driven, non-blocking runtime.'
    ),
    KnowledgeCard(
        'gk_virat_kohli', 'gk',
        ('who is virat kohli', 'virat kohli biography', 'king kohli'),
        'Virat Kohli is one of the greatest Indian cricketers and former captain across all formats, famous for his chasing mastery, fitness standards, 50+ ODI centuries (the most in history), and winning the 2011 ODI & 2024 T20 World Cups.'
    ),
    KnowledgeCard(
        'gk_sachin_tendulkar', 'gk',
        ('who is sachin tendulkar', 'god of cricket', 'sachin tendulkar records'),
        "Sachin Tendulkar is an Indian cricket legend known as the 'Master Blaster', the only player with 100 international centuries and the highest run-scorer in both Test and ODI cricket. He was awarded the Bharat Ratna in 2014."
    ),
    KnowledgeCard(
        'gk_ms_dhoni', 'gk',
        ('who is ms dhoni', 'mahendra singh dhoni', 'captain cool'),
        "MS Dhoni ('Captain Cool') is a legendary Indian wicketkeeper-batsman and former captain - the only captain to win all three major ICC white-ball trophies: 2007 T20 World Cup, 2011 ODI World Cup, and 2013 Champions Trophy."
    ),
    KnowledgeCard(
        'gk_neeraj_chopra', 'gk',
        ('who is neeraj chopra', 'neeraj chopra javelin', 'olympic gold india'),
        "Neeraj Chopra is an Indian track-and-field athlete who won India's first-ever Olympic athletics gold medal in men's javelin throw at Tokyo 2020 (87.58m), followed by World Championship gold (2023) and Paris 2024 Olympic silver."
    ),
    KnowledgeCard(
        'gk_chandrayaan3', 'gk',
        ('what is chandrayaan', 'what is chandrayaan 3', 'india moon landing'),
        "Chandrayaan-3 is ISRO's lunar mission that made India the fourth country to soft-land on the Moon and the first ever to land near the lunar south pole on August 23, 2023, deploying the Vikram lander and Pragyan rover."
    ),
    KnowledgeCard(
        'gk_gaganyaan', 'gk',
        ('what is gaganyaan', 'india human spaceflight', 'isro gaganyaan'),
        "Gaganyaan is ISRO's human spaceflight program aiming to launch Indian astronauts (Gaganyatris) to a ~400 km low-Earth orbit for a 3-day mission and safely recover the crew module in the sea."
    ),
    KnowledgeCard(
        'gk_upi_india', 'gk',
        ('what is upi', 'how does upi work', 'unified payments interface india'),
        'UPI (Unified Payments Interface), built by NPCI in India, enables instant 24/7 bank-to-bank transfers using a Virtual Payment Address (VPA) or QR code with zero MDR fees, processing billions of real-time transactions every month.'
    ),
    KnowledgeCard(
        'gk_indian_constitution', 'gk',
        ('indian constitution', 'when is republic day', 'who wrote indian constitution'),
        "The Constitution of India, drafted by the committee chaired by Dr. B. R. Ambedkar, was adopted on Nov 26, 1949 and took effect on Jan 26, 1950 (Republic Day). It is the world's longest written national constitution."
    ),
    KnowledgeCard(
        'gk_mysuru', 'gk',
        ('what is mysuru', 'about mysore', 'mysuru karnataka'),
        "Mysuru (Mysore), Karnataka's cultural capital, is renowned for the illuminated Mysuru Palace, grand Dasara celebrations, Chamundi Hills, silk sarees, sandalwood, Mysuru Pak, and its thriving education and tech ecosystem."
    ),
    KnowledgeCard(
        'gk_bitcoin', 'gk',
        ('what is bitcoin', 'how does bitcoin work', 'cryptocurrency explained'),
        'Bitcoin (created in 2009 under the pseudonym Satoshi Nakamoto) is the first decentralized digital currency. Transactions are verified by proof-of-work miners on a public blockchain, with supply hard-capped at 21 million BTC.'
    ),
    KnowledgeCard(
        'fin_sip', 'gk',
        ('what is sip', 'mutual fund sip', 'systematic investment plan'),
        'A SIP (Systematic Investment Plan) invests a fixed amount regularly (e.g., monthly) into a mutual fund. It averages out market volatility (rupee-cost averaging) and harnesses long-term compounding without needing to time the market.'
    ),
    KnowledgeCard(
        'fin_compound_interest', 'gk',
        ('what is compound interest', 'rule of 72', 'how does compounding work'),
        'Compound interest earns returns on both your principal and previously accumulated interest: A = P*(1 + r/n)^(n*t). By the Rule of 72, divide 72 by your annual return % to estimate years to double your money (e.g., 12% doubles in ~6 years).'
    ),
    KnowledgeCard(
        'sci_sound_wave', 'science',
        ('what is sound wave', 'speed of sound', 'how does sound travel'),
        'Sound is a longitudinal mechanical pressure wave that needs a medium (air, water, or solid) - it cannot travel through a vacuum. In dry air at 20C, sound travels at ~343 m/s (~1,235 km/h), much slower than light.'
    ),
    KnowledgeCard(
        'life_pomodoro', 'everyday',
        ('what is pomodoro technique', 'how to focus studying', 'productivity tips'),
        'The Pomodoro Technique breaks work into focused 25-minute intervals followed by a 5-minute break, with a longer 15-30 minute break after 4 cycles. It defeats procrastination and prevents mental fatigue.'
    ),
    KnowledgeCard(
        'life_interview', 'everyday',
        ('how to prepare for interview', 'technical interview tips', 'resume tips'),
        'For tech interviews: keep your resume to 1 page with quantified project impact, master data structures & debugging fundamentals, think out loud clearly, clarify constraints before coding, and test edge cases.'
    ),
    KnowledgeCard(
        'life_hydration', 'everyday',
        ('how much water should i drink', 'hydration tips', 'dehydration signs'),
        'Most adults need roughly 2.5-3.5 liters of total fluids daily (more in hot weather or exercise). Light pale-yellow urine is a practical hydration sign; dark urine, headache, or fatigue signals dehydration.'
    ),
    KnowledgeCard(
        'gk_continents', 'gk',
        ('continents of the world', 'how many continents', 'oceans of the world'),
        'There are 7 continents (Asia, Africa, North America, South America, Antarctica, Europe, Australia/Oceania) and 5 major oceans (Pacific, Atlantic, Indian, Southern, Arctic). The Pacific is the largest and deepest.'
    ),
)


def build_rag_training_pairs() -> List[Tuple[int, str, str]]:
    """Return (card_idx, paraphrase_query, domain) pairs for contrastive RAG training."""
    pairs: List[Tuple[int, str, str]] = []
    for idx, card in enumerate(KNOWLEDGE_CARDS):
        for q in card.queries:
            pairs.append((idx, q.lower().strip(), card.domain))
    return pairs


def build_nanogpt_corpus() -> List[str]:
    """
    Build clean instruction-response sequences (User: ... \nAI: ... <EOS>) for
    training BlackBox-NanoGPT from scratch without internet downloads.
    """
    sequences: List[str] = []

    # 1. All structured KnowledgeCards + query variations
    for card in KNOWLEDGE_CARDS:
        for q in card.queries:
            sequences.append(f"Q: {q}\nA: {card.answer}")

    # 2. High-signal telemetry-conditioned dialogues & general conversation
    conv_pairs = [
        ("hi", "Hello! BlackBox X-AI is online and monitoring your vehicle offline on ESP32. How can I help?"),
        ("hello", "Hi there! All offline AI engines are active. Ask about car health, sensor readings, or science and tech."),
        ("hey", "Hey! I am BlackBox X-AI. Need a live vehicle diagnostic, time-to-fault forecast, or a general AI chat?"),
        ("who are you", "I am BlackBox X-AI, a custom open-source dual-model Edge AI and NanoLM running completely offline inside an ESP32."),
        ("what can you do", "I monitor engine temperature, vibration, g-force, battery voltage, and current, run 5 anomaly and Kalman RUL engines, adapt via TinyOL, and answer general science, coding, and car questions offline."),
        ("how does ai work", "My Edge X-AI fuses an INT8 Masked Autoencoder, an 8-class Temporal Classifier, 8D Latent Mahalanobis, CUSUM drift, and a Kalman predictor in 2.7 KB of weights, paired with NanoLM for chat."),
        ("is the engine safe", "With normal temperature around 75 to 90 C, stable vibration, and battery near 13.8 to 14.3 V, the vehicle is safe to drive."),
        ("why is temperature rising", "Rising engine temperature points to cooling stress from low coolant, a stuck thermostat, fan delay, or heavy load. Check Kalman TTF and stop safely if coolant passes 105 C."),
        ("why is voltage low", "Voltage below 12.2 V while running usually signals alternator undercharging, slipping belt, heavy electrical draw, or a weak 12V battery."),
        ("why is current high", "High current draw paired with voltage sag indicates a heavy load, cooling fan lockup, relay fault, or electrical short circuit."),
        ("why is vibration high", "Elevated vibration RMS often comes from wheel imbalance, worn mounts, rough road impact, or engine misfire."),
        ("how to calibrate sensors", "Keep the car or test bench in steady normal condition and send 'calibrate start'. I collect 60 samples to learn TinyOL bias and Welford 8D latent baselines into NVS flash."),
        ("what is overfitting", "Overfitting occurs when a neural net memorizes training noise instead of general patterns. L2 regularization, data augmentation, and validation early stopping prevent it."),
        ("what is quantization", "Quantization maps 32-bit floats to 8-bit integers using scale and zero-point, cutting RAM and flash by 4x so neural models run fast on microcontrollers."),
        ("what is kalman filter", "A Kalman filter tracks noisy measurements and physical velocity simultaneously using optimal covariance gain, predicting time remaining before thermal or voltage limits break."),
        ("tell me something cool", "On your ESP32-D0WD, my neural autoencoder and fault classifier together weigh under 3 kilobytes and evaluate in microseconds - faster than a single blink!"),
        ("thank you", "You are welcome! Drive safely - I am keeping continuous watch on all sensors and NVS black-box logs."),
        ("bye", "Goodbye and safe travels! BlackBox stays active offline monitoring telemetry."),
        ("good morning", "Good morning! Systems initialized cleanly and offline AI engines are ready whenever you are."),
        ("good night", "Good night! Remember to stay curious and push clean code."),
        ("explain ohm law", "Ohm's Law says V = I * R, and electrical power P = V * I. High fault currents heat wiring quadratically because resistive heat equals I^2 * R."),
        ("difference between i2c and spi", "I2C uses two addressable wires for slower sensors, whereas SPI uses four push-pull wires for high-speed full-duplex communication."),
        ("what is transformer attention", "Self-attention lets each token compare Query against past Keys to weight Value features dynamically, capturing context across the prompt."),
    ]
    for q, a in conv_pairs:
        sequences.append(f"Q: {q}\nA: {a}")

    return sequences
