# C3-Companion

A small desk robot built on the ESP32-C3. It shows animated eyes, shuffles around without falling off the desk, and doubles as a dashboard for your Linux PC and AI plan usage.

- **Companion mode:** blinking, glancing eyes; squints when your hand is near; small random movements with four-sensor edge protection.
- **Dashboard mode:** System, AI usage, Weather and Stopwatch cards.

**Status:** the firmware compiles against Arduino-ESP32 2.0.17 and the parser tests pass. It has not yet been run on hardware or against live accounts.

## How it works

```
CachyOS PC                                         Robot
  psutil, nvidia-smi ─┐
  Claude Code status  ─┤
  codex app-server    ─┼─ daemon/c3d.py ─ Mosquitto :1883 ─ Wi-Fi ─ ESP32-C3
  agy /usage          ─┤        (JSON every 3 s, topic deskbuddy/telemetry)
  Open-Meteo          ─┘
```

A separate high-priority FreeRTOS task owns the motors and cliff sensors, so edge detection keeps running while gestures or the network block.

## What the AI numbers mean

You sign in to each vendor's own tool in your browser. This project never reads your passwords, cookies or tokens.

| Card row | Source | What it measures | Freshness |
|---|---|---|---|
| Claude | Claude Code status line `rate_limits` | Claude Pro/Max 5-hour and weekly plan limits | Updates only while you use Claude Code |
| Codex | `codex app-server` → `account/rateLimits/read` | Codex limits on your ChatGPT plan, **not** ChatGPT chat message caps | Every 5 min |
| AGY | `agy -p /usage --output-format json` | Antigravity quota (`gemini` or `3p` group), **not** the Gemini app | Every 5 min |

Polling claude.ai with cookies or a copied OAuth token would be fresher, but Anthropic's terms don't allow it, so it is deliberately left out.

`*` beside a name means the value is old or missing. `--` means unknown.

## Hardware

- [Bill of materials](hardware/bom.csv)
- [Netlist](hardware/netlist.csv)

| Function | GPIO |
|---|---|
| Left motor IN1, IN2 | 0, 1 |
| Right motor IN3, IN4 | 3, 10 |
| Front cliff L, R | 4, 5 |
| Rear cliff L, R | 20, 21 (1 kΩ in series on 21) |
| Touch | 6 |
| Gesture INT (reserved) | 7 |
| I2C SDA, SCL | 8, 9 |
| Spare | 2 |

Assembly notes:

- Mount the cliff sensors 5–8 mm above the desk, **ahead of** the wheels at the front and **behind** them at the back.
- Tie all grounds together. Never power motors from the 3V3 pin.
- Set the MT3608 to 5.0 V with nothing connected to its output.
- Slide SW1 to CHARGE to charge. This disconnects the robot from the cell.

## Setup

Commands assume the repo is at `~/c3-companion`.

### 1. MQTT broker

```bash
sudo pacman -S --needed mosquitto python
sudo mosquitto_passwd -c /etc/mosquitto/passwd c3
sudo chown mosquitto:mosquitto /etc/mosquitto/passwd
cat daemon/mosquitto-c3.conf | sudo tee -a /etc/mosquitto/mosquitto.conf
sudo systemctl enable --now mosquitto
sudo ufw allow from 192.168.0.0/16 to any port 1883 proto tcp   # if ufw is on
```

Adjust the subnet to match your LAN.

### 2. Sign in (browser)

Install each tool using its vendor's instructions, then:

```bash
claude          # then /login
codex login
agy             # first run opens Google sign-in
```

Add this to `~/.claude/settings.json` (Claude Code 2.1.80 or newer). It replaces any status line you already have.

```json
{
  "statusLine": {
    "type": "command",
    "command": "python3 ~/c3-companion/daemon/claude_statusline.py"
  }
}
```

Send one message in Claude Code so the first reading is written.

### 3. Daemon

```bash
python -m venv .venv
.venv/bin/pip install -r daemon/requirements.txt
mkdir -p ~/.config/c3-companion
cp daemon/env.example ~/.config/c3-companion/env
chmod 600 ~/.config/c3-companion/env     # then set MQTT_PASS in it

.venv/bin/python daemon/c3d.py --once    # takes 20 s, prints the payload

mkdir -p ~/.config/systemd/user
cp daemon/c3-companion.service ~/.config/systemd/user/
systemctl --user daemon-reload
systemctl --user enable --now c3-companion
mosquitto_sub -u c3 -P 'your-password' -t deskbuddy/telemetry
```

GPU stats need a working `nvidia-smi` (a GTX 1060 needs the NVIDIA 580 legacy driver branch).

### 4. Firmware

```bash
cp include/secrets.example.h include/secrets.h   # fill in Wi-Fi and MQTT
pio run -t upload
pio device monitor
```

Or open the folder in VS Code with the PlatformIO extension. If upload fails, hold BOOT, tap RESET, release BOOT and retry.

## First power-up

Motors are **disabled** by default (`MOTORS_ENABLED = false` in `include/config.h`).

1. Check the OLED shows eyes and the serial monitor reports no missing devices.
2. With the robot on the desk, serial should print `FL=0 FR=0 RL=0 RR=0`. Hang each corner over the edge: that sensor should read `1`. Turn the module's potentiometer until it does. If the logic is reversed, change `CLIFF_EDGE_LEVEL`.
3. Raise the chassis on a small block so the wheels spin free, and hold white card under all four sensors. Set `MOTORS_ENABLED = true` and temporarily lower `NUDGE_MIN_MS`/`NUDGE_MAX_MS` to 2000/4000. Fix wheel direction with `INVERT_LEFT`/`INVERT_RIGHT`.
4. Test on the desk with your hand ready to catch it. Then restore the nudge timings.

A black or glossy desk mat may read as an edge. Test on the surface you will use.

## Controls

| Action | Effect |
|---|---|
| Double tap | Switch Companion / Dashboard |
| Swipe left or right (dashboard) | Change card |
| Single tap | Companion: happy eyes. Dashboard: next card, or start/stop on the Stopwatch |
| Long press on Stopwatch | Reset |

Swipe to leave the Stopwatch card, since a tap there controls the timer. If swipes are reversed, set `SWAP_SWIPE`.

## Troubleshooting

| Symptom | Check |
|---|---|
| `OFFLINE` card | Daemon running, `MQTT_HOST` is the PC's LAN IP, password matches, firewall open, 2.4 GHz Wi-Fi |
| Reboots when motors start | Boost at 5 V, C1 fitted, battery charged, lower `DRIVE_PWM` |
| Never moves | `MOTORS_ENABLED`, serial shows all zeros, DRV8833 EEP high |
| Codex or AGY shows `--` | `journalctl --user -u c3-companion`; the service `PATH` must include the CLI |
| Claude shows `--` | Status line configured and one Claude Code message sent |

## Repository layout

```
src/        firmware (motion, eyes, dashboard, telemetry)
include/    config.h, secrets.example.h
daemon/     PC collector, status line hook, service and broker config
hardware/   BOM and netlist
tests/      python3 -m unittest discover -s tests
```
