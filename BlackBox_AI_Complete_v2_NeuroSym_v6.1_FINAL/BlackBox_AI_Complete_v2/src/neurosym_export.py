"""
BlackBox Neuro-Symbolic v5 Exporter (Ultra-Compressed On-Chip AI)
Builds 4 compact Flash (.rodata) data structures for ESP32:
  1. Canonical Bit-Level Huffman Compressed Knowledge Vault (~50% text reduction)
  2. Sorted-Hash CSR Inverted Index + Quantized IDF for Okapi BM25+ (O(log V) lookup)
  3. 128-bit Binary Quantized SimHash Semantic Fingerprints (16 B/card, popcount Hamming)
  4. Bitmask Forward-Chaining Diagnostic Expert System (Component x Symptom causal rules)
"""

import heapq
import math
import re
import shutil
from collections import Counter, defaultdict
from pathlib import Path
from typing import Dict, List, Tuple

from src.corpus_builder import KNOWLEDGE_CARDS

ROOT = Path(__file__).resolve().parent.parent
FW_DIR = ROOT / "firmware"
SKETCH_DIR = FW_DIR / "BlackBox_Firmware"

# ============================================================================
# 1. SHARED STOPWORDS, SYNONYMS & LIGHTWEIGHT STEMMER (Bit-exact with C++)
# ============================================================================
STOPWORDS = {
    "a", "an", "the", "is", "are", "was", "were", "be", "been", "am", "to", "of",
    "in", "on", "at", "for", "with", "by", "from", "as", "it", "its", "this",
    "that", "these", "those", "my", "your", "our", "his", "her", "their", "i",
    "you", "we", "they", "me", "him", "us", "them", "do", "does", "did", "can",
    "could", "would", "should", "will", "shall", "may", "might", "what", "who",
    "why", "how", "when", "where", "which", "and", "or", "but", "if", "so",
    "not", "no", "yes", "very", "just", "too", "also", "get", "got", "make",
    "making", "made", "have", "has", "had", "there", "here", "tell", "give",
    "explain", "define", "please", "about", "into", "out", "up", "down", "some",
    "any", "all", "more", "most", "much", "many", "than", "then", "now", "car",
}

# Canonical synonym folding (must match C++ foldSynonym())
SYNONYMS = {
    "sound": "noise", "sounds": "noise", "noisy": "noise", "loud": "noise",
    "rattle": "noise", "rattling": "noise", "clunk": "noise", "clunking": "noise",
    "squeak": "noise", "squeaking": "noise", "squeal": "noise", "squealing": "noise",
    "knock": "noise", "knocking": "noise", "ticking": "noise", "hissing": "noise",
    "popping": "noise", "roaring": "noise", "grinding": "noise", "whining": "noise",
    "tire": "tyre", "tires": "tyre", "tyres": "tyre",
    "shaking": "vibrat", "shake": "vibrat", "wobble": "vibrat", "shudder": "vibrat",
    "hot": "overheat", "heating": "overheat", "boil": "overheat", "boiling": "overheat",
    "dripping": "leak", "leaking": "leak", "leaks": "leak", "puddle": "leak",
    "smelling": "smell", "odor": "smell", "odour": "smell", "stink": "smell", "fumes": "smell",
    "petrol": "fuel", "gasoline": "fuel", "diesel": "fuel", "mileage": "fuel",
    "dead": "weak", "dying": "weak", "drained": "weak", "flat": "puncture",
    "crank": "start", "starting": "start", "ignition": "start",
    "muffler": "exhaust", "silencer": "exhaust", "tailpipe": "exhaust",
    "gearbox": "transmission", "gears": "transmission", "shifting": "transmission",
    "ac": "aircon", "airconditioner": "aircon", "cooling": "coolant",
}

def fnv1a32(s: str) -> int:
    h = 2166136261
    for b in s.encode("ascii", "ignore"):
        h ^= b
        h = (h * 16777619) & 0xFFFFFFFF
    return h

def fnv1a64(s: str, seed: int = 14695981039346656037) -> int:
    h = seed
    for b in s.encode("ascii", "ignore"):
        h ^= b
        h = (h * 1099511628211) & 0xFFFFFFFFFFFFFFFF
    return h

def stem_word(w: str) -> str:
    if w in SYNONYMS:
        return SYNONYMS[w]
    n = len(w)
    if n > 5 and w.endswith("ing"):
        w = w[:-3]
    elif n > 4 and w.endswith("ed"):
        w = w[:-2]
    elif n > 4 and w.endswith("es") and not w.endswith(("ses", "xes")):
        w = w[:-2]
    elif n > 4 and w.endswith("s") and not w.endswith("ss"):
        w = w[:-1]
    return SYNONYMS.get(w, w)

def tokenize(text: str) -> List[str]:
    raw = re.findall(r"[a-z0-9]+", text.lower())
    out = []
    for w in raw:
        if len(w) < 2:
            continue
        if w in STOPWORDS:
            continue
        st = stem_word(w)
        if st and st not in STOPWORDS:
            out.append(st)
    return out

