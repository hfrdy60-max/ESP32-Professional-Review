# PCB Rev6 — Injector resistance measurement and ADC fault protection
Status: corrected safety proposal; NOT FOR FABRICATION until relay/contact and fault tests pass.

## Required firmware behavior
- ADC: GPIO34 (PIN_RES).
- Healthy injector range: 9–17 ohm (90–170 tenths of ohm).
- Measurement dwell: 100 ms per injector.
- Only one injector is selected for each resistance measurement.
- Injector rail supply is disconnected during resistance test.
- A short/open/out-of-range injector must never receive pulses.

## Low-voltage measurement circuit
Use a dedicated 3.3 V test supply path:
+3V3 -> R_PULLUP 100 ohm, 1%, 0.5 W -> RES_TEST_NODE.
Selected injector connects from RES_TEST_NODE to ground through the selected low-side MOSFET, with all other channels OFF.
RES_TEST_NODE -> R_ADC 100 kohm, 1% -> GPIO34.
At GPIO34 place C_ADC 100 nF to quiet analog ground and low-leakage clamp diodes to 3V3_A and GND. Use a clamp arrangement whose leakage is characterized at the measurement voltage. The 100 kohm resistor limits fault current if the relay path is miswired or a contact fails.
Firmware must allow the ADC node to settle before sampling; the 100 ms measurement dwell includes settling and sampling. Verify with actual ESP32 ADC attenuation and calibration.

The resistance formula remains:
R_INJ = 100 * V_NODE / (3.300 - V_NODE)
The 100 kohm ADC protection resistor is downstream of the measurement node and is not part of this divider equation.

## Rail isolation
- Use a break-before-make, mechanically interlocked relay arrangement that physically disconnects the injector 12 V rail before the 3.3 V test source is connected.
- Prefer a DPDT relay: one pole switches the injector common positive between +12V_INJ and the 3.3 V resistance-test source; the second pole provides an independent series break in the 12 V feed or a hardware test-mode interlock.
- The relay must be de-energized to the safe default state: injector 12 V disconnected from the injector common during boot/reset and whenever control power is lost.
- Do not use a single SPDT contact as the only barrier between 12 V and GPIO34.
- Do not connect 12 V to RES_TEST_NODE under any relay state. Confirm using continuity and powered fault tests.
- Relay coil is controlled by GPIO23 only if the current firmware's PIN_RAIL logic is verified to select the safe state correctly. If the relay must have a separate test/rail-select state, revise hardware only after verifying firmware state transitions. Never infer the required polarity from relay symbol orientation.

## ADC protection requirements
- The 100 kohm series resistor is mandatory.
- Clamp to the ESP32 3.3 V rail and ground with low-leakage external diodes; do not rely solely on internal ESP32 ESD structures.
- Add 100 nF at GPIO34 after the series resistor to provide ADC sampling charge and filtering. Verify settling time; if 100 ms is insufficient, use a buffer amplifier rather than reducing the protection resistance blindly.
- Add test points at RES_TEST_NODE and ADC34.
- Calculate worst-case injection current for a 12 V single-fault condition and confirm it is below the external clamp rating and ESP32 pin injection limits from the exact module/chip datasheet.
- If the exact ESP32 absolute maximum/injection limits cannot be established, the design must add galvanic isolation or a dedicated analog buffer with input protection before GPIO34.

## Test sequence
1. Power logic from USB only; verify GPIO34 is never above 3.3 V.
2. With injector 12 V absent, check relay default continuity and 12 V isolation.
3. Energize relay states individually and verify no state connects +12V_INJ to RES_TEST_NODE or GPIO34.
4. Simulate one welded contact / one stuck relay state using a safe current-limited source and verify 100 kohm + clamps keep ADC safe.
5. Test 0, 1, 4.7, 9, 10, 12, 15, 17, 18 ohm and open reference loads.
6. Confirm 100 ms dwell and ensure the three unselected injector MOSFETs remain OFF.
7. Verify a short/open channel is excluded from all subsequent pulse operations.

Do not approve the resistance circuit based only on a schematic symbol or nominal relay truth table. Test the actual relay part and its contact arrangement.
