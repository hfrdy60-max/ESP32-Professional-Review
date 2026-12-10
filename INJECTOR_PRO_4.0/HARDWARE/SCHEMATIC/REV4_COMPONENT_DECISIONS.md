> **Pump update — 2026-12-10:** For the current PCB design, the pump branch is superseded by [PCB_REV4_10A/PUMP_STAGE_10A_STALL.md](../PCB_REV4_10A_10A/PUMP_STAGE_10A_STALL.md) (see corrected relative path in the hardware index). Treat the pump as a 12V brushed motor with a user-reported ~10A locked-rotor peak, not a 6A design-current load. The old 6A statements below are historical. The pump diode candidate is upgraded from MBR1045 to STPS20H100CT; F3 remains TBD by the measured current profile and fuse time-current curve. No plug-in current-sensor module is included and no electronic stall cutoff is claimed.

# INJECTOR PRO 4.1 — تصمیمات یکپارچه سخت‌افزار Rev4

**شاخه:** development  
**مرجع Firmware:** config.h در همان شاخه  
**وضعیت:** COMPONENT BASELINE SELECTED / PRE-CAD / NOT FOR FABRICATION / NOT APPROVED FOR LIVE LOAD

این سند مرجع جدید انتخاب قطعات و نگاشت Rev4 است. اسناد Rev1 تا Rev3 حفظ می‌شوند تا سابقه تغییرات پاک نشود؛ هر جا با این سند تعارض دارند، این Rev4 برای طراحی بعدی مرجع است.

## 1) مبنای طراحی و محدودیت

- ورودی نامی: منبع تنظیم‌شده 12V DC با ظرفیت 20A؛ این طراحی برای اتصال مستقیم به برق خودرو، دینام، سیستم 24V یا load-dump تأیید نشده است.
- پمپ: موتور DC ذغالی دو سیمه؛ شاخه برای 6A طراحی می‌شود. جریان دائم، استارت و گیرپاژ با اندازه‌گیری واقعی هنوز تأیید نشده‌اند.
- چهار خروجی مستقل Low-side برای انژکتورهای High-Z با مقاومت 9.0 تا 17.0Ω. انژکتور Low-Z یا خارج از این رنج نباید پالس دریافت کند.
- BLE از رادیوی داخلی ESP32؛ Wi-Fi برای کنترل دستگاه استفاده نمی‌شود.
- چهار دکمه مستقل؛ انکودر در نسخه فعال وجود ندارد.
- OLED: SSD1306، 128×64، I²C، 3.3V.
- فشار با گیج مکانیکی؛ کنترل پمپ حلقه‌باز است و سنسور فشار الکترونیکی نداریم.
- سنسور NTC و اندازه‌گیری ولتاژ در این baseline باقی می‌مانند، چون Firmware با CAL_STRICT=1 به سلامت این دو ورودی برای کالیبراسیون نیاز دارد و حفاظت دمای/افت ولتاژ را اجرا می‌کند. حذف آن‌ها بدون تغییر رفتار Firmware مجاز نیست.
- تست مقاومت انژکتور با مدار محدودشده 3.3V جزء اصلی قفل ایمنی است و حذف نمی‌شود.

## 2) نگاشت پایه قطعی Rev4

| سیگنال | GPIO | جهت | توضیح |
|---|---:|---|---|
| OLED SDA | 21 | I/O | I²C |
| OLED SCL | 22 | I/O | I²C |
| NEXT | 18 | Input | دکمه به GND، INPUT_PULLUP |
| PREVIOUS | 19 | Input | دکمه به GND، INPUT_PULLUP |
| SELECT / OK | 4 | Input | دکمه به GND، INPUT_PULLUP |
| BACK / STOP | 33 | Input | دکمه به GND، INPUT_PULLUP |
| Pump + | 16 | Input | دکمه به GND |
| Pump − | 17 | Input | دکمه به GND |
| Buzzer | 13 | Output | درایور BC337 |
| Injector rail relay | 23 | Output | درایور BC337؛ جایگزین GPIO15 |
| Injector 1 | 25 | RMT Output | TC4426/NPN → IRL540N |
| Injector 2 | 26 | RMT Output | TC4426/NPN → IRL540N |
| Injector 3 | 27 | RMT Output | TC4426/NPN → IRL540N |
| Injector 4 | 14 | RMT Output | TC4426/NPN → IRL540N |
| Pump PWM | 32 | Output | 20kHz |
| Resistance ADC | 34 | Input only | مدار اهم‌سنج |
| NTC ADC | 35 | Input only | NTC 10k B3950 |
| Supply ADC | 36 / VP | Input only | ADC1_CH0، تقسیم 100k/10k |

