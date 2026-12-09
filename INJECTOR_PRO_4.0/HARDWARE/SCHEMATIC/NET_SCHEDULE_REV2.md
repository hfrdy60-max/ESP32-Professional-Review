# جدول Net و ارتباط بین Sheetها — INJECTOR PRO Rev2

**وضعیت: PRE-CAD INTERFACE CONTROL / NOT FOR FABRICATION**

این جدول مرجع یکپارچه‌سازی است. اسم Netها باید دقیقاً یکسان در تمام Sheetها به‌کار روند؛ اتصال‌هایی که در این سند مشخص نشده‌اند نباید حدس زده شوند.

## 1) تغذیه قدرت

| Net | مبدأ | مقصد / اتصال | توضیح |
|---|---|---|---|
| VIN_12V_RAW | J1-1 | ورودی F1 | ورودی منبع خارجی |
| PGND | J1-2 | زمین حفاظت ورودی / TVS | برگشت قدرت |
| VIN_FUSED | خروجی F1 | D1 کاتد؛ Drain Q5–Q8 | پیش از حفاظت پلاریته |
| +12V_PROT | Source Q5–Q8 | K1-30؛ ورودی F4 مدار کنترل | باس محافظت‌شده پیش از E-STOP |
| +12V_CTRL_RAW | +12V_PROT | F4 → حلقه NC E-STOP/OFF/START/K3 | مدار فرمان رله‌ها |
| RUN_LATCH | کلید START یا K3-30/87 | بوبین K1-86 و K3-86 | خط نگهدارنده |
| GND_CTRL | بوبین K1/K3-85 | زمین مدار کنترل | بوبین رله‌ها |
| +12V_SYS_BUS | K1-87 | C_BUS؛ F2، F3، K2-87 و شاخه‌ها | پس از رله اصلی |
| +12V_INJ | +12V_SYS_BUS | K2-87 | ریل 12V انژکتورها هنگام آزمون |
| +12V_PUMP | +12V_SYS_BUS | F3؛ موتور پمپ و D7 کاتد | شاخه پمپ |
| +12V_LOGIC_IN | +12V_SYS_BUS | F2 → U2 VIN | شاخه منطق |
| +5V_SYS | U2 OUT | JP1، U4–U6 VDD و pull-ups | باس 5 ولت |
| +5V_DRV | +5V_SYS | U4/U5/U6 pin6؛ R16–R20 pull-ups | درایور گیت |
| +5V_DEVKIT | +5V_SYS از JP1 | U3/ESP32 5V/VIN | هنگام اتصال USB جامپر JP1 باز |
| +3V3_MCU | U3 3V3 OUT | OLED، R_MEAS، Pull-upها و منطق کم‌مصرف | نباید به بیرون 3.3V تزریق شود |
| GND_LOGIC | U3 GND | OLED، NPN emitters، ADC و UI | زمین منطق |
| GND_DRV | U4–U6 pin3 | برگشت تغذیه درایور | در نقطه کنترل‌شده به GND_STAR |
| PGND_POWER | Source Q1–Q4/Q9، D7/D8 و برگشت بار | ناحیه قدرت | نباید از زیر ADC عبور کند |
| GND_STAR | نقطه اتصال کنترل‌شده | PGND, GND_LOGIC, GND_DRV | محل فیزیکی پس از Layout تعیین شود |

## 2) ریل انژکتور و تست مقاومت

| Net | مبدأ | مقصد |
|---|---|---|
| INJ_COMMON_HI | K2-30 | پایه 1 کانکتورهای J9–J12 |
| RES_TEST_BUS | +3V3_MCU از R35 | K2-87a و R36 |
| RES_ADC | R36 خروجی | U3 GPIO34 |
| INJ1_LOW | Drain Q1 | پایه 2 J9 |
| INJ2_LOW | Drain Q2 | پایه 2 J10 |
| INJ3_LOW | Drain Q3 | پایه 2 J11 |
| INJ4_LOW | Drain Q4 | پایه 2 J12 |

- K2 خاموش: 30↔87a و منبع 3.3V محدودشده به INJ_COMMON_HI.
- K2 روشن: 30↔87 و منبع 12V انژکتورها به INJ_COMMON_HI.
- ADC فقط از سمت 87a، پیش از COM/30، به گره RES_TEST_BUS وصل شود؛ 12V نباید به GPIO34 برسد.
- در آزمون مقاومت، فقط یک MOSFET در هر زمان روشن شود و سه کانال دیگر خاموش بمانند.

## 3) سیگنال‌های ورودی Gate Driverها

