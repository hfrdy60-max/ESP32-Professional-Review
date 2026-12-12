# تغییرات INJECTOR PRO

## V6.0-core2-dev
- شاخه V6 از commit نسخه V5.0-dev ساخته شد؛ نسخه V5 دست‌نخورده باقی ماند.
- شرط نسخه هدف به Arduino-ESP32 Core 2.x تغییر کرد.
- RMT TX از API جدید Core 3 به driver/rmt.h و API legacy در ESP-IDF 4.4 پورت شد.
- بافر مستقل و پایدار RMT برای هر کانال افزوده شد تا داده تا پایان TX ثابت بماند.
- LEDC پمپ و بازر به API کانال‌محور Core 2 تبدیل شدند.
- شناسه Firmware به 6.0-core2-dev تغییر کرد؛ پروتکل BLE روی 2 باقی ماند.
- منوها، زمان‌بندی تست نشتی 10s+60s، prime و post-drain مطابق منطق V5 حفظ شدند.
- وضعیت compile/upload/hardware test: انجام نشده؛ نیازمند آزمون واقعی.

## مبنای نسخه
V5.0-dev — commit `276926759b2baa2d3d0032b6edbfdcba01ad6379`
