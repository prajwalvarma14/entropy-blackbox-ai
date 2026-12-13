#!/usr/bin/env python3
"""
BlackBox X-AI — 500-Case Ultimate Live ESP32 Serial HIL Stress-Test Suite (v3)
==============================================================================
Uses the exact same Serial [QA] protocol as blackbox_ai_studio.py — no g++ needed!
Tests 12 categories: greetings, reactions, Hinglish/Kannada/Gen-Z slang,
emotional support, deep talk & offline refusals, heavy typos, personal memory,
60 calculations/tools, 45 CS/AI/science knowledge cards, full Lean-6-Game flows,
35 Car/OBD/ECU telemetry regressions, and 25 adversarial/CAPS/punctuation traps.

Usage:
    python test_blackbox_chat_v3_500.py --port COM12
    python test_blackbox_chat_v3_500.py --port COM12 --delay 0.03
    python test_blackbox_chat_v3_500.py --dry-run
"""

import argparse
import csv
import datetime
import re
import statistics
import sys
import time
from typing import List, Tuple

try:
    import serial
except ImportError:
    serial = None


QA_META_RE = re.compile(r"\[QA\]\s+cmd=(\S+)\s+valid=(\S+)\s+parse=(\d+)\s+us")

CHAT_HIJACK_PHRASES = (
    "obd p",
    "hard/heavy steering",
    "steering diagnosis",
    "musty ac smell",
    "evaporator coil",
    "sensor_fault",
    "vehicle status is",
    "coolant",
    "alternator",
    "throttle body",
    "radiator",
    "brake pad",
    "capsaicin",
    "cap theorem",
    "lorentz force",
    "virtual reality (vr)",
    "sunk cost fallacy",
    "alphago",
    "abdul kalam",
)


