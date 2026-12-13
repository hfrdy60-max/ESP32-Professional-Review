INJECTOR PRO V5.0-dev - four-header layout

This folder contains the V5 single-file source split into four sequential headers.
No functional logic was intentionally changed during the split.
Target: ESP32-WROOM / Arduino-ESP32 Core 3.x.

Files:
- INJECTOR_PRO_V5.ino: includes the four headers.
- Config_Bitmaps.h: original source lines 9-577.
- Storage_Pump.h: original source lines 578-1936.
- Calibration_UI.h: original source lines 1937-4472.
- BLE_Main.h: original source lines 4473-5967, including BLE and setup/loop.

Important: this is a structural split only. It has not been verified by an ESP32 compiler. Arduino .ino auto-prototype behavior does not automatically apply inside headers; compile-time declaration issues may remain.
