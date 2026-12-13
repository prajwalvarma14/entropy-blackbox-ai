#!/usr/bin/env python3
"""Validate cards/cards.jsonl before exporting neurosym_vault.h."""
import json
import sys
from pathlib import Path

KNOWN_DOMAINS = {
    "auto", "career", "chat_career", "chat_deep", "chat_everyday", "chat_fun",
    "chat_health", "chat_india", "chat_life", "chat_mind", "chat_tech",
    "chat_world", "cs", "dsa", "electronics", "embedded", "emergency",
    "everyday", "finance", "first_aid", "gk", "health", "history", "india",
    "math", "misc", "obd", "philosophy", "physics", "programming", "psych",
    "science", "space", "tech", "ai", "automotive", "chat", "cloud", "cyber", "dev", "econ", "general", "life", "mathphys", "ml", "safety", "sysdesign",
}

def validate_jsonl(path: Path) -> int:
    seen = set()
    errors = 0
    warnings = 0
    count = 0
    for lineno, raw in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
        if not raw.strip():
            continue
        count += 1
        try:
            obj = json.loads(raw)
        except json.JSONDecodeError as e:
            print(f"ERROR line {lineno}: invalid JSON: {e}")
            errors += 1
            continue
        cid = obj.get("cid", "")
        dom = obj.get("domain", "")
        qs = obj.get("queries", [])
        ans = obj.get("answer", "")
        if not cid or not isinstance(cid, str):
            print(f"ERROR line {lineno}: missing/invalid cid")
            errors += 1
        elif cid in seen:
            print(f"ERROR line {lineno}: duplicate cid '{cid}'")
            errors += 1
        else:
            seen.add(cid)
        if not isinstance(qs, list) or len(qs) == 0 or any(not isinstance(q, str) or not q.strip() for q in qs):
            print(f"ERROR line {lineno} ({cid}): empty or invalid queries")
            errors += 1
        if not isinstance(ans, str) or not ans.strip():
            print(f"ERROR line {lineno} ({cid}): empty answer")
            errors += 1
        elif any(ord(ch) > 127 for ch in ans):
            print(f"ERROR line {lineno} ({cid}): non-ASCII characters in answer")
            errors += 1
        if len(ans) > 395:
            print(f"WARN  line {lineno} ({cid}): answer length {len(ans)} > 395 (BLE MTU limit)")
            warnings += 1
        if dom not in KNOWN_DOMAINS:
            print(f"WARN  line {lineno} ({cid}): unknown domain '{dom}'")
            warnings += 1
    print(f"Validated {count} cards: {errors} errors, {warnings} warnings.")
    return 1 if errors else 0

if __name__ == "__main__":
    p = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(__file__).parent / "cards.jsonl"
    sys.exit(validate_jsonl(p))
