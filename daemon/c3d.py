#!/usr/bin/env python3
"""C3-Companion telemetry daemon: PC stats, AI plan usage and weather -> MQTT.

No passwords, cookies or tokens are read here. Each AI number comes from the
vendor's own CLI, which you sign in to once through your browser.
"""
import json
import os
import queue
import shutil
import subprocess
import sys
import threading
import time
import urllib.request
from datetime import datetime
from pathlib import Path

CACHE = Path(os.environ.get("XDG_CACHE_HOME", Path.home() / ".cache")) / "c3-companion"
TOPIC = "deskbuddy/telemetry"
PUBLISH_EVERY = 3
AI_EVERY = int(os.environ.get("AI_REFRESH_SECONDS", "300"))
WEATHER_EVERY = 600
LAT = os.environ.get("WEATHER_LAT", "23.81")
LON = os.environ.get("WEATHER_LON", "90.41")
AGY_GROUP = os.environ.get("AGY_GROUP", "gemini")  # "gemini" or "3p" (Claude/GPT models)


def to_epoch(value):
    """Accept unix seconds or ISO 8601; return None if unusable."""
    if isinstance(value, (int, float)):
        return float(value)
    try:
        return datetime.fromisoformat(value.replace("Z", "+00:00")).timestamp()
    except (AttributeError, ValueError):
        return None


def countdown(reset_at, now):
    if reset_at is None or reset_at <= now:
        return "--"
    minutes = int(reset_at - now) // 60
    if minutes >= 1440:
        return f"{minutes // 1440}d"
    return f"{minutes // 60}h{minutes % 60:02d}" if minutes >= 60 else f"{minutes}m"


def window(used, reset):
    return {"used": float(used), "reset": to_epoch(reset)}


def render(usage, now, max_age):
    """Turn {'at':..,'h5':window,'wk':window} into the compact device format."""
    out = {"h5": -1, "wk": -1, "rst": "--", "stale": True}
    if not usage:
        return out
    stale = now - usage.get("at", 0) > max_age
    for key in ("h5", "wk"):
        w = usage.get(key)
        if not w:
            continue
        if w["reset"] is not None and w["reset"] <= now:  # window rolled over since we read it
            out[key], stale = 0, True
        else:
            out[key] = max(0, min(100, round(w["used"])))
    if usage.get("h5"):
        out["rst"] = countdown(usage["h5"]["reset"], now)
    out["stale"] = stale
    return out


# ---- Claude: written by claude_statusline.py ----
def read_claude():
    try:
        return json.loads((CACHE / "claude.json").read_text())
    except (OSError, ValueError):
        return None


# ---- ChatGPT / Codex: official app-server JSON-RPC ----
def parse_codex(result):
    snap = (result.get("rateLimitsByLimitId") or {}).get("codex") or result.get("rateLimits") or {}
    usage = {}
    for name in ("primary", "secondary"):
        w = snap.get(name)
        if not w or w.get("usedPercent") is None:
            continue
        minutes = w.get("windowDurationMins") or (300 if name == "primary" else 10080)
        usage["h5" if minutes <= 1440 else "wk"] = window(w["usedPercent"], w.get("resetsAt"))
    return usage


