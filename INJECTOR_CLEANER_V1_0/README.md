# INJECTOR CLEANER V1.0 (Experimental)

Standalone four-injector wash demonstrator for ESP32 DevKit V1 / ESP32-WROOM.

## Features
- Four synchronized active-HIGH RMT outputs.
- Four-minute automatic cycle.
- Idle, low-speed, acceleration, high-speed, and mixed patterns.
- Software pulse-width ceiling: 19.9 ms.
- SSD1306 128x64 OLED driven directly over I2C; no external display library.
- One button: short press starts; another short press stops.
- Active buzzer with non-blocking beep timing.
- No long blocking delays in the main loop.

## Pin map
| Function | GPIO |
|---|---:|
| Injector 1 | 25 |
| Injector 2 | 26 |
| Injector 3 | 27 |
| Injector 4 | 14 |
| OLED SDA | 21 |
| OLED SCL | 22 |
| Active buzzer input | 13 |
| Start/Stop button to GND | 23 |

OLED address: 0x3C.

## Timing model
RMT resolution is 100 kHz (10 us per tick). Four RMT TX channels are grouped by the ESP-IDF RMT sync manager. Each channel repeats a one-symbol waveform in hardware. Displayed RPM is a simulated estimate, not a crankshaft measurement.

Four-minute schedule:
- 0:00–0:30 idle: 900 simulated RPM, 3.0 ms pulse
- 0:30–1:15 low: 1500 simulated RPM, 4.0 ms pulse
- 1:15–1:45 acceleration: 3000 simulated RPM, 6.0 ms pulse
- 1:45–2:30 high: 4500 simulated RPM, 2.5 ms pulse
- 2:30–4:00 mixed: low / acceleration / high, 15 seconds each

## Build
Install PlatformIO Core and run pio run. GitHub Actions also builds this project on push and pull request.

## Important safety notes
- This is experimental firmware, not a validated injector-cleaner controller.
- GPIO outputs are active-HIGH logic signals and must connect only to a compatible injector-driver input. Never connect an injector coil directly to an ESP32 pin.
- Verify driver input polarity and electrical compatibility before connecting it.
- First test with the injector driver disconnected or with safe dummy loads / logic analyzer.
- Stop disables all RMT channels; hardware-level fail-safe shutdown is still required.
- The displayed RPM is simulated; there is no crank sensor or real engine-speed feedback.
- Validate pulse width, repetition rate, output synchronization, reset behavior, and stop behavior on the bench before connecting fuel or injectors.
