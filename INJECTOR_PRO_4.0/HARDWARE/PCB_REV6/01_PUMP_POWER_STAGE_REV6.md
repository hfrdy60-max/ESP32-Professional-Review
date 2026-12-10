# PCB Rev6 — Pump power stage correction
Status: corrected design proposal; NOT FOR FABRICATION pending pump measurements and CAD verification.

## Requirements
- 12 V brushed DC pump, stated locked-rotor current approximately 10 A.
- PWM = GPIO32, 20 kHz, 10-bit as configured in firmware.
- No separate pump relay control exists in the current firmware. Do not assign GPIO23 to pump switching; GPIO23 is the injector rail relay.
- Do not route pump return current through ESP32 ground or ADC ground.

## Power topology
+12V_PUMP -> F_PUMP -> MOTOR+.
MOTOR- -> QP1 Drain.
QP1 Source -> PGND_STAR.
D_FLY: Schottky freewheel diode, anode at MOTOR-/QP1 Drain and cathode at +12V_PUMP.
QP1 Gate <- dedicated gate driver output through 10–22 ohm resistor; 47k–100k Gate-to-Source pulldown.
Driver input <- GPIO32 through a defined fail-safe interface. Add an input pulldown so reset/boot means OFF.
Driver supply decoupling: 100nF ceramic plus 4.7–10uF directly at driver pins.

## MOSFET and gate drive
- Do not freeze IRLR7843 or any generic 50N06 without the exact manufacturer datasheet and guaranteed RDS(on) at the actual gate voltage.
- Candidate through-hole MOSFET for evaluation: IRLZ44N (logic-level, TO-220). It is only a candidate, not an approved substitute. Verify genuine part, RDS(on), SOA, thermal resistance and switching loss.
- Use a gate driver with a defined 10–12 V drive supply only if the selected MOSFET requires it and the driver's absolute maximum is respected. If retaining a 5 V driver, select a MOSFET whose RDS(on) is guaranteed at 4.5–5 V.
- Fit a heatsink footprint/clearance. Thermal calculation must use measured continuous pump current and worst-case ambient temperature. Do not claim a TO-220 on bare FR4 can dissipate multi-watt loss without a heatsink.

## Flyback and transient protection
- SS56 (5 A) is rejected.
- Evaluate a 20 A-class, 60–100 V Schottky arrangement with verified per-die current rating and thermal conditions. STPS20H100CT is a candidate dual common-cathode part; verify each diode leg's rating and mount both legs correctly in parallel only if the manufacturer's datasheet permits current sharing. Otherwise use a single suitably rated diode.
- Diode cathode -> +12V_PUMP; anode -> MOSFET drain/motor negative.
- A 1.5KE27A TVS on the drain is not accepted with a 55 V MOSFET without a clamp/overshoot calculation. The flyback diode is the primary inductive-current path. Any secondary TVS must have a clamp voltage below the MOSFET rating with adequate margin at the real pulse current.
- Use 35 V minimum bulk capacitors on a nominal 12 V automotive-like branch; coordinate any input TVS clamp with capacitor rating. Place 100nF ceramic plus 470–1000uF/35V low-ESR bulk close to the pump power stage.

## Stall protection — mandatory
A 15 A fuse will not reliably clear a 10 A stall. It protects against wiring shorts, not necessarily a motor that remains stalled at 10 A.
- Add discrete current sensing (not a plug-in sensor module): 10 mΩ, 3 W or higher Kelvin-connected shunt in the pump return, plus comparator-based shutdown. At 10 A the shunt develops 100 mV and dissipates 1 W.
- Make the trip threshold adjustable during commissioning. Do not set a final threshold until normal running current, startup current and locked-rotor current are measured. Set it above legitimate startup/running peaks but below the sustained stall region.
- The comparator must latch the pump OFF until the operator acknowledges/restarts; automatic retry into a jam is prohibited.
- Add a normally-closed thermal cutoff attached to the MOSFET heatsink as independent backup. Select its trip temperature only after thermal tests; it must interrupt driver enable, not carry motor current.
- F_PUMP is a separate branch fuse selected to protect the wiring and connector. Its rating must be coordinated with measured startup current and wire ampacity; do not describe it as stall protection.

If the user refuses even a discrete shunt/comparator, then a reliable electronic stall cutoff cannot be claimed. In that case the pump must be treated as a 10 A continuous-rated load and motor thermal protection must be provided by the pump itself or an external thermal breaker.

## PCB copper and connectors
- Use 2 oz (70 um) outer copper for the pump power path.
- Use broad copper pours, not a single narrow trace. Initial layout target: at least 8 mm effective width on both +12V_PUMP and PGND high-current paths, with no neck-downs; confirm by IPC-2152/thermal analysis and measured temperature rise.
- If a narrow section is unavoidable, use parallel top/bottom pours with a dense via array; do not count a single via as a 10 A connection.
- Pump connector: screw/automotive connector with documented >=15 A continuous rating at the actual wire gauge and temperature; 20 A class preferred. KF301 5.08 mm is rejected unless exact manufacturer rating proves adequate.
- Use short, heavy external wires for motor current. Place fuse close to the 12 V source.
- Keep high-current path physically separated from ESP32, ADC and BLE antenna area.

## Commissioning measurements required
Record with a current clamp or suitable series instrument:
1. No-load current.
2. Normal loaded current at minimum/nominal/maximum operating pressure.
3. Startup peak and duration.
4. Locked-rotor current and safe test duration using a current-limited bench supply.
5. MOSFET, diode, connector and PCB copper temperatures at worst-case duty.
Only after these measurements can QP1, diode, fuse and current-trip threshold be frozen.
