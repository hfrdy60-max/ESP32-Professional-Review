> **Current pump-current override — 2026-12-10:** The old 6A branch statement in this historical sheet is superseded by [PCB_REV4_10A/PUMP_STAGE_10A_STALL.md](../../PCB_REV4_10A/PUMP_STAGE_10A_STALL.md). Use approximately 10A only as the locked-rotor peak, not as continuous operating current. D7 is upgraded to STPS20H100CT and C15 to 470µF/35V in the current PCB package. F3 remains TBD. This sheet remains a draft and is not approved for fabrication.

# SHEET 06R — درایور PWM پمپ با TC4426 و ورودی NPN ایزوله

**وضعیت: DRAFT REV1 — جایگزین بخش ورودی TC4427 در Sheet 06 قبلی؛ NOT FOR FABRICATION**

## قطعات قدرت (بدون تغییر معماری)
- Q5=IRLZ44N، N-channel 55V، TO-220.
- D5=MBR1045، Schottky 10A/45V؛ کاتد به +12V_PUMP و آند به PUMP_SW.
- D6=1.5KE27A، کاتد به PUMP_SW/Drain و آند به PGND، به‌عنوان TVS ثانویه.
- شاخه پمپ با مبنای طراحی 6A؛ جریان دائم/استارت/گیرپاژ هنوز باید اندازه‌گیری شود.
- PWM اسمی Firmware=20kHz.

## اصلاح ورودی Gate Driver
- U6=TC4426 دوکاناله معکوس‌کننده، PDIP-8، از +5V_DRV تغذیه می‌شود.
- GPIO32 به‌طور مستقیم به U6 وصل نمی‌شود.
- Q_IF5=BC547B:
  - GPIO32 → R_B5=4.7kΩ → Base.
  - R_BE5=100kΩ بین Base و GND.
  - Emitter به GND_LOGIC.
  - Collector به U6 pin2 (IN A).
  - R_PU5=10kΩ از U6 pin2 به +5V_DRV.
- U6 pin7 (OUT A) → R_G5=22Ω → Gate Q5.
- R_GS5=10kΩ از Gate به Source Q5.
- U6 pin6=+5V_DRV؛ pin3=GND_DRV؛ pin4 (ورودی کانال استفاده‌نشده) به GND؛ pin5 خروجی کانال استفاده‌نشده بدون اتصال؛ pin1 و pin8 NC.
- C_U6A=100nF و C_U6B=4.7–10µF نزدیک پایه‌های VDD/GND.

## رفتار منطقی
- GPIO32 LOW → Q_IF5 خاموش → U6 input HIGH → TC4426 output LOW → پمپ خاموش.
- GPIO32 HIGH → Q_IF5 روشن → U6 input LOW → TC4426 output HIGH → MOSFET روشن.
- +5V_DRV=0V → Pull-up هم صفر است؛ GPIO32 هیچ مسیر مستقیمی به ورودی U6 ندارد.
- اگر ESP32 خاموش و +5V_DRV روشن باشد، R_BE5 ترانزیستور را خاموش نگه می‌دارد و خروجی TC4426 در حالت LOW باقی می‌ماند.

## مسیر قدرت
- +12V_PUMP پس از F_PUMP به مثبت موتور و کاتد D5 می‌رود.
- سر منفی موتور به PUMP_SW/Drain Q5 وصل است.
- D5 آند به PUMP_SW و کاتد به +12V_PUMP.
- D6 از PUMP_SW به PGND با کاتد سمت Drain.
- Source Q5 به PGND_POWER.
- مسیر برگشت پمپ نباید از GND_ADC/ESP32 عبور کند.

## آزمون پذیرش
1. با USB روشن و +5V_DRV خاموش، GPIO32 را HIGH/LOW کن؛ ورودی U6 نباید از VDD+0.3V بیشتر شود.
2. با +5V_DRV روشن و ESP32 در Reset/خاموش، Gate Q5 باید LOW بماند.
3. شکل موج PWM روی Gate در 20kHz و dutyهای 10، 25، 50، 75 و 100 درصد اندازه‌گیری شود.
4. دمای Q5 و D5 در جریان واقعی ثبت شود.
5. جریان استارت و گیرپاژ پمپ پیش از انتخاب فیوز نهایی اندازه‌گیری شود.

**ممنوعیت:** این Sheet برای کارکرد واقعی پمپ تأیید نشده است؛ آزمون USB-only و شکل موج 20kHz الزامی است.
