# Net Schedule Rev4 — INJECTOR PRO 4.1-dev

Authority: active config.h plus Rev4 component decisions and 10A pump update. PRE-CAD / NOT FOR FABRICATION. Legacy NET_SCHEDULE_REV2.md is historical and must not be imported without reconciliation.

## Logic and UI
| Net | GPIO | Destination |
|---|---:|---|
| OLED_SDA / OLED_SCL | 21 / 22 | SSD1306 3.3V I2C |
| BTN_NEXT / BTN_PREV | 18 / 19 | Switches to GND |
| BTN_OK | 4 | Switch to GND |
| BTN_BACK | 33 | Switch to GND |
| BTN_PRESS_UP / DOWN | 16 / 17 | Switches to GND |
| BUZZER_CMD | 13 | BC337 buzzer driver |
| RAIL_RELAY_CMD | 23 | Relay low-side driver |
| INJ1..4_CMD | 25 / 26 / 27 / 14 | Isolated gate-driver inputs |
| PUMP_PWM_CMD | 32 | 20kHz pump driver input |
| RES_ADC | 34 | Protected resistance measurement |

GPIO35 and GPIO36 are not populated as sensors in this revision because their firmware features are disabled. BLE is integrated in ESP32. No pressure transducer, encoder, external BLE module, current-sense module, voltage sensor or liquid-temperature sensor is included.

## Injector channels
For each channel n=1..4: +12V_INJ to connector pin 1; connector pin 2 to INJn_LOW and Qn Drain; Qn Source to PGND_POWER; Qn Gate from its dedicated TC4426 channel through 22R series resistor; 10k Gate-to-Source pull-down. Individual transient clamp remains provisional until injector coil current/inductance and drain waveform are measured. Do not join channel drains. Only resistance-qualified injectors may be pulsed.

## Resistance measurement
GPIO34 is the only active measurement ADC. Use 3.3V through 100R current limiting and the Rev4 break-before-make rail-isolation relay arrangement. Firmware range is 9.0–17.0 ohms; dwell is 100ms per channel. 12V injector rail must be physically isolated from the measurement path in every relay state, including reset and loss of control power. GPIO34 must never see 12V. One channel at a time.

## Pump branch
+12V_SYS_BUS → F3 → +12V_PUMP → pump positive. Pump negative → PUMP_SW → Q9 Drain. Q9 Source → PGND_POWER. Gate via driver and 22R series; 10k Gate-to-Source pull-down. D7 dual Schottky freewheel candidate STPS20H100CT: common cathode to +12V_PUMP, both anodes to PUMP_SW; verify exact package/pinout. D8 secondary TVS provisional; verify clamp against Q9 VDS. C15 470uF/35V low-ESR and C16 100nF/50V local bypass. PWM GPIO32 at 20kHz. User-reported ~10A occurs only at mechanical stall; not a continuous rating. No current sensor or electronic stall cutoff. F3 remains TBD pending measured operating/start/stall profile and time-current coordination.

## Power and grounds
Use named rails VIN_12V_RAW, +12V_PROT, +12V_SYS_BUS, +12V_INJ, +12V_PUMP, +5V_SYS, +3V3_MCU, PGND_POWER, GND_LOGIC and GND_DRV. Join grounds at a controlled star point based on final current loops. Do not route pump/injector returns through ESP32, ADC, OLED or antenna area.

This is an interconnect baseline, not a completed electrical schematic. Resolve relay topology, protection, driver pinouts, clamp selection, MOSFET SOA, fuse coordination, connector footprints, DevKit geometry, ERC/DRC and thermal/current tests before release.