GPIO5 و GPIO15 از ورودی STOP و کنترل رله حذف شدند؛ هر دو از پایه‌های Strapping در ESP32 کلاسیک‌اند. GPIO36 فقط ورودی است و برای ADC ولتاژ استفاده می‌شود. GPIO33 ورودی دیجیتال با Pull-up داخلی است. GPIO23 خروجی رله است. منبع رسمی پین‌ها و Strapping:  
- https://docs.espressif.com/projects/arduino-esp32/en/latest/boards/ESP32-DevKitC-1.html
- https://www.espressif.com/sites/default/files/documentation/esp32-wroom-32_datasheet_en.pdf

## 3) BOM پایه منتخب

### ورودی 12V، حفاظت و توزیع

| Ref | قطعه منتخب | تعداد | نکته |
|---|---|---:|---|
| J1 | ترمینال قدرت قفل‌دار/پیچی، حداقل 30A DC | 1 | مدل نهایی بر اساس footprint و دسترسی بازار تأیید شود |
| F1 | MAXI blade fuse، 20A | 1 | فیوز اصلی؛ هماهنگی با سیم و منحنی زمانی لازم |
| D1 | Littelfuse 1.5KE20A، TVS یک‌طرفه | 1 | کاندید برای منبع تنظیم‌شده 12V با بیشینه عادی کمتر از 17.1V |
| Q5–Q8 | Infineon IRF4905PBF، P-MOSFET، TO-220 | 4 | موازی؛ RDS(on) حداکثر 20mΩ در VGS=-10V |
| R_RP1–R_RP4 | 47Ω، 0.25W | 4 | مقاومت مستقل Gate هر P-MOSFET |
| R_RP_PD | 10kΩ، 0.25W | 1 | بایاس مشترک Gate |
| DZ_RP | زنر 15V، 1W، محوری | 1 | محدودکننده VGS؛ جهت دقیق در شماتیک نهایی |
| C_IN | 470µF / 35V / 105°C | 1 | ظرفیت ریپل مطابق منبع تأیید شود |
| C_IN_HF | 100nF / 50V X7R | 1 | بای‌پس ورودی |

محاسبه آرایه IRF4905 با فرض تقسیم جریان ایده‌آل: Req≈5mΩ؛ در 20A افت≈0.10V و اتلاف مجموع≈2W (حدود 0.5W برای هر قطعه). این فقط تخمین اولیه در 25°C است؛ تقسیم جریان، افزایش RDS(on) با دما، افت اتصالات و حرارت واقعی باید با بار اندازه‌گیری شود. تب فلزی همه Q5–Q8 به VIN_FUSED متصل است؛ هیت‌سینک از بدنه فلزی/زمین عایق شود.

### تغذیه منطق و Gate Driver

| Ref | قطعه منتخب | تعداد | نکته |
|---|---|---:|---|
| U2 | Texas Instruments LM2596T-5.0/NOPB، TO-220-5 | 1 | خروجی ثابت 5V، ریتینگ نامی 3A؛ هیت‌سینک طبق آزمون |
| D2 | 1N5825 Schottky، 5A/40V | 1 | Catch diode مبدل |
| L1 | سلف 33µH، Isat حداقل 4A، DCR پایین | 1 | MPN بر اساس موجودی/footprint واقعی تثبیت شود |
| C_U2_IN | 680µF / 35V Low-ESR | 1 | نزدیک U2 |
| C_U2_OUT | 330µF / 10V Low-ESR | 1 | نزدیک U2 |
| C_U2_HF | 100nF / 50V X7R | 2 | ورودی و خروجی |
| F2 | فیوز شاخه منطق 1A | 1 | مقدار نهایی با اندازه‌گیری جریان 5V |
| U4–U6 | Microchip TC4426EPA، PDIP-8، دوکاناله معکوس‌کننده | 3 | U4/U5 برای چهار انژکتور؛ U6 برای پمپ |
| Q_IF1–Q_IF5 | BC547B، TO-92 | 5 | رابط کلکتورباز برای جلوگیری از تزریق 3.3V به Driver خاموش |
| R_B1–R_B5 | 4.7kΩ، 0.25W | 5 | مقاومت Base از GPIO |
| R_BE1–R_BE5 | 100kΩ، 0.25W | 5 | Base-Emitter pull-down |
| R_PU1–R_PU5 | 10kΩ، 0.25W | 5 | Pull-up ورودی TC4426 به +5V_DRV |
| C_U4–C_U6 | 100nF + 4.7µF برای هر IC | 3 مجموعه | بای‌پس نزدیک پایه‌های 6 و 3 |

