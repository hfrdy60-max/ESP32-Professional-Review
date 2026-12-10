# INJECTOR PRO — PCB Rev5 review and baseline

## Source document
- Original design document: `INJECTOR_PRO_R5_PCB_DESIGN.pdf`
- The PDF is retained in the ChatGPT file library. This repository note records the review baseline; it is **not** a substitute for the original PDF or native CAD files.

## Decision
Use Rev5 as the starting reference for the next design iteration. Do not approve fabrication yet.

## Blocking items before Rev6 / fabrication
1. **Firmware pin-map mismatch:** Rev5 assigns GPIO4 to the rail relay, GPIO23 to the pump relay, GPIO33 to E-stop, GPIO36 to Back, GPIO39 to OK, and GPIO35 to voltage sensing. This conflicts with the previously audited firmware configuration: GPIO4 Select, GPIO33 Back/Stop, GPIO23 injector-rail relay, GPIO32 pump PWM, and GPIO34 resistance ADC. Reconcile against the current repository firmware before changing either side.
2. **Removed sensors:** Rev5 includes a voltage-sense circuit even though voltage and liquid-temperature sensing were excluded from the current revision. Do not populate or route these unless explicitly reinstated.
3. **Pump power stage:** The PDF's SS56 5A flyback diode, SRD-12V 10A relay, KF301 connector and 1.7 mm trace assumption are not accepted as a 10A stall-capable design. Validate MOSFET SOA/Rds(on)/thermal dissipation, driver gate current, diode/freewheel path, relay DC motor rating, connector, copper width/thickness, vias, fuse coordination and transient protection. A 15A fuse alone does not guarantee protection against a sustained 10A stall. Add a suitable current-limit or thermal-protection strategy; do not assume a current-sensor module is allowed.
4. **Injector ADC protection:** Verify that a welded/faulted rail relay cannot expose GPIO34 to 12V. The proposed 1k series resistor and BAT54S clamps need a fault-current and pin-injection analysis.
5. **Injector transient clamp:** Recheck the 33V TVS with the selected MOSFET's drain rating and the actual injector inductance/current. Ensure worst-case clamp voltage, including tolerance and dynamic overshoot, remains below the MOSFET absolute maximum with margin.
6. **Supply transient coordination:** The SMCJ18A clamp must be coordinated with capacitor voltage ratings; 25V electrolytics may be insufficient at the TVS clamp level.
7. **Mechanical footprint:** The PDF appears to assume a 30-pin ESP32 module. The recorded user board is a 38-pin ESP32 DevKit V1. Confirm exact board dimensions, pin pitch, row spacing and pin order before finalizing sockets and board outline.
8. **CAD verification:** The PDF alone does not provide the native KiCad schematic/PCB, netlist, BOM source or manufacturing outputs. Routing and DRC are not demonstrated as complete. Require native editable project files and successful ERC/DRC before fabrication.

## Working rules
- Preserve the Rev5 PDF as the reference baseline; do not silently treat it as electrically verified.
- Keep the 38-pin ESP32 DevKit V1 and current firmware pin assignments as the baseline unless the user approves a deliberate change.
- Pump design target must account for the stated approximately 10A locked-rotor/stall condition, not only normal running current.
- No fabrication approval until all blockers above are closed and the native CAD project is checked.

## Status
Review completed; Rev5 accepted only as a starting reference. Rev6 corrections and native CAD validation remain open.
