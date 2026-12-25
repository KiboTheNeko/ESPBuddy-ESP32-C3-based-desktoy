<div align="center">

# ESPBuddy

**A small desk robot that blinks, wanders, avoids falling off your desk, and shows your PC stats and AI usage.**

[![License: MIT](https://img.shields.io/badge/license-MIT-green.svg)](../LICENSE)
![Board: ESP32-C3 SuperMini](https://img.shields.io/badge/board-ESP32--C3%20SuperMini-blue)
![Built with PlatformIO](https://img.shields.io/badge/built%20with-PlatformIO-orange)
[![Simulate in Wokwi](https://img.shields.io/badge/simulate-Wokwi-9cf)](#try-it-in-the-simulator)

[Simulator](#try-it-in-the-simulator) · [Hardware](#hardware) · [Setup](#setup) · [First power-up](#first-power-up) · [Troubleshooting](#troubleshooting)

</div>

## What it does

| Mode | What you see |
|---|---|
| **Companion** | Animated eyes that glance, blink and squint when your hand is near, plus small random movements |
| **Dashboard** | Cards for PC load, Claude / Codex / Antigravity usage, weather, and a stopwatch |

Double tap the touch pad to switch between them.

> [!NOTE]
> **Project status:** the firmware builds, and the motion and parser tests pass. It has not yet been run on real hardware or against live accounts, so follow [First power-up](#first-power-up) before letting it drive.

## How it works

```mermaid
flowchart LR
  subgraph PC["Linux PC"]
    S["psutil, nvidia-smi"] --> D["daemon/c3d.py"]
    A["Claude Code, Codex, Antigravity CLIs"] --> D
    W["Open-Meteo weather"] --> D
    D --> M["Mosquitto MQTT"]
  end
  M -- "Wi-Fi, JSON every 3 s" --> E["ESP32-C3"]
  C["4 cliff sensors + belly LDR"] --> E
  T["Touch, gesture sensor"] --> E
  E --> O["OLED"]
  E --> R["Motors"]
```

### Fall protection

A separate high-priority task reads the sensors every 5 ms, so protection keeps running while the display or network is busy.

| Layer | Sensor | When it trips |
|---|---|---|
| 1 | Four TCRT5000 cliff sensors at the corners | Brakes. If a front sensor trips while creeping forward, it also backs up and turns away |
| 2 | One LDR facing down under the belly | Brakes and stays put until it is dark again |

The belly is dark while the robot sits on a desk. If it slides over an edge or is picked up, light reaches the LDR and the motors stop, even in the middle of an escape move.

The LDR is a backup, not a replacement for the cliff sensors: it **cannot detect an edge in a dark room**, and a disconnected LDR looks the same as darkness.

## Try it in the simulator

You need [VS Code](https://code.visualstudio.com/) with the PlatformIO and [Wokwi](https://docs.wokwi.com/vscode/getting-started) extensions.

```bash
git clone https://github.com/KiboTheNeko/ESPBuddy-ESP32-C3-based-desktoy.git ~/c3-companion
cd ~/c3-companion
cp include/secrets.example.h include/secrets.h
pio run -e wokwi
```

Open `diagram.json` in VS Code and press play. The `wokwi` build turns the motors on and moves every 3–6 seconds.

![ESPBuddy circuit in Wokwi: board, OLED, touch button, LDR module, four cliff switches and four motor LEDs](Wokwi_Simulation.png)

| In the simulator | Stands for |
|---|---|
| Four LEDs | Motor direction pins. All four light briefly when braking |
| Photoresistor module | Belly LDR. Click it and raise the lux to 500 to trigger the stop |
| Four slide switches | Cliff sensors: left = desk, right = edge |
| Green button, or the <kbd>T</kbd> key | Touch pad |

The gesture sensor has no Wokwi part, so the serial monitor reports it as not found. PC data stays `OFFLINE` because the simulator does not reach your broker.

## Hardware

Full parts list: [hardware/bom.csv](../hardware/bom.csv). Every connection: [hardware/netlist.csv](../hardware/netlist.csv).

| Function | GPIO |
|---|---|
| Left motor IN1, IN2 | 0, 1 |
| Right motor IN3, IN4 | 3, 10 |
| **Belly LDR** | **2** |
| Front cliff L, R | 4, 5 |
| Rear cliff L, R | 20, 21 (1 kΩ in series on 21) |
| Touch | 6 |
| Gesture INT (reserved) | 7 |
| I2C SDA, SCL | 8, 9 |

### LDR wiring

```
3V3 ── 10 kΩ ──┬── LDR ── GND
               │
             GPIO2
```

Brighter light gives a lower reading. If you use a ready-made LDR module, power it from **3V3** (not 5 V) and connect its `AO` pin to GPIO2. Check that its reading drops in light.

### Assembly notes

- Mount the LDR in the **center of the underside, facing down**, and shade it from light coming in at the sides. Keep it away from the lit TCRT5000 modules and their status LEDs.
- Mount the cliff sensors 5–8 mm above the desk, **ahead of** the wheels at the front and **behind** them at the back.
- Tie all grounds together. Never power motors from the 3V3 pin.
- Set the MT3608 to 5.0 V with nothing connected to its output.
- Slide SW1 to CHARGE to charge. This disconnects the robot from the cell.

## Setup

Commands assume the repo is at `~/c3-companion`, as cloned above. The package commands are for Arch-based Linux; use your distribution's equivalent.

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
cp include/secrets.example.h include/secrets.h   # fill in Wi-Fi, MQTT and an OTA password
pio run -t upload
pio device monitor
```

Or open the folder in VS Code with the PlatformIO extension. If upload fails, hold BOOT, tap RESET, release BOOT and retry.

### 5. Update over Wi-Fi (OTA)

Flash once over USB as above. After that, the robot accepts updates over your local network:

```bash
sudo ufw allow from 192.168.0.0/16 to any port 3233 proto tcp   # once, if ufw is on
pio run -e ota -t upload
```

In VS Code, use **PlatformIO → ota → Upload**. The robot stops moving, the screen freezes while it updates, then it restarts.

- The password is `OTA_PASS` from `include/secrets.h`. To change it, set the new one and flash over USB.
- If `espbuddy.local` is not found, add `--upload-port` with the robot's IP address.
- If a bad update stops the robot from starting or joining Wi-Fi, flash it over USB again.

#### Adding an expression

Expressions are drawn by code in [src/eyes.cpp](../src/eyes.cpp), so a new one is a normal firmware update. Use `happy()` as the pattern: it sets a timer, and `draw()` changes the eye shape until the timer ends. Declare your function in [src/eyes.h](../src/eyes.h), call it from [src/main.cpp](../src/main.cpp), and upload with the `ota` environment.

## First power-up

Motors are **disabled** by default (`MOTORS_ENABLED = false` in [include/config.h](../include/config.h)).

1. **Screen.** Check the OLED shows eyes and the serial monitor reports no missing devices.
2. **Cliff sensors.** On the desk, serial should print `FL=0 FR=0 RL=0 RR=0`. Hang each corner over the edge: that sensor should read `1`. Turn the module's potentiometer until it does. If the logic is reversed, change `CLIFF_EDGE_LEVEL`.
3. **LDR.** In your normal room light, note the `light=` value with the robot flat on the desk, then with its belly over the edge. Set `LIGHT_STOP_RAW` about halfway between. Serial prints `STOP` whenever the light would stop the motors. On the desk it must not appear.
4. **Wheels.** Raise the chassis on a small block so the wheels spin free. Hold white card under all four cliff sensors and keep the LDR covered. In the non-Wokwi section of the config, set `MOTORS_ENABLED = true` and temporarily lower `NUDGE_MIN_MS`/`NUDGE_MAX_MS` to 2000/4000. Fix wheel direction with `INVERT_LEFT`/`INVERT_RIGHT`. Uncover the LDR: the wheels must stop.
5. **Desk.** Test with your hand ready to catch it, then restore the nudge timings.

A black or glossy desk mat may read as an edge. Test on the surface you will use, and recheck the LDR if the lighting changes a lot.

## Controls

| Action | Effect |
|---|---|
| Double tap | Switch Companion / Dashboard |
| Swipe left or right (dashboard) | Change card |
| Single tap | Companion: happy eyes. Dashboard: next card, or start/stop on the Stopwatch |
| Long press on Stopwatch | Reset |

Swipe to leave the Stopwatch card, since a tap there controls the timer. If swipes are reversed, set `SWAP_SWIPE`.

## What the AI numbers mean

You sign in to each vendor's own tool in your browser. This project never reads your passwords, cookies or tokens.

| Card row | Source | What it measures | Freshness |
|---|---|---|---|
| Claude | Claude Code status line `rate_limits` | Claude Pro/Max 5-hour and weekly plan limits | Updates only while you use Claude Code |
| Codex | `codex app-server` → `account/rateLimits/read` | Codex limits on your ChatGPT plan, **not** ChatGPT chat message caps | Every 5 min |
| AGY | `agy -p /usage --output-format json` | Antigravity quota (`gemini` or `3p` group), **not** the Gemini app | Every 5 min |

Polling claude.ai with cookies or a copied OAuth token would be fresher, but Anthropic's terms don't allow it, so it is deliberately left out.

`*` beside a name means the value is old or missing. `--` means unknown.

## Troubleshooting

| Symptom | Check |
|---|---|
| `OFFLINE` card | Daemon running, `MQTT_HOST` is the PC's LAN IP, password matches, firewall open, 2.4 GHz Wi-Fi |
| Reboots when motors start | Boost at 5 V, C1 fitted, battery charged, lower `DRIVE_PWM` |
| Never moves | `MOTORS_ENABLED`, serial shows all zeros and no `STOP`, DRV8833 EEP high |
| Codex or AGY shows `--` | `journalctl --user -u c3-companion`; the service `PATH` must include the CLI |
| Claude shows `--` | Status line configured and one Claude Code message sent |
| Stops at random on the desk | Light leaking under the chassis. Shade the LDR or lower `LIGHT_STOP_RAW` |
| LDR never triggers | Raise `LIGHT_STOP_RAW`; check `light=` drops when you shine a torch at it |
| OTA: `No response from the ESP` | Robot on and on the same network; try its IP address with `--upload-port` |
| OTA: `No response from device` | The PC firewall is blocking TCP port 3233 |
| OTA: `Authentication Failed` | `OTA_PASS` differs from the one last flashed. Flash over USB |
| Build stops at `OTA_PASS` | Add it to `include/secrets.h`; see `secrets.example.h` |
| Build fails with `No module named 'intelhex'` | `~/.platformio/penv/bin/python -m pip install intelhex`, then build with `~/.platformio/penv/bin/pio` |

## Repository layout

```
src/           firmware (motion, eyes, dashboard, telemetry, OTA)
include/       config.h, secrets.example.h
daemon/        PC collector, status line hook, service and broker config
hardware/      BOM and netlist
tests/         motion and parser tests
diagram.json   Wokwi circuit (wokwi.toml points it at the firmware)
```

## Contributing

Issues and pull requests are welcome, especially reports from real hardware. Before opening a pull request, run:

```bash
pio run -e esp32-c3-supermini -e wokwi
python3 -m unittest discover -s tests
g++ -std=c++17 -DWOKWI_SIM -Itests/stubs -Iinclude -Isrc tests/test_motion.cpp -o /tmp/test_motion && /tmp/test_motion
```

Never commit `include/secrets.h`. It holds your Wi-Fi, MQTT and OTA passwords and is git-ignored.

## Contributors

- [Shadid Al Akib (@KiboTheNeko)](https://github.com/KiboTheNeko): creator and maintainer
- [Claude](https://claude.com/claude-code) (Anthropic's AI assistant): LDR fall protection, Wokwi simulation, motion tests and documentation

## License

[MIT](../LICENSE)
