#!/usr/bin/env python3
"""
BlackBox X-AI v16 - Q20 Transposed Bitmask Database Generator
Usage:
    python3 tools/generate_q20_db.py data/q20_items.json firmware/BlackBox_Firmware/q20_database.h
"""

import json
import os
import re
import sys
from typing import Dict, List

ITEM_COUNT = 500
ATTR_COUNT = 64
WORD_COUNT = (ITEM_COUNT + 63) // 64  # 8 x uint64_t = 512 bits

ATTR_QUESTIONS: List[str] = [
    "Is it a living organism?",
    "Is it an animal?",
    "Is it a man-made physical object or machine?",
    "Can humans eat or drink it?",
    "Is it a physical place, building, or location?",
    "Is it an abstract concept, feeling, or phenomenon?",
    "Does it occur naturally without being manufactured?",
    "Can you physically touch or hold it?",
    "Is it commonly found indoors?",
    "Is it commonly found outdoors?",
    "Can it fit in an adult human hand?",
    "Is it typically larger than an adult human?",
    "Is it typically larger than a passenger car?",
    "Is it commonly made with metal?",
    "Does it come from plants, wood, or paper?",
    "Is it soft, flexible, or liquid?",
    "Does it have a hard or rigid outer body?",
    "Can it move quickly on its own or under power?",
    "Does it use electricity or electronics?",
    "Does it normally make a recognizable sound?",
    "Is it commonly bright, vivid, or colorful?",
    "Is its typical shape round, oval, or curved?",
    "Is it a mammal?",
    "Is it a bird?",
    "Does it live in water or spend most time in water?",
    "Can it fly through the air?",
    "Does it walk on four legs?",
    "Is it primarily a predator or meat-eater?",
    "Is it commonly kept as a pet or farm animal?",
    "Does it primarily live in the wild?",
    "Is it an insect, spider, or other invertebrate?",
    "Is it a reptile or amphibian?",
    "Does it have fur, hair, or feathers?",
    "Is it venomous or physically dangerous to humans?",
    "Is it commonly active at night?",
    "Does it have a visible tail?",
    "Is it a vehicle used for transport?",
    "Is it a tool, utensil, or musical instrument?",
    "Is it furniture or a home appliance/fixture?",
    "Do people wear it on their body?",
    "Does it have a screen, lens, or glass surface?",
    "Is it used for communication, reading, or media?",
    "Is it used for sports, games, or music?",
    "Does it have a sharp blade, needle, or edge?",
    "Do people commonly carry it with them daily?",
    "Does it have an engine or burn fuel?",
    "Does it typically taste sweet?",
    "Does it typically taste savory, salty, or spicy?",
    "Is it a fruit, vegetable, nut, or grain?",
    "Is it a drink or beverage?",
    "Is it commonly served hot or cooked?",
    "Is it commonly eaten raw?",
    "Does it typically contain meat, dairy, or eggs?",
    "Is it typically baked, toasted, or fried?",
    "Is it a building or human-built structure?",
    "Is it strongly defined by water (sea, river, rain)?",
    "Do many members of the public gather there?",
    "Is it used for travel, work, or formal study?",
    "Is it a human emotion, feeling, or moral virtue?",
    "Is it a scientific, technical, or math concept?",
    "Is it a social, cultural, legal, or economic concept?",
    "Is it generally viewed as positive or pleasant?",
    "Is it typically expensive, rare, or high-value?",
    "Do most people encounter or use it almost daily?",
]


def _popcount(x: int) -> int:
    return x.bit_count() if hasattr(int, "bit_count") else bin(x).count("1")