# ============================================================================
# 2. EXTRA HIGH-SIGNAL AUTOMOTIVE & GENERAL CARDS (Fixes exhaust sound, etc.)
# ============================================================================
EXTRA_CARDS = [
    ("auto_exhaust_noise", "auto",
     ("why my exhaust making sound", "exhaust making loud noise", "muffler rattling sound", "exhaust leak noise", "car silencer loud sound"),
     "A loud, roaring, hissing, or rattling exhaust sound usually comes from: 1) a rusted hole or cracked weld in the muffler or exhaust pipe, 2) a blown exhaust manifold gasket (ticking/hissing on cold start), 3) a loose metallic heat shield rattling at certain RPMs, or 4) a broken catalytic converter honeycomb rattling inside. Inspect underneath when cold - exhaust leaks can let toxic CO gas enter the cabin."),
    ("auto_engine_knock", "auto",
     ("engine knocking sound", "why is my engine ticking", "metallic tapping from engine", "engine making noise"),
     "Engine noises by sound: light rapid ticking at idle = low oil level or noisy hydraulic lifters; sharp metallic pinging under acceleration = pre-ignition/detonation (low-octane fuel or carbon buildup); deep heavy knocking = worn rod bearings (stop driving immediately and check oil pressure)."),
    ("auto_ac_smell", "auto",
     ("ac smelling bad", "musty smell from car ac", "ac not cooling", "car air conditioner warm air"),
     "A musty AC smell comes from mold/bacteria on the damp evaporator coil - replace the cabin air filter and use evaporator foam cleaner. If AC blows warm air, check for low refrigerant (leak), a blown compressor fuse/relay, or a failing condenser cooling fan."),
    ("auto_suspension_noise", "auto",
     ("suspension making clunking noise", "car rattling over bumps", "shock absorber bad", "strut noise"),
     "Clunking or knocking over bumps points to worn sway-bar end links, ball joints, control arm bushings, or leaking shock absorbers/struts. Excessive bouncing after a speed bump confirms worn shocks - inspect soon to protect steering stability and tyre wear."),
    ("auto_burning_smell", "auto",
     ("burning smell in car", "smell of burning rubber", "sweet smell in car", "burning oil smell"),
     "Car smells tell the fault: sweet syrup smell = coolant leak (heater core/radiator); burnt toast/paper = slipping clutch or dragging brake pad; acrid burning oil = oil dripping onto hot exhaust manifold; melting plastic = electrical short (stop immediately and check fuse box)."),
    ("auto_coolant_leak", "auto",
     ("coolant leaking under car", "green fluid under car", "pink fluid leaking", "radiator leak"),
     "Bright green, orange, or pink watery fluid under the front of the car is engine coolant. Common leak points: cracked radiator hose, loose clamp, failing water pump weep hole, or cracked overflow tank. Do not drive if coolant is low - overheating can warp the cylinder head."),
    ("auto_oil_leak", "auto",
     ("oil leaking under car", "black fluid under car", "engine oil dripping"),
     "Dark brown or black slick fluid under the engine is motor oil (reddish fluid is transmission or power-steering fluid). Common culprits: worn drain plug washer, oil filter gasket, valve cover gasket, or oil pan seal. Check the dipstick before driving."),
    ("auto_car_pulls_side", "auto",
     ("car pulling to one side", "steering pulls left", "wheel alignment issue"),
     "If the car pulls left or right while cruising, check for uneven tyre pressure first, then wheel alignment or uneven tyre wear. If it pulls sharply ONLY while braking, suspect a sticking brake caliper or worn brake hose on one side."),
    ("auto_rough_idle", "auto",
     ("engine rough idle", "car shaking at idle", "rpm fluctuating at idle", "engine stalling at stop"),
     "Rough or surging idle is usually caused by a dirty throttle body or idle air control valve, vacuum hose leak, dirty MAF sensor, worn spark plugs, or clogged fuel injectors. Scan OBD-II codes (like P0300 or P0505) to pinpoint the exact cylinder or air leak."),
    ("auto_poor_mileage", "auto",
     ("low fuel mileage", "why is my car consuming more fuel", "improve car mileage", "fuel economy bad"),
     "Sudden drop in fuel economy comes from under-inflated tyres, clogged air filter, faulty O2/MAF sensor (running rich), dragging brake caliper, or worn spark plugs. Maintain door-jamb tyre PSI, smooth acceleration, and regular air-filter changes."),
    ("auto_headlight_dim", "auto",
     ("headlights dim or flickering", "car lights flickering", "alternator headlight dim"),
     "Headlights that dim at idle and brighten when revving point to a weak alternator or failing voltage regulator. Flickering on bumps indicates a loose battery terminal, corroded ground strap, or failing bulb socket."),
    ("auto_transmission_slip", "auto",
     ("gearbox slipping", "transmission delayed shifting", "hard shifting gears"),
     "Delayed engagement, harsh shifts, or RPM flaring between gears indicates low or burnt transmission fluid, a clogged transmission filter, or a failing shift solenoid. Check ATF level/color (should be bright red, not dark burnt brown)."),
    # --- v5.4 Expansion: 8 Essential First-Aid Cards ---
    ("fa_nosebleed", "safety",
     ("nosebleed first aid", "how to stop a nosebleed", "nose bleeding lean forward"),
     "Nosebleed First Aid: Sit upright and lean slightly FORWARD (never tilt head back, which sends blood into the throat). Pinch the soft lower bridge of the nose firmly for 10-15 continuous minutes while breathing through the mouth. Apply a cold compress to the nose bridge; seek medical help if bleeding lasts over 20 minutes."),
    ("fa_sprain_rice", "safety",
     ("sprained ankle first aid", "rice method sprain", "twisted ankle treatment"),
     "Sprain First Aid (RICE method): Rest the injured joint immediately, Ice for 15-20 minutes every 2-3 hours (wrapped in cloth, never directly on skin), apply gentle Compression with an elastic bandage (not too tight), and Elevate the limb above heart level to reduce swelling."),
    ("fa_electric_shock", "safety",
     ("electric shock first aid", "electrocution emergency", "someone got electric shock"),
     "Electric Shock First Aid: NEVER touch the victim while they are still in contact with live power. Switch off the main breaker/power source first, or push the wire away using a dry non-conductive object (wooden stick/plastic). Once safe, call 112/108, check breathing, start CPR if unresponsive, and treat burns."),
    ("fa_hypothermia", "safety",
     ("hypothermia first aid", "severe shivering cold exposure", "hypothermia warming steps"),
     "Hypothermia First Aid: Move the person indoors/out of wind, gently remove wet clothing, and cover with warm dry blankets (including head/neck). Give warm sweet non-alcoholic drinks ONLY if fully conscious. Rewarm gradually - never use scalding hot water or rub frostbitten limbs."),
    ("fa_fainting", "safety",
     ("fainting first aid", "someone fainted what to do", "person collapsed fainting"),
     "Fainting First Aid: Lay the person flat on their back in a cool airy spot, loosen tight collars/belts, and elevate their legs ~30 cm (12 inches) to restore blood flow to the brain. Check breathing; if they do not regain consciousness within 1-2 minutes, roll to recovery position and call 112/108."),
    ("fa_seizure", "safety",
     ("seizure first aid", "epilepsy fit emergency", "someone having a seizure"),
     "Seizure First Aid: Stay calm, clear hard/sharp objects away, and cushion/protect the person's head with a jacket or pillow. Gently roll them onto their side (recovery position) once jerking stops. Time the seizure. NEVER restrain them or put anything in their mouth. Call 112/108 if it lasts over 5 minutes."),
    ("fa_anaphylaxis", "safety",
     ("anaphylaxis first aid", "severe allergic reaction epipen", "allergic shock emergency"),
     "Anaphylaxis (Severe Allergic Reaction) First Aid: Immediately inject an epinephrine auto-injector (EpiPen) into the outer mid-thigh (even through clothing) and call emergency 112/108. Have the person lie flat with legs elevated (or sit upright if breathing is hard). A second dose may be needed after 5-15 minutes."),
    ("fa_fracture", "safety",
     ("fracture broken bone first aid", "how to splint a broken bone", "suspected bone fracture"),
     "Fracture First Aid: Immobilize the injured limb above and below the fracture using a padded splint (rolled magazine, board, or sling) without forcing or trying to realign the bone. Apply an ice pack wrapped in cloth for swelling, control any open bleeding with sterile gauze, and get hospital X-ray care."),
    # --- v5.4 Expansion: 8 Automotive & Diagnostic Cards ---
    ("auto_spark_misfire", "auto",
     ("spark plug misfire symptoms", "sparkplug misfire engine", "engine misfire causes"),
     "Engine Misfire Diagnosis: Rough idle, shaking, hesitation, and flashing check-engine light (P0300-P0304) usually stem from fouled/worn spark plugs, failed ignition coils, vacuum leaks, or clogged fuel injectors. Avoid driving hard with a flashing CEL - unburnt fuel can melt the catalytic converter."),
    ("auto_stall_iacv", "auto",
     ("engine rpm dropping and dying", "engine stalling at red light", "idle air control valve"),
     "Engine Stalling / RPM Dropping Diagnosis: When RPMs dip and the engine stalls at idle or stops, inspect the Idle Air Control Valve (IACV) or electronic throttle body for carbon buildup, check for intake vacuum leaks, test the MAF sensor, and verify fuel pump pressure."),
    ("auto_power_steering_hard", "auto",
     ("steering wheel hard to turn", "heavy steering wheel", "power steering stiff"),
     "Hard/Heavy Steering Diagnosis: Check power-steering fluid level and condition first, inspect the serpentine drive belt for looseness or glazing, check for a failing hydraulic pump (whining noise), or scan the EPS (Electric Power Steering) module and fuse/battery voltage."),
    ("auto_uphill_power_loss", "auto",
     ("engine losing power uphill", "car sluggish acceleration", "loss of engine power"),
     "Engine Power Loss Diagnosis: Sluggish acceleration or losing power uphill points to a clogged fuel filter or weak fuel pump, dirty air filter or MAF sensor, clogged catalytic converter (high exhaust backpressure), turbo boost leak, or low cylinder compression."),
    ("auto_temp_needle_red", "auto",
     ("engine temp needle going to red", "temperature gauge red zone", "car overheating red zone"),
     "Engine Overheat Warning (Temp Needle in Red): Pull over safely ASAP, turn AC OFF, turn cabin heater to MAX HOT to draw heat from the engine, and shut off the engine if needle hits H. NEVER open a hot radiator cap. Check coolant level (once cold), radiator fan, thermostat, and hoses."),
    ("auto_wheel_balance_align", "auto",
     ("wheel balance vs wheel alignment", "steering wheel shaking at highway speed", "car shakes at 90 kmh"),
     "Wheel Balance vs Alignment: Steering wheel or floor vibration at highway speeds (80-110 km/h) means unbalanced tyres, lost wheel weights, or a bent rim. Pulling to one side or uneven tyre edge wear means wheel alignment (camber/caster/toe) is off."),
    ("auto_radiator_check", "auto",
     ("radiator coolant leak check", "radiator overheating causes", "how to check radiator"),
     "Radiator & Cooling Check: When the engine is completely COLD, inspect radiator fins for debris, squeeze upper/lower hoses for cracks or swelling, check the overflow reservoir level, and look for sweet-smelling green/pink/orange puddles under the front bumper."),
    ("auto_alt_vs_batt", "auto",
     ("alternator vs battery test", "normal car battery voltage", "how to test car alternator"),
     "Battery vs Alternator Voltage Test: With engine OFF, a healthy 12V battery reads 12.4-12.7V (below 12.0V = discharged/weak). With engine RUNNING, a healthy alternator charges at 13.8-14.4V. Below 13.2V while running means a failing alternator or loose drive belt."),
    # --- v5.4 Expansion: 9 Science, CS & Embedded Cards ---
    ("sci_ohms_law", "science",
     ("ohm law formula", "voltage current resistance power", "v equals i r"),
     "Ohm's Law relates voltage (V, volts), current (I, amps), and resistance (R, ohms): V = I * R. Electrical power is P = V * I = I^2 * R = V^2 / R. Used everywhere in circuit design, shunt current sensing, and resistor sizing."),
    ("sci_newton_laws", "science",
     ("newton laws of motion", "first second third law of motion", "f equals ma"),
     "Newton's Three Laws of Motion: 1) Inertia - an object stays at rest or constant velocity unless acted on by a net force. 2) F = m * a (force equals mass times acceleration). 3) Action-Reaction - every force has an equal and opposite reaction force."),
    ("sci_photosynthesis_eq", "science",
     ("photosynthesis equation", "how plants make food chlorophyll", "photosynthesis plant"),
     "Photosynthesis converts sunlight, water, and CO2 into glucose and oxygen inside plant chloroplasts using chlorophyll: 6CO2 + 6H2O + light -> C6H12O6 + 6O2. It powers Earth's food web and produces atmospheric oxygen."),
    ("sci_mitochondria_bio", "science",
     ("mitochondria cell biology", "powerhouse of the cell atp", "mitochondria cell power"),
     "Mitochondria are double-membrane organelles known as the powerhouse of eukaryotic cells. Through cellular respiration (Krebs cycle + oxidative phosphorylation), they convert nutrients and oxygen into ATP (adenosine triphosphate), the cell's energy currency."),
    ("sci_pythagorean", "science",
     ("pythagorean theorem", "pythagorean theorem formula", "right triangle hypotenuse"),
     "The Pythagorean Theorem states that in any right-angled triangle, the square of the hypotenuse (c, longest side opposite the 90-degree angle) equals the sum of squares of the other two sides: a^2 + b^2 = c^2."),
    ("emb_pwm", "embedded",
     ("what is pwm", "pulse width modulation duty cycle", "esp32 pwm ledc"),
     "PWM (Pulse Width Modulation) rapidly switches a digital pin ON and OFF at a fixed frequency; the Duty Cycle (% ON time) sets the effective average voltage/power. On ESP32, the LEDC peripheral drives hardware PWM for LED dimming, servos, and DC motor speed control."),
    ("emb_can_bus", "embedded",
     ("what is can bus", "can bus automotive protocol", "controller area network"),
     "CAN Bus (Controller Area Network) is a rugged two-wire differential serial bus (CAN-H, CAN-L with 120-ohm termination) used in vehicles for real-time ECU communication (engine, ABS, airbags, OBD-II) with priority-based message arbitration and built-in CRC error checking."),
    ("emb_pid_control", "embedded",
     ("what is pid controller", "proportional integral derivative control", "pid feedback loop"),
     "A PID Controller continuously adjusts an actuator to minimize error (setpoint - measured value) using three terms: P (Proportional to present error), I (Integral of past accumulated error to eliminate steady-state offset), and D (Derivative of rate-of-change to damp overshoot)."),
    ("cs_hash_table", "cs",
     ("what is hash table", "hash map data structure", "o1 lookup hash"),
     "A Hash Table maps keys to array buckets via a hash function (like FNV-1a), giving O(1) average time for insert, lookup, and delete. Collisions are resolved via separate chaining (linked lists) or open addressing (linear/quadratic probing)."),
    # --- v6.0 ULTIMATE Expansion: 30 Critical OBD-II DTC Codes ---
    ("obd_p0100", "obd", ("what is p0100", "p0100 code", "obd p0100"),
     "OBD-II P0100: Mass Air Flow (MAF) Circuit Malfunction. The ECU lost a valid signal from the MAF sensor. Check the MAF electrical connector, blown fuse, dirty sensing wire (clean with MAF-safe spray), or intake air leak."),
    ("obd_p0113", "obd", ("what is p0113", "p0113 code", "obd p0113"),
     "OBD-II P0113: Intake Air Temperature (IAT) Sensor Circuit High Input. Indicates an open circuit or unplugged IAT/MAF harness reading -40C. Inspect the intake air sensor plug and wiring for breaks."),
    ("obd_p0118", "obd", ("what is p0118", "p0118 code", "obd p0118"),
     "OBD-II P0118: Engine Coolant Temperature (ECT) Sensor Circuit High. Causes hard cold starts, rich fuel mixture, and radiator fan staying on. Check ECT sensor connector, wiring, low coolant air pocket, or replace ECT sensor."),
    ("obd_p0130", "obd", ("what is p0130", "p0130 code", "obd p0130"),
     "OBD-II P0130: O2 Sensor Circuit Malfunction (Bank 1, Sensor 1 - upstream pre-cat). Affects air-fuel ratio and fuel economy. Inspect upstream O2 sensor wiring, exhaust leak before the sensor, or replace the aged O2 sensor."),
    ("obd_p0135", "obd", ("what is p0135", "p0135 code", "obd p0135"),
     "OBD-II P0135: O2 Sensor Heater Circuit Malfunction (Bank 1, Sensor 1). The sensor's internal heater failed to warm up quickly after cold start. Check O2 heater fuse, 12V supply, and heater resistance (typically 4-15 ohms)."),
    ("obd_p0172", "obd", ("what is p0172", "p0172 code", "obd p0172"),
     "OBD-II P0172: System Too Rich (Bank 1) - too much fuel or too little air. Causes black exhaust smoke and poor mileage. Check clogged air filter, leaking fuel injector, stuck-open EVAP purge valve, dirty MAF, or high fuel pressure."),
    ("obd_p0174", "obd", ("what is p0174", "p0174 code", "obd p0174"),
     "OBD-II P0174: System Too Lean (Bank 2) on V6/V8 engines. Check for intake vacuum leaks, cracked PCV hose, dirty MAF sensor, or weak fuel pump. Often paired with P0171 when the leak affects both cylinder banks."),
    ("obd_p0201", "obd", ("what is p0201", "p0201 code", "obd p0201"),
     "OBD-II P0201: Cylinder 1 Injector Circuit Malfunction. Causes rough idle and misfire. Check injector #1 connector, wiring continuity, and coil resistance (typically 10-16 ohms for high-impedance injectors)."),
    ("obd_p0301", "obd", ("what is p0301", "p0301 code", "obd p0301"),
     "OBD-II P0301: Cylinder 1 Misfire Detected. Swap ignition coil #1 with cylinder #2 to see if the code moves to P0302 (bad coil); otherwise inspect spark plug #1, fuel injector #1, or cylinder compression."),
    ("obd_p0302", "obd", ("what is p0302", "p0302 code", "obd p0302"),
     "OBD-II P0302: Cylinder 2 Misfire Detected. Inspect spark plug #2, swap ignition coil #2 with an adjacent cylinder to isolate a bad coil, and check injector #2 wiring and cylinder compression."),
    ("obd_p0303", "obd", ("what is p0303", "p0303 code", "obd p0303"),
     "OBD-II P0303: Cylinder 3 Misfire Detected. Check spark plug #3 gap/fouling, swap ignition coil #3 to test, verify fuel injector #3 pulse, and check for vacuum leaks near intake runner #3."),
    ("obd_p0304", "obd", ("what is p0304", "p0304 code", "obd p0304"),
     "OBD-II P0304: Cylinder 4 Misfire Detected. Inspect spark plug #4, swap ignition coil #4 with another cylinder, check injector #4, and avoid hard driving if the check-engine light flashes."),
    ("obd_p0325", "obd", ("what is p0325", "p0325 code", "obd p0325"),
     "OBD-II P0325: Knock Sensor 1 Circuit Malfunction (Bank 1). The ECU retards ignition timing for safety, reducing power and mileage. Inspect the knock sensor harness (often rodent-chewed under intake) or replace the sensor."),
    ("obd_p0340", "obd", ("what is p0340", "p0340 code", "obd p0340"),
     "OBD-II P0340: Camshaft Position (CMP) Sensor Circuit Malfunction. Causes long cranking, stalling, or no-start. Inspect CMP sensor plug, timing belt/chain alignment, or replace the camshaft sensor."),
    ("obd_p0401", "obd", ("what is p0401", "p0401 code", "obd p0401"),
     "OBD-II P0401: Exhaust Gas Recirculation (EGR) Flow Insufficient. Carbon soot clogs the EGR valve or intake passages, causing pinging under load. Clean the EGR valve/passages or test the DPFE differential pressure sensor."),
    ("obd_p0440", "obd", ("what is p0440", "p0440 code", "obd p0440"),
     "OBD-II P0440: Evaporative Emission (EVAP) Control System Malfunction. First tighten or replace a cracked fuel cap, then check EVAP purge solenoid, charcoal canister, and cracked vapor hoses."),
    ("obd_p0455", "obd", ("what is p0455", "p0455 code", "obd p0455"),
     "OBD-II P0455: EVAP System Large Leak Detected. Most commonly a loose, missing, or bad fuel cap seal, or a disconnected EVAP hose / stuck-open vent valve. Safe to drive short-term, fix before emissions test."),
    ("obd_p0500", "obd", ("what is p0500", "p0500 code", "obd p0500"),
     "OBD-II P0500: Vehicle Speed Sensor (VSS) Malfunction. Causes dead speedometer, erratic automatic shifting, or ABS light. Check VSS/wheel-speed sensor connector, damaged reluctor ring, or wiring."),
    ("obd_p0507", "obd", ("what is p0507", "p0507 code", "obd p0507"),
     "OBD-II P0507: Idle Air Control System RPM Higher Than Expected. Engine idles too fast (often >1000 RPM). Check for intake vacuum leaks, dirty/sticking throttle body butterfly, or failed IACV/PCV valve."),
    ("obd_p0606", "obd", ("what is p0606", "p0606 code", "obd p0606"),
     "OBD-II P0606: ECM/PCM Processor Fault. Before replacing the ECU, check battery voltage, corroded ECU ground straps, and water intrusion at the ECU harness - low voltage frequently triggers false P0606."),
    ("obd_p0715", "obd", ("what is p0715", "p0715 code", "obd p0715"),
     "OBD-II P0715: Input/Turbine Speed Sensor Circuit Malfunction (Automatic Transmission). Causes harsh shifting or limp mode. Check ATF level, sensor connector, or replace the transmission input speed sensor."),
    ("obd_p0730", "obd", ("what is p0730", "p0730 code", "obd p0730"),
     "OBD-II P0730: Incorrect Gear Ratio (Transmission Slipping). Check transmission fluid level and color first (burnt/low ATF), then inspect shift solenoids, valve body, or worn clutch packs."),
    ("obd_p0740", "obd", ("what is p0740", "p0740 code", "obd p0740"),
     "OBD-II P0740: Torque Converter Clutch (TCC) Circuit Malfunction. Reduces highway fuel economy and raises transmission temp. Inspect TCC solenoid wiring, fluid condition, or replace the TCC solenoid."),
    ("obd_b0001", "obd", ("what is b0001", "b0001 code", "obd b0001"),
     "OBD-II B0001: Driver Frontal Stage 1 Airbag Deployment Control fault. Illuminates the SRS/Airbag warning light - airbag may not deploy in a crash. Inspect clockspring behind steering wheel and yellow SRS connectors (disconnect battery 15 min first)."),
    ("obd_c0035", "obd", ("what is c0035", "c0035 code", "obd c0035"),
     "OBD-II C0035: Left Front Wheel Speed Sensor Circuit fault. Turns on ABS and traction-control lights; normal brakes still work without ABS anti-lock. Inspect sensor wire near knuckle, clean iron debris off tone ring, or replace sensor."),
    ("obd_c0040", "obd", ("what is c0040", "c0040 code", "obd c0040"),
     "OBD-II C0040: Right Front Wheel Speed Sensor Circuit fault. Disables ABS/ESP on slippery roads. Check right-front hub bearing play, tone ring teeth, and wheel speed sensor wiring harness."),
    ("obd_u0100", "obd", ("what is u0100", "u0100 code", "obd u0100"),
     "OBD-II U0100: Lost Communication with ECM/PCM over CAN Bus. Check battery voltage, blown ECU main relay/fuse, corroded ground, and CAN-H/CAN-L termination resistance (~60 ohms across pins 6 & 14 with battery disconnected)."),
    ("obd_u0101", "obd", ("what is u0101", "u0101 code", "obd u0101"),
     "OBD-II U0101: Lost Communication with Transmission Control Module (TCM). Causes stuck gear or limp mode. Check TCM power fuse, ground, and CAN bus wiring between ECM and TCM."),
    ("obd_u0121", "obd", ("what is u0121", "u0121 code", "obd u0121"),
     "OBD-II U0121: Lost Communication with Anti-Lock Brake System (ABS) Control Module. Inspect ABS pump fuse, ground strap, and CAN bus connector at the ABS hydraulic unit."),
    ("obd_u0140", "obd", ("what is u0140", "u0140 code", "obd u0140"),
     "OBD-II U0140: Lost Communication with Body Control Module (BCM). Affects lights, wipers, central locking, or immobilizer. Check battery health, BCM fuses, and water leaks near the cabin fuse box."),
    # --- v6.0 ULTIMATE Expansion: 24 Automotive, Dashboard Lights, EV & Highway Cards ---
    ("auto_abs_light", "auto", ("abs warning light on", "what is abs light", "abs light dashboard"),
     "ABS Warning Light: Anti-lock braking is disabled, though regular hydraulic brakes still function. Common causes: dirty/failed wheel speed sensor (C0035/C0040), blown ABS fuse, or low brake fluid. If the RED brake light is ALSO on, stop immediately."),
    ("auto_tpms_light", "auto", ("tpms warning light", "what is tpms light", "tyre pressure light"),
     "TPMS (Tyre Pressure Monitoring System) Light: Solid light means one or more tyres is >=25% under-inflated - check cold PSI against the driver door-jamb sticker (typically 32-35 PSI). Flashing for 60s then solid means a dead TPMS sensor battery."),
    ("auto_epc_light", "auto", ("epc warning light", "what is epc light", "epc light on car"),
     "EPC (Electronic Power Control) Light (common on VW/Skoda/Audi): Fault in drive-by-wire throttle body, accelerator pedal sensor, brake-light switch, or engine speed sensor. Car may enter limp mode - scan OBD-II codes promptly."),
    ("auto_dpf_light", "auto", ("dpf warning light", "what is dpf regen", "diesel particulate filter"),
     "DPF (Diesel Particulate Filter) Warning (BS6 diesels): Soot has accumulated from short city trips. Drive steadily at 60-80 km/h (2,000-2,500 RPM) for 15-20 minutes for passive regeneration, or run parked regen per owner manual. Ignoring it clogs the DPF."),
    ("auto_adblue_def", "auto", ("adblue warning light", "what is adblue def", "diesel exhaust fluid"),
     "AdBlue / DEF (32.5% urea + deionized water) reduces NOx in BS6 SCR diesel engines. Refill ONLY into the blue DEF cap (NEVER into the diesel fuel tank!). If the DEF tank runs empty, the ECU legally prevents engine restart."),
    ("auto_glow_plug", "auto", ("glow plug light", "diesel glow plug warning", "coil light dashboard"),
     "Glow Plug (Coil) Light: On cold start, wait 2-5 seconds until it turns off before cranking a diesel engine. If it flashes while driving, it signals an engine management fault (fuel rail pressure, EGR, injector, or brake switch)."),
    ("auto_srs_airbag", "auto", ("airbag warning light", "srs light on dashboard", "what is srs light"),
     "SRS / Airbag Warning Light: A fault exists in the airbag, seatbelt pretensioner, crash sensor, or steering clockspring (often a loose yellow connector under the front seat). Airbags may NOT deploy in a collision - get scanned ASAP."),
    ("auto_oil_pressure_light", "auto", ("red oil can light", "oil pressure warning light", "low oil pressure"),
     "RED Oil Pressure Warning Light = STOP ENGINE IMMEDIATELY! It means loss of oil pressure (not just low oil), which can seize bearings in seconds. Pull over, shut off engine, wait 5 min, check dipstick, and tow if oil level is full."),
    ("auto_esp_traction", "auto", ("esp traction control light", "what is esc esp", "car skidding icon"),
     "Traction Control / ESP (Electronic Stability Program) Light: Flashing briefly on wet/gravel roads means ESP is actively braking individual wheels to prevent a skid. Solid light means ESP is turned off or has a wheel-speed/steering-angle sensor fault."),
    ("auto_cruise_control", "auto", ("how does cruise control work", "adaptive cruise control", "what is adas"),
     "Cruise Control holds a steady highway speed automatically; Adaptive Cruise Control (ACC) uses front radar/camera to maintain a safe following gap and brake/accelerate with traffic. Never use cruise control in heavy rain (hydroplaning risk)."),
    ("auto_regen_braking", "auto", ("regenerative braking ev", "how does regen braking work", "one pedal driving"),
     "Regenerative Braking in EVs and hybrids runs the traction motor in reverse as a generator when you lift off the accelerator, converting kinetic energy back into battery charge (recovering 15-30% range) and dramatically extending friction brake pad life."),
    ("auto_ev_soh", "auto", ("ev battery health soh", "ev battery degradation tips", "how to charge ev battery"),
     "EV Battery Health (SoH): Keep daily NMC lithium-ion state-of-charge between 20% and 80%, reserve 100% charges for long trips, minimize back-to-back DC fast charging in extreme heat, and avoid leaving the car parked at 0% or 100% for weeks."),
    ("auto_hybrid_car", "auto", ("how does hybrid car work", "strong hybrid vs mild hybrid", "phev meaning"),
     "Hybrid Vehicles combine a petrol engine with an electric motor. Mild Hybrids (48V ISG) assist torque/start-stop; Strong Hybrids (Toyota/Honda) drive short distances purely on EV power; PHEVs plug in for 40-100 km electric-only range."),
    ("auto_bs6_norms", "auto", ("what is bs6 emission", "bs4 vs bs6 difference", "bharat stage 6"),
     "BS6 (Bharat Stage 6, equivalent to Euro 6) cuts diesel NOx by ~68% and particulate matter by ~82% using DPF, SCR/AdBlue, ultra-low-sulfur fuel (10 ppm max), and real-time OBD-II emission monitoring."),
    ("auto_hydroplaning", "auto", ("what is hydroplaning", "car skidding in rain", "aquaplaning recovery"),
     "Hydroplaning happens when tyres ride on a wedge of standing water and lose grip. Recovery: DO NOT slam brakes or yank the steering wheel; ease smoothly off the accelerator, keep the wheel pointed straight, and wait for tyres to regain traction."),
    ("auto_brake_fade", "auto", ("brake fade downhill ghat", "brakes overheating mountain", "engine braking downhill"),
     "Brake Fade on long downhill ghats happens when overheated pads/fluid lose friction. Prevent it by downshifting to 2nd/3rd gear (or B/L mode) to use Engine Braking instead of riding the brake pedal continuously."),
    ("auto_jump_start", "auto", ("jump start cable order", "how to jump start car", "red black jumper cable"),
     "Safe Jump-Start Order: 1) Red (+) to dead battery (+), 2) Red (+) to donor battery (+), 3) Black (-) to donor battery (-), 4) Black (-) to unpainted metal ground bolt on dead car (NOT dead battery negative, avoiding sparks near hydrogen gas)."),
    ("auto_towing_awd", "auto", ("how to tow awd car", "flatbed tow awd vs fwd", "towing automatic car"),
     "Towing Rule: AWD/4WD vehicles MUST be towed on a flatbed truck (all 4 wheels off the ground) or you will destroy the center differential. FWD cars need front wheels lifted; RWD cars need rear wheels lifted (or flatbed)."),
    ("auto_tyre_blowout", "auto", ("tyre blowout highway", "what to do tire burst", "front tyre burst driving"),
     "Tyre Blowout Recovery: Grip the steering wheel firmly, DO NOT slam the brakes (which causes a violent spin), briefly hold steady throttle to stabilize straight-line momentum, then gently coast down, activate hazard lights, and pull onto the shoulder."),
    ("auto_car_submerged", "auto", ("car submerged in water escape", "sinking car escape steps", "break car window underwater"),
     "Submerged Car Escape (SWOC): Seatbelts off, Windows open/broken IMMEDIATELY (power windows work briefly; aim glass-breaker at side window corners, never laminated windshield), Out children first. Do not wait for cabin to fill."),
    ("auto_turbo_cooldown", "auto", ("turbocharger cooldown rule", "idle turbo engine before off", "turbo care tips"),
     "Turbocharger Care: After hard highway driving or climbing hills, idle the engine for 30-60 seconds before shutting off so circulating oil cools the glowing turbine bearing and prevents oil coking. Always use full-synthetic oil."),
    ("auto_dsg_vs_cvt", "auto", ("dsg vs cvt vs torque converter", "automatic gearbox types", "amt vs cvt"),
     "Automatic Transmissions: Torque Converter = smoothest & most durable; CVT = belt/pulley infinite ratios for best city efficiency; DCT/DSG = twin-clutch lightning shifts (watch overheating in bumper-to-bumper traffic); AMT = budget automated manual."),
    ("auto_oil_viscosity", "auto", ("what does 5w30 oil mean", "engine oil viscosity grade", "synthetic vs mineral oil"),
     "Engine Oil Grade (e.g., 5W-30): '5W' is cold-start winter viscosity (lower = flows faster at startup); '30' is hot operating viscosity at 100C. Always follow your owner manual grade and use full-synthetic for turbo/BS6 engines."),
    ("auto_coolant_flush", "auto", ("when to change coolant", "coolant color green pink", "mixing coolant types"),
     "Coolant Maintenance: Replace coolant every 3-5 years (or 60,000-100,000 km) to prevent rust and water-pump corrosion. Use a 50/50 coolant-to-distilled-water mix and never mix incompatible IAT (green) and OAT (pink/orange) coolants."),
    # --- v6.0 ULTIMATE Expansion: 14 Life-Safety, Survival & First-Aid Cards ---
    ("fa_stroke_fast", "safety", ("stroke signs fast test", "how to spot a stroke", "brain stroke emergency"),
     "Stroke Recognition (F.A.S.T.): Face drooping on one side, Arm weakness/drift when raised, Speech slurred or strange, Time to call emergency 112/108 IMMEDIATELY. Note the exact time symptoms started - clot-busting treatment is time-critical."),
    ("fa_heart_attack", "safety", ("heart attack warning signs", "chest pain emergency steps", "myocardial infarction first aid"),
     "Heart Attack Signs: Crushing chest pressure/pain spreading to left arm, jaw, neck, or back, cold sweat, nausea, and shortness of breath. Call 112/108 immediately, keep person seated/calm, and if not allergic, chew 1 regular aspirin (300-325 mg)."),
    ("fa_asthma_attack", "safety", ("asthma attack first aid", "inhaler emergency steps", "wheezing cant breathe"),
     "Asthma Attack First Aid: Sit the person upright (never lay flat), keep calm, and help them take their blue reliever inhaler (salbutamol/albuterol) - 1 puff every 30-60 seconds up to 10 puffs via spacer if available. Call 112/108 if no rapid relief."),
    ("fa_hypoglycemia", "safety", ("low blood sugar first aid", "diabetic hypoglycemia emergency", "sugar drop shaking sweating"),
     "Low Blood Sugar (Hypoglycemia) First Aid: Signs are shaking, sweating, confusion, and dizziness. If conscious and able to swallow, give 15g fast-acting sugar (3 glucose tablets, half cup fruit juice, or 1 tbsp sugar in water) and recheck in 15 min."),
    ("fa_dehydration_ors", "safety", ("ors formula homemade", "dehydration first aid", "oral rehydration solution"),
     "WHO Homemade ORS (Oral Rehydration Solution) for dehydration/diarrhea: Dissolve 6 level teaspoons of sugar + 1/2 level teaspoon of salt in 1 liter of clean drinking water. Sip frequently in small amounts; seek care if vomiting persists."),
    ("fa_bee_sting", "safety", ("bee sting first aid", "insect wasp sting treatment", "remove bee stinger"),
     "Bee/Wasp Sting First Aid: Scrape the stinger out sideways with a flat card/fingernail (don't squeeze venom sac with tweezers), wash with soap and water, and apply a cold pack for 15 min. Call 112/108 immediately for swelling throat/hives (anaphylaxis)."),
    ("fa_dog_bite", "safety", ("dog bite first aid", "animal bite rabies steps", "stray dog bite treatment"),
     "Dog/Animal Bite First Aid: Wash the wound thoroughly under running water with soap for a FULL 15 minutes immediately (critical to kill rabies virus), apply povidone-iodine/antiseptic, DO NOT suture tightly, and get anti-rabies vaccine (ARV) + tetanus shot at a hospital."),
    ("fa_eye_chemical", "safety", ("chemical splash in eye", "eye burn first aid", "battery acid in eye"),
     "Chemical in Eye First Aid: Flush the eye continuously with clean lukewarm water or saline for AT LEAST 15-20 minutes (tilt head so injured eye is lower, preventing runoff into the good eye). Remove contact lenses if easy; go to ER immediately."),
    ("fa_concussion", "safety", ("concussion signs head injury", "head hit warning signs", "brain concussion first aid"),
     "Concussion Red Flags: After any head impact, seek emergency care immediately for worsening headache, repeated vomiting, unequal pupils, slurred speech, drowsiness, confusion, or fluid from ears/nose. Rest mentally/physically and never resume sport same day."),
    ("fa_co_poisoning", "safety", ("carbon monoxide poisoning", "co gas car exhaust danger", "headache nausea closed garage"),
     "Carbon Monoxide (CO) Poisoning: Odorless, colorless lethal gas from car exhaust or generators in enclosed spaces. Signs: headache, dizziness, nausea, confusion. Immediately move everyone to fresh outdoor air and call 112/108."),
    ("fa_lightning_safety", "safety", ("lightning safety rules", "thunderstorm safety in car", "safe inside car lightning"),
     "Lightning Safety: A hard-top metal car is a safe Faraday cage (keep windows up, don't touch metal frame). Outdoors, NEVER shelter under isolated trees or open water; get inside a grounded building and wait 30 minutes after the last thunder."),
    ("fa_earthquake", "safety", ("earthquake safety steps", "drop cover hold on", "what to do in earthquake"),
     "Earthquake Safety: Indoors -> DROP to hands/knees, COVER head/neck under a sturdy table away from glass, HOLD ON until shaking stops (never use elevators). Outdoors -> move to open area away from buildings, trees, and power lines."),
    ("fa_flood_driving", "safety", ("driving through flood water", "turn around dont drown", "car hydrolock water"),
     "Flood Driving Rule ('Turn Around, Don't Drown'): Just 30 cm (1 ft) of moving water floats most cars, and water sucked into the air intake causes catastrophic engine Hydrolock (bent connecting rods). Never cross flooded underpasses."),
    ("fa_heat_cramps", "safety", ("heat cramps first aid", "muscle cramps hot weather", "heat exhaustion signs"),
     "Heat Cramps / Exhaustion First Aid: Move to shade or AC, loosen clothing, apply cool wet towels, gently stretch cramped muscles, and sip water or ORS/electrolytes slowly. If confusion or fainting occurs, treat as life-threatening Heatstroke (112/108)."),
    # --- v6.0 ULTIMATE Expansion: 34 Core STEM, CS, AI & Embedded Cards ---
    ("cs_quicksort", "cs", ("what is quicksort", "quicksort time complexity", "partition sorting algorithm"),
     "QuickSort is a divide-and-conquer sorting algorithm that picks a pivot, partitions elements smaller/larger than the pivot, and recurses. Average time O(n log n), worst-case O(n^2) (avoided via random/median-of-3 pivot), in-place O(log n) stack space."),
    ("cs_mergesort", "cs", ("what is mergesort", "merge sort complexity", "stable sorting algorithm"),
     "MergeSort recursively splits an array in half, sorts each half, and merges sorted halves. Guaranteed O(n log n) time in best, average, and worst cases, and is Stable (preserves equal-element order), requiring O(n) extra memory."),
    ("cs_binary_search", "cs", ("what is binary search", "binary search complexity", "ologn search"),
     "Binary Search finds a target in a SORTED array by repeatedly halving the search interval: compare mid = low + (high - low) / 2 (avoids integer overflow). Time complexity O(log n), space O(1) iterative - searches 1 million items in <=20 steps!"),
    ("cs_dp", "cs", ("what is dynamic programming", "memoization vs tabulation", "overlapping subproblems"),
     "Dynamic Programming (DP) solves complex problems with optimal substructure and overlapping subproblems by caching results: Top-Down Memoization (recursion + cache) or Bottom-Up Tabulation (iterative table), turning exponential time into polynomial time."),
    ("cs_big_o", "cs", ("what is big o notation", "time complexity order", "o1 ologn on onlogn"),
     "Big-O Notation describes worst-case algorithm growth rate as input size n grows: O(1) constant < O(log n) logarithmic < O(n) linear < O(n log n) linearithmic < O(n^2) quadratic < O(2^n) exponential."),
    ("ai_gradient_descent", "ai", ("what is gradient descent", "sgd adam optimizer", "learning rate ml"),
     "Gradient Descent minimizes a model's loss function by iteratively stepping weights opposite the gradient: w = w - lr * dL/dw. Mini-batch SGD and Adam (adaptive momentum + RMSProp) speed convergence on deep neural networks."),
    ("ai_backprop", "ai", ("what is backpropagation", "chain rule neural network", "how neural networks train"),
     "Backpropagation computes exact loss gradients for every weight in a neural network by applying the calculus Chain Rule backward from the output layer to the input layer, enabling gradient descent to update millions of weights efficiently."),
    ("ai_dropout", "ai", ("what is dropout regularization", "prevent overfitting ml", "l1 l2 regularization"),
     "Overfitting occurs when a model memorizes training noise and fails on unseen data. Regularization combats it: Dropout randomly zeroes neurons during training; L2 (weight decay) penalizes large weights; Early Stopping halts when validation loss rises."),
    ("ai_precision_recall", "ai", ("precision vs recall", "what is f1 score", "accuracy vs f1"),
     "Precision = TP / (TP + FP) (how many predicted positives are truly positive). Recall = TP / (TP + FN) (how many actual positives were caught). F1 Score = 2 * P * R / (P + R) is their harmonic mean - essential for imbalanced anomaly detection."),
    ("ai_confusion_matrix", "ai", ("what is confusion matrix", "true positive false positive", "tp fp tn fn"),
     "A Confusion Matrix tabulates classifier predictions against ground truth into 4 cells: True Positive (TP), False Positive (FP - false alarm), True Negative (TN), and False Negative (FN - missed fault)."),
    ("ai_quantization", "ai", ("int8 int4 quantization", "how does quantization work", "model compression tinyml"),
     "Quantization maps 32-bit float weights (FP32) to compact 8-bit (INT8, 4x smaller) or 4-bit (INT4, 8x smaller) integers using scale and zero-point: q = round(x / scale). It slashes Flash/RAM and accelerates MCU inference with minimal accuracy loss."),
    ("ai_lora", "ai", ("what is lora fine tuning", "low rank adaptation llm", "qlora meaning"),
     "LoRA (Low-Rank Adaptation) freezes pretrained LLM weights and injects tiny trainable rank-r matrices A and B (deltaW = B*A) into attention layers, cutting trainable parameters by >99% and enabling fine-tuning on consumer GPUs."),
    ("ai_self_attention", "ai", ("what is self attention", "query key value attention", "scaled dot product attention"),
     "Scaled Dot-Product Attention computes Attention(Q, K, V) = softmax((Q * K^T) / sqrt(d_k)) * V, allowing every token in a Transformer to dynamically weigh and attend to all other relevant tokens in parallel."),
    ("emb_dma", "embedded", ("what is dma embedded", "direct memory access microcontroller", "esp32 dma"),
     "DMA (Direct Memory Access) transfers data directly between peripherals (ADC, SPI, I2S, UART) and RAM without CPU intervention, freeing the ESP32 cores to run AI inference while sensor streams arrive at high speed."),
    ("emb_isr", "embedded", ("what is interrupt isr", "esp32 iram_attr interrupt", "hardware interrupt embedded"),
     "An Interrupt Service Routine (ISR) pauses normal CPU execution to handle urgent hardware events (GPIO edge, timer, UART RX) in microseconds. Keep ISRs ultra-short (set a flag/queue, never call Serial.print or malloc; mark IRAM_ATTR on ESP32)."),
    ("emb_watchdog", "embedded", ("what is watchdog timer", "esp32 wdt reset", "task watchdog embedded"),
     "A Watchdog Timer (WDT) is a hardware safety countdown that automatically reboots a frozen microcontroller if firmware hangs in an infinite loop and fails to 'feed/pet' the timer periodically."),
    ("emb_buck_boost", "embedded", ("buck vs boost converter", "dc dc converter efficiency", "ldo vs buck"),
     "A Buck converter efficiently steps DC voltage DOWN (e.g., 12V car battery -> 5V/3.3V at 85-95% efficiency); a Boost converter steps voltage UP. Unlike linear LDO regulators, switching converters don't waste excess voltage purely as heat."),
    ("emb_lipo_lifepo4", "embedded", ("lipo vs lifepo4 battery", "lithium battery chemistry", "18650 nominal voltage"),
     "Li-Ion/LiPo (3.6-3.7V nominal, 4.2V max) offers highest energy density (~250 Wh/kg) for drones/phones. LiFePO4 (3.2V nominal, 3.65V max) is thermally safer (virtually fire-proof) and lasts 3,000-5,000+ cycles for solar and EVs."),
    ("emb_pullup", "embedded", ("pull up vs pull down resistor", "floating gpio pin", "input_pullup esp32"),
     "A Pull-Up resistor (typically 10k ohm to VCC) or Pull-Down resistor (to GND) prevents a digital GPIO input from 'floating' at random noise voltage when a switch is open. ESP32 pins support internal INPUT_PULLUP (~45k ohm)."),
    ("emb_debounce", "embedded", ("what is switch debouncing", "button bounce fix", "hardware software debounce"),
     "Mechanical pushbuttons physically bounce open/closed for 5-20 ms when pressed, causing multiple false triggers. Fix via software debounce (ignore edges for 20-50 ms using millis()) or an RC low-pass filter + Schmitt trigger."),
    ("emb_nyquist", "embedded", ("what is nyquist theorem", "nyquist sampling rate", "aliasing signal processing"),
     "The Nyquist-Shannon Sampling Theorem states you must sample a signal at strictly MORE than 2x its highest frequency (f_s > 2 * f_max) to reconstruct it accurately without Aliasing (false lower-frequency ghosts)."),
    ("emb_fft", "embedded", ("what is fft", "fast fourier transform", "time domain to frequency domain"),
     "FFT (Fast Fourier Transform) converts a time-domain signal (like accelerometer vibration) into its frequency spectrum in O(N log N) time instead of O(N^2), letting you spot exact bearing/imbalance frequencies."),
    ("emb_rc_filter", "embedded", ("rc low pass filter", "cutoff frequency formula", "1 over 2 pi r c"),
     "An RC Low-Pass Filter passes low frequencies and attenuates high-frequency noise above its -3 dB cutoff frequency: f_c = 1 / (2 * pi * R * C). Widely used for anti-aliasing before MCU ADC pins."),
    ("emb_opamp", "embedded", ("what is op amp", "operational amplifier gain", "inverting non inverting opamp"),
     "An Operational Amplifier (Op-Amp) is a high-gain differential voltage amplifier. With negative feedback, it builds precise non-inverting amplifiers (Gain = 1 + Rf/Rin), inverting amplifiers (-Rf/Rin), voltage followers, and active filters."),
    ("emb_relay_mosfet", "embedded", ("relay vs mosfet", "when to use mosfet vs relay", "flyback diode relay"),
     "Mechanical Relays provide full galvanic isolation and switch AC/high-voltage loads (always add a flyback diode across the coil!). MOSFETs switch DC loads silently in nanoseconds with zero mechanical wear, ideal for PWM."),
    ("sci_kirchhoff", "science", ("kirchhoff laws kcl kvl", "kirchhoff current voltage law", "circuit analysis laws"),
     "Kirchhoff's Laws: KCL (Current Law) - sum of currents entering any circuit node equals sum leaving (charge conservation). KVL (Voltage Law) - sum of all voltage rises and drops around any closed loop equals zero (energy conservation)."),
    ("sci_faraday", "science", ("faraday law induction", "electromagnetic induction", "how alternator generates power"),
     "Faraday's Law of Electromagnetic Induction: A changing magnetic flux through a coil induces an electromotive force (voltage) proportional to -N * dPhi/dt. This principle powers alternators, electric generators, and transformers."),
    ("sci_thermo", "science", ("laws of thermodynamics", "first second law thermodynamics", "entropy meaning"),
     "Thermodynamics: 0th = thermal equilibrium; 1st = energy is conserved (deltaU = Q - W); 2nd = entropy (disorder) of an isolated system never decreases and heat flows spontaneously hot -> cold; 3rd = absolute zero (0 K) cannot be reached."),
    ("sci_doppler", "science", ("what is doppler effect", "siren pitch change physics", "redshift doppler"),
     "The Doppler Effect is the apparent shift in wave frequency when source and observer move relative to each other: pitch sounds higher as an ambulance approaches (waves compressed) and lower as it moves away (waves stretched)."),
    ("sci_bernoulli", "science", ("what is bernoulli principle", "how airplane wings generate lift", "fluid speed pressure"),
     "Bernoulli's Principle states that in a steady, incompressible fluid flow, an increase in fluid speed occurs simultaneously with a decrease in static pressure (P + 0.5*rho*v^2 + rho*g*h = constant) - key to carburetors, venturis, and aerodynamics."),
    ("sci_ideal_gas", "science", ("ideal gas law formula", "pv equals nrt", "gas pressure temperature"),
     "The Ideal Gas Law relates pressure (P), volume (V), moles (n), gas constant (R = 8.314 J/mol*K), and Kelvin temperature (T): P * V = n * R * T. Explains why tyre PSI rises when tyres heat up on highways!"),
    ("sci_quadratic", "science", ("quadratic formula", "solve ax2 bx c", "discriminant quadratic"),
     "The Quadratic Formula solves a*x^2 + b*x + c = 0: x = (-b +/- sqrt(b^2 - 4*a*c)) / (2*a). The discriminant D = b^2 - 4ac tells root count: D > 0 (2 real roots), D = 0 (1 repeated root), D < 0 (2 complex roots)."),
    ("sci_dna_rna", "science", ("dna vs rna difference", "what is dna double helix", "mrna role"),
     "DNA is a double-stranded helix (A-T, C-G bases, deoxyribose sugar) storing permanent genetic instructions in the nucleus. RNA is single-stranded (uses Uracil U instead of T, ribose sugar) and carries/translates instructions to build proteins."),
    ("sci_ph_scale", "science", ("what is ph scale", "acid vs base ph", "neutral ph water"),
     "The pH Scale (0 to 14) measures hydrogen ion concentration (-log10[H+]): pH < 7 is acidic (lemon ~2, battery acid ~1), pH = 7 is neutral (pure water), and pH > 7 is basic/alkaline (baking soda ~9, bleach ~12). Each unit is a 10x change."),
]

