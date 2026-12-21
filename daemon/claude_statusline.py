#!/usr/bin/env python3
"""Claude Code status line: caches the plan limits Claude Code hands to it."""
import json
import os
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from c3d import CACHE, read_claude, window  # noqa: E402


def extract(doc):
    limits = doc.get("rate_limits") or {}
    usage = {}
    for source, key in (("five_hour", "h5"), ("seven_day", "wk")):
        w = limits.get(source)
        if w and w.get("used_percentage") is not None:
            usage[key] = window(w["used_percentage"], w.get("resets_at"))
    return usage


def main():
    try:
        usage = extract(json.load(sys.stdin))
    except ValueError:
        return
    if usage:
        CACHE.mkdir(parents=True, exist_ok=True)
        tmp = CACHE / f"claude.{os.getpid()}.tmp"
        # Keep a window that is missing from this update.
        tmp.write_text(json.dumps({**(read_claude() or {}), **usage, "at": time.time()}))
        tmp.replace(CACHE / "claude.json")  # atomic
    label = {"h5": "5h", "wk": "wk"}
    print(" | ".join(f"{label[k]} {round(v['used'])}%" for k, v in usage.items()) or "usage: waiting")


if __name__ == "__main__":
    main()