def build_500_test_cases() -> List[Tuple[str, str, List[str], bool]]:
    """
    Returns 500 tuples of (category, query, expected_keywords, is_general_chat).
    """
    raw: List[Tuple[str, str, List[str], bool]] = []

    # ------------------------------------------------------------------
    # 01. Greetings, Farewells & Time-of-Day (45 tests)
    # ------------------------------------------------------------------
    c01 = [
        "yo", "heyy", "hi", "hi bro", "hello",
        "hey", "hey there", "hey bro", "hola", "namaste",
        "gm", "good morning", "morning", "good afternoon", "good evening",
        "evening", "gn", "good night", "good night bro", "night",
        "wsp", "wsp bro", "wassup", "what's up", "whats up",
        "sup", "sup bro", "how are u", "how are you", "how r u doing",
        "how is it going", "what are u doing", "wyd", "nothing much", "just chilling",
        "all good", "im fine", "fine", "doing good", "brb",
        "gtg", "ttyl", "cya", "u awake?", "still up?",
    ]
    for q in c01:
        raw.append(("01. Greetings & Check-ins", q, [], True))

    # ------------------------------------------------------------------
    # 02. Short Reactions, Fillers & Continuations (50 tests)
    # ------------------------------------------------------------------
    c02 = [
        "why", "really?", "fr?", "for real?", "for real bro?",
        "nice", "okay", "ok", "cool", "hmm",
        "interesting", "yaa anything else", "anything else", "tell me more", "go on",
        "and then?", "same here", "true", "true that", "haha",
        "lol", "lmao", "hehe", "no way", "makes sense",
        "fair enough", "got it", "continue", "wdym", "wait what",
        "seriously?", "damn", "whoa", "wow", "why tho",
        "say less", "facts", "nvm", "never mind", "my bad",
        "sorry", "oops", "i agree", "agree", "crazy",
        "mind blown", "wild", "bet", "word", "alright",
    ]
    for q in c02:
        raw.append(("02. Reactions & Follow-ups", q, [], True))

    # ------------------------------------------------------------------
    # 03. Hinglish, Kannada/South-Indian & Gen-Z Slang (55 tests)
    # ------------------------------------------------------------------
    c03 = [
        "kya scene hai", "kya haal hai bhai", "bor ho gaya yaar", "bas timepass", "sahi hai bro",
        "mast hai", "chalo kuch baat karte hain", "aur batao", "kuch naya batao", "bore lag raha hai",
        "ekdum mast", "theek hai bro", "idk man", "lowkey tired", "no cap",
        "vibe check", "im dead", "bruh", "chill kar", "sab badhiya",
        "kya kar raha hai", "bhai sun", "macha", "macha what scene", "en samachara",
        "chill maar", "tension mat le", "thak gaya yaar", "neend aa rahi hai", "bhook lagi hai",
        "im cooked", "delulu", "sus", "goated", "valid",
        "kya chal raha hai", "khana khaya", "pak gaya yaar", "bhai ek baat bata", "scene kya hai",
        "en madthidya", "oota aytha", "chennagide", "guru", "anna",
        "deadass", "ngl", "tbh", "smh", "based",
        "lit", "fire", "mid", "touch grass", "main character",
    ]
    for q in c03:
        raw.append(("03. Hinglish, Desi & Gen-Z", q, [], True))

    # ------------------------------------------------------------------
    # 04. Emotional Support, Advice & Decisions (45 tests)
    # ------------------------------------------------------------------
    c04 = [
        "had a really rough day", "i feel burned out", "cant sleep", "im stressed about exams",
        "nobody listens", "i feel lonely", "just need to vent", "vent",
        "everything feels overwhelming", "im tired of everything", "feeling anxious today", "feeling low",
        "i messed up today", "need some motivation", "hype me up", "stop procrastinating",
        "thanks that actually helped", "appreciate you bro", "im bored", "entertain me",
        "i feel stuck", "im overthinking", "cant focus", "cheer me up",
        "roast me", "compliment me", "should i study or sleep", "should i buy a laptop or pc",
        "wish me luck", "interview tomorrow", "hackathon tomorrow", "calm me down",
        "pep talk", "stop overthinking", "stay motivated", "build confidence",
        "deal with failure", "failed my exam", "i am sad", "i am happy",
        "i am angry", "feeling lazy", "need a break", "good job",
        "you are awesome",
    ]
    for q in c04:
        raw.append(("04. Emotional & Advice", q, [], True))

    # ------------------------------------------------------------------
    # 05. Deep Talk, Identity, Fun & Offline Refusals (45 tests)
    # ------------------------------------------------------------------
    c05 = [
        "deep talk", "deep thoughts", "late night talk", "talk to me",
        "what is consciousness", "hard problem", "hard problem of consciousness", "philosophy",
        "meaning of life", "are we in a simulation", "simulation hypothesis", "are we alone",
        "do you have feelings", "are you alive", "who made you", "what are you",
        "ask me a question", "shower thought", "surprise me", "tell me a joke",
        "is free will real", "why do we dream", "what is love", "what is happiness",
        "will ai take over", "will ai replace programmers", "are you chatgpt", "are you gemini",
        "whats the weather in delhi", "whats the weather today", "who won the match today", "latest news",
        "bitcoin price right now", "can you browse the internet", "debate me", "would you rather",
        "truth or dare", "tell me a riddle", "write a haiku", "give me a quote",
        "tell me a story", "another one", "do you sleep", "where do you live",
        "flex on me",
    ]
    for q in c05:
        raw.append(("05. Deep Talk & Offline OOD", q, [], True))

    # ------------------------------------------------------------------
    # 06. Heavy Typos, Stretched Letters & Fast Texting (45 tests)
    # ------------------------------------------------------------------
    c06 = [
        "wht r u doing", "im bord", "tel me smthing cool", "how r u tday", "thx bro",
        "gud mrng", "gud nite", "dep thots", "anthing else", "tll me more",
        "im stresed", "cnt sleep", "wht is ur name", "u ther?", "borde af",
        "helooo", "hiiiii", "hw r u", "im tirdd", "soooo boreddd",
        "tel me a jok", "gud evng", "gnite", "thnks bro", "ntg much",
        "juz chilin", "okaayy", "dep tlk", "consciusness", "anthng else",
        "yesssss", "nooooo", "hlo", "whtsap", "plz help",
        "sory", "ty bro", "tysm", "kya haal h", "bor ho gya",
        "mast h", "sahi h", "chalo bat krte h", "aur btao", "gud aftrnoon",
    ]
    for q in c06:
        raw.append(("06. Heavy Typos & Fast Text", q, [], True))

    # ------------------------------------------------------------------
    # 07. Personal Working Memory & Recall (15 tests)
    # ------------------------------------------------------------------
    c07 = [
        ("my name is Prajwal", ["prajwal"]),
        ("what is my name", ["prajwal"]),
        ("i live in Mysuru", ["mysuru"]),
        ("i like robotics", ["robotics"]),
        ("my goal is edge ai", ["edge ai"]),
        ("what do you know about me", ["prajwal", "mysuru", "robotics"]),
        ("who am i", ["prajwal"]),
        ("call me Boss", ["boss"]),
        ("what is my name", ["boss"]),
        ("my name is Prajwal", ["prajwal"]),
        ("what did we just talk about", ["talk", "topic", "started"]),
        ("last topic", ["topic", "started"]),
        ("repeat that", ["topic", "started", "prajwal"]),
        ("i am from Karnataka", ["karnataka"]),
        ("what do you know about me", ["prajwal", "karnataka"]),
    ]
    for q, exp in c07:
        raw.append(("07. Personal Memory", q, exp, False))

    # ------------------------------------------------------------------
    # 08. Calculations, Conversions & Engineering Tools (60 tests)
    # ------------------------------------------------------------------
    c08 = [
        ("15% of 240", ["36"]),
        ("20% of 1500", ["300"]),
        ("18% of 4500", ["810"]),
        ("5% of 800", ["40"]),
        ("12.5% of 640", ["80"]),
        ("25 * 48", ["1200"]),
        ("144 / 12", ["12"]),
        ("999 + 1001", ["2000"]),
        ("500 - 175", ["325"]),
        ("(15 + 25) * 4", ["160"]),
        ("(100 - 20) / 8", ["10"]),
        ("2^10", ["1024"]),
        ("2^16", ["65536"]),
        ("3^5", ["243"]),
        ("sqrt(625)", ["25"]),
        ("sqrt(144)", ["12"]),
        ("sqrt(2)", ["1.41"]),
        ("100 km to miles", ["62.1"]),
        ("50 miles to km", ["80.4", "80.5"]),
        ("10 km to miles", ["6.2"]),
        ("37 c to f", ["98.6"]),
        ("0 c to f", ["32"]),
        ("100 c to f", ["212"]),
        ("100 f to c", ["37.7", "37.8"]),
        ("68 f to c", ["20"]),
        ("70 kg to lbs", ["154.3"]),
        ("100 kg to lbs", ["220.4", "220.5"]),
        ("150 lbs to kg", ["68.0"]),
        ("100 kmh to mph", ["62.1"]),
        ("60 mph to kmh", ["96.5", "96.6"]),
        ("2.2 bar to psi", ["31.9"]),
        ("32 psi to bar", ["2.2"]),
        ("100 kw to hp", ["134.1"]),
        ("200 hp to kw", ["149.1"]),
        ("200 nm to lbft", ["147.5"]),
        ("split 1450 by 5", ["290"]),
        ("split 3600 by 6", ["600"]),
        ("split 999 by 3", ["333"]),
        ("bmi 70 kg 175 cm", ["22.8", "22.9"]),
        ("bmi 80 kg 180 cm", ["24.6", "24.7"]),
        ("bmi 60 kg 170 cm", ["20.7", "20.8"]),
        ("255 in binary", ["11111111"]),
        ("42 in binary", ["101010"]),
        ("16 in binary", ["10000"]),
        ("255 in hex", ["ff"]),
        ("1024 in hex", ["400"]),
        ("4095 in hex", ["fff"]),
        ("quad 1 -5 6", ["3", "2"]),
        ("quad 1 -7 12", ["4", "3"]),
        ("quad 1 0 -9", ["3", "-3"]),
        ("compound 10000 at 10% for 3 years", ["13310"]),
        ("compound 5000 at 8% for 5 years", ["7346"]),
        ("reverse blackbox", ["xobkcalb"]),
        ("reverse esp32", ["23pse"]),
        ("is racecar a palindrome", ["palindrome", "yes"]),
        ("is madam a palindrome", ["palindrome", "yes"]),
        ("morse sos", ["...", "---"]),
        ("flip a coin", ["heads", "tails"]),
        ("roll a dice", ["rolled", "dice"]),
        ("generate a password", ["password"]),
    ]
    for q, exp in c08:
        raw.append(("08. Calculations & Tools", q, exp, False))

    # ------------------------------------------------------------------
    # 09. CS, AI, Science & Space Knowledge Vault (45 tests)
    # ------------------------------------------------------------------
    c09 = [
        ("what is docker", ["container", "docker", "os"]),
        ("what is big o", ["time", "complexity", "o("]),
        ("what is esp32", ["esp32", "240", "wi-fi", "ble", "dual"]),
        ("what is mqtt", ["mqtt", "broker", "pub", "iot"]),
        ("what is i2c", ["i2c", "sda", "scl", "wire"]),
        ("what is spi", ["spi", "mosi", "miso", "clock"]),
        ("what is uart", ["uart", "tx", "rx", "baud", "serial"]),
        ("what is pwm", ["pwm", "duty", "pulse"]),
        ("what is can bus", ["can", "bus", "ecu", "differential"]),
        ("what is kalman filter", ["kalman", "state", "noise", "predict"]),
        ("what is pid controller", ["pid", "proportional", "integral", "derivative"]),
        ("what is crispr", ["crispr", "dna", "gene", "cas9"]),
        ("what is fermi paradox", ["fermi", "alien", "galaxy", "quiet"]),
        ("what is black hole", ["gravity", "event horizon", "light"]),
        ("what is quantum computing", ["qubit", "superposition", "quantum"]),
        ("what is blockchain", ["block", "hash", "ledger", "decentralized"]),
        ("what is rest api", ["http", "get", "post", "rest"]),
        ("what is git", ["git", "version", "commit", "branch"]),
        ("what is linux", ["linux", "kernel", "open"]),
        ("what is python", ["python", "interpreted", "language"]),
        ("what is neural network", ["layer", "weight", "neuron", "train"]),
        ("what is overfitting", ["memoriz", "train", "generaliz", "overfit"]),
        ("what is gradient descent", ["gradient", "loss", "step", "minimum"]),
        ("what is tinyml", ["microcontroller", "int8", "edge", "tinyml"]),
        ("what is bluetooth low energy", ["ble", "gatt", "power", "bluetooth"]),
        ("what is tcp vs udp", ["tcp", "udp", "reliable", "packet"]),
        ("what is dns", ["dns", "domain", "ip"]),
        ("what is sql", ["sql", "database", "query", "table"]),
        ("what is recursion", ["itself", "base case", "recursion"]),
        ("what is hash table", ["o(1)", "hash", "key", "bucket"]),
        ("what is binary search", ["o(log", "sorted", "half", "binary"]),
        ("what is rsa", ["rsa", "prime", "public", "key"]),
        ("what is relativity", ["einstein", "time", "gravity", "light"]),
        ("what is photosynthesis", ["sunlight", "co2", "oxygen", "chlorophyll"]),
        ("what is dna", ["helix", "genetic", "base", "nucleotide"]),
        ("what is entropy", ["disorder", "thermodynamics", "entropy", "second law"]),
        ("what is rule of 72", ["72", "double", "interest"]),
        ("what is feynman technique", ["explain", "simple", "gap", "feynman"]),
        ("what is flow state", ["flow", "focus", "challenge", "skill"]),
        ("what is cpr", ["compression", "chest", "100", "cpr"]),
        ("what is jwst", ["james webb", "infrared", "l2", "telescope"]),
        ("what is tardigrades", ["tardigrade", "space", "vacuum", "extrem"]),
        ("what is transformer", ["attention", "transformer", "token", "self-attention"]),
        ("what is shazam", ["fingerprint", "spectrogram", "audio", "hash"]),
        ("what is doker", ["container", "docker", "os"]),
    ]
    for q, exp in c09:
        raw.append(("09. Knowledge Vault", q, exp, False))

    # ------------------------------------------------------------------
    # 10. Lean 6-Game Full Interactive Flows (35 tests)
    # ------------------------------------------------------------------
    c10 = [
        ("menu games", ["tic-tac-toe", "20q", "word scramble"]),
        ("ttt", ["ttt", "board", "turn"]),
        ("5", ["ttt", "board"]),
        ("1", ["ttt", "board"]),
        ("quit game", ["game ended"]),
        ("ttt easy", ["ttt", "easy", "board"]),
        ("9", ["ttt", "board"]),
        ("quit game", ["game ended"]),
        ("rps rock", ["rps", "rock", "score"]),
        ("rps paper", ["rps", "paper", "score"]),
        ("rps scissors", ["rps", "scissors", "score"]),
        ("rps rock", ["rps", "rock", "score"]),
        ("rps paper", ["rps", "paper", "score"]),
        ("20q", ["20q", "q1"]),
        ("yes", ["20q", "q2", "left", "guess"]),
        ("no", ["20q", "q3", "left", "guess"]),
        ("skip", ["20q", "q4", "left", "guess", "skip"]),
        ("undo", ["20q", "undo", "left"]),
        ("quit game", ["game ended"]),
        ("math blitz", ["math blitz", "(a)"]),
        ("a", ["math blitz", "correct", "wrong", "streak", "score"]),
        ("math blitz", ["math blitz", "(a)"]),
        ("b", ["math blitz", "correct", "wrong", "streak", "score"]),
        ("quit game", ["game ended"]),
        ("guess the number", ["1 and 100", "guess"]),
        ("guess 50", ["higher", "lower", "bingo"]),
        ("guess 75", ["higher", "lower", "bingo"]),
        ("guess 25", ["higher", "lower", "bingo"]),
        ("quit game", ["game ended"]),
        ("word scramble", ["word scramble", "hint"]),
        ("hint", ["extra hint", "clue", "starts with"]),
        ("give up", ["the word was", "word scramble"]),
        ("word scramble", ["word scramble", "hint"]),
        ("hint", ["extra hint", "clue", "starts with"]),
        ("give up", ["the word was", "word scramble"]),
    ]
    for q, exp in c10:
        raw.append(("10. Lean 6-Game Flows", q, exp, False))

    # ------------------------------------------------------------------
    # 11. Car, OBD-II & Live Sensor Telemetry Regression (35 tests)
    # ------------------------------------------------------------------
    c11 = [
        ("status", ["status", "sensor", "normal", "fault", "temp", "ok"]),
        ("temp", ["temp", "c", "sensor", "n/a"]),
        ("voltage", ["volt", "v", "batt", "n/a"]),
        ("vibration", ["vib", "g", "n/a"]),
        ("current", ["curr", "a", "n/a"]),
        ("power", ["power", "w", "n/a", "volt"]),
        ("full report", ["report", "grade", "temp", "volt", "status", "fault"]),
        ("is it safe to drive", ["safe", "drive", "fault", "sensor", "caution"]),
        ("will it overheat", ["overheat", "temp", "sensor", "fault", "trend"]),
        ("which fault", ["fault", "class", "sensor", "normal", "offline"]),
        ("why fault", ["fault", "anomaly", "sensor", "monitoring"]),
        ("fusion", ["fusion", "mse", "latent", "sensor", "fault"]),
        ("ai benchmark", ["benchmark", "us", "ms", "inference", "nanolm"]),
        ("engine overheating", ["coolant", "thermostat", "radiator", "overheat", "temp", "engine"]),
        ("brake squealing", ["brake", "pad", "rotor", "wear"]),
        ("battery draining", ["battery", "alternator", "volt", "parasitic"]),
        ("hard steering", ["steering", "fluid", "belt", "pump", "eps"]),
        ("ac smells musty", ["musty", "evaporator", "filter", "ac", "mold"]),
        ("check engine light", ["obd", "code", "cel", "scan", "misfire", "sensor"]),
        ("car shaking at idle", ["idle", "mount", "misfire", "spark", "vibrat"]),
        ("white smoke exhaust", ["coolant", "head gasket", "smoke", "condensation"]),
        ("P0300", ["p0300", "misfire", "cylinder", "spark"]),
        ("P0128", ["p0128", "thermostat", "coolant"]),
        ("P0171", ["p0171", "lean", "air", "fuel", "vacuum"]),
        ("P0420", ["p0420", "catalyst", "catalytic", "o2"]),
        ("P0562", ["p0562", "voltage", "low", "battery", "alternator"]),
        ("P0118", ["p0118", "coolant", "temp", "sensor"]),
        ("P0335", ["p0335", "crankshaft", "position", "sensor"]),
        ("P0101", ["p0101", "maf", "air flow", "sensor"]),
        ("hi what is temp", ["temp", "c", "sensor", "n/a"]),
        ("hey check battery", ["batt", "volt", "v", "12"]),
        ("yo car status", ["status", "sensor", "fault", "normal", "grade"]),
        ("menu", ["blackbox", "hub", "menu"]),
        ("menu sensors", ["sensors", "status", "temp", "voltage"]),
        ("menu tools", ["tools", "binary", "hex", "bmi"]),
    ]
    for q, exp in c11:
        raw.append(("11. Car & ECU Regression", q, exp, False))

    # ------------------------------------------------------------------
    # 12. Adversarial, CAPS, Spacing & Punctuation Robustness (25 tests)
    # ------------------------------------------------------------------
    c12 = [
        ("HELLO!!!", ["hey", "yo", "hi", "hello", "namaste", "blackbox"], False),
        ("   yo   ", ["hey", "yo", "hi", "namaste"], False),
        ("WHAT IS CONSCIOUSNESS???", ["consciousness", "hard problem", "topic", "simulation", "philosophy"], False),
        ("OK...", ["right on", "same page", "solid", "sense", "anytime"], False),
        ("25*48", ["1200"], False),
        ("100KM TO MILES", ["62.1"], False),
        ("WORD SCRAMBLE", ["word scramble", "hint"], False),
        ("HINT", ["extra hint", "clue", "starts with"], False),
        ("GIVE UP", ["the word was", "word scramble"], False),
        ("TTT", ["ttt", "board"], False),
        ("5", ["ttt", "board"], False),
        ("QUIT GAME", ["game ended"], False),
        ("20Q", ["20q", "q1"], False),
        ("QUIT GAME", ["game ended"], False),
        ("STATUS", ["status", "sensor", "fault", "normal", "temp"], False),
        ("p0300", ["p0300", "misfire"], False),
        ("SURPRISE ME", ["cool fact", "surprise me"], False),
        ("SHOWER THOUGHT", ["shower thought"], False),
        ("DEEP THOUGHTS!!!", ["deep", "hard problem", "philosophy", "simulation", "consciousness"], False),
        ("WSP BRO???", ["chill", "240 mhz", "right here", "good", "convo"], False),
        ("KYA SCENE HAI??", ["sorted", "chill", "mast", "240 mhz"], False),
        ("IM BORED!!!", ["boredom", "20q", "word scramble", "ttt", "same energy"], False),
        ("TELL ME A JOKE!", ["?", "!"], False),
        ("MENU GAMES", ["tic-tac-toe", "20q", "word scramble"], False),
        ("ANYTHING ELSE?", ["brain", "memory", "gravity", "rolling", "shower thought"], False),
    ]
    for q, exp, is_c in c12:
        raw.append(("12. Adversarial & CAPS", q, exp, is_c))

    assert len(raw) == 500, f"Expected 500 cases, got {len(raw)}"
    return raw


