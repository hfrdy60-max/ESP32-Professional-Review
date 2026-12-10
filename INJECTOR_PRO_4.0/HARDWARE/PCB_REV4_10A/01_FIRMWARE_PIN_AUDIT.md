# Firmware-to-PCB Pin Audit — INJECTOR PRO 4.1-dev

Source: INJECTOR_PRO_4.0/config.h on development branch. Audited 2026-12-10. PRE-CAD / NOT FOR FABRICATION.

| Function | GPIO | Role |
|---|---:|---|
| OLED SDA/SCL | 21/22 | I2C |
| NEXT/PREVIOUS | 18/19 | Buttons to GND |
| SELECT/OK | 4 | Button to GND |
| BACK/STOP | 33 | Button to GND |
| Pressure +/− | 16/17 | Buttons to GND |
| Buzzer | 13 | Driver input |
| Injector rail relay | 23 | Relay driver input |
| Injector 1–4 | 25/26/27/14 | RMT driver inputs |
| Pump PWM | 32 | 20kHz PWM |
| Resistance ADC | 34 | ADC input-only |
| NTC ADC | 35 | Defined, feature disabled |
| Supply ADC | 36/VP | Defined, feature disabled |

Feature flags in config.h: ENABLE_BLE=1, ENABLE_VOLTAGE_SENSOR=0, ENABLE_LIQUID_TEMP_SENSOR=0. Current hardware direction excludes voltage and liquid-temperature sensor circuits. Do not populate those circuits in this PCB revision.

Corrections to legacy drawings: remove encoder; do not use old BACK=GPIO5 or relay=GPIO15; GPIO33 is BACK/STOP, GPIO23 is relay; GPIO34 is resistance ADC only; GPIO16/17 are pressure buttons. Never connect loads directly to ESP32 GPIO. Gate/relay drivers must default OFF during reset and power loss. Protect GPIO34 from any possible 12V exposure. Preserve WROOM antenna keepout.

This audit does not claim ERC/DRC or physical validation.