# ============================================================================
# 3. BITMASK FORWARD-CHAINING DIAGNOSTIC EXPERT SYSTEM (Component x Symptom)
# ============================================================================
# Components (bits 0..15)
COMP_EXHAUST      = 1 << 0
COMP_ENGINE       = 1 << 1
COMP_BRAKE        = 1 << 2
COMP_BATTERY      = 1 << 3
COMP_TYRE         = 1 << 4
COMP_STEERING     = 1 << 5
COMP_CLUTCH       = 1 << 6
COMP_TRANSMISSION = 1 << 7
COMP_AIRCON       = 1 << 8
COMP_COOLANT      = 1 << 9
COMP_SUSPENSION   = 1 << 10
COMP_FUEL         = 1 << 11
COMP_LIGHT        = 1 << 12
COMP_OIL          = 1 << 13

# Symptoms (bits 0..11)
SYMP_NOISE    = 1 << 0
SYMP_SMOKE    = 1 << 1
SYMP_SMELL    = 1 << 2
SYMP_LEAK     = 1 << 3
SYMP_VIBRATE  = 1 << 4
SYMP_OVERHEAT = 1 << 5
SYMP_WONTSTART= 1 << 6
SYMP_WEAK     = 1 << 7
SYMP_PULL     = 1 << 8
SYMP_SLIP     = 1 << 9
SYMP_STALL    = 1 << 10
SYMP_WARM     = 1 << 11

