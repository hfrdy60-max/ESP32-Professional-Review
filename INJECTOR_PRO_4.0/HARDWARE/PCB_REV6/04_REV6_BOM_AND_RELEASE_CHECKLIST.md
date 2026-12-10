# PCB Rev6 — Preliminary BOM and release checklist
Status: preliminary only. Values marked TBD require measurements or exact datasheet review.

## Preliminary component direction
| Ref | Function | Rev6 direction | Status |
|---|---|---|---|
| U_MCU | Controller | User's 38-pin ESP32 DevKit V1 in female sockets | Confirm exact board dimensions |
| QP1 | Pump low-side switch | Logic-level TO-220 MOSFET, e.g. IRLZ44N candidate only | Verify genuine datasheet, RDS(on), SOA and heatsink |
| U_DRV_P | Pump gate driver | Dedicated gate driver; select supply/output to match QP1 | Verify truth table and fail-safe state |
| D_FLY | Pump freewheel | 20 A-class Schottky solution, STPS20H100CT candidate | Verify per-die current, thermal design, polarity |
| R_SHUNT | Pump current sensing | 10 mΩ, >=3 W, Kelvin terminals | Calibrate trip threshold from pump measurements |
| U_OC | Overcurrent cutoff | LM393-class comparator with latch and manual reset | Design threshold/hysteresis and test fail-safe |
| TH1 | Thermal backup | NC thermal cutoff on MOSFET heatsink, in driver-enable path | Trip temperature TBD after thermal test |
| C_PUMP | Pump bulk | 470–1000 uF, 35 V, low ESR + 100 nF ceramic | Verify ripple and transient |
| K0 | Main power disconnect | Automotive DC-rated relay/contactor, manual-start latch | Exact model and DC motor-load rating required |
| K_RAIL | Injector rail relay | Relay contact arrangement compatible with current firmware and resistance-test isolation | Exact DPDT/break-before-make part TBD |
| R_PULLUP | Resistance test | 100 ohm, 1%, 0.5 W | Existing design value |
| R_ADC | ADC fault current limit | 100 kohm, 1% | Verify ADC settling/accuracy |
| C_ADC | ADC filter | 100 nF | Verify 100 ms dwell settling |
| F_PUMP | Pump branch fuse | TBD from measured startup current and cable ampacity | Not stall protection |
| J_PUMP | Pump connector | Documented >=15 A continuous, 20 A class preferred | KF301 rejected absent datasheet proof |
| TVS_IN | Input transient clamp | TVS coordinated with 35 V bulk capacitors | Exact surge and clamp calculation required |

## Release checklist
- [ ] 38-pin DevKit V1 measured and socket footprint verified.
- [ ] GPIO table matches config.h exactly.
- [ ] GPIO33 remains BACK/STOP; E-stop is hardwired only.
- [ ] GPIO23 is injector rail relay only.
- [ ] GPIO32 is pump PWM only.
- [ ] Voltage and liquid-temperature sensors absent from populated BOM.
- [ ] Pump running/startup/stall currents measured.
- [ ] Current-limit threshold selected from measurements and tested.
- [ ] QP1 thermal calculation and heatsink verified.
- [ ] D_FLY current and thermal ratings verified.
- [ ] Connector, fuse, wire and copper meet measured load.
- [ ] ADC protection single-fault test passes.
- [ ] Relay contact sequencing and de-energized safe state verified.
- [ ] E-stop cuts all required power and requires manual restart.
- [ ] ERC passes on native schematic.
- [ ] DRC passes on native PCB.
- [ ] Gerbers, drill files, BOM and pick/place generated from same revision.
- [ ] First power-up completed with current-limited bench supply and dummy loads.

## Fabrication status
NOT APPROVED. This preliminary BOM intentionally does not invent a final fuse value, overcurrent trip threshold, relay part number or PCB outline without the required measurements and manufacturer data.