TC4426 ورودی معکوس‌کننده با VDD=4.5–18V و جریان پیک سورس/سینک 1.5A است. شرط منطقی HIGH حداقل 2.4V و LOW حداکثر 0.8V است. چون GPIO=3.3V نباید به ورودی Driver بی‌تغذیه وصل شود، هر فرمان از BC547B کلکتورباز عبور می‌کند و pull-up ورودی Driver فقط از +5V_DRV تغذیه می‌شود. منطق نهایی پس از دو مرحله معکوس‌سازی غیرمعکوس باقی می‌ماند.

### چهار درایور انژکتور

| Ref | قطعه منتخب | تعداد | نکته |
|---|---|---:|---|
| Q1–Q4 | Infineon IRL540N، N-MOSFET، 100V، TO-220 | 4 | RDS(on) حداکثر 63mΩ در VGS=4.5V |
| R_G1–R_G4 | 22Ω، 0.25W | 4 | Gate series |
| R_GS1–R_GS4 | 10kΩ، 0.25W | 4 | Gate-to-Source pull-down |
| D3–D6 | Littelfuse 1.5KE33A، TVS یک‌طرفه | 4 | کلمپ مستقل Drain هر کانال؛ مقدار اولیه و مشروط به شکل موج |
| J_INJ1–J_INJ4 | کانکتور دوپین قفل‌دار، حداقل 3A DC | 4 | Pin1 مشترک +12V_INJ، Pin2 درین کانال |

هر Gate از TC4426 خروجی +5V_DRV با مقاومت 22Ω راه‌اندازی می‌شود. Source به PGND_POWER، Drain به خروجی منفی انژکتور. TVS هر کانال از Drain به PGND، کاتد به Drain و آند به PGND. IRL540N در 4.5V مشخصه RDS(on)≤63mΩ دارد؛ در بیشینه نظری 14.4V/9Ω، جریان هر سیم‌پیچ تقریباً 1.6A و تلفات هدایتی اسمی MOSFET در 25°C حدود 0.16W است. تلفات گرم، SOA و شکل موج خاموشی باید اندازه‌گیری شوند.

**هشدار مهم پیش‌تخلیه:** بازماندن هم‌زمان چهار انژکتور 9Ω در 14.4V می‌تواند حدود 6.4A جریان و حدود 23W توان در هر سیم‌پیچ ایجاد کند؛ انرژی تقریبی هر سیم‌پیچ در 2s حدود 46J است. این توالی قبل از تأیید حرارتی انژکتور واقعی، مسیر PCB، رله و فیوز مجاز به آزمون با سوخت نیست.

### درایور پمپ 12V / 6A طراحی

| Ref | قطعه منتخب | تعداد | نکته |
|---|---|---:|---|
| Q9 | Infineon IRLZ44N، N-MOSFET، 55V، TO-220 | 1 | RDS(on) حداکثر 35mΩ در VGS=4.5V |
| D7 | Littelfuse MBR1045، Schottky، 10A/45V، TO-220AC | 1 | Freewheel؛ کاتد به +12V_PUMP، آند به PUMP_SW |
| D8 | Littelfuse 1.5KE27A، TVS یک‌طرفه | 1 | حفاظت ثانویه Drain-to-PGND |
| R_G5 | 22Ω، 0.25W | 1 | Gate series |
| R_GS5 | 10kΩ، 0.25W | 1 | Gate-to-Source pull-down |
| C_PUMP | 470µF / 25V / Low-ESR | 1 | کنار مرحله قدرت |
| C_PUMP_HF | 100nF / 50V X7R | 1 | کنار MOSFET/کانکتور |
| F3 | فیوز شاخه پمپ 10A | 1 | انتخاب اولیه؛ تا اندازه‌گیری استارت/گیرپاژ نهایی نیست |
| J_PUMP | کانکتور دوپین حداقل 10A DC | 1 | سیم متناسب با جریان واقعی |

