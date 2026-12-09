# INJECTOR PRO 4.1 — Project Closure Audit
Date: 2026-12-09
Branch: development
Repository: hfrdy60-max/ESP32-Professional-Review

## Purpose
This report establishes the verified baseline and the gates required before the project can be called complete. It does not authorize PCB fabrication or live-load operation.

## Verified software baseline
- Last verified Firmware source baseline: `62118e9f1a384c311fb05b6497ca582913e7b380` on `development`.
- GitHub Actions firmware workflow Run `48304299420`: **SUCCESS**. It completed the main ESP32 Dev Module build with `min_spiffs`, standalone `BLE_BOARD_TEST` build, and Stage 1 static regression checks.
- Independent Stage 1 static workflow Run `48304299481`: **SUCCESS**.
- Main Firmware image: 1,291,601 / 1,966,080 bytes (65.7%); global RAM: 69,888 / 327,680 bytes (21.3%).
- Standalone BLE board-test image: 1,137,701 / 1,310,720 bytes (86.8%); global RAM: 38,808 / 327,680 bytes (11.8%).
- This confirms compile and source-level CI only. It does not confirm behavior on a physical ESP32, electrical load, temperature, pressure, real fuel rail or E-STOP response.

## Confirmed source baseline and remaining hardware discrepancies
1. Optional/deferred sensor policy is now explicit in Firmware:
   - `ENABLE_VOLTAGE_SENSOR=0` and `ENABLE_LIQUID_TEMP_SENSOR=0` in the current build; these ADC paths are not sampled.
   - With the pump-control setting ON, automatic pump-map operation and Quick Check require both sensors enabled, live, valid and individually calibrated, plus a valid multi-point pump table.
   - If a sensor/table prerequisite is absent, normal tests enter a warning-driven manual PWM fallback at 50%, adjustable from 0 to 100%; the duty is not persisted. With pump control OFF, normal operation commands 100% PWM. `cset.pctMax` and independent shutdown interlocks still apply.
   - Because the modules are disabled, actual voltage-drop sensing and liquid-temperature cutoff are unavailable in this current hardware configuration. This is a known limitation, not a completed hardware safety test.
   - `CAL_STRICT=1` preserves the 30-second settle requirement for future sensor-enabled table calibration.
2. Current source pin map is authoritative for the Rev4 design:
   - NEXT=GPIO18, PREVIOUS=GPIO19, OK=GPIO4, BACK/STOP=GPIO33, pump +/−=GPIO16/17.
   - Injector outputs GPIO25/26/27/14, pump PWM GPIO32, buzzer GPIO13, rail relay GPIO23, resistance ADC GPIO34, NTC ADC GPIO35 (currently disabled), supply ADC GPIO36/VP (currently disabled).
   - GPIO5/GPIO15 are not used for STOP or rail relay in this revision. The four navigation buttons plus separate pump adjustment buttons are intentional.
3. Hardware architecture remains open:
   - Earlier BOM/decision-log snapshots contain a TC4426/TC4427 polarity conflict. The final populated design must select one topology and reconcile BOM, schematic and firmware interface polarity against manufacturer datasheets before PCB work.
   - IRL540N injector MOSFETs, IRLZ44N pump MOSFET, TVS clamp parts, reverse-polarity MOSFET array, relays, DC/DC, connectors and fuses still require datasheet-level electrical/thermal checks and exact orderable footprints. No fuse rating is approved based solely on nominal pump current.
4. The resistance-test SPDT relay topology must be verified for break-before-make behavior, isolation of 3.3V measurement from 12V rail, ADC protection and fail-safe contact state.
5. The E-STOP relay/latch topology and power-domain interruption still require integrated circuit review and measured contact-release timing. Software STOP is not a substitute for independent hardware interruption.
6. Existing hardware deliverables remain design notes/conceptual SVG sheets. There is no verified integrated KiCad project, ERC/DRC report, footprint-checked PCB or released fabrication package.

## Remaining closure work
A. Freeze the final hardware BOM and driver topology against manufacturer datasheets. Check gate-driver polarity/logic thresholds, VDD/VGS limits, MOSFET RDS(on) at actual gate voltage, VDS margin, SOA, repetitive inductive energy, TVS clamp voltage, relay DC ratings, coil suppression and thermal rise.
B. Complete integrated native CAD schematics and PCB only after the parts architecture is consistent. Verify footprints against exact orderable parts, calculate copper width using current/copper thickness/length/temperature rise, then pass ERC/DRC.
C. Bench-test in stages: power-only, reset/boot safe states, resistance standards, isolated dummy loads, injector channels, pump with current-limited supply, hardware E-STOP, BLE reconnect/STOP, and only then controlled fluid/pressure tests. Record measured conditions, equipment and results.
D. If the app-driven wash-program engine is resumed later, it must be a separate implementation phase. The current `APP_DRIVEN_WASH_ENGINE_PLAN.md` is architecture documentation only; that engine is not in the current Firmware and must not be described as implemented.
E. Source-level CI is green, but physical behavior of RMT, BLE reconnect/STOP latency, ADC scale, thermal behavior, relay contacts and pressure remains NOT TESTED until measurements are recorded.

## Release gates
- Software CI green is necessary but not sufficient.
- No Gerber or "ready to fabricate" claim until integrated CAD ERC/DRC passes and footprints/clearances are checked.
- No live pump/injector/fuel-rail operation until hardware E-STOP, power protection, MOSFET/clamp thermal behavior, sensor measurement, and pressure/mechanical safety have passed documented bench tests.
- Items that require physical hardware or instruments must remain explicitly marked NOT TESTED until measured.

## Current release status
**SOFTWARE SOURCE + CI BASELINE: PASS (HEAD 62118e9)**
**SOURCE/HARDWARE CONSISTENCY: OPEN**
**FINAL BOM: OPEN**
**INTEGRATED CAD / ERC / DRC: OPEN**
**PCB FABRICATION: NOT APPROVED**
**LIVE-LOAD OPERATION: NOT APPROVED**
