# INJECTOR PRO Rev4 — PCB Placement and Routing Plan

**Status:** Layout specification before native KiCad placement; not a fabrication drawing.

## 1. Board stack-up

- Two copper layers.
- FR-4, 1.6mm nominal thickness.
- External copper baseline: 2oz / approximately 70µm.
- Solder mask both sides; silkscreen component references and connector polarity.
- Board outline and mounting holes: provisional until enclosure/panel measurements are available.
- ESP32 DevKit V1 uses removable female sockets. Use a 2×19, 2.54mm socket pattern as the initial universal layout candidate; confirm the actual DevKit row spacing and pin count before locking the footprint.
- Maintain the ESP32 antenna keepout at the module end; no copper pours, tracks, relays, heatsinks or metal enclosure parts inside the module's antenna clearance region.

## 2. Functional zones

| Zone | Contents | Placement rule |
|---|---|---|
| A — Input and protection | J1, F1, D1, Q_RP1–Q_RP4, C_IN | At the power-entry edge; short input loop. |
| B — Main bus / relay / E-STOP | K0, K1, K2, K3, relay drivers, F_MAIN and branch distribution | Near the center power spine; keep relay contacts and high-current paths wide. |
| C — Injector power | Q1–Q4, D3–D6, J_INJ1–J_INJ4, F5 | Along one board edge; each MOSFET/clamp adjacent to its connector. |
| D — Pump power | F3, J8, Q9, D7, D8, C15, C16, U6, Q_IF5 | Separate board edge, compact high-current loop and heatsink access. |
| E — Logic supply | U2, D2, L1, C_U2_IN/OUT, F2, JP1 | Between main bus and ESP32, away from pump switching node. |
| F — ESP32 / UI | U3 sockets, OLED header, four button headers, buzzer driver | Quiet area, antenna keepout preserved. |
| G — Measurement | R35/R36/C17, NTC divider, supply divider and ADC protection | Beside ESP32 ADC pins; Kelvin/quiet ground return. |

## 3. Recommended placement sequence

1. Fix the board outline and mounting holes only after enclosure dimensions are measured.
2. Place the 2×19 ESP32 socket pair first and reserve the antenna keepout.
3. Place OLED and four button connectors near the panel-facing edge.
4. Place J1 and the input protection at the opposite power-entry edge.
5. Place K0 and the main power distribution spine between input and load zones.
6. Place the four injector connectors in channel order; place each MOSFET and its clamp close to the matching connector.
7. Place the pump connector, fuse, MOSFET, Schottky array and local capacitors as one compact power cluster.
8. Place DC/DC and gate-driver ICs outside the ESP32 antenna keepout and away from ADC traces.
9. Place the resistance-test relay and analog parts close to the ESP32 ADC34, but outside high-current return paths.
10. Add test points for 12V_RAW, 12V_PROT, 12V_SYS_BUS, +5V_SYS, +5V_DRV, +3V3, PGND, GND_LOGIC, PUMP_SW, each injector drain and GPIO34 ADC node.

## 4. Copper and return paths

| Net/path | Layout baseline |
|---|---|
| Main 12V input / K0 contact | 12mm equivalent 2oz external copper or busbar/wire link; no narrow necks. |
| Pump +12V / PUMP_SW / PGND | 6mm minimum external 2oz copper baseline; dual-layer pours and stitching vias. |
| Injector common supply | 4mm minimum external 2oz baseline; verify simultaneous 4-channel pre-open current and fuse. |
| Individual injector return | 1.5–2mm baseline; each channel short and independent to the power return plane. |
| 5V logic power | 0.8mm baseline, sized to measured current and copper length. |
| Signal / ADC | 0.25–0.30mm; keep away from switch nodes and high-current loops. |

- Keep pump and injector return currents out of GND_LOGIC and GND_ADC.
- Join PGND_POWER and GND_LOGIC at a controlled power-return point close to the supply entry / main bus; exact star point is set from the final schematic and current paths.
- Do not split a high-current return plane in a way that forces current through a narrow bridge.
- Use via arrays for layer transitions; a single small via is not a 10A path.
- Do not route high-current nets through 2.54mm headers.

## 5. Assembly and serviceability

- Through-hole power parts (TO-220, relays, fuses and screw/locking terminals) should be accessible for replacement.
- Keep TO-220 tabs and heatsinks electrically isolated where the tab is not at chassis potential. Q9 tab is Drain/PUMP_SW; D7 tab is common cathode/+12V_PUMP for the selected package.
- Mark every external connector with signal, polarity and channel number on silkscreen.
- Provide mechanical clearance for the actual heatsink body and screw, not only the TO-220 footprint.
- Add a jumper to isolate USB 5V from board +5V_SYS, as specified by Rev4.

## 6. Board dimensions

Do not lock a fabricated outline from the schematic alone. The ESP32 DevKit variant, connector bodies, heatsinks, relay bodies, enclosure and front-panel cable exits determine the actual outline. A provisional CAD board can be arranged with a generous outline and later trimmed after physical measurements, but it must remain marked PRELIMINARY and not for fabrication.