D7 مسیر Freewheel اصلی موتور است و D8 فقط کلمپ ثانویه؛ TVS جای دیود هرزگرد را نمی‌گیرد. IRLZ44N در 6A و RDS(on)=35mΩ تلفات هدایتی نظری حدود 1.26W در 25°C دارد. D7 نیز ممکن است چند وات تلفات داشته باشد و نیازمند سطح مس/هیت‌سینک باشد. تب MOSFET به Drain/PUMP_SW و تب دیود به کاتد/+12V_PUMP متصل است؛ بدون عایق الکتریکی، هیت‌سینک مشترک ممنوع است.

### رله‌ها و توقف اضطراری

| Ref | قطعه منتخب | تعداد | وظیفه |
|---|---|---:|---|
| K1 | Omron G8JN-1A7T-R 12DC | 1 | رله اصلی NO، باس کل دستگاه |
| K2 | Omron G8JN-1C7T-R 12DC | 1 | رله SPDT تغییر مسیر 3.3V اهم‌سنج / 12V ریل |
| K3 | Omron G8JN-1A7T-R 12DC | 1 | رله خودنگهدار START/E-STOP |
| Q16 | BC337-40، TO-92 | 1 | درایور بوبین K2 |
| R_RLY_B | 220Ω، 0.25W | 1 | مقاومت Base برای Q16 |
| R_RLY_PD | 10kΩ، 0.25W | 1 | Base pull-down |
| F4 | فیوز کنترل 1A | 1 | شاخه K1/K3/K2 و شستی‌ها |
| S_ESTOP | قارچی قفل‌شونده، کنتاکت NC | 1 | قطع سخت‌افزاری مستقل از ESP32 |
| S_OFF | شستی NC | 1 | خاموشی عادی |
| S_START | شستی NO | 1 | روشن‌کردن مجدد بعد از آزادسازی E-STOP |

در دیتاشیت Omron G8JN، نسخه 12V با suppression resistor داخلی موجود است؛ جریان بوبین حدود 176mA و ریتینگ بار مقاومتی SPDT تا 35A برای NO و 20A برای NC گزارش شده است. بنابراین دیود 1N4007 موازی بوبین برای نسخه‌های -R نصب نمی‌شود. اعداد 35A/20A بار مقاومتی‌اند و جایگزین آزمون کلیدزنی بار موتور/جریان هجومی نیستند.

- K1 پایه 30 از +12V_PROT و پایه 87 به +12V_SYS_BUS؛ 87a استفاده نشود.
- K2 پایه 30 به INJ_COMMON_HI، پایه 87 به +12V_INJ، پایه 87a به RES_TEST_BUS؛ کنترلر فقط هنگام عملیات سوخت K2 را تحریک می‌کند. اتصال 3.3V و 12V باید با کنتاکت انتقالی تأییدشده و بدون هم‌پوشانی انجام شود.
- K3 برای نگهداری RUN_LATCH مدار START/E-STOP استفاده می‌شود.
- آزادکردن کلید قارچی نباید K1 را دوباره وصل کند؛ START مجدد لازم است.
- کنتاکت‌های K1/K3/K2 و زمان افت ریل باید با نمونه واقعی اندازه‌گیری شود. رله، استاندارد ایمنی عملکردی PL/SIL ایجاد نمی‌کند و کلید جداساز فیزیکی ورودی برای سرویس لازم است.

### حسگرها، اهم‌سنج و پنل

