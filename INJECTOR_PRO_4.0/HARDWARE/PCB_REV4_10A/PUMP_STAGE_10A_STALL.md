# Pump Power Stage — 10A Stall Peak Update

**Revision:** Rev4.1-10A  
**Date:** 2026-12-10  
**Supersedes:** 6A pump design-current statements in older Rev4 drafts  
**Status:** component/layout baseline for CAD; NOT FOR FABRICATION

## 1. Operating definition

- Supply: regulated 12V DC system bus.
- Motor: brushed DC, two-wire.
- Normal operating current: below 10A.
- User-reported peak: approximately 10A only during mechanical stall/locked rotor.
- PWM: 20kHz, 10-bit, ESP32 GPIO32.
- Topology: N-channel MOSFET low-side switch.
- No plug-in current-sensor module is included.
- The 10A figure is a peak fault condition; it is not permission to run the pump continuously at 10A.

A locked rotor can hold the motor at high current until the supply is removed or a protection device opens. Firmware cannot identify this condition from the present hardware because no pump-current feedback is installed. The 10A condition must therefore be treated as a fault case, not as a normal software-controlled operating point.

## 2. Updated power path

`+12V_SYS_BUS → F3 → +12V_PUMP → J8-1 → PUMP+`

`PUMP− → PUMP_SW → Q9 Drain`

`Q9 Source → PGND_POWER`

Freewheel and transient paths:

- D7: Schottky freewheel array; common cathode to +12V_PUMP, anodes to PUMP_SW.
- D8: secondary TVS; cathode to PUMP_SW/Drain, anode to PGND_POWER.
- C15 and C16: local bulk/high-frequency bypass from +12V_PUMP to PGND_POWER, placed close to J8/Q9.

Keep the pump current loop local. Do not route pump return current through GND_LOGIC, the ESP32 socket, OLED, or ADC ground paths.

## 3. Selected/candidate components

| Ref | Part | Current design decision | Notes |
|---|---|---|---|
| Q9 | Infineon IRLZ44NPBF, TO-220 | Retain as candidate | 55V N-MOSFET, logic-level; RDS(on) max 35mΩ at 4V and 25mΩ at 5V. Must pass pulse SOA and thermal checks. |
| U6 | Microchip TC4426EPA, PDIP-8 | Retain | Powered from +5V_DRV; dual inverting driver, one channel used for pump. |
| Q_IF5 | BC547B, TO-92 | Retain | Isolates ESP32 GPIO32 from the TC4426 input when +5V_DRV is off. |
| R_B5 | 4.7kΩ | Retain | GPIO32 to Q_IF5 base. |
| R_BE5 | 100kΩ | Retain | Q_IF5 base-emitter pull-down. |
| R_PU5 | 10kΩ | Retain | TC4426 input pull-up to +5V_DRV. |
| R25 | 22Ω | Retain | Gate series resistor, placed beside Q9 gate. |
| R30 | 10kΩ | Retain | Gate-source pull-down, placed beside Q9. |
| D7 | STMicroelectronics STPS20H100CT, TO-220AB | Replace MBR1045 candidate | Dual common-cathode Schottky, 2 × 10A, 100V. Use both anodes in parallel to PUMP_SW and common cathode to +12V_PUMP; verify thermal mounting and current sharing. |
| D8 | Littelfuse 1.5KE27A | Provisional | Secondary Drain-to-PGND clamp; verify measured clamp waveform against Q9's 55V VDS limit and parasitic overshoot. |
| C15 | 470µF / 35V, 105°C, low-ESR | Update from 25V | Local bulk capacitor. 35V rating gives more margin against input transients than the old 25V entry. |
| C16 | 100nF / 50V X7R | Retain | Local high-frequency bypass. |
| F3 | Automotive blade fuse | Value remains TBD | Select from measured normal current, startup profile, locked-rotor current, time-current curve, DC interrupt rating, cable and connector capacity. Do not automatically set it to 10A. |
| J8 | 2-pin locking/screw power connector | Minimum 15A DC rating; 20A class preferred | Exact footprint must match the purchased connector. |
| H_SINK_Q9 | TO-220 heatsink | Provision required | Final size depends on pulse duration, repetition, ambient temperature and thermal test. |
| H_SINK_D7 | TO-220 heatsink | Provision required | D7 tab is the common cathode; isolate the heatsink from chassis/other nodes unless the mechanical design intentionally keeps it at +12V_PUMP. |

### Why D7 changes

