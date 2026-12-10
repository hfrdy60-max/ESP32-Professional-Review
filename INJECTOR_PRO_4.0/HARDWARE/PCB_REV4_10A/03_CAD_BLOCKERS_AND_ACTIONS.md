# CAD Blockers and Action Register — PCB Rev4 / 10A Stall

Updated 2026-12-10. Active engineering register.

## Confirmed
- Firmware reference: development branch, INJECTOR_PRO_4.0/config.h.
- Pump: 12V two-wire brushed DC; approximately 10A only during locked-rotor/stall per user.
- Pump PWM GPIO32 at 20kHz.
- Injector outputs GPIO25, 26, 27, 14.
- Resistance ADC GPIO34; valid range 9–17 ohms; 100ms dwell.
- BLE enabled.
- Voltage and liquid-temperature sensor feature flags disabled; omit both circuits.
- No current sensor; no electronic stall cutoff.

## CAD sequence
1. Correct legacy net schedule against active firmware.
2. Freeze symbols, pin numbers and exact manufacturer package variants.
3. Capture input protection and hardware E-STOP/main relay.
4. Capture 5V supply, ESP32 socket and UI.
5. Capture four injector low-side channels and individual clamp networks.
6. Capture resistance test and fail-safe rail isolation.
7. Capture 10A stall pump stage and gate driver.
8. Annotate, assign footprints and export netlist.
9. Run ERC and resolve actionable errors.
10. Place and route PCB; define stackup, net classes and keepouts; run DRC.
11. Validate copper, connectors, fuse, SOA, thermal behavior and E-STOP.
12. Generate Gerber/drill only after all gates pass.

## Hard blockers
- Exact ESP32 DevKit V1 variant and socket row spacing (30/38-pin variants exist).
- Exact purchased footprints for relays, fuse holders, pump/injector connectors, MOSFETs and heatsinks.
- Final input/reverse-polarity protection and independent E-STOP topology.
- Pin-by-pin confirmation of three TC4426EPA devices and five BC547B interface stages.
- Injector clamp sizing from actual coil inductance/current and measured drain waveform.
- Pump D7 package/pinout and thermal mounting; D8 clamp versus MOSFET VDS.
- Fuse coordination from measured normal/start/stall profile; 10A peak alone does not define fuse value.
- Verify 2oz copper, pours, via arrays, connector ratings, cable and temperature rise.
- Ensure GPIO34 cannot be exposed to 12V through relay faults.
- KiCad ERC/DRC and physical tests.

Legacy Rev2 schedule and old UI sheets show stale mappings including encoder, GPIO5/GPIO15 and sensor inputs. They are not authoritative. Use 01_FIRMWARE_PIN_AUDIT.md and 02_NET_SCHEDULE_REV4.md.

NOT FOR FABRICATION. No native KiCad project, validated ERC/DRC report, geometry verification or Gerber/drill output is claimed here.