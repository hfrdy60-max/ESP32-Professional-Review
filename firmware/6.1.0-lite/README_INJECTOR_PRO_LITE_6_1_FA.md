# INJECTOR PRO LITE 6.1-dev

Target: ESP32-WROOM / DevKit V1, Arduino-ESP32 Core 3.x.

## Changes in this lite profile
- Based on the V5.0-dev source; the V5 branch/file is not modified.
- Voltage-sensor feature is disabled at compile time (`ENABLE_VOLTAGE_SENSOR=0`), consistent with the current hardware plan.
- Liquid-temperature sensor remains disabled.
- Four bitmap assets that had no runtime references were removed.
- Existing actuator control, BLE, resistance checks, leak/flow/wash/coil workflows, settings, and safety code are otherwise retained from the V5 source.

## Important validation status
This file is a conservative lite profile, not a rewrite of the full firmware. It has not been compiled with Arduino Lab or tested on an ESP32 board. Do not connect fuel, pump, or injector power until compilation and bench tests are completed. If Arduino Lab reports only a generic failure, test this file in a second Core-3.x Arduino build environment to distinguish IDE/toolchain failure from a source error.

## Download
Open the `.ino` file and use the Raw view to download it.
