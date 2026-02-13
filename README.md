# ESP32 BETT Gate Transmitter

ESP32 firmware that transmits BETT protocol gate codes at 433.92 MHz using a CC1101 transceiver. Designed for Loxone relay integration.

## Features

- BETT protocol OOK transmission (18-bit fixed code)
- Trigger-based operation via relay input (active HIGH)
- 100ms debounce on trigger to prevent false activations
- Disables WiFi/Bluetooth to minimize timing jitter
- Serial debug output

## Hardware

| Component | Details |
|-----------|---------|
| MCU | [ESP32-C3 Super Mini](https://www.amazon.de/dp/B0DMNBWTFD) or [ESP32 DevKit V4](https://www.amazon.de/dp/B07Z849GM6) |
| Radio | [CC1101 module](https://www.amazon.de/dp/B0CPY69GGY), 433 MHz variant |
| Trigger | Loxone relay (or any dry contact) |

### CC1101 Module Pinout

```
┌─────────────────────────────────────────────┐
│                                        ◎    │
│  ○ ○     ┌────────┐                         │
│  1 2     │        │                         │
│  ○ ○     │ CC1101 │                         │
│  3 4     │        │               ┌────┐    │
│  ○ ○     └────────┘          ─────┤SMA ├─── │
│  5 6                              └────┘    │
│  ○ ○     ┌──┐      ┌──┐                     │
│  7 8     └──┘      └──┘                     │
│                                        ◎    │
└─────────────────────────────────────────────┘

1: GND          2: VCC (3.3V only!)
3: GDO0         4: CSN
5: SCK          6: MOSI
7: MISO/GDO1    8: GDO2
```

### Wiring - ESP32-C3 Super Mini

```
CC1101          ESP32-C3
───────         ────────
VCC      ────── 3.3V (NOT 5V!)
GND      ────── GND
CSN      ────── GPIO 7
SCK      ────── GPIO 4
MOSI     ────── GPIO 6
MISO     ────── GPIO 5
GDO0     ────── GPIO 3

Loxone Relay    ESP32-C3
────────────    ────────
COM      ────── 3.3V
NO       ────── GPIO 10
```

### Wiring - ESP32 DevKit V4

```
CC1101          ESP32
───────         ─────
VCC      ────── 3.3V (NOT 5V!)
GND      ────── GND
CSN      ────── GPIO 5
SCK      ────── GPIO 18
MOSI     ────── GPIO 23
MISO     ────── GPIO 19
GDO0     ────── GPIO 2

Loxone Relay    ESP32
────────────    ─────
COM      ────── 3.3V
NO       ────── GPIO 15
```

## Setup

1. Clone the repository:
   ```bash
   git clone https://github.com/lian/esp32-bett-transmitter.git
   cd esp32-bett-transmitter
   ```

2. Create your config file with your BETT key:
   ```bash
   cp src/config.h.example src/config.h
   ```

3. Edit `src/config.h` and set your key:
   ```c
   #define BETT_KEY 0x12345  // Your 18-bit key here
   ```

4. Build and upload:
   ```bash
   # For ESP32-C3 Super Mini
   pio run -e esp32-c3 -t upload

   # For ESP32 DevKit V4
   pio run -e devkit-v4 -t upload
   ```

5. Monitor serial output:
   ```bash
   pio device monitor
   ```

## Usage

The device transmits the BETT code whenever the trigger input is HIGH:

- **Relay open** → Idle (no transmission)
- **Relay closed** → Transmitting

The trigger requires 100ms of stable state before changing (debounce).

## BETT Protocol

| Parameter | Value |
|-----------|-------|
| Frequency | 433.92 MHz |
| Modulation | OOK (ASK) |
| Bit count | 18 bits |

### Bit Encoding (from Flipper Zero)

| Bit | HIGH | LOW |
|-----|------|-----|
| 1 | 2000 µs | 340 µs |
| 0 | 340 µs | 2000 µs |

The last bit includes an extended LOW period (+ 14000 µs) as the inter-frame gap. Bits are transmitted MSB first. Frames repeat continuously while triggered.

## Finding Your BETT Key

Use a Flipper Zero or RTL-SDR to capture your existing remote:

1. Flipper Zero: Sub-GHz → Read → hold your remote button
2. The display shows the protocol and key (e.g., `BETT 12345`)
3. Use that hex value in your `config.h`

## Troubleshooting

| Problem | Solution |
|---------|----------|
| CC1101 not detected | Check SPI wiring, ensure 3.3V (not 5V) |
| Gate doesn't respond | Verify key with Flipper Zero, try adjusting TE ±20µs |
| Erratic timing | WiFi/BT should be disabled automatically |
| ESP32 crashes | Watchdog is fed every 10 frames, should not occur |

## Acknowledgments

- [Flipper Zero firmware](https://github.com/flipperdevices/flipperzero-firmware) - BETT protocol implementation and CC1101 configuration reference
- [SmartRC-CC1101-Driver-Lib](https://github.com/LSatan/SmartRC-CC1101-Driver-Lib) - CC1101 Arduino library
- **Screaming GPUs in a datacenter somewhere**

## License

MIT
