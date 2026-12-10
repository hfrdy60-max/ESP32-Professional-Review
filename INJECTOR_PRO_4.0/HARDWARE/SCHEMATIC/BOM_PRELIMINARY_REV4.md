> **Pump BOM override — 2026-12-10:** Use the current [PCB_REV4_10A pump-stage update](../PCB_REV4_10A/PUMP_STAGE_10A_STALL.md). Q9 remains IRLZ44NPBF as a candidate subject to SOA/thermal validation. Replace pump freewheel diode D7 MBR1045 with STMicroelectronics STPS20H100CT (dual 10A legs, 100V, TO-220AB; both anodes tied to PUMP_SW, common cathode to +12V_PUMP). Update C15 from 470µF/25V to 470µF/35V. J8 should be rated at least 15A DC, with 20A class preferred. Pump current is ~10A peak only during stall; F3 is not automatically 10A and remains TBD from measured startup/normal/stall profile and fuse time-current data. No current-sensor module is included.

# BOM یکپارچه INJECTOR PRO — Rev4

**شاخه:** development  
**وضعیت:** SELECTED DESIGN BASELINE / PRE-CAD / NOT FOR PURCHASE OF POWER PARTS UNTIL VALIDATION

شماره‌قطعه‌های نیمه‌هادی و رله‌ها در این فهرست مشخص شده‌اند. مقاومت‌ها و خازن‌ها با مقدار، تلرانس و توان تعیین می‌شوند و برند آن‌ها تا زمان خرید لازم نیست. قطعات قدرت و رله‌ها فقط از فروشنده معتبر و با دیتاشیت/مارکینگ قابل ردیابی تهیه شوند.

## 1) کنترل و منطق

| Ref | قطعه / MPN | مقدار یا مشخصه | تعداد | وضعیت |
|---|---|---|---:|---|
| U2 | TI LM2596T-5.0/NOPB | Buck ثابت 5V، 3A، TO-220-5 | 1 | انتخاب اصلی |
| D2 | 1N5825 | Schottky 5A/40V | 1 | انتخاب اصلی |
| L1 | Power inductor | 33µH، Isat≥4A، DCR پایین، THT preferred | 1 | مشخصه انتخاب شده؛ MPN با موجودی خرید |
| C3 | Electrolytic | 680µF/35V، 105°C، Low-ESR | 1 | انتخاب مشخصه |
| C4 | Ceramic | 100nF/50V X7R | 1 | انتخاب مشخصه |
| C5 | Electrolytic | 330µF/10V، 105°C، Low-ESR | 1 | انتخاب مشخصه |
| C6 | Ceramic | 100nF/10V X7R | 1 | انتخاب مشخصه |
| F2 | Blade fuse | 1A شاخه منطق | 1 | اولیه؛ اندازه‌گیری جریان 5V لازم |
| U3 | ESP32 DevKit V1 / ESP32-WROOM-32 | قابل تعویض، 30 یا 38 پین مطابق برد واقعی | 1 | footprint پس از اندازه‌گیری |
| J3 | Female headers | 2 ردیف، pitch 2.54mm | 2 ردیف | footprint پس از اندازه‌گیری |
| OLED1 | SSD1306 128×64 I²C | تغذیه و منطق 3.3V، آدرس 0x3C | 1 | مدل ماژول باید تأیید شود |
| R37–R38 | I²C pull-ups | 4.7kΩ، 1%، 0.25W | 2 | DNP اگر OLED pull-up داخلی دارد |
| C7 | Electrolytic | 100µF/10V | 1 | نزدیک DevKit |
| C8 | Ceramic | 100nF/10V X7R | 1 | نزدیک DevKit |
| JP1 | Power isolation jumper | 2-pin، جداسازی 5V USB از +5V_SYS | 1 | ضروری |

## 2) Gate Driver و رابط فرمان

| Ref | قطعه / MPN | مقدار یا مشخصه | تعداد | وضعیت |
|---|---|---|---:|---|
| U4–U6 | Microchip TC4426EPA | Dual inverting MOSFET driver، PDIP-8، 1.5A peak | 3 | انتخاب اصلی |
| Q10–Q14 | BC547B | NPN signal transistor، TO-92 | 5 | انتخاب اصلی |
| R6–R10 | Base series | 4.7kΩ، 1%، 0.25W | 5 | انتخاب اصلی |
| R11–R15 | Base-Emitter pull-down | 100kΩ، 1%، 0.25W | 5 | انتخاب اصلی |
| R16–R20 | TC4426 input pull-up | 10kΩ، 1%، 0.25W به +5V_DRV | 5 | انتخاب اصلی |
| C9/C10 | U4 bypass | 100nF X7R + 4.7µF | 1 مجموعه | الزامی |
| C11/C12 | U5 bypass | 100nF X7R + 4.7µF | 1 مجموعه | الزامی |
| C13/C14 | U6 bypass | 100nF X7R + 4.7µF | 1 مجموعه | الزامی |

## 3) قدرت انژکتورها

