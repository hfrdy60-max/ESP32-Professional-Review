# INJECTOR PRO 4.1 — PCB Rev4 / Pump 10A Stall Update

**Target branch:** development  
**Firmware reference:** INJECTOR_PRO_4.0/config.h and INJECTOR_PRO_4.0/INJECTOR_PRO_4.0.ino  
**Hardware baseline:** Rev4  
**Status:** PCB DESIGN INPUT / PRE-CAD — NOT FOR FABRICATION

## Purpose

This folder is the active PCB design work area. It carries forward the Rev4 firmware pin map and hardware architecture, with the user's latest pump-current clarification:

- Pump: 12V brushed DC, two-wire.
- Normal operating current: below 10A.
- Approximately 10A is the peak expected only during a mechanical stall/locked-rotor condition.
- 10A is therefore a fault/transient design point, not the declared continuous operating current.
- No plug-in current-sensor module is added in this revision.
- Pump PWM remains 20kHz from ESP32 GPIO32.
- Pump power stage remains N-channel MOSFET low-side switching, with gate drive through the Rev4 NPN/TC4426 interface.

## Files

- `PUMP_STAGE_10A_STALL.md` — updated pump-stage electrical and thermal design.
- `PLACEMENT_AND_ROUTING_PLAN.md` — board zoning, placement, routing, and footprint strategy.

## Authority and change control

1. The firmware in the `development` branch is the GPIO authority.
2. `REVISION_INDEX_REV4.md` and `REV4_COMPONENT_DECISIONS.md` are the Rev4 hardware authority except where this folder explicitly supersedes the pump-current assumptions.
3. Older 6A pump statements remain in historical documents and are superseded for the pump branch by this folder.
4. This folder does not declare ERC/DRC passed and does not authorize fabrication or live-load testing.
5. The final board outline and exact DevKit socket geometry remain provisional until the physical DevKit and enclosure/panel are measured.

## Current firmware pin map

| Function | GPIO |
|---|---:|
| OLED SDA / SCL | 21 / 22 |
| NEXT / PREVIOUS | 18 / 19 |
| SELECT / OK | 4 |
| BACK / STOP | 33 |
| Pump pressure + / − | 16 / 17 |
| Buzzer | 13 |
| Rail relay | 23 |
| Injector outputs 1–4 | 25 / 26 / 27 / 14 |
| Pump PWM | 32 |
| Resistance ADC | 34 |
| NTC ADC | 35 |
| Supply ADC | 36 / VP |

## Release gates

- Native KiCad schematic and PCB created from the Rev4 net schedule.
- Exact footprints verified against purchased parts and the physical DevKit.
- ERC and DRC run and all actionable errors resolved.
- Copper-width, connector, fuse, MOSFET SOA, diode, TVS, and thermal checks documented.
- USB-only, reset/boot, relay transfer, E-STOP, and current-limited load tests passed.
- Gerber and drill outputs generated only after all previous gates are closed.
