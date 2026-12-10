# PCB Rev6 — Power input, hardwired E-stop and grounding
Status: design requirements; NOT FOR FABRICATION.

## Input and branch protection
- Supply: external regulated 12 V / 20 A.
- Main input connector, main fuse and K0 main relay/contact must be rated from the total load and measured inrush, not by a generic printed current number.
- Separate branches: pump, injector rail, logic DC/DC and relay/control.
- Place each branch fuse close to the distribution point. Pump fuse protects cable/connector; electronic stall protection is handled separately by the current-limit comparator.
- Logic DC/DC input must be separated from pump switching current and include local input/output capacitance.
- Input TVS and bulk capacitor must be coordinated. If an 18 V standoff TVS is used, calculate its maximum clamp voltage at surge current and use 35 V capacitors; verify the supply's actual transient envelope.

## Hardwired E-stop
- GPIO33 is reserved for firmware BACK/STOP. It is not E-stop.
- E-stop is a normally-closed, mechanically latching switch in series with the main relay/contactor coil enable.
- Use a manual-reset/start latch: releasing the E-stop must not restart the unit; operator must press START.
- Main contactor must interrupt the positive 12 V distribution feeding pump, injector rail and logic DC/DC. Keep the upstream supply disconnect accessible.
- E-stop contact rating and relay DC motor-load rating must be verified from manufacturer datasheets.
- A welded main contact is a single-fault limitation; retain a physical upstream disconnect. This hobby device is not a certified PL/SIL safety system.

## Grounding
- Create separate PGND (pump/MOSFET return), IGND (injector return) and AGND (ADC/ESP32 reference) copper regions.
- Join at a controlled star near the negative input terminal / bulk capacitor negative.
- Pump current must not pass through the ESP32 ground return, ADC divider ground or OLED ground.
- Route ADC34 and its analog ground away from the pump drain, gate drive, relay coil and PWM nodes.
- Gate-driver ground return must be short and Kelvin-referenced to the MOSFET source.
- Keep switching node (pump drain) copper small; do not run it under ESP32 or BLE antenna.

## Board mechanics
- Use two 2.54 mm socket rows for the actual 38-pin DevKit V1.
- Do not use a generic 30-pin footprint.
- Before freezing PCB outline, measure the actual user's board: pin pitch, row spacing, board width/length, USB connector overhang, antenna keep-out, mounting holes and component underside clearance.
- Keep ESP32 antenna at the board edge with no copper, traces or metal enclosure directly underneath/in front of it.