| Ref | قطعه / MPN | مقدار یا مشخصه | تعداد | وضعیت |
|---|---|---|---:|---|
| Q1–Q4 | Infineon IRL540NPBF | N-MOSFET، 100V، TO-220، RDS(on)≤63mΩ @4.5V | 4 | انتخاب اصلی مشروط به آزمون |
| R21–R24 | Gate series | 22Ω، 1%، 0.25W | 4 | انتخاب اصلی |
| R26–R29 | Gate-Source pull-down | 10kΩ، 1%، 0.25W | 4 | انتخاب اصلی |
| D3–D6 | Littelfuse 1.5KE33A | TVS یک‌طرفه، 1500W peak family | 4 | مقدار اولیه؛ شکل موج/انرژی کویل لازم |
| J9–J12 | Injector connectors | 2-pin keyed، ≥3A DC per channel | 4 | مدل بر اساس فضای پنل/سیم |
| F5 | Automotive blade fuse | 10A شاخه مشترک انژکتورها | 1 | اولیه؛ آزمون پیش‌تخلیه و زمان-جریان لازم |

## 4) قدرت پمپ

| Ref | قطعه / MPN | مقدار یا مشخصه | تعداد | وضعیت |
|---|---|---|---:|---|
| Q9 | Infineon IRLZ44NPBF | N-MOSFET، 55V، TO-220، RDS(on)≤35mΩ @4.5V | 1 | انتخاب اصلی مشروط به آزمون |
| D7 | Littelfuse MBR1045 | Schottky 10A/45V، TO-220AC | 1 | انتخاب اصلی؛ دمای دیود باید سنجیده شود |
| D8 | Littelfuse 1.5KE27A | TVS یک‌طرفه، Drain-to-PGND | 1 | کلمپ ثانویه؛ شکل موج لازم |
| R25 | Gate series | 22Ω، 1%، 0.25W | 1 | انتخاب اصلی |
| R30 | Gate-Source pull-down | 10kΩ، 1%، 0.25W | 1 | انتخاب اصلی |
| C15 | Pump bulk | 470µF/25V، 105°C، Low-ESR | 1 | انتخاب مشخصه |
| C16 | Pump HF bypass | 100nF/50V X7R | 1 | انتخاب مشخصه |
| F3 | Automotive blade fuse | 10A شاخه پمپ | 1 | اولیه؛ استارت/گیرپاژ اندازه‌گیری شود |
| J8 | Pump connector | 2-pin keyed/screw، ≥10A DC | 1 | مدل بر اساس مکانیک |
| H_SINK_Q9 | Heatsink | TO-220 مناسب Q9 با عایق الکتریکی | 1 | براساس تست دما |
| H_SINK_D7 | Heatsink | مناسب D7؛ از تب Q9 عایق | 1 | براساس تست دما |

## 5) حفاظت ورودی و رله‌ها

| Ref | قطعه / MPN | مقدار یا مشخصه | تعداد | وضعیت |
|---|---|---|---:|---|
| F1 | MAXI blade fuse | 20A main input | 1 | انتخاب اولیه؛ تطبیق سیم/منبع لازم |
| D1 | Littelfuse 1.5KE20A | TVS یک‌طرفه ورودی، VRWM=17.1V | 1 | فقط منبع تنظیم‌شده با Vmax عادی زیر 17.1V |
| Q5–Q8 | Infineon IRF4905PBF | P-MOSFET، 55V، TO-220، RDS(on)≤20mΩ @VGS=-10V | 4 | آرایه موازی؛ تست حرارتی/جریان اشتراک |
| R1–R4 | P-MOSFET gate resistor | 47Ω، 1%، 0.25W | 4 | انتخاب اصلی |
| R5 | P-MOSFET gate pull-down | 10kΩ، 1%، 0.25W | 1 | انتخاب اصلی |
| DZ_RP | Zener | 15V/1W، کاتد به +12V_PROT، آند به G_RP | 1 | انتخاب اولیه |
| C1 | Input bulk | 470µF/35V، 105°C | 1 | انتخاب مشخصه |
| C2 | Input HF bypass | 100nF/50V X7R | 1 | انتخاب مشخصه |
| K1 | Omron G8JN-1A7T-R 12DC | 12V, SPST-NO، built-in resistor suppressor | 1 | انتخاب اصلی؛ بار موتور باید آزموده شود |
| K2 | Omron G8JN-1C7T-R 12DC | 12V, SPDT, NO/NC, built-in resistor suppressor | 1 | انتخاب اصلی |
| K3 | Omron G8JN-1A7T-R 12DC | 12V, SPST-NO، self-hold | 1 | انتخاب اصلی |
| Q16 | BC337-40 | NPN relay coil driver، TO-92 | 1 | انتخاب اصلی |
| R33 | Relay driver base resistor | 220Ω، 1%، 0.25W | 1 | اصلاح‌شده از 470Ω |
| R34 | Relay base pull-down | 10kΩ، 1%، 0.25W | 1 | انتخاب اصلی |
| F4 | Blade fuse | 1A control relay circuit | 1 | اولیه؛ coil-current check |
| S_ESTOP | Mushroom emergency switch | Latching, NC contact | 1 | انتخاب مکانیکی/ریتینگ DC لازم |
| S_OFF | Momentary switch | NC | 1 | انتخاب مکانیکی |
| S_START | Momentary switch | NO | 1 | انتخاب مکانیکی |

