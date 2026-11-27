# Arduino Ultrasonic Radar

An HC-SR04 distance sensor on an SG90 servo sweeps left and right; a small local web dashboard draws what it sees as a live radar.

- **Board:** Arduino Uno / Nano (ATmega328P, incl. CH340 clones)
- **Firmware:** plain C with avr-libc, no Arduino IDE needed
- **Dashboard:** Python + one HTML page, live over Server-Sent Events

## Wiring

| Part | Pin | Arduino |
|---|---|---|
| HC-SR04 | VCC / GND | 5V / GND (via breadboard rails) |
| HC-SR04 | Trig | D10 |
| HC-SR04 | Echo | D9 |
| SG90 servo | orange (signal) | D6 |
| SG90 servo | red / brown | 5V / GND (via breadboard rails) |

Open `wiring.html` for a full diagram.

**Power:** the servo's current spikes can reset the board, or even corrupt its program, when everything runs off USB. Put a 470–1000 µF capacitor across the 5V/GND rails, or power the servo separately (shared GND).

## Firmware

```sh
sudo apt install gcc-avr avr-libc avrdude
cd firmware
make upload                 # radar sweep (default)
make upload PROG=distance   # fixed sensor, no servo
```

Serial output at 115200 baud:

- `radar.c`: `SCAN <angle> <cm>`, sweeping 15°–165° in 3° steps, ~17 s per side, median of 3 pings per angle
- `distance.c`: `DIST <cm>` about 10 times a second
- `-1` means no echo

## Dashboard

```sh
pip install pyserial
python3 server.py           # then open http://localhost:8765
```

The page shows:

- radar view (range and left/right flip selectable)
- current distance and closest object
- 30-second chart
- raw serial log
- the wiring guide

It reconnects on its own if the USB cable drops. Close any other serial monitor first, because only one program can hold the port.
