# Arduino Ultrasonic Radar

![Platform](https://img.shields.io/badge/platform-ATmega328P-00979D)
![Firmware](https://img.shields.io/badge/firmware-C%20%2F%20avr--libc-555)
![Dashboard](https://img.shields.io/badge/dashboard-Python%203-3776AB)
![Dependencies](https://img.shields.io/badge/browser%20deps-none-success)

An HC-SR04 ultrasonic sensor mounted on an SG90 servo sweeps a 150° arc. A small local web dashboard turns the readings into a live radar map.

<p align="center">
  <img src="docs/dashboard.png" alt="Radar dashboard showing a near object at 15–40°, another at ~37 cm, and a wall at ~126 cm" width="820">
  <br><sub>Dashboard replaying a sweep recorded from the real hardware (<code>samples/sweep.log</code>).</sub>
</p>

## Contents

- [Features](#features)
- [Hardware](#hardware)
- [Wiring](#wiring)
- [Quick start](#quick-start)
- [How it works](#how-it-works)
- [Serial protocol](#serial-protocol)
- [Configuration](#configuration)
- [Troubleshooting](#troubleshooting)
- [Project layout](#project-layout)

## Features

- **Bare-metal firmware.** Plain C on avr-libc, about 2.4 KB. No Arduino IDE and no libraries needed.
- **Stable readings.** The servo settles at each step, then the firmware takes 3 pings and reports the median.
- **Live radar view.** Objects are plotted by angle and distance, open space is shaded, and the closest object is called out.
- **Charts and stats.** Current distance, a 30-second history, min/max/average, and the raw serial log.
- **Survives a flaky USB link.** The dashboard reconnects on its own and drops lines garbled by a board reset.
- **Replay mode.** Run the dashboard from a recorded log, with no hardware attached.
- **Zero front-end dependencies.** One HTML file, Server-Sent Events and inline SVG.

## Hardware

| Part | Notes |
|---|---|
| Arduino Uno or Nano | Any ATmega328P board @ 16 MHz, including CH340 clones |
| HC-SR04 ultrasonic sensor | 2 cm – 4 m range, 5 V |
| SG90 micro servo | Sensor mounted on the servo horn |
| Breadboard and jumper wires | To share 5 V / GND between the sensor and the servo |
| 470–1000 µF capacitor (≥10 V) | **Strongly recommended:** goes across the 5 V / GND rails (see [Troubleshooting](#troubleshooting)) |

## Wiring

<p align="center">
  <img src="docs/wiring.png" alt="Wiring diagram: HC-SR04 Trig to D10, Echo to D9; SG90 signal to D6; both powered from breadboard rails fed by the Arduino's 5V and GND" width="640">
</p>

| From | To |
|---|---|
| Arduino 5V / GND | Breadboard **+** / **−** rails |
| HC-SR04 VCC / GND | **+** / **−** rails |
| HC-SR04 Trig | **D10** |
| HC-SR04 Echo | **D9** |
| SG90 signal (orange) | **D6** |
| SG90 power (red) / ground (brown) | **+** / **−** rails |

An interactive version of the diagram is in [`wiring.html`](wiring.html), and the dashboard also serves it at `/wiring`.

## Quick start

### 1. Flash the firmware

```sh
sudo apt install gcc-avr avr-libc avrdude
cd firmware
make upload                 # radar sweep (default)
make upload PROG=distance   # fixed sensor, no servo
```

Set the serial port with `PORT=/dev/ttyACM0` if yours differs.

### 2. Run the dashboard

```sh
pip install pyserial
python3 server.py
```

Open <http://localhost:8765>. Only one program can hold the serial port, so close the Arduino IDE serial monitor and stop the dashboard before running `make upload`.

### Try it without hardware

```sh
python3 server.py --replay samples/sweep.log
```

## How it works

```mermaid
flowchart LR
    subgraph Board["Arduino (ATmega328P)"]
        S[SG90 servo<br/>D6] --- F[radar.c]
        U[HC-SR04<br/>Trig D10 / Echo D9] --- F
    end
    F -- "USB serial 115200<br/>SCAN angle cm" --> P[server.py]
    P -- "Server-Sent Events" --> B[index.html<br/>radar · stats · chart]
```

**Firmware (`firmware/radar.c`)**

- **Timer1** runs at 0.5 µs per tick. It times both the servo pulse (600–2400 µs for 0–180°) and the echo pulse.
- **Each step:**
  1. Hold the servo for 8 frames (about 160 ms) so the arm stops wobbling.
  2. Take 3 pings at least 60 ms apart, so a late echo from one ping isn't read by the next.
  3. Report the median of the 3 readings.
- **Distance:** `cm = echo_µs / 58`.
- **No echo:** if nothing comes back within 30 ms (about 5 m), the reading is reported as no echo.

**Dashboard (`server.py` + `index.html`)**

- **Reading the board:** a background thread reads the serial port, parses each line, and broadcasts it as an SSE event.
- **Dead connections:** if the port goes silent for 5 s, the server reopens it. This covers a USB re-plug that leaves a stale handle.
- **Rendering:** the browser draws everything in SVG, with no build step.

## Serial protocol

One line per reading, 115200 baud, 8N1:

| Line | Meaning |
|---|---|
| `RADAR ready` / `HC-SR04 ready` | Firmware booted |
| `SCAN <angle> <cm>` | Radar firmware: distance at a servo angle (15–165) |
| `DIST <cm>` | Distance firmware: about 10 readings per second |
| `<cm>` = `-1` | No echo: nothing in range, or the surface absorbed or deflected the pulse |

## Configuration

**Firmware** (`#define`s at the top of `firmware/radar.c`):

| Setting | Default | Effect |
|---|---|---|
| `ANGLE_MIN` / `ANGLE_MAX` | 15 / 165 | Sweep limits, kept clear of the servo's end stops |
| `ANGLE_STEP` | 3 | Degrees per step |
| `SETTLE_FRAMES` | 8 | 20 ms frames to hold before measuring |
| `PINGS` | 3 | Readings per angle (median reported) |

With the defaults, a sweep takes about 17 s per side.

**Dashboard** (`python3 server.py --help`):

| Option | Default | |
|---|---|---|
| `--serial` | `/dev/ttyUSB0` | Serial port |
| `--http-port` | `8765` | Web server port |
| `--replay FILE` | – | Play a recorded log instead of reading the board |
| `--speed` | `1.0` | Replay speed multiplier |

## Troubleshooting

| Symptom | Likely cause and fix |
|---|---|
| `RADAR ready` keeps reappearing; sweep never finishes | The servo's current spikes pull 5 V down and the board resets. Add a 470–1000 µF capacitor across the rails, or power the servo from a separate 5–6 V supply with its ground shared with the Arduino. |
| Board goes completely silent after many resets | Repeated brown-outs can corrupt flash memory. Re-flash with `make upload`. |
| Every reading is `-1` | The sensor has lost power or ground, or Trig and Echo are swapped. With a separate servo supply, make sure its ground is connected to the Arduino's GND. |
| Board keeps disconnecting from USB | Usually a worn cable or socket. Try a data cable you know works, or a powered hub. |
| Dashboard shows "Board not connected" | The port is in use or the path is wrong. Close other serial monitors, or pass `--serial`. |
| Objects appear mirrored | Tick **Flip left/right** in the dashboard, which depends on how the servo is mounted. |

## Project layout

```
.
├── firmware/
│   ├── radar.c        # servo sweep + ultrasonic ranging
│   ├── distance.c     # fixed sensor, no servo
│   └── Makefile       # build / upload with avr-gcc + avrdude
├── samples/
│   └── sweep.log      # real sweep recorded from the hardware
├── docs/              # README images
├── server.py          # serial reader + HTTP/SSE server
├── index.html         # dashboard
└── wiring.html        # wiring diagram
```
