# INJECTOR PRO 4.1 — Project Closure Audit
Date: 2026-12-09
Branch: development
Repository: hfrdy60-max/ESP32-Professional-Review

## Purpose
This report establishes the verified baseline and the gates required before the project can be called complete. It does not authorize PCB fabrication or live-load operation.

## Verified software baseline
- Latest observed firmware workflow: run #395, commit `3dc0e621e59195d25752af6922bdf97d91ba6d57`, conclusion SUCCESS.
- The firmware workflow completed all of these steps successfully: ESP32 Dev Module build using the min_spiffs OTA partition, standalone BLE board-test build, and Stage 1 static regression checks.
- Latest observed Stage 1 static workflow: run #28, same commit, conclusion SUCCESS.
- A separate Stage 1 workflow run #28 also completed successfully.
- This confirms CI build/static checks only. It does not confirm behavior on a physical ESP32, under electrical load, or with a real fuel rail.

## Confirmed source baseline and discrepancies
1. The active firmware configuration is not yet fully aligned with the user's latest hardware scope:
   - It still declares and initializes NTC and supply-voltage ADC inputs.
   - It retains calibration rules and sensor-related behavior that depend on those inputs.
   - The hardware documents describe the NTC/voltage sheet as optional/DNP. Firmware and hardware must be reconciled before a production build.
2. The UI/pin map must be frozen from the current source, not copied from older notes:
   - Current source declares NEXT=GPIO18, PREV=GPIO19, BACK=GPIO33, OK=GPIO4, pressure +/−=GPIO16/17.
   - Current source declares injector outputs GPIO25/26/27/14, pump PWM GPIO32, buzzer GPIO13, rail relay GPIO23, resistance ADC GPIO34, NTC GPIO35, voltage ADC GPIO36.
   - This differs from older proposed maps that used GPIO5/GPIO15 and from the earlier four-button NEXT/PREV/SELECT/STOP agreement. Confirm the final four-button behavior and retain only one authoritative pin table.
3. The BOM and decision log conflict:
   - Preliminary BOM Rev3 lists TC4426EPA, an inverting driver.
   - The hardware decision log selects TC4427, a non-inverting driver.
   - These are not interchangeable without changing polarity/fail-safe logic. The BOM must be corrected to the chosen non-inverting topology, or the firmware/interface logic must be explicitly redesigned and revalidated.
4. Several BOM entries remain candidates, not approved parts:
   - IRL540N injector MOSFETs, IRLZ44N pump MOSFET, TVS clamp parts, reverse-polarity MOSFET array, relays, LM2596 module/implementation, connectors, and fuses require datasheet-level electrical/thermal checks and exact footprints.
   - No final part number or fuse rating may be inferred from nominal 6 A pump design current alone.
5. The resistance-test schematic uses an SPDT relay to select 3.3 V measurement versus 12 V injector supply. Contact behavior, isolation, sequencing, ADC protection, and default state must be verified with the exact relay and hardware before connection to real injectors.
6. The E-STOP documents describe a hardware latch, but the complete relay/coil-release topology and power-domain behavior must be checked as one circuit. A software STOP is not a substitute for independent hardware interruption.
7. Existing hardware deliverables are Markdown and conceptual SVG sheets. There is no verified integrated KiCad project, completed ERC/DRC report, final footprint-checked PCB, or released fabrication package in the reviewed directory.

## Required closure work
A. Freeze one authoritative functional specification and one GPIO/pin map. Preserve the agreed menu order and all safety timings. Remove obsolete menu/features only after tracing every reference.
B. Reconcile firmware with the agreed hardware scope, including the optional/deferred sensors and calibration behavior. Keep all injector outputs fail-safe OFF until a valid resistance test is completed; out-of-range/open/short channels must never receive pulses.
C. Complete a source-level review of BLE queues/reconnect/STOP priority, RMT lifecycle/timeouts, nonblocking state machines, NVS validation, pump timeout/thermal handling, and startup/reset behavior. Run the full CI workflow after each code change.
D. Freeze a parts architecture using manufacturer datasheets and exact orderable packages. Check gate-driver polarity, logic thresholds, VDD/VGS limits, MOSFET RDS(on) at actual gate voltage, VDS margin, SOA, repetitive inductive energy, TVS clamping, relay DC ratings, coil suppression, and thermal rise.
E. Produce integrated native CAD schematics and PCB only after A–D are consistent. Verify all footprints against exact purchased/available parts, calculate copper width from current, copper thickness, length, and temperature rise, then run ERC/DRC.
F. Bench-test in stages: power-only, reset/boot safe states, resistance standards, isolated dummy loads, injector channels, pump with current-limited supply, hardware E-STOP, BLE reconnect/STOP, and finally controlled fluid/pressure tests. Record measured values and instrument setup.

## Release gates
- Software CI green is necessary but not sufficient.
- No Gerber or "ready to fabricate" claim until integrated CAD ERC/DRC passes and footprints/clearances are checked.
- No live pump/injector/fuel-rail operation until hardware E-STOP, power protection, MOSFET/clamp thermal behavior, sensor measurement, and pressure/mechanical safety have passed documented bench tests.
- Items that require physical hardware or instruments must remain explicitly marked NOT TESTED until measured.

## Current release status
**SOFTWARE CI BASELINE: PASS**
**SOURCE/HARDWARE CONSISTENCY: OPEN**
**FINAL BOM: OPEN**
**INTEGRATED CAD / ERC / DRC: OPEN**
**PCB FABRICATION: NOT APPROVED**
**LIVE-LOAD OPERATION: NOT APPROVED**