# Expert rules: (comp_mask, symp_mask, response_text)
EXPERT_RULES = [
    (COMP_EXHAUST, SYMP_NOISE,
     "Exhaust Noise Diagnosis: Likely a rusted hole/crack in the muffler or pipe, blown exhaust manifold gasket (ticking on cold start), loose heat shield rattling at specific RPMs, or broken catalytic converter honeycomb. Inspect when cold - exhaust leaks risk CO gas entering the cabin."),
    (COMP_EXHAUST, SYMP_SMOKE,
     "Exhaust Smoke Diagnosis: Thick sweet white smoke = burning coolant (head gasket); black smoke = rich fuel mixture (air filter/injector/MAF); blue-grey smoke = burning engine oil (rings/valve seals/turbo). Check coolant & oil levels before driving."),
    (COMP_EXHAUST, SYMP_SMELL,
     "Exhaust Smell Diagnosis: Rotten-egg sulfur smell = failing catalytic converter or rich fuel trim; raw petrol smell = misfire/leaking injector; sharp exhaust fumes in cabin = exhaust pipe/manifold leak (drive with windows open and repair urgently)."),
    (COMP_EXHAUST, SYMP_VIBRATE,
     "Exhaust Vibration Diagnosis: Usually a torn rubber exhaust hanger, loose exhaust clamp, or misaligned pipe touching the underbody frame. Check hangers once the exhaust cools down."),
    (COMP_ENGINE, SYMP_NOISE,
     "Engine Noise Diagnosis: Light rapid ticking = low oil or hydraulic lifters; sharp metallic pinging on acceleration = detonation/low-octane fuel; deep heavy knocking = worn rod bearings (STOP driving immediately and check oil level/pressure)."),
    (COMP_ENGINE, SYMP_VIBRATE | SYMP_STALL,
     "Engine Roughness/Stall Diagnosis: Common causes are cylinder misfire (spark plugs/coils, P0300), vacuum leak, dirty throttle body/MAF sensor, or worn engine mounts. Check live ECU vibration and scan OBD-II codes."),
    (COMP_ENGINE, SYMP_OVERHEAT,
     "Engine Overheat Diagnosis: Check coolant level (ONLY when cold!), radiator fan operation, thermostat, and water pump belt. Pull over safely if temperature exceeds 105C to avoid warping the cylinder head."),
    (COMP_ENGINE, SYMP_SMOKE,
     "Under-Hood Engine Smoke: Steam/white vapor = coolant leak onto hot engine or blown radiator hose; blue/grey acrid smoke = oil dripping onto exhaust manifold; electrical smoke = short circuit (kill ignition immediately)."),
    (COMP_ENGINE, SYMP_WONTSTART,
     "No-Start Diagnosis: Clicks or slow crank = weak battery (<12.0V) or corroded terminals; strong crank but no fire = fuel delivery/empty tank, spark plugs/coils, or faulty crankshaft position sensor (P0335)."),
    (COMP_BRAKE, SYMP_NOISE,
     "Brake Noise Diagnosis: High-pitched squealing = worn brake pad wear-indicator tab (replace pads soon); harsh metal grinding = pads worn down to backing plate damaging rotors (repair immediately)."),
    (COMP_BRAKE, SYMP_VIBRATE,
     "Brake Vibration Diagnosis: Pulsing pedal or steering shake while braking is almost always warped front brake rotors or uneven pad deposits. Have rotor runout measured and pads/rotors serviced."),
    (COMP_BRAKE, SYMP_PULL,
     "Brake Pull Diagnosis: Pulling to one side under braking points to a sticking brake caliper piston, collapsed rubber brake hose, or oil-contaminated pads on one wheel. Inspect urgently for safe stopping."),
    (COMP_BRAKE, SYMP_SMELL | SYMP_OVERHEAT | SYMP_SMOKE,
     "Overheated Brake Diagnosis: Burning smell or smoke from a wheel means a seized caliper or driving with the handbrake partially engaged. Pull over to cool down - never spray cold water on hot rotors."),
    (COMP_BRAKE, SYMP_WEAK | SYMP_LEAK,
     "Soft/Spongy Brake Diagnosis: Indicates air in hydraulic lines, old moisture-laden brake fluid, or a fluid leak at a caliper/wheel cylinder/master cylinder. Check brake fluid reservoir immediately; do not drive if pedal sinks to floor."),
    (COMP_BATTERY, SYMP_WEAK | SYMP_WONTSTART,
     "Battery/Charging Diagnosis: Healthy 12V battery reads ~12.6V engine-off and 13.8-14.4V engine-running. Below 12.0V off = weak/discharged battery; below 13.2V running = failing alternator or slipping belt."),
    (COMP_TYRE, SYMP_NOISE | SYMP_VIBRATE,
     "Tyre/Wheel Diagnosis: Humming/growling rising with speed = worn wheel bearing or cupped tyres; steering shake at 80-110 km/h = unbalanced wheels or bent rim. Check tyre PSI cold (30-35 PSI) and tread depth."),
    (COMP_TYRE, SYMP_LEAK | SYMP_WEAK,
     "Flat/Low Tyre Diagnosis: Check for embedded nails, leaking valve stem, or rim bead corrosion. Never drive on a flat tyre - swap to the spare on flat ground with hazards and handbrake on."),
    (COMP_STEERING, SYMP_VIBRATE | SYMP_NOISE,
     "Steering Noise/Shake Diagnosis: Whining when turning = low power-steering fluid or failing pump; clicking on sharp turns = worn CV axle joint; vibration at highway speed = wheel balance or tie-rod wear."),
    (COMP_STEERING, SYMP_PULL | SYMP_WEAK,
     "Steering Pull/Heavy Feel: Check front tyre pressures first, then wheel alignment, power steering fluid/electric assist fuse, and worn ball joints or control-arm bushings."),
    (COMP_CLUTCH, SYMP_SLIP | SYMP_SMELL | SYMP_NOISE,
     "Clutch Diagnosis: Rising RPM without speed gain + burnt-paper smell = worn clutch friction disc; grinding when engaging gears = failing slave/master cylinder or worn release bearing."),
    (COMP_TRANSMISSION, SYMP_SLIP | SYMP_NOISE | SYMP_LEAK,
     "Transmission Diagnosis: Delayed/hard shifts or RPM flare = low/burnt ATF fluid, clogged filter, or shift solenoid fault (scan P0700 sub-codes). Reddish fluid under the car indicates a transmission seal leak."),
    (COMP_AIRCON, SYMP_SMELL,
     "AC Odor Diagnosis: Musty smell comes from mold on the damp evaporator coil. Replace the cabin air filter, run fresh-air fan mode for 2 minutes before parking, and use AC evaporator cleaner."),
    (COMP_AIRCON, SYMP_WARM | SYMP_WEAK | SYMP_NOISE,
     "AC Cooling/Noise Diagnosis: Warm air points to low refrigerant (leak), blown compressor relay/fuse, or dead condenser fan. Rattling when AC turns on indicates a failing compressor clutch bearing."),
    (COMP_COOLANT, SYMP_LEAK | SYMP_OVERHEAT | SYMP_SMELL,
     "Cooling System Diagnosis: Sweet smell or green/pink/orange fluid = coolant leak (hose, clamp, water pump, or radiator). Top up only when cold and pressure-test before driving long distances."),
    (COMP_SUSPENSION, SYMP_NOISE | SYMP_VIBRATE,
     "Suspension Diagnosis: Clunking over bumps = worn sway-bar links, ball joints, or strut mounts; excessive bouncing after speed bumps = blown shock absorbers/struts. Inspect to prevent uneven tyre wear."),
    (COMP_FUEL, SYMP_SMELL | SYMP_LEAK | SYMP_WEAK,
     "Fuel System Diagnosis: Raw fuel smell/leak = cracked fuel line, loose gas cap (P0442), or leaking injector (fire hazard - fix immediately). Poor mileage = under-inflated tyres, dirty air filter, or bad O2/MAF sensor."),
    (COMP_LIGHT, SYMP_WEAK | SYMP_VIBRATE,
     "Lighting/Electrical Diagnosis: Lights dimming at idle & brightening on rev = weak alternator; flickering on bumps = loose battery clamp, corroded ground strap, or loose bulb connector."),
    (COMP_OIL, SYMP_LEAK | SYMP_SMELL | SYMP_SMOKE,
     "Oil System Diagnosis: Black/brown slick drip under engine = drain plug washer, oil filter gasket, or valve cover leak. Burning oil smell = oil dripping onto hot exhaust. Check dipstick level immediately."),
]

# ============================================================================
# 4. CANONICAL BIT-LEVEL HUFFMAN CODEC (Zero-Heap C++ Decoder)
# ============================================================================
def build_canonical_huffman(strings: List[str]):
    # Include NUL terminator (0) for every string so decoder stops cleanly
    freq = Counter()
    for s in strings:
        b = s.encode("ascii", "ignore")
        for ch in b:
            freq[ch] += 1
        freq[0] += 1

    # Build Huffman tree
    heap = [[w, [sym, 0]] for sym, w in freq.items()]
    heapq.heapify(heap)
    while len(heap) > 1:
        lo = heapq.heappop(heap)
        hi = heapq.heappop(heap)
        for pair in lo[1:]:
            pair[1] += 1
        for pair in hi[1:]:
            pair[1] += 1
        heapq.heappush(heap, [lo[0] + hi[0]] + lo[1:] + hi[1:])

    lengths = {sym: max(1, length) for sym, length in heap[0][1:]}
    max_len = max(lengths.values())
    assert max_len <= 24, f"Huffman code too long: {max_len}"

    # Canonical code assignment: sort by (length, symbol)
    ordered = sorted(lengths.items(), key=lambda x: (x[1], x[0]))
    codes: Dict[int, Tuple[int, int]] = {}
    code = 0
    prev_len = 0
    count_by_len = [0] * (max_len + 1)
    symbols_ordered = []

    for sym, clen in ordered:
        code <<= (clen - prev_len)
        codes[sym] = (code, clen)
        count_by_len[clen] += 1
        symbols_ordered.append(sym)
        code += 1
        prev_len = clen

    # Encode all strings into a single packed bitstream with bit offsets
    bit_buf = bytearray()
    cur_byte = 0
    cur_bits = 0
    bit_offsets = []

    def push_bits(val: int, nbits: int):
        nonlocal cur_byte, cur_bits
        for i in range(nbits - 1, -1, -1):
            cur_byte = (cur_byte << 1) | ((val >> i) & 1)
            cur_bits += 1
            if cur_bits == 8:
                bit_buf.append(cur_byte)
                cur_byte = 0
                cur_bits = 0

    for s in strings:
        bit_offsets.append(len(bit_buf) * 8 + cur_bits)
        for ch in s.encode("ascii", "ignore"):
            c, cl = codes[ch]
            push_bits(c, cl)
        c, cl = codes[0]
        push_bits(c, cl)

    if cur_bits > 0:
        bit_buf.append(cur_byte << (8 - cur_bits))

    # Self-test canonical decoder (exact mirror of C++ decoder)
    first_code = [0] * (max_len + 1)
    first_sym = [0] * (max_len + 1)
    c_acc = 0
    s_acc = 0
    for l in range(1, max_len + 1):
        c_acc <<= 1
        first_code[l] = c_acc
        first_sym[l] = s_acc
        c_acc += count_by_len[l]
        s_acc += count_by_len[l]

    def decode_one(bit_pos: int) -> str:
        out = bytearray()
        bp = bit_pos
        while True:
            code_val = 0
            for l in range(1, max_len + 1):
                bit = (bit_buf[bp >> 3] >> (7 - (bp & 7))) & 1
                bp += 1
                code_val = (code_val << 1) | bit
                if code_val - first_code[l] < count_by_len[l]:
                    sym = symbols_ordered[first_sym[l] + (code_val - first_code[l])]
                    if sym == 0:
                        return out.decode("ascii")
                    out.append(sym)
                    break

    for idx, orig in enumerate(strings):
        dec = decode_one(bit_offsets[idx])
        assert dec == orig.encode("ascii", "ignore").decode("ascii"), f"Huffman mismatch at {idx}"

    raw_bytes = sum(len(s.encode("ascii", "ignore")) + 1 for s in strings)
    return {
        "max_len": max_len,
        "count_by_len": count_by_len,
        "first_code": first_code,
        "first_sym": first_sym,
        "symbols": symbols_ordered,
        "bitstream": bytes(bit_buf),
        "bit_offsets": bit_offsets,
        "raw_bytes": raw_bytes,
    }