def fetch_codex():
    proc = subprocess.Popen([shutil.which("codex") or "codex", "app-server"], text=True,
                            stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
    lines = queue.Queue()
    threading.Thread(target=lambda: [lines.put(x) for x in proc.stdout], daemon=True).start()
    try:
        for msg in (
            {"id": 1, "method": "initialize",
             "params": {"clientInfo": {"name": "c3-companion", "title": "C3-Companion", "version": "1.0"}}},
            {"method": "initialized", "params": {}},
            {"id": 2, "method": "account/rateLimits/read", "params": None},
        ):
            proc.stdin.write(json.dumps(msg) + "\n")
        proc.stdin.flush()
        deadline = time.monotonic() + 30
        while True:
            reply = json.loads(lines.get(timeout=max(0.1, deadline - time.monotonic())))
            if reply.get("id") == 2:
                if "error" in reply:
                    raise RuntimeError(reply["error"].get("message", "app-server error"))
                return parse_codex(reply["result"])
    finally:
        proc.kill()
        proc.wait()


# ---- Antigravity: official CLI /usage command ----
def parse_agy(doc, group=AGY_GROUP):
    usage = {}
    groups = doc.get("command", {}).get("data", {}).get("groups", [])
    for bucket in (b for g in groups for b in g.get("buckets", [])):
        fraction = bucket.get("remaining_fraction")
        if fraction is None:
            continue
        for suffix, key in (("5h", "h5"), ("weekly", "wk")):
            if bucket.get("id") == f"{group}-{suffix}":
                usage[key] = window(100 * (1 - fraction), bucket.get("reset_time"))
    return usage


def fetch_agy():
    run = subprocess.run([shutil.which("agy") or "agy", "-p", "/usage", "--output-format", "json"],
                         capture_output=True, text=True, timeout=60, stdin=subprocess.DEVNULL,
                         cwd=Path.home(), check=True)
    return parse_agy(json.loads(run.stdout, strict=False))


# ---- Weather (Open-Meteo, no key) ----
def sky(code):
    if code == 0:
        return "Clear"
    if code <= 3:
        return "Cloudy"
    if code in (45, 48):
        return "Fog"
    if code >= 95:
        return "Storm"
    return "Rain" if 51 <= code <= 82 else "Other"


def fetch_weather():
    url = (f"https://api.open-meteo.com/v1/forecast?latitude={LAT}&longitude={LON}"
           "&current=temperature_2m,relative_humidity_2m,weather_code"
           "&hourly=precipitation_probability&forecast_hours=1&timezone=auto")
    with urllib.request.urlopen(url, timeout=15) as response:
        doc = json.load(response)
    cur = doc["current"]
    return {"t": round(cur["temperature_2m"]), "hum": round(cur["relative_humidity_2m"]),
            "rain": doc["hourly"]["precipitation_probability"][0], "sky": sky(cur["weather_code"])}


def system_stats():
    import psutil
    stats = {"cpu": round(psutil.cpu_percent()), "ram": round(psutil.virtual_memory().percent),
             "gpu": -1, "gtemp": -1}
    try:
        out = subprocess.run(["nvidia-smi", "--query-gpu=utilization.gpu,temperature.gpu",
                              "--format=csv,noheader,nounits"],
                             capture_output=True, text=True, timeout=2, check=True).stdout
        stats["gpu"], stats["gtemp"] = (int(v) for v in out.splitlines()[0].split(","))
    except (OSError, subprocess.SubprocessError, ValueError, IndexError):
        pass
    return stats


def poll(name, fetch, every, store):
    """Refresh one slow source on its own thread; keep the last good value."""
    while True:
        try:
            value = fetch()
            if not value:
                raise RuntimeError("no data returned")
            store[name] = {**value, "at": time.time()}
        except Exception as exc:  # one broken source must not stop the others
            print(f"[{name}] {type(exc).__name__}: {exc}", file=sys.stderr, flush=True)
        time.sleep(every)


def payload(store):
    now = time.time()
    weather = store.get("wx")
    return {
        "sys": system_stats(),
        "ai": {
            "claude": render(read_claude(), now, 900),
            "codex": render(store.get("codex"), now, AI_EVERY * 3),
            "agy": render(store.get("agy"), now, AI_EVERY * 3),
        },
        "wx": {k: v for k, v in weather.items() if k != "at"} if weather else {},
    }


def main():
    store = {}
    for name, fetch, every in (("codex", fetch_codex, AI_EVERY), ("agy", fetch_agy, AI_EVERY),
                               ("wx", fetch_weather, WEATHER_EVERY)):
        threading.Thread(target=poll, args=(name, fetch, every, store), daemon=True).start()

    if "--once" in sys.argv:  # debugging: wait for sources, print, exit
        time.sleep(20)
        print(json.dumps(payload(store), indent=2))
        return

    import paho.mqtt.client as mqtt
    client = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2, client_id="c3d")
    if os.environ.get("MQTT_USER"):
        client.username_pw_set(os.environ["MQTT_USER"], os.environ.get("MQTT_PASS"))
    client.connect_async(os.environ.get("MQTT_HOST", "127.0.0.1"), int(os.environ.get("MQTT_PORT", "1883")))
    client.loop_start()
    while True:
        client.publish(TOPIC, json.dumps(payload(store), separators=(",", ":")))
        time.sleep(PUBLISH_EVERY)


if __name__ == "__main__":
    main()