The previous MBR1045 is a 10A/45V part, leaving essentially no current-rating margin at the newly declared 10A stall peak and less voltage margin than desired. STPS20H100CT is a dual 10A-per-leg, 100V Schottky array. The package pinout is A2–K–A1; K is the common cathode. Tie A1 and A2 together at PUMP_SW and K to +12V_PUMP. Confirm the exact purchased package variant before assigning the PCB footprint.

Manufacturer datasheet: https://www.st.com/resource/en/datasheet/CD00001292.pdf

### Q9 electrical limits

Infineon lists IRLZ44N as an active 55V logic-level MOSFET in TO-220, with maximum RDS(on) of 35mΩ at VGS=4.5V (and 22mΩ at 10V). At 10A, the first-order room-temperature conduction estimate using 35mΩ is:

`P = I²R = 10² × 0.035 ≈ 3.5W`

This is only a conservative static estimate at the specified test point; hot RDS(on), pulse duration, switching loss, SOA and heatsink performance must be evaluated. The MOSFET's headline drain-current rating is not a substitute for SOA validation.

Manufacturer page: https://www.infineon.com/part/IRLZ44N

## 4. PCB copper and connector update

Baseline PCB remains 2-layer FR-4, 1.6mm, 2oz external copper.

- Pump high-current path: 6mm minimum external copper width as the layout baseline, with wide pours on both layers and frequent stitching vias where the geometry permits.
- No neck-down at F3, J8, Q9, D7, or the +12V_PUMP/PGND_POWER transitions.
- Keep the pump switching loop short: J8, D7, Q9, D8 and C15/C16 should form one compact power-stage cluster.
- Put Q9 and D7 at a board edge for heatsink access and airflow.
- Use a connector rated at least 15A DC; 20A class is preferred.
- Pump harness baseline: AWG14 / approximately 2.5mm² minimum; increase for long cable runs, high ambient temperature or bundled harnesses.
- Use copper pours and via arrays rather than routing the 10A path through narrow signal-style traces.
- Do not pass pump current under the ESP32 module, its antenna keepout, OLED I²C, or ADC inputs.

The 6mm width is a conservative layout starting point, not a standalone current certification. Final acceptance must include actual copper geometry, via count, connector/contact resistance, fuse, cable, ambient temperature and measured temperature rise.

## 5. Fuse and stall protection policy

- F3 is not automatically 10A just because the locked-rotor peak is about 10A.
- A fuse must tolerate the pump's measured normal current and startup pulse while protecting the selected cable, connector and PCB copper under a fault.
- A fuse may not open quickly enough to protect a MOSFET from every stall transient. Q9 and D7 must be checked for the measured fault duration and repetition.
- No electronic pump-current cutoff is claimed in this revision because no current-feedback circuit is installed.
- The hardware E-STOP/main relay remains the independent means of removing power.
- If the motor can remain stalled indefinitely, the design must either prove the fuse clears safely before thermal damage or add a separately engineered hardware overcurrent cutoff in a later revision. Do not rely on firmware timing alone.

## 6. Layout placement order

1. J8 pump connector at the board edge.
2. F3 immediately upstream of J8/+12V_PUMP.
3. Q9 at the board edge with heatsink clearance.
4. D7 beside J8/Q9, with its common-cathode connection kept short.
5. D8 close to Q9 Drain and PGND_POWER.
6. C15/C16 close to the pump supply entry and power return.
7. R25 and R30 directly beside Q9 Gate/Source.
8. U6 and Q_IF5 in the logic-driver zone; keep the Gate trace short and away from ADC traces.
9. Keep the GPIO32 signal as a low-current logic route only.

## 7. Mandatory validation before fabrication release

- Verify D7 package variant and pinout against the physical part.
- Verify Q9 manufacturer, package, pinout and authenticity.
- Scope Q9 VGS and VDS at 20kHz, including 100% duty transitions and pump disconnect.
- Measure pump normal current, startup current, stall peak and duration using a current-limited test fixture.
- Measure Q9 and D7 case/junction-temperature proxies at the worst operating condition.
- Verify D8 clamp voltage and ensure Q9 VDS remains below its absolute maximum with margin.
- Verify F3 time-current behavior against the actual startup/stall profile.
- Verify that E-STOP removes the pump bus independently of firmware.
- Run KiCad ERC/DRC after the native CAD project is built.

**Release status:** NOT FOR FABRICATION / NOT APPROVED FOR LIVE-LOAD OPERATION.