# ============================================================================
# 5. 128-BIT BINARY SIMHASH SEMANTIC FINGERPRINTS (16 Bytes / Card)
# ============================================================================
def compute_simhash128(text: str) -> Tuple[int, int]:
    acc = [0] * 128
    # Word stems (weight 3)
    toks = tokenize(text)
    for t in toks:
        h1 = fnv1a64(t, 14695981039346656037)
        h2 = fnv1a64(t, 0x9E3779B97F4A7C15)
        for b in range(64):
            acc[b] += 3 if ((h1 >> b) & 1) else -3
            acc[64 + b] += 3 if ((h2 >> b) & 1) else -3
    # Character 3-grams of stems (weight 1 — gives morphology/typo resilience)
    for t in toks:
        padded = f"^{t}$"
        for i in range(len(padded) - 2):
            g = padded[i:i+3]
            h1 = fnv1a64(g, 0xCBF29CE484222325)
            h2 = fnv1a64(g, 0x517CC1B727220A95)
            for b in range(64):
                acc[b] += 1 if ((h1 >> b) & 1) else -1
                acc[64 + b] += 1 if ((h2 >> b) & 1) else -1
    lo = 0
    hi = 0
    for b in range(64):
        if acc[b] >= 0:
            lo |= (1 << b)
        if acc[64 + b] >= 0:
            hi |= (1 << b)
    return lo, hi