| Ref | قطعه | تعداد | وظیفه |
|---|---|---:|---|
| NTC1 | NTC 10kΩ, B=3950, probe insulated/waterproof | 1 | دمای مایع |
| R_NTC | 10kΩ, 1%, 0.25W | 1 | مقاومت ثابت NTC |
| C_NTC | 100nF X7R | 1 | فیلتر GPIO35 |
| R_VTOP | 100kΩ, 1%, 0.25W | 1 | بالایی تقسیم ولتاژ |
| R_VBOT | 10kΩ, 1%, 0.25W | 1 | پایینی تقسیم ولتاژ |
| R_VSER | 1kΩ, 1%, 0.25W | 1 | سری ADC36 |
| DZ_V | BZX55C3V3، 3.3V/0.5W | 1 | کلمپ تکمیلی ADC36 به GND |
| C_V | 100nF X7R | 1 | فیلتر ADC36 |
| R_MEAS | 100Ω, 1%, 0.5W | 1 | جریان‌محدودشده تست مقاومت |
| R_ADC | 1kΩ, 1% | 1 | سری GPIO34 |
| C_ADC | 100nF X7R | 1 | فیلتر GPIO34 |
| OLED1 | SSD1306 128×64, 3.3V I²C | 1 | نمایشگر |
| Q15 | BC337-40 | 1 | درایور Passive Piezo |
| R_BZ | 1kΩ | 1 | Base buzzer |
| R_BZ_PD | 10kΩ | 1 | Base pull-down |
| BTN1–BTN4 | شستی لحظه‌ای NO | 4 | NEXT/PREV/SELECT/STOP |
| F5 | فیوز شاخه انژکتور 10A | 1 | مقدار اولیه بر اساس پیش‌تخلیه؛ آزمون حرارتی لازم |

تقسیم ولتاژ منبع اکنون 100kΩ/10kΩ با ضریب 11.0 است. ولتاژ نمونه ADC نظری: 12V→1.091V، 14.4V→1.309V، 16V→1.455V و 27.7V→2.518V. مقاومت سری، خازن و زنر 3.3V حفاظت تکمیلی‌اند؛ ورودی 12V باید از TVS اصلی عبور کند. پس از ساخت با مولتی‌متر کالیبره شود.

مدار تست مقاومت: 3.3V → 100Ω → رله K2 87a/30 → سیم‌پیچ انژکتور منتخب → MOSFET همان کانال → GND؛ GPIO34 از گره سنجش از طریق 1kΩ تغذیه می‌شود. هر کانال 100ms سنجیده می‌شود؛ فقط محدوده 9.0–17.0Ω مجاز به تحریک است.

## 4) الزامات PCB و سیم‌کشی

- PCB دو لایه FR-4، ضخامت 1.6mm، مس خارجی 2oz (70µm) به‌عنوان baseline.
- مسیر اصلی ورودی 20A: ترجیحاً busbar یا wire-link مسی؛ اگر مسیر روی PCB لازم شد، pour معادل حداقل 12mm روی هر دو لایه با stitching via فراوان و بدون گلوگاه. عرض نهایی باید با محاسبه IPC-2221، طول مسیر، دمای محیط و افزایش دمای مجاز کنترل شود.
- مسیر پمپ 6A: حداقل 4mm روی لایه خارجی 2oz؛ ترجیحاً pour و مسیر برگشت موازی کنترل‌شده.
- شاخه مشترک انژکتورها تا 6.4A: حداقل 4mm روی 2oz؛ هر برگشت کانال 1.5–2mm.
- مسیرهای منطق 1A: حداقل 0.8mm؛ سیگنال‌ها 0.25–0.3mm.
- سطح مس، viaها و عرض به تنهایی ریتینگ جریان را تضمین نمی‌کنند؛ ترمینال، فیوز، کابل، گرما و افت ولتاژ تعیین‌کننده‌اند.
- سیم ورودی حداقل AWG12 / حدود 4mm²؛ سیم پمپ حداقل AWG14 / حدود 2.5mm²؛ انژکتور هر کانال AWG18 / حدود 0.75mm². سطح مقطع نهایی با طول کابل، دما و روش نصب بازبینی شود.
- ورودی اصلی و پمپ با ترمینال حداقل 30A و 10A DC پیوسته؛ هر انژکتور حداقل 3A؛ هدر 2.54mm فقط برای سیگنال.
- برگشت جریان پمپ/انژکتورها نباید از زیر ESP32، ADC، OLED یا آنتن عبور کند. GND_LOGIC، GND_DRV و PGND_POWER در یک نقطه کنترل‌شده ادغام شوند.
- MOSFETها را نزدیک کانکتور بار و TVS هر کانال را نزدیک Drain/کانکتور بگذار؛ حلقه‌های جریان القایی کوچک باشند.
- تب TO-220 هر IRL540N به Drain همان کانال متصل است؛ برای هیت‌سینک مشترک به عایق الکتریکی جداگانه نیاز دارد. تب IRLZ44N به PUMP_SW است. تب‌های آرایه IRF4905 همه VIN_FUSED هستند و از شاسی عایق می‌شوند.
- DevKit V1 ممکن است 30 یا 38 پین باشد؛ footprint مادگی و اندازه برد تا اندازه‌گیری نمونه واقعی کاربر قطعی نمی‌شود. Keepout آنتن DevKit رعایت شود.

