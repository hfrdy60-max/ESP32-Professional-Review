# INJECTOR PRO — PCB Rev6 master corrections
Status: engineering correction baseline; NOT RELEASED FOR FABRICATION.

## Design baseline
- MCU: user's 38-pin ESP32 DevKit V1; two 2.54 mm socket rows; exact board outline and pin-row spacing must be measured from the actual board before footprints are frozen.
- Supply: external regulated 12 V / 20 A supply.
- Four injector low-side channels.
- Pump: 12 V brushed DC motor, approximately 10 A locked-rotor/stall condition. Do not call 10 A a brief surge unless measured stall duration proves that.
- BLE retained. Liquid-temperature NTC and 12 V supply-voltage sensing are REQUIRED and must be included in the schematic, PCB, BOM and firmware integration. No plug-in current-sensor module.
- Firmware GPIO assignments are authoritative; no reassignment is permitted in PCB Rev6 without an approved firmware change.

## Firmware pin map — preserve
| Function | GPIO | PCB requirement |
|---|---:|---|
| OLED SDA / SCL | 21 / 22 | I2C |
| NEXT / PREV | 18 / 19 | Active-low buttons |
| BACK / STOP | 33 | Active-low button; NOT E-stop |
| OK / SELECT | 4 | Active-low button |
| Pressure + / - | 16 / 17 | Active-low buttons |
| Injector 1..4 | 25, 26, 27, 14 | Four low-side gate-driver inputs |
| Pump PWM | 32 | 20 kHz PWM to dedicated gate driver |
| Injector rail relay | 23 | Relay driver only; this is NOT a pump relay |
| Resistance ADC | 34 | ADC1 input through protected, filtered network |
| Buzzer | 13 | Buzzer driver |
| Liquid NTC | GPIO35 | ADC input; 10k NTC B3950 per existing hardware baseline; include divider, filtering and open/short detection |
| Supply voltage sense | GPIO36 | ADC input; 39k/10k divider per existing hardware baseline, 100nF filter; calibrate ratio and preserve warning threshold below 9V |

Do not place any PCB function on GPIO36/39: these are input-only ESP32 pins and are not available for output drive. Do not assign the emergency-stop chain to GPIO33.

## Corrected architecture
1. E-stop is a hardwired, normally-closed safety chain that drops the main power contactor/relay. It is not a GPIO input and does not rely on firmware.
2. GPIO23 controls only the injector rail relay (PIN_RAIL).
3. GPIO32 controls pump PWM through a gate driver. There is no separate pump relay output in the current firmware map.
4. Pump branch uses its own fuse, motor-rated connectors, wide copper pours and a current-limit/thermal shutdown stage. A fuse is not a substitute for stall protection.
5. Resistance test uses an isolated low-voltage test path and a protected ADC. Injector 12 V rail must be disconnected during measurement.
6. Keep high-current pump return (PGND) away from ADC/ESP32 ground routing; join at a controlled power-ground star near supply input.
7. Keep optional sensor footprints and nets out of the populated Rev6 BOM and routing.

## Explicit corrections from Rev5
- Delete the Rev5 GPIO assignments: GPIO4 rail relay, GPIO23 pump relay, GPIO33 E-stop, GPIO36 Back, GPIO39 OK, GPIO35 voltage sense.
- Replace with the table above.
- Restore and retain the voltage-sense circuit and liquid-temperature NTC circuit; Rev6 must include both.
- Replace SS56 5 A pump flyback diode and 1.7 mm pump trace assumption.
- Do not rely on SRD-12V 10 A relay for a motor branch unless its exact DC motor-load rating is documented; current firmware does not command a separate pump relay.
- Replace the 30-pin ESP32 footprint assumption with measured 38-pin DevKit V1 socket geometry.
- Add explicit ADC fault isolation and current-limit protection.

## Release gates
Rev6 remains NOT FOR FABRICATION until: actual pump running/stall current is measured; current-limit threshold is set from those measurements; exact part datasheets are checked; schematic/ERC and PCB/DRC are run on native KiCad files; board outline and DevKit socket dimensions are measured; E-stop and ADC fault-injection tests pass.


## Sensor restoration — user-confirmed correction (2026-12-11)
The earlier Rev6 exclusion of voltage and liquid-temperature sensing was incorrect and is superseded by this section.

- Liquid temperature: retain a 10k NTC, B=3950 sensor on GPIO35 (PIN_NTC), matching the existing hardware baseline. The probe must be suitable for immersion/contact with the cleaning fluid and chemically compatible with that fluid and its container. Do not assume a generic epoxy NTC is chemically compatible; select a sealed stainless-steel or otherwise fluid-compatible probe after checking its datasheet.
- Supply voltage: retain the 12 V input divider on GPIO36 (PIN_VSENS), using the existing baseline values 39k upper / 10k lower and 100nF filter, subject to resistor tolerance, ADC calibration and fault-voltage checks. Firmware low-voltage warning threshold remains 9.0 V; verify actual code behavior before release.
- Firmware config currently declares ENABLE_VOLTAGE_SENSOR=0 and ENABLE_LIQUID_TEMP_SENSOR=0. GPIO36 and GPIO35 are already assigned to the sensors. Do not claim the sensing features are active in firmware until the acquisition, calibration, fault handling, display/alarm and pump-control paths are implemented and tested, and the feature flags are deliberately enabled.
- These sensing circuits are separate from the pump MOSFET heatsink thermal cutoff and the pump stall-current protection. The NTC measures liquid only; it is not a substitute for a heatsink thermal switch.
