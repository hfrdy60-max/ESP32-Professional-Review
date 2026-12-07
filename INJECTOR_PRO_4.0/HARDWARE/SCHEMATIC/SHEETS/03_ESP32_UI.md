# SHEET 03 — ESP32 DevKit V1 و رابط کاربر

**وضعیت: DRAFT 0.1 — NOT FOR FABRICATION**

## هدف
اتصال برد قابل‌تعویض ESP32 DevKit V1 به نمایشگر OLED، انکودر، کلیدهای پنل، بازر و ورودی‌های کنترلی درایورهای قدرت. BLE از خود ماژول ESP32 استفاده می‌کند و ماژول بی‌سیم جداگانه لازم نیست.

## تغذیه و سوکت DevKit
- J_ESP32: دو ردیف سوکت مادگی قابل تعویض برای DevKit V1.
- تعداد پایه‌ها و فاصله دقیق ردیف‌ها هنوز قطعی نیست؛ باید با برد واقعی کاربر اندازه‌گیری شود. DevKitهای با نام V1 ممکن است 30 یا 38 پین باشند.
- پایه تغذیه 5V/VIN برد از `+5V_DEVKIT` در Sheet 02 و از طریق JP1 تغذیه می‌شود.
- GND برد به `GND_LOGIC` متصل است.
- پایه 3V3 برد فقط به‌عنوان خروجی `+3V3_MCU` برای OLED، Pull-upها و منطق کم‌مصرف استفاده می‌شود؛ هیچ منبع خارجی به پایه 3V3 تزریق نشود.
- هنگام اتصال USB، جامپر JP1 در Sheet 02 باز باشد.
- اطراف آنتن PCB خود DevKit باید در لبه برد و دور از مس، قطعات فلزی، سلف‌ها و مسیرهای قدرت فضای آزاد داشته باشد.

## رابط OLED
- نوع فعلی Firmware: SSD1306، وضوح 128×64، باس I²C، آدرس 0x3C.
- J_OLED چهار پین: 1=GND، 2=+3V3_MCU، 3=SDA، 4=SCL.
- SDA به GPIO21 و SCL به GPIO22.
- R1 و R2: دو مقاومت Pull-up برابر 4.7kΩ از SDA و SCL به +3V3_MCU.
- ماژول OLED باید با تغذیه 3.3V و سطح منطقی 3.3V سازگار باشد؛ از ماژولی که فقط ورودی 5V دارد استفاده نشود.

## انکودر و کلیدهای پنل
- J_ENC پنج پین: A/CLK، B/DT، SW، +3V3 (در صورت نیاز ماژول)، GND.
- CLK=GPIO18، DT=GPIO19، SW=GPIO23؛ ورودی‌ها با Pull-up داخلی و کلیدها به GND.
- کلیدهای Pressure + و Pressure − فعلاً روی GPIO16 و GPIO17 باقی می‌مانند و به GND سوئیچ می‌شوند؛ Firmware فعلی برای آن‌ها INPUT_PULLUP دارد.
- کلیدهای BACK و OK در نقشه سخت‌افزاری پیشنهادی به GPIO36 و GPIO39 منتقل می‌شوند. هر دو ورودی فقط‌خواندنی هستند و Pull-up داخلی ندارند؛ برای هر پایه یک مقاومت 10kΩ به +3V3_MCU و کلید لحظه‌ای به GND لازم است.
- برچسب پایه‌های GPIO36 و GPIO39 روی DevKit ممکن است به صورت VP/SVP و VN/SVN باشد؛ با نوشته‌های واقعی برد تطبیق داده شود.

## پیشنهاد اصلاح Pin Mapping برای رفع ریسک Boot
| عملکرد | Mapping فعلی در Firmware | Mapping پیشنهادی روی شماتیک |
|---|---:|---:|
| BACK | GPIO5 | GPIO36 |
| OK | GPIO4 | GPIO39 |
| Rail relay control | GPIO15 | GPIO4 |
| Pressure + | GPIO16 | GPIO16 |
| Pressure − | GPIO17 | GPIO17 |
| Encoder CLK / DT / SW | 18 / 19 / 23 | بدون تغییر |
| OLED SDA / SCL | 21 / 22 | بدون تغییر |
| Buzzer PWM | GPIO13 | بدون تغییر |

**علت:** GPIO5 و GPIO15 در ESP32 کلاسیک پایه‌های Strapping هستند. GPIO36 و GPIO39 فقط ورودی‌اند و Pull-up داخلی ندارند، بنابراین برای کلیدهای BACK/OK با Pull-up خارجی مناسب‌اند. GPIO4 خروجی قابل‌استفاده است و در فهرست Strapping pins نیست.

**مهم:** این جدول یک پیشنهاد سخت‌افزاری است، نه تغییر اعمال‌شده در برنامه. Firmware فعلی هنوز از GPIO5/GPIO4/GPIO15 برای BACK/OK/RELAY استفاده می‌کند. پیش از نصب برد نهایی باید تغییر پین‌ها در کد، تست Reset/Boot و تست تمام کلیدها انجام شود. اگر ماژول ESP32-WROVER یا ماژول دارای PSRAM باشد، دسترسی GPIO16/17 باید دوباره بررسی شود؛ این طرح بر پایه ESP32-WROOM است.