### برآورد اولیه عرض مسیر با IPC-2221

برآورد تقریبی برای مس خارجی 2oz با افزایش دمای 10°C، پیش از ضرایب Layout/اتصالات:
- 6A: حدود 1.75mm؛ baseline انتخاب‌شده 4mm.
- 10A: حدود 3.54mm؛ baseline انتخاب‌شده 6mm.
- 20A: حدود 9.21mm؛ baseline انتخاب‌شده 12mm یا busbar.
این اعداد معیار اولیه‌اند، نه تأیید جریان PCB نهایی؛ محاسبه باید با ابعاد و طول واقعی در CAD/ابزار معتبر دوباره اجرا شود.

## 5) مواردی که هنوز مجاز به «تأیید نهایی» نیستند

1. مدل و مشخصات واقعی منبع 12V/20A و بیشینه ولتاژ آن.
2. جریان استارت، دائم و گیرپاژ پمپ؛ به‌خصوص صحت فیوز اولیه F3=10A.
3. جریان واقعی سیم‌پیچ و انرژی/اندوکتانس انژکتور؛ کلمپ 1.5KE33A هنوز provisional است.
4. دمای Q5–Q8، Q1–Q4، Q9، D7 و کانکتورها زیر بار؛ عایق هیت‌سینک.
5. اندازه‌گیری زمان release رله‌ها و قطع باس در E-STOP؛ ریتینگ بار DC واقعی.
6. کالیبراسیون ADC36 و GPIO34 با مولتی‌متر و مقاومت‌های مرجع.
7. عملکرد NTC و حفاظت دمای مایع در محل نصب واقعی.
8. آزمون USB-only، Reset/Boot، GPIOهای جدید، RMT و BLE.
9. footprint دقیق DevKit، OLED، رله‌ها و کانکتورها.
10. پروژه Native KiCad، ERC/DRC و بررسی حرارتی/فاصله‌ها.

**نتیجه:** این Rev4 انتخاب قطعات و الزامات طراحی را یکپارچه می‌کند؛ هنوز شماتیک CAD قابل ویرایش، ERC/DRC، PCB layout و مجوز ساخت نیست. Gerber/Drill و اتصال پمپ/انژکتور واقعی تا عبور از آزمون‌ها ممنوع است.

## 6) منابع رسمی/فنی

- Microchip TC4426/TC4427/TC4428: https://ww1.microchip.com/downloads/en/DeviceDoc/20001422G.pdf
- Infineon IRL540N: https://www.infineon.com/part/IRL540N
- Infineon IRLZ44N: https://www.infineon.com/part/IRLZ44N
- Infineon IRF4905: https://www.infineon.com/part/IRF4905
- Texas Instruments LM2596: https://www.ti.com/product/LM2596
- Littelfuse MBR1045: https://www.littelfuse.com/assetdocs/littelfuse_power_semiconductor_schottky_diode_mbr1045_datasheet.pdf?assetguid=161372d2-6740-425c-9996-267cb4ce6a3a
- Littelfuse TVS 1.5KE: https://www.littelfuse.com/~/media/Electronics/Datasheets/TVS_Diodes/Littelfuse_TVS_Diode_1_5KE_Datasheet.pdf.pdf
- Omron G8JN: https://omronfs.omron.com/en_US/ecb/products/pdf/en-g8jn.pdf
- Espressif ESP32-WROOM-32 datasheet: https://www.espressif.com/sites/default/files/documentation/esp32-wroom-32_datasheet_en.pdf