سه مدل G8JN دارای suppression resistor داخلی -R هستند؛ برای بوبین آن‌ها دیود 1N4007 خارجی به‌طور پیش‌فرض نصب نمی‌شود. زمان رهاشدن کنتاکت K1 و K2 با نمونه واقعی سنجیده شود.

## 6) اندازه‌گیری و رابط پنل

| Ref | قطعه / MPN | مقدار یا مشخصه | تعداد | وضعیت |
|---|---|---|---:|---|
| NTC1 | NTC probe | 10kΩ, B=3950, insulated/waterproof probe | 1 | انتخاب مشخصه؛ عمق/جای نصب تعیین شود |
| R44 | NTC fixed resistor | 10kΩ، 1%، 0.25W | 1 | انتخاب اصلی |
| C18 | NTC filter | 100nF X7R | 1 | انتخاب اصلی |
| R41 | Voltage divider upper | 100kΩ، 1%، 0.25W | 1 | ضریب کل 11.0 |
| R42 | Voltage divider lower | 10kΩ، 1%، 0.25W | 1 | ضریب کل 11.0 |
| R43 | ADC series | 1kΩ، 1%، 0.25W | 1 | حفاظت تکمیلی |
| DZ_V | BZX55C3V3 | Zener 3.3V/0.5W | 1 | clamp تکمیلی GPIO36 |
| C19 | Supply ADC filter | 100nF X7R | 1 | نزدیک GPIO36 |
| R35 | Resistance test resistor | 100Ω، 1%، 0.5W | 1 | منبع تست 3.3V |
| R36 | Resistance ADC series | 1kΩ، 1%، 0.25W | 1 | انتخاب اصلی |
| C17 | Resistance ADC filter | 100nF X7R | 1 | نزدیک GPIO34 |
| Q15 | BC337-40 | NPN passive piezo driver, TO-92 | 1 | انتخاب اصلی |
| R31 | Buzzer base resistor | 1kΩ، 1%، 0.25W | 1 | انتخاب اصلی |
| R32 | Buzzer base pull-down | 10kΩ، 1%، 0.25W | 1 | انتخاب اصلی |
| J4 | OLED connector | 1×4, 2.54mm | 1 | انتخاب مشخصه |
| J6 | Button connectors | 1×2, 2.54mm each | 4 | چهار دکمه |
| J7 | Passive piezo connector | 1×2, 2.54mm | 1 | انتخاب مشخصه |
| F4/F5 | Control/Injector fuses | 1A / 10A | 1 each | در بخش‌های قبل ثبت شده |

## 7) کابل، ترمینال و PCB

| مورد | baseline Rev4 | توضیح |
|---|---|---|
| PCB | دو لایه FR-4، 1.6mm، مس 2oz | ابعاد نهایی بعد از پنل/DevKit |
| ورودی اصلی | ترمینال ≥30A؛ AWG12 / 4mm² | سیم و کانکتور مطابق نصب |
| پمپ | ترمینال ≥10A؛ AWG14 / 2.5mm² | جریان استارت باید اندازه‌گیری شود |
| هر انژکتور | کانکتور ≥3A؛ AWG18 / 0.75mm² | سیم مجزا |
| منطق | ترمینال/هدر ≤1A؛ AWG22 / 0.34mm² | فقط سیگنال |
| مسیر اصلی 20A | 12mm معادل 2oz یا busbar/wire link | هیچ neck-down باریک |
| مسیر پمپ 6A | 4mm روی 2oz | top/bottom pour و stitching |
| شاخه انژکتورها | 4mm مشترک؛ 1.5–2mm هر کانال | حلقه‌های کوتاه |
| سیگنال | 0.25–0.3mm | دور از لبه سوئیچینگ |

## 8) موارد خرید ممنوع تا رفع شرط‌ها

- MOSFETهای قدرت/TVSها/رله‌ها را به‌صورت عمده پیش از تست نمونه اولیه خریداری نکن.
- مدل DevKit و footprint دو ردیف سوکت را قبل از اندازه‌گیری برد واقعی تثبیت نکن.
- F3=10A و F5=10A مقدارهای اولیه‌اند؛ بدون اندازه‌گیری جریان واقعی و هماهنگی سیم/کانکتور، مقدار نهایی نیستند.
- F1=20A باید با کابل ورودی، منبع و ظرفیت قطع فیوز هماهنگ شود.
- ریتینگ بار مقاومتی رله جایگزین ریتینگ موتور DC نیست.
- انتخاب 1.5KE33A/1.5KE27A تا اندازه‌گیری شکل موج و انرژی القایی تأیید نهایی نیست.