## بازر
- Firmware روی GPIO13 فرکانس‌های متغیر تولید می‌کند؛ بنابراین قطعه پیشنهادی یک Passive Piezo 5V است، نه Active buzzer با نوسان‌ساز داخلی.
- Q_BZ: ترانزیستور NPN پایه‌دار BC337-40 برای راه‌اندازی بازر از ریل 5V.
- R_BZ: مقاومت پایه 1kΩ بین GPIO13 و Base.
- R_BZ_PD: مقاومت 10kΩ از Base به GND برای خاموش‌ماندن هنگام Reset.
- Emitter به GND؛ Collector به منفی بازر؛ مثبت بازر به +5V_SYS.
- برای Piezo خالص دیود هرزگرد لازم نیست. اگر در خرید نهایی بازر مغناطیسی انتخاب شد، حفاظت القایی باید متناسب با آن اضافه شود.

## سیگنال‌های کنترلی به Sheetهای قدرت
این Sheet فقط مسیرهای منطقی را به درایورها می‌دهد؛ هیچ GPIO نباید مستقیم به سیم‌پیچ انژکتور، موتور پمپ یا بوبین رله وصل شود.
- GPIO25 → INJ1_CMD
- GPIO26 → INJ2_CMD
- GPIO27 → INJ3_CMD
- GPIO14 → INJ4_CMD
- GPIO32 → PUMP_PWM_CMD
- GPIO4 (mapping پیشنهادی) → RAIL_RELAY_CMD
- هر ورودی Gate Driver باید Pull-down سخت‌افزاری داشته باشد و در Reset/Boot، خروجی قدرت خاموش بماند؛ جزئیات در Sheet 05 و 07.

## BLE
- ارتباط BLE از رادیوی داخلی ESP32 انجام می‌شود.
- هیچ کانکتور یا ماژول RF جداگانه لازم نیست.
- keepout آنتن DevKit و فاصله از مدارهای سوئیچینگ/قدرت رعایت شود.

## BOM اولیه

| Ref | قطعه | مقدار/نوع | تعداد | وضعیت |
|---|---|---|---:|---|
| J_ESP32 | Female header sockets | مطابق تعداد/فاصله پایه‌های DevKit واقعی | 2 ردیف | اندازه‌گیری لازم |
| J_OLED | Header | 1×4, 2.54mm | 1 | کاندید |
| R1, R2 | I²C pull-ups | 4.7kΩ, 1/8W | 2 | لازم |
| J_ENC | Header | 1×5, 2.54mm | 1 | کاندید |
| J_BACK / J_OK | Button connectors | 1×2, 2.54mm | 2 | کاندید |
| J_PUP / J_PDN | Button connectors | 1×2, 2.54mm | 2 | کاندید |
| R3, R4 | External pull-ups for GPIO36/39 | 10kΩ, 1/8W | 2 | لازم |
| Q_BZ | NPN transistor | BC337-40, TO-92 | 1 | کاندید |
| R_BZ | Base resistor | 1kΩ | 1 | اولیه |
| R_BZ_PD | Base pull-down | 10kΩ | 1 | اولیه |
| J_BUZ | Piezo connector | 1×2, 2.54mm | 1 | کاندید |
| TP_3V3 | Test point | +3V3_MCU | 1 | لازم |
| TP_GND | Test point | GND_LOGIC | 1 | لازم |

## آزمون پذیرش
1. DevKit با 5V از JP1 و با USB به‌صورت جداگانه روشن شود؛ هیچ‌وقت هر دو منبع 5V هم‌زمان به هم متصل نشوند.
2. OLED با آدرس 0x3C شناسایی شود و خطوط I²C در سطح 3.3V باقی بمانند.
3. تمام ورودی‌ها در حالت آزاد و فشرده مقدار پایدار داشته باشند؛ خصوصاً GPIO36/39 با Pull-up خارجی.
4. در Reset/Boot، رله ریل و تمام Gate Driverها خاموش بمانند.
5. BLE در وضعیت عادی ارتباط برقرار کند؛ محل آنتن نباید زیر صفحه زمین یا کنار سلف قدرت قرار بگیرد.
6. خروجی بازر در چند فرکانس بدون بارگذاری بیش از حد GPIO13 کار کند.
7. پس از اعمال Pin Mapping جدید در Firmware، عملکرد کلیدها و رله در آزمون جداگانه تأیید شود.

## منابع فنی
- Espressif ESP32 Hardware Design Guidelines — Strapping pins: https://docs.espressif.com/projects/esp-hardware-design-guidelines/en/latest/esp32/schematic-checklist.html
- Espressif ESP-IDF GPIO summary — ورودی-only و پایه‌های مجاز: https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/peripherals/gpio.html

**ممنوعیت فعلی:** این Sheet پیش‌نویس است. footprint سوکت DevKit و Pin Mapping پیشنهادی تا زمان اندازه‌گیری برد واقعی و هماهنگ‌سازی Firmware نهایی نشده‌اند.
