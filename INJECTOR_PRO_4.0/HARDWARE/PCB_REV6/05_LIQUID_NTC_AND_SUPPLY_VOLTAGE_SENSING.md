# PCB Rev6 — Liquid temperature NTC and supply-voltage sensing
Status: REQUIRED hardware blocks; schematic and PCB implementation pending. NOT FOR FABRICATION.

This document corrects the earlier Rev6 decision that incorrectly excluded both sensors. The user confirmed that the NTC measures the cleaning liquid.

## 1. Liquid temperature — NTC on GPIO35
- Preserve firmware pin assignment: PIN_NTC = GPIO35.
- Preserve the existing hardware baseline: 10k NTC, B=3950.
- The NTC probe must be sealed and chemically compatible with the actual injector-cleaning fluid. A generic epoxy-coated bead must not be assumed safe for immersion. Prefer a sealed stainless-steel probe with a documented temperature range and chemical compatibility, subject to checking the cleaning fluid SDS.
- Use a precision fixed resistor in the divider, initially 10k, 1%; connect the NTC divider to 3V3_A and quiet analog ground. Confirm which leg is NTC and which is fixed resistor in the schematic and document the equation used by firmware.
- Add a local 100nF filter capacitor at the ADC node. Keep the trace away from pump PWM, MOSFET drain and injector switching nodes.
- Provide a 2-pin locking connector and test point. Label it LIQUID_NTC; do not confuse it with a MOSFET/heatsink temperature sensor.
- Firmware must detect open-circuit, short-circuit and implausible readings. Sensor fault during a pump-enabled operation must force pump OFF and raise a clear fault; do not silently substitute a plausible temperature.
- Temperature trip and restart hysteresis must be configurable/verified against the cleaning-fluid and injector-seal temperature limits. Do not invent a maximum temperature until the fluid specification is known. Pump must not chatter around the threshold.
- Calibrate at two or more known temperatures with the actual probe and divider; store calibration/Steinhart-Hart or Beta parameters as appropriate.

## 2. 12 V supply-voltage sense — GPIO36
- Preserve firmware pin assignment: PIN_VSENS = GPIO36.
- Existing baseline divider: 39k upper resistor from +12V input to VSENS node, 10k lower resistor from node to AGND, 100nF from node to AGND. Verify the exact existing resistor values and orientation against source schematic before layout.
- Divider ratio with 39k/10k is 4.9:1; 14.7 V input gives approximately 3.0 V at the ADC node. Check resistor tolerance and worst-case input/transients, and ensure GPIO36 remains within the ESP32 ADC pin limits under all single-fault conditions.
- Use 1% resistors, place the lower resistor and capacitor close to the ESP32 ADC return, and route the node as a quiet analog net.
- Include a test point at +12V_SENSE and provide calibration against a trusted multimeter at 9 V, 12 V and the highest allowed input voltage.
- User requirement: low-voltage warning must not activate above 9.0 V; the warning threshold is 9.0 V. Add hysteresis and filtering to prevent alarm flicker. Confirm whether the existing firmware threshold is actually implemented before enabling the feature.
- Protect against input surges at the 12 V input using the coordinated fuse/reverse-polarity/TVS front end. Do not rely on the divider resistors as transient protection.

## 3. Firmware integration gate
The current repository config.h declares:
- ENABLE_VOLTAGE_SENSOR = 0
- ENABLE_LIQUID_TEMP_SENSOR = 0
- PIN_NTC = GPIO35
- PIN_VSENS = GPIO36

Therefore hardware presence is required, but these features are not yet active in the current firmware build. Before release:
1. Implement ADC sampling, averaging/filtering and conversion for both sensors.
2. Implement NTC open/short/implausible-value fault handling.
3. Implement calibrated supply-voltage conversion and the 9.0 V warning behavior.
4. Implement liquid-temperature display/alarm and pump stop/restart hysteresis using a user-approved fluid-safe limit.
5. Ensure a sensor fault cannot leave the pump running unsafely.
6. Enable both feature flags only after compile and bench tests; test with simulated sensor values and real calibrated probes.

## 4. Separation from other protections
- The liquid NTC measures fluid temperature only.
- A separate normally-closed thermal cutoff on the pump MOSFET heatsink remains a hardware backup and is not replaced by the liquid NTC.
- Pump stall-current protection and the branch fuse remain separate protections.
- Emergency stop remains hardwired and independent of ESP32 firmware.

## 5. Release checklist
- [ ] Probe material and seal verified against cleaning-fluid SDS.
- [ ] NTC curve and calibration recorded.
- [ ] NTC open/short tests pass and pump shuts down safely on sensor fault.
- [ ] Voltage divider checked at 9 V, 12 V and maximum input.
- [ ] GPIO36 remains within safe input limits under transient and single-fault analysis.
- [ ] 9.0 V warning threshold and hysteresis verified.
- [ ] Firmware feature flags enabled only after implementation and tests.
- [ ] Schematic ERC and PCB DRC pass on native CAD files.