| سیگنال MCU | GPIO | رابط NPN | TC4426 |
|---|---:|---|---|
| INJ1_CMD | 25 | Q10, Base via R6 | U4 pin2 |
| INJ2_CMD | 26 | Q11, Base via R7 | U4 pin4 |
| INJ3_CMD | 27 | Q12, Base via R8 | U5 pin2 |
| INJ4_CMD | 14 | Q13, Base via R9 | U5 pin4 |
| PUMP_PWM_CMD | 32 | Q14, Base via R10 | U6 pin2 |

هر ورودی Driver از طریق R16–R20 به +5V_DRV pull-up دارد. Emitter NPNها به GND_LOGIC وصل است و Base هر کدام با R11–R15 به GND_LOGIC pull-down می‌شود.

## 4) خروجی Gate Driver و بارها

| Driver | خروجی | مسیر | بار |
|---|---|---|---|
| U4 pin7 | INJ1_DRV_OUT | R21=22Ω | Q1 Gate |
| U4 pin5 | INJ2_DRV_OUT | R22=22Ω | Q2 Gate |
| U5 pin7 | INJ3_DRV_OUT | R23=22Ω | Q3 Gate |
| U5 pin5 | INJ4_DRV_OUT | R24=22Ω | Q4 Gate |
| U6 pin7 | PUMP_DRV_OUT | R25=22Ω | Q9 Gate |

R26–R29=10kΩ از Gate به Source ماسفت‌های Q1–Q4 و R30=10kΩ از Gate به Source Q9.

## 5) مسیر پمپ

- +12V_PUMP بعد از F3 به مثبت موتور پمپ و کاتد D7 وصل است.
- منفی موتور به PUMP_SW و Drain Q9 وصل است.
- آند D7 به PUMP_SW.
- D8: کاتد PUMP_SW، آند PGND_POWER.
- Source Q9 به PGND_POWER.
- PWM ورودی از U3 GPIO32 از مسیر Q14/U6 تأمین می‌شود.

## 6) سیگنال‌های پنل و اختیاری

| سیگنال | GPIO / اتصال | وضعیت |
|---|---|---|
| OLED SDA/SCL | GPIO21/GPIO22 | فعال |
| NEXT / PREVIOUS | GPIO18 / GPIO19 | فعال؛ چهار دکمه مستقل، انکودر حذف شده |
| SELECT / OK | GPIO4 | فعال |
| BACK / STOP | GPIO33 | Rev4؛ از GPIO5 منتقل شد |
| Pressure +/− | GPIO16 / GPIO17 | فعال |
| Buzzer PWM | GPIO13 → R31 → Q15 | فعال |
| Rail relay | GPIO23 → R33 → Q16 | Rev4؛ از GPIO15 منتقل شد |
| Resistance ADC | GPIO34 | ضروری؛ ورودی-only |
| NTC ADC | GPIO35 | Rev4 populated؛ برای CAL_STRICT لازم است |
| Supply ADC | GPIO36 / VP | Rev4؛ تقسیم 39k/10k و 100nF، ADC1_CH0 |


## 7) حلقه E-STOP/START

- +12V_CTRL_RAW → F4 → S_ESTOP (NC) → S_OFF (NC) → CTRL_FEED.
- S_START (NO) بین CTRL_FEED و RUN_LATCH.
- K3 contact 30 به CTRL_FEED و 87 به RUN_LATCH؛ 87a بدون اتصال.
- K3 coil 86 و K1 coil 86 به RUN_LATCH؛ هر دو پایه85 به GND_CTRL.
- فشردن E-STOP/OFF باید K3 و K1 را بیندازد؛ آزادکردن E-STOP خودکار Restart نکند.

## 8) کنترل اتصال زمین و نویز
- GND_STAR نقطه منطقی مشترک PGND_POWER، GND_LOGIC و GND_DRV است؛ مکان دقیق باید با Layout و مسیرهای جریان انتخاب شود.
- جریان پمپ و انژکتورها به هیچ وجه از مسیر GND_ADC/ESP32 عبور نکنند.
- مسیرهای Drain، TVS و موتور از آنتن BLE، I²C و ADC فاصله داشته باشند.
- نام‌گذاری Netهای بالا باید بدون تفاوت املایی بین Sheetها تکرار شود.

**ممنوعیت:** این جدول اتصال‌ها یک net schedule پیش از CAD است؛ به‌تنهایی جایگزین شماتیک الکتریکی، ERC/DRC یا آزمون سخت‌افزاری نیست.
