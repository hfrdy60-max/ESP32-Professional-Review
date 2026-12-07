# SHEET 05R — چهار درایور انژکتور با ورودی ایزوله NPN / TC4426

**وضعیت: DRAFT REV1 — جایگزین بخش ورودی TC4427 در Sheet 05 قبلی؛ NOT FOR FABRICATION**

## هدف
چهار کانال مستقل Low-side برای انژکتورهای High-Z با مقاومت مجاز 9 تا 17Ω. جریان انژکتور از MOSFET قدرت عبور می‌کند. ESP32 فقط فرمان منطقی می‌دهد و مستقیماً به ورودی Gate Driver متصل نمی‌شود.

## اصلاح حیاتی ورودی
ورودی TC4427/TC4426 حداکثر تا VDD+0.3V مجاز است. اگر +5V_DRV خاموش باشد، وصل‌کردن مستقیم GPIO=3.3V به ورودی آی‌سی با این حد مطابقت ندارد. مقاومت سری به‌تنهایی این مشکل را حل نمی‌کند.

راهکار این نسخه:
- U4/U5 = دو عدد TC4426EPA دوکاناله معکوس‌کننده، DIP-8.
- Q_IF1…Q_IF4 = چهار عدد NPN سیگنال BC547B.
- R_B=4.7kΩ از GPIO به Base هر NPN.
- R_BE=100kΩ بین Base و Emitter/GND.
- Collector هر NPN به ورودی TC4426 متصل می‌شود.
- R_PU=10kΩ از ورودی TC4426 به +5V_DRV.
- خروجی TC4426 از طریق R_G=22Ω به Gate همان MOSFET.
- R_GS=10kΩ بین Gate و Source ماسفت برای خاموشی سخت‌افزاری در قطع Driver.

## منطق عملکرد
- GPIO LOW یا شناور → NPN خاموش → Pull-up ورودی TC4426 را HIGH می‌کند → خروجی معکوس‌کننده LOW → ماسفت خاموش.
- GPIO HIGH → NPN روشن → ورودی TC4426 را به GND می‌کشد → خروجی معکوس‌کننده HIGH → ماسفت روشن.
- +5V_DRV=0V → منبع Pull-up نیز 0V است؛ ورودی TC4426 به 3.3V از GPIO وصل نیست و در حالت خاموش نزدیک صفر می‌ماند.
- ESP32 خاموش و +5V_DRV روشن → مقاومت Base-Emitter، NPN را خاموش نگه می‌دارد؛ Pull-up ورودی HIGH و خروجی Driver LOW می‌شود.

## نگاشت و پین‌آوت
| بار | GPIO | NPN | TC4426 | خروجی | MOSFET |
|---|---:|---|---|---|---|
| INJ1 | 25 | Q_IF1 | U4 pin2 | U4 pin7 | Q1 |
| INJ2 | 26 | Q_IF2 | U4 pin4 | U4 pin5 | Q2 |
| INJ3 | 27 | Q_IF3 | U5 pin2 | U5 pin7 | Q3 |
| INJ4 | 14 | Q_IF4 | U5 pin4 | U5 pin5 | Q4 |

پین‌آوت PDIP-8:
1=NC، 2=IN A، 3=GND، 4=IN B، 5=OUT B، 6=VDD، 7=OUT A، 8=NC.

## درایور و قطعات قدرت هر کانال
- Q1…Q4: IRL540N، N-channel، 100V، TO-220، Logic-Level.
- Gate R_G=22Ω؛ Gate-Source R_GS=10kΩ.
- TVS D1…D4 = 1.5KE33A، کاتد به Drain و آند به PGND؛ مقدار نهایی بعد از شکل موج و انرژی کویل.
- Source ماسفت‌ها به PGND_POWER؛ Drain به پایه LOW کانکتور انژکتور.
- پایه HIGH تمام انژکتورها به INJ_COMMON_HI از K1 پایه 30.
- ورودی U4/U5 از +5V_DRV؛ GND pin3 به GND_DRV.
- برای هر آی‌سی 100nF و 4.7–10µF بای‌پس نزدیک pin6/pin3.
- هر TC4426 باید ورودی استفاده‌نشده را به مرجع ثابت وصل کند؛ چون خروجی کانال استفاده‌نشده به بار متصل نیست، طبق دستور دیتاشیت ورودی آن را به GND متصل می‌کنیم و خروجی را NC می‌گذاریم.

## BOM تغییر‌یافته
| Ref | قطعه | مقدار/نوع | تعداد |
|---|---|---|---:|
| U4,U5 | Dual inverting MOSFET driver | TC4426EPA, PDIP-8 | 2 |
| Q_IF1–Q_IF4 | NPN signal transistor | BC547B, TO-92 | 4 |
| R_B1–R_B4 | Base resistor | 4.7kΩ | 4 |
| R_BE1–R_BE4 | Base pull-down | 100kΩ | 4 |
| R_PU1–R_PU4 | Driver-input pull-up | 10kΩ to +5V_DRV | 4 |
| Q1–Q4 | Injector power MOSFET | IRL540N, TO-220 | 4 |
| R_G1–R_G4 | Gate series resistor | 22Ω | 4 |
| R_GS1–R_GS4 | Gate-source pull-down | 10kΩ | 4 |
| D1–D4 | Injector clamp | 1.5KE33A, provisional | 4 |
| C_U4/U5 | Local decoupling | 100nF + 4.7–10µF each | 2 sets |
| J_INJ1–4 | Injector connectors | 2-pin rated ≥3A DC, keyed | 4 |

## آزمون پذیرش
1. +5V_DRV را خاموش و ESP32 را از USB روشن کن؛ GPIO را بین LOW/HIGH تغییر بده. ورودی TC4426 نباید از VDD+0.3V بیشتر شود.
2. در همان حالت، Gate هر MOSFET با R_GS به Source نزدیک صفر بماند.
3. +5V_DRV را روشن و ESP32 را خاموش/Reset کن؛ هر چهار خروجی Gate باید LOW باشد.
4. در حالت عادی، GPIO HIGH باید Gate را HIGH کند؛ GPIO LOW باید Gate را LOW کند.
5. ارتباط BLE/Loop و پالس‌های RMT با این رابط در حالت کاری واقعی بررسی شود.
6. U4/U5 از نظر دما با پنج کانال پالس و نرخ تکرار مورد نظر بررسی شوند.
7. بعد از تست مقاومتی و جریان‌محدود، فقط سپس انژکتور واقعی به مدار متصل شود.

## منابع
- Microchip TC4426/TC4427 datasheet: https://ww1.microchip.com/downloads/en/DeviceDoc/20001422G.pdf
- Microchip TC4426 product page: https://www.microchip.com/en-us/product/TC4426
- Infineon IRL540N: https://www.infineon.com/part/IRL540N
- Littelfuse 1.5KE series: https://www.littelfuse.com/~/media/Electronics/Datasheets/TVS_Diodes/Littelfuse_TVS_Diode_1_5KE_Datasheet.pdf.pdf

**ممنوعیت:** این Sheet فقط پیش‌نویس اصلاح‌شده است؛ آزمون USB-only و waveform پیش از ساخت PCB لازم است.