def send_and_capture(ser, query: str, timeout_s: float = 2.0) -> Tuple[str, str, int, float]:
    t0 = time.perf_counter()
    ser.reset_input_buffer()
    ser.write((query + "\n").encode("utf-8"))
    ser.flush()

    cmd = "TIMEOUT"
    parse_us = -1
    answer_lines: List[str] = []
    deadline = t0 + timeout_s
    got_meta = False

    while time.perf_counter() < deadline:
        raw_line = ser.readline()
        if not raw_line:
            if got_meta and answer_lines:
                break
            continue
        line = raw_line.decode("utf-8", errors="replace").strip()
        if not line:
            continue
        m = QA_META_RE.search(line)
        if m:
            cmd = m.group(1)
            parse_us = int(m.group(3))
            got_meta = True
            deadline = min(deadline, time.perf_counter() + 0.35)
            continue
        if line.startswith("[QA] "):
            answer_lines.append(line[5:].strip())
            if got_meta:
                break

    rtt_ms = (time.perf_counter() - t0) * 1000.0
    return cmd, " ".join(answer_lines).strip(), parse_us, rtt_ms


def evaluate(answer: str, expected: List[str], is_general_chat: bool) -> Tuple[bool, str]:
    if not answer:
        return False, "EMPTY"
    if len(answer) > 395 or any(ord(c) < 32 or ord(c) > 126 for c in answer):
        return False, "HUD_UNSAFE"
    low = answer.lower()
    if "don't have that exact topic" in low or "offline esp32 ai (1,300 cards" in low:
        return False, "FALLBACK"
    if is_general_chat:
        for bad in CHAT_HIJACK_PHRASES:
            if bad in low:
                return False, f"HIJACK({bad})"
        return True, "OK"
    if expected:
        if any(k.lower() in low for k in expected):
            return True, "OK"
        return False, f"MISMATCH(want:{'|'.join(expected[:3])})"
    return True, "OK"