# ============================================================================
# 6. BUILD & EXPORT C++ HEADER (firmware/neurosym_vault.h)
# ============================================================================
def export_all():
    # Combine KNOWLEDGE_CARDS + EXTRA_CARDS
    cards = []
    seen_ids = set()
    for c in KNOWLEDGE_CARDS:
        if c.cid not in seen_ids:
            seen_ids.add(c.cid)
            cards.append((c.cid, c.domain, c.queries, c.answer.encode("ascii", "ignore").decode("ascii")))
    for cid, dom, qs, ans in EXTRA_CARDS:
        if cid not in seen_ids:
            seen_ids.add(cid)
            cards.append((cid, dom, qs, ans.encode("ascii", "ignore").decode("ascii")))

    n_cards = len(cards)
    n_rules = len(EXPERT_RULES)

    # All Huffman strings: [0 .. n_cards-1] = card answers, [n_cards .. n_cards+n_rules-1] = expert rules
    all_strings = [c[3] for c in cards] + [r[2] for r in EXPERT_RULES]
    huff = build_canonical_huffman(all_strings)

    # Build CSR Inverted Index over queries (weight 3) + answer (weight 1)
    # Keyed by 32-bit FNV-1a hash of stemmed token
    postings: Dict[int, Dict[int, int]] = defaultdict(lambda: defaultdict(int))
    doc_lens = []
    simhashes = []

    for cid_idx, (_, dom, qs, ans) in enumerate(cards):
        q_text = " ".join(qs)
        p_toks = tokenize(qs[0]) if qs else []
        s_toks = tokenize(" ".join(qs[1:])) if len(qs) > 1 else []
        q_toks = p_toks + s_toks
        a_toks = tokenize(ans)
        doc_lens.append(min(255, max(1, len(q_toks) + len(a_toks) // 2)))

        for t in p_toks:
            postings[fnv1a32(t)][cid_idx] += 5
        for t in s_toks:
            postings[fnv1a32(t)][cid_idx] += 3
        for t in a_toks:
            postings[fnv1a32(t)][cid_idx] += 1

        # 128-bit SimHash over queries + first 120 chars of answer
        simhashes.append(compute_simhash128(q_text + " " + ans[:120]))

    avg_dl = sum(doc_lens) / max(1, len(doc_lens))

    # Sort vocabulary by hash for O(log V) binary search in C++
    vocab_hashes = sorted(postings.keys())
    vocab_entries = []  # (hash, idf_q8, post_off, post_len)
    flat_postings = []  # (card_id_u16, tf_u8) packed as uint16_t: (card_id << 4) | min(15, tf)
    # Wait: up to 4095 cards with 12-bit card_id + 4-bit tf = 2 bytes per posting!
    assert n_cards < 4096

    for h in vocab_hashes:
        doc_map = postings[h]
        df = len(doc_map)
        idf = math.log((n_cards - df + 0.5) / (df + 0.5) + 1.0)
        idf_q = min(255, max(1, int(round(idf * 32.0))))  # Q3.5 fixed-point
        off = len(flat_postings)
        for doc_id, tf in sorted(doc_map.items()):
            tf_c = min(15, tf)
            flat_postings.append((doc_id << 4) | tf_c)
        vocab_entries.append((h, idf_q, off, len(doc_map)))

    # Domain table
    domains = sorted({c[1] for c in cards})
    dom_to_id = {d: i for i, d in enumerate(domains)}
    card_dom_ids = [dom_to_id[c[1]] for c in cards]

    # Emit C++ header
    out_lines = [
        "#pragma once",
        "// Auto-generated by src/neurosym_export.py — BlackBox Neuro-Symbolic v5 Vault",
        "// Algorithms: Canonical Huffman + CSR BM25+ Inverted Index + 128-bit SimHash + Bitmask Expert Rules",
        "#include <stdint.h>",
        "",
        f"#define NSYM_NUM_CARDS      {n_cards}U",
        f"#define NSYM_NUM_RULES      {n_rules}U",
        f"#define NSYM_NUM_STRINGS    {len(all_strings)}U",
        f"#define NSYM_VOCAB_SIZE     {len(vocab_entries)}U",
        f"#define NSYM_POSTINGS_SIZE  {len(flat_postings)}U",
        f"#define NSYM_HUFF_MAX_LEN   {huff['max_len']}U",
        f"#define NSYM_AVG_DOC_LEN    {avg_dl:.2f}f",
        "",
        "struct NsymVocabEntry {",
        "    uint32_t hash;",
        "    uint16_t post_off;",
        "    uint8_t  post_len;",
        "    uint8_t  idf_q;",
        "};",
        "",
        "struct NsymExpertRule {",
        "    uint16_t comp_mask;",
        "    uint16_t symp_mask;",
        "    uint16_t str_idx;",
        "};",
        "",
        f"static const char* const kNsymDomains[{len(domains)}] = {{ " +
        ", ".join(f'"{d}"' for d in domains) + " };",
        "",
    ]

    def fmt_arr(name: str, ctype: str, vals: List[int], per_line: int = 16, hex_fmt: bool = False):
        out_lines.append(f"static const {ctype} {name}[{len(vals)}] = {{")
        for i in range(0, len(vals), per_line):
            chunk = vals[i:i+per_line]
            if hex_fmt:
                row = ", ".join(f"0x{v:X}" for v in chunk)
            else:
                row = ", ".join(str(v) for v in chunk)
            out_lines.append(f"    {row},")
        out_lines.append("};")
        out_lines.append("")

    fmt_arr("kNsymHuffCount", "uint8_t", huff["count_by_len"], 18)
    fmt_arr("kNsymHuffFirstCode", "uint32_t", huff["first_code"], 12)
    fmt_arr("kNsymHuffFirstSym", "uint8_t", huff["first_sym"], 18)
    fmt_arr("kNsymHuffSyms", "uint8_t", huff["symbols"], 16)
    fmt_arr("kNsymHuffBits", "uint8_t", list(huff["bitstream"]), 16, hex_fmt=True)
    fmt_arr("kNsymStrBitOff", "uint32_t", huff["bit_offsets"], 12)
    fmt_arr("kNsymCardDom", "uint8_t", card_dom_ids, 20)
    fmt_arr("kNsymDocLen", "uint8_t", doc_lens, 20)

    # 128-bit SimHash fingerprints (lo, hi)
    out_lines.append(f"static const uint64_t kNsymSimLo[{n_cards}] = {{")
    for i in range(0, n_cards, 4):
        row = ", ".join(f"0x{simhashes[j][0]:016X}ULL" for j in range(i, min(i+4, n_cards)))
        out_lines.append(f"    {row},")
    out_lines.append("};")
    out_lines.append("")
    out_lines.append(f"static const uint64_t kNsymSimHi[{n_cards}] = {{")
    for i in range(0, n_cards, 4):
        row = ", ".join(f"0x{simhashes[j][1]:016X}ULL" for j in range(i, min(i+4, n_cards)))
        out_lines.append(f"    {row},")
    out_lines.append("};")
    out_lines.append("")

    # Sorted Vocabulary (8 bytes/entry)
    out_lines.append(f"static const NsymVocabEntry kNsymVocab[{len(vocab_entries)}] = {{")
    for h, idf_q, off, plen in vocab_entries:
        out_lines.append(f"    {{ 0x{h:08X}UL, {off}U, {min(255, plen)}U, {idf_q}U }},")
    out_lines.append("};")
    out_lines.append("")

    # Packed Postings (2 bytes/entry)
    fmt_arr("kNsymPostings", "uint16_t", flat_postings, 16, hex_fmt=True)

    # Expert Rules (6 bytes/rule)
    out_lines.append(f"static const NsymExpertRule kNsymExpertRules[{n_rules}] = {{")
    for idx, (cm, sm, _) in enumerate(EXPERT_RULES):
        out_lines.append(f"    {{ 0x{cm:04X}U, 0x{sm:04X}U, {n_cards + idx}U }},")
    out_lines.append("};")
    out_lines.append("")

    header_text = "\n".join(out_lines)
    (FW_DIR / "neurosym_vault.h").write_text(header_text)
    shutil.copy2(FW_DIR / "neurosym_vault.h", SKETCH_DIR / "neurosym_vault.h")

    # Compute exact Flash .rodata footprint
    huff_bytes = len(huff["bitstream"]) + len(huff["bit_offsets"]) * 4 + len(huff["symbols"]) + 64
    bm25_bytes = len(vocab_entries) * 8 + len(flat_postings) * 2 + n_cards * 2
    sim_bytes = n_cards * 16
    rule_bytes = n_rules * 6
    total_rodata = huff_bytes + bm25_bytes + sim_bytes + rule_bytes

    print(f"[NeuroSym v5] Cards: {n_cards} | Expert Rules: {n_rules} | Vocab: {len(vocab_entries)} | Postings: {len(flat_postings)}")
    print(f"[NeuroSym v5] Huffman Text : {len(huff['bitstream']):,} B (raw {huff['raw_bytes']:,} B -> {100.0*len(huff['bitstream'])/huff['raw_bytes']:.1f}% of original!)")
    print(f"[NeuroSym v5] CSR BM25 Idx : {bm25_bytes:,} B")
    print(f"[NeuroSym v5] 128b SimHash : {sim_bytes:,} B (16 B/card)")
    print(f"[NeuroSym v5] TOTAL FLASH  : {total_rodata:,} B ({total_rodata/1024.0:.1f} KB)  [vs 490.8 KB in v4 -> {490.8/(total_rodata/1024.0):.1f}x SMALLER!]")

if __name__ == "__main__":
    export_all()