def validate_q20_items(q20_items: Dict[str, List[int]]) -> List[int]:
    assert len(ATTR_QUESTIONS) == ATTR_COUNT, f"Expected {ATTR_COUNT} questions"
    assert len(q20_items) == ITEM_COUNT, f"Expected {ITEM_COUNT} items, got {len(q20_items)}"

    name_re = re.compile(r"^[a-z]{3,20}$")
    names = list(q20_items.keys())
    bitmasks: List[int] = []

    for name in names:
        bits = q20_items[name]
        assert name_re.match(name), f"Invalid item name: {name!r}"
        assert len(bits) == ATTR_COUNT, f"{name}: expected {ATTR_COUNT} bits, got {len(bits)}"
        mask = 0
        set_bits = 0
        for a, b in enumerate(bits):
            assert b in (0, 1), f"{name}: attr {a} is not binary ({b!r})"
            if b:
                mask |= (1 << a)
                set_bits += 1
        assert set_bits >= 5, f"{name}: only {set_bits} set bits (min 5)"
        assert (ATTR_COUNT - set_bits) >= 5, f"{name}: only {ATTR_COUNT - set_bits} unset bits (min 5)"
        bitmasks.append(mask)

    min_hamming = ATTR_COUNT
    for i in range(ITEM_COUNT):
        mi = bitmasks[i]
        for j in range(i + 1, ITEM_COUNT):
            d = _popcount(mi ^ bitmasks[j])
            if d < min_hamming:
                min_hamming = d
            assert d >= 2, f"Hamming distance < 2 between {names[i]!r} and {names[j]!r} (d={d})"

    assert min_hamming >= 2, f"min_hamming_distance={min_hamming} < 2"
    return bitmasks


def c_escape(s: str) -> str:
    return s.replace("\\", "\\\\").replace('"', '\\"')


def generate_header(q20_items: Dict[str, List[int]], out_path: str) -> None:
    bitmasks = validate_q20_items(q20_items)
    names = list(q20_items.keys())

    attr_yes_mask = [[0 for _ in range(WORD_COUNT)] for _ in range(ATTR_COUNT)]
    for i, mask in enumerate(bitmasks):
        word_idx = i >> 6
        bit_val = 1 << (i & 63)
        for a in range(ATTR_COUNT):
            if (mask >> a) & 1:
                attr_yes_mask[a][word_idx] |= bit_val

    os.makedirs(os.path.dirname(out_path) or ".", exist_ok=True)
    with open(out_path, "w", encoding="ascii", newline="\n") as f:
        f.write("// Auto-generated by tools/generate_q20_db.py - DO NOT EDIT\n")
        f.write("#pragma once\n")
        f.write("#include <cstdint>\n\n")
        f.write(f"static constexpr uint16_t kQ20ItemCount = {ITEM_COUNT};\n")
        f.write(f"static constexpr uint8_t  kQ20AttrCount = {ATTR_COUNT};\n")
        f.write(f"static constexpr uint8_t  kQ20Words     = {WORD_COUNT};\n\n")

        f.write(f"static const char* const kItemNames[{ITEM_COUNT}] = {{\n")
        for i in range(0, ITEM_COUNT, 8):
            chunk = ", ".join(f'"{c_escape(n)}"' for n in names[i : i + 8])
            f.write(f"    {chunk},\n")
        f.write("};\n\n")

        f.write(f"static const char* const kAttrQuestions[{ATTR_COUNT}] = {{\n")
        for q in ATTR_QUESTIONS:
            f.write(f'    "{c_escape(q)}",\n')
        f.write("};\n\n")

        f.write(f"static const uint64_t kAttrYesMask[{ATTR_COUNT}][{WORD_COUNT}] = {{\n")
        for a in range(ATTR_COUNT):
            words = ", ".join(f"0x{w:016X}ULL" for w in attr_yes_mask[a])
            f.write(f"    {{{words}}},\n")
        f.write("};\n")


def main() -> None:
    if len(sys.argv) < 2:
        sys.stderr.write("Usage: python3 tools/generate_q20_db.py <q20_items.json> [out_header.h]\n")
        sys.exit(1)
    in_path = sys.argv[1]
    out_path = sys.argv[2] if len(sys.argv) >= 3 else "firmware/BlackBox_Firmware/q20_database.h"
    with open(in_path, "r", encoding="utf-8") as f:
        q20_items = json.load(f)
    generate_header(q20_items, out_path)
    print(f"Generated {out_path} ({ITEM_COUNT} items x {ATTR_COUNT} attrs, validated OK)")


if __name__ == "__main__":
    main()