def main() -> int:
    ap = argparse.ArgumentParser(description="BlackBox X-AI 500-Case Serial HIL Stress Test")
    ap.add_argument("--port", default="COM12", help="ESP32 Serial port (default: COM12)")
    ap.add_argument("--baud", type=int, default=115200, help="Baud rate (default: 115200)")
    ap.add_argument("--delay", type=float, default=0.03, help="Delay between queries in sec (default: 0.03)")
    ap.add_argument("--limit", type=int, default=0, help="Run only first N tests (0 = all 500)")
    ap.add_argument("--dry-run", action="store_true", help="Print test breakdown without opening serial")
    args = ap.parse_args()

    cases = build_500_test_cases()
    if args.limit > 0:
        cases = cases[:args.limit]

    cat_counts = {}
    for c, _, _, _ in cases:
        cat_counts[c] = cat_counts.get(c, 0) + 1

    print("=" * 72)
    print(f"BlackBox X-AI v3 ULTIMATE Stress Test Suite — {len(cases)} Total Cases")
    print("=" * 72)
    for c, n in sorted(cat_counts.items()):
        print(f"  {c:<32s} : {n:3d} tests")

    if args.dry_run:
        print("\n[DRY-RUN] Ready! Close Arduino Serial Monitor and run:")
        print(f"  python test_blackbox_chat_v3_500.py --port {args.port}")
        return 0

    if serial is None:
        print("ERROR: pyserial not installed. Run: pip install pyserial")
        return 1

    print(f"\nOpening {args.port} @ {args.baud} baud (settling 1.5s)...")
    ser = serial.Serial(args.port, args.baud, timeout=0.25)
    time.sleep(1.5)
    ser.reset_input_buffer()

    results = []
    parse_times = []
    t_start = time.perf_counter()

    for idx, (cat, q, exp, is_chat) in enumerate(cases, 1):
        cmd, ans, parse_us, rtt_ms = send_and_capture(ser, q)
        ok, reason = evaluate(ans, exp, is_chat)
        if parse_us >= 0:
            parse_times.append(parse_us)
        results.append({
            "id": idx, "category": cat, "query": q, "command": cmd,
            "parse_us": parse_us, "rtt_ms": round(rtt_ms, 1),
            "passed": ok, "reason": reason, "answer": ans,
        })
        tag = "PASS" if ok else f"FAIL [{reason}]"
        if not ok or idx % 25 == 0 or idx == len(cases):
            elapsed = time.perf_counter() - t_start
            eta = (elapsed / idx) * (len(cases) - idx)
            print(f"[{idx:3d}/{len(cases)}] {tag:<24s} | {q:<32s} | ETA {eta:4.1f}s")
        time.sleep(args.delay)

    ser.close()

    csv_path = "chat_v3_500_results.csv"
    with open(csv_path, "w", newline="", encoding="utf-8") as f:
        w = csv.DictWriter(f, fieldnames=["id", "category", "query", "command", "parse_us", "rtt_ms", "passed", "reason", "answer"])
        w.writeheader()
        w.writerows(results)

    passed = sum(1 for r in results if r["passed"])
    p50_us = int(statistics.median(parse_times)) if parse_times else 0
    p95_us = int(sorted(parse_times)[int(0.95 * len(parse_times))]) if parse_times else 0

    md_lines = [
        f"# BlackBox X-AI 500-Case Hardware Report ({datetime.datetime.now().strftime('%Y-%m-%d %H:%M:%S')})",
        f"- **Score**: **{passed}/{len(results)} ({100.0 * passed / len(results):.1f}%)**",
        f"- **Parse Latency**: p50 = `{p50_us} us`, p95 = `{p95_us} us`",
        "",
        "## Category Breakdown",
    ]
    for c in sorted(cat_counts):
        cp = sum(1 for r in results if r["category"] == c and r["passed"])
        ct = cat_counts[c]
        md_lines.append(f"- **{c}**: {cp}/{ct}")

    fails = [r for r in results if not r["passed"]]
    md_lines.append("")
    md_lines.append(f"## Failures ({len(fails)})")
    for r in fails:
        md_lines.append(f"- `#{r['id']}` `[{r['reason']}]` **Q:** `{r['query']}` -> `{r['answer'][:140]}`")

    md_path = "chat_v3_500_report.md"
    with open(md_path, "w", encoding="utf-8") as f:
        f.write("\n".join(md_lines) + "\n")

    print("\n" + "=" * 72)
    print(f"FINAL SCORE: {passed}/{len(results)} ({100.0 * passed / len(results):.1f}%) | p50={p50_us}us | p95={p95_us}us")
    print(f"Saved: {csv_path} & {md_path}")
    print("=" * 72)
    if fails:
        print(f"\nUpload {csv_path} back to Gemini to patch all {len(fails)} remaining cases!")
    else:
        print("500/500 PERFECT SCORE ON LIVE ESP32 HARDWARE!!")
    return 0


if __name__ == "__main__":
    sys.exit(main())