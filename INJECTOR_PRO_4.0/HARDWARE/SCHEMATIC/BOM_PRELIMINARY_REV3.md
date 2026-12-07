# BOM مقدماتی INJECTOR PRO — Rev2 / Global References

**وضعیت: PRELIMINARY / NOT FOR PURCHASE OR FABRICATION**

این نسخه بر اساس برنامه شماره‌گذاری سراسری Rev2 تهیه شده است. مقادیر TBD و کاندیدها نهایی نیستند.

## BOM خلاصه بر اساس Ref سراسری

| Ref | Part / Description | Preliminary value / MPN | Qty | State |
|---|---|---|---:|---|
| U2 | Buck regulator | LM2596T-5.0, TO-220-5 | 1 | Candidate |
| U4–U6 | Dual inverting gate driver | TC4426EPA, PDIP-8 | 3 | Candidate |
| U3 | Controller board | ESP32 DevKit V1 | 1 | Verify exact 30/38-pin board |
| Q1–Q4 | Injector low-side MOSFET | IRL540N, 100V, TO-220 | 4 | Candidate |
| Q5–Q8 | Reverse-polarity P-MOSFET array | IRF4905, 55V, TO-220 | 4 | Candidate; thermal test required |
| Q9 | Pump MOSFET | IRLZ44N, 55V, TO-220 | 1 | Candidate |
| Q10–Q14 | NPN driver-interface | BC547B, TO-92 | 5 | Candidate |
| Q15 | Buzzer transistor | BC337-40, TO-92 | 1 | Candidate |
| Q16 | Injector rail relay driver | BC337-40, TO-92 | 1 | Candidate |
| K1 | Main power relay | 12V NO automotive, DC motor-rated | 1 | MPN TBD |
| K2 | Injector rail SPDT relay | 12V 5-pin, break-before-make | 1 | Contact rating TBD |
| K3 | Self-hold relay | 12V SPDT automotive | 1 | MPN TBD |
| D1 | Input TVS | 1.5KE20A provisional | 1 | Depends on source Vmax |
| D2 | LM2596 catch diode | 1N5825 | 1 | Candidate |
| D3–D6 | Injector clamp TVS | 1.5KE33A | 4 | Validate coil waveform |
| D7 | Pump freewheel diode | MBR1045, 10A/45V | 1 | Candidate |
| D8 | Pump secondary TVS | 1.5KE27A | 1 | Candidate |
| D9 | P-MOSFET gate Zener | 15V / 1W | 1 | Candidate |
| D10–D12 | Relay coil clamp | value/type TBD after coil release-time test; 1N4007 is DNP by default | 3 | Safety review open |
| F1 | Main input fuse | TBD | 1 | Wire/current dependent |
| F2 | Logic branch fuse | TBD | 1 | TBD |
| F3 | Pump branch fuse | User-selected after measurement | 1 | Do not infer |
| F4 | Control fuse | 1A provisional | 1 | Coil-current check |
| L1 | Buck inductor | 33µH, Isat ≥3.5A, low DCR | 1 | Vendor TBD |
| R1–R4 | P-MOSFET individual gate resistors | 47Ω | 4 | Preliminary |
| R5 | Common Gate pull-down | 10kΩ | 1 | Preliminary |
| R6–R10 | NPN base resistors | 4.7kΩ | 5 | Preliminary |
| R11–R15 | NPN base-emitter pull-downs | 100kΩ | 5 | Preliminary |
| R16–R20 | TC4426 input pull-ups | 10kΩ | 5 | Preliminary |
| R21–R25 | MOSFET gate series | 22Ω | 5 | Preliminary |
| R26–R30 | MOSFET Gate-Source pull-downs | 10kΩ | 5 | Preliminary |
| R31 | Buzzer base resistor | 1kΩ | 1 | Preliminary |
| R32 | Buzzer base pull-down | 10kΩ | 1 | Preliminary |
| R33 | Rail relay NPN base resistor | 470Ω | 1 | Coil-current check |
| R34 | Rail relay NPN base pull-down | 10kΩ | 1 | Preliminary |
| R35 | Resistance-measure series resistor | 100Ω, 1%, 0.5W | 1 | Required |
| R36 | Resistance ADC series resistor | 1kΩ, 1% | 1 | Required |
| R37–R38 | I²C pull-ups | 4.7kΩ | 2 | DNP if OLED board already has pull-ups |
| R39–R40 | External button pull-ups | 10kΩ | 2 | Only after proposed GPIO remap |
| C1 | Input bulk capacitor | 470µF/35V | 1 | Preliminary |
| C2 | Input bypass | 100nF/50V | 1 | Preliminary |
| C3 | LM2596 input bulk | 680µF/35V | 1 | Preliminary |
| C4 | LM2596 input ceramic | 100nF/50V | 1 | Preliminary |
| C5 | 5V output bulk | 330µF/35V Low-ESR | 1 | Preliminary |
| C6 | 5V output bypass | 100nF | 1 | Preliminary |
| C7 | DevKit local bulk | 100µF/10V | 1 | Preliminary |
| C8 | DevKit bypass | 100nF | 1 | Preliminary |
| C9/C10 | U4 local bypass | 100nF + 4.7–10µF | 1 set | Preliminary |
| C11/C12 | U5 local bypass | 100nF + 4.7–10µF | 1 set | Preliminary |
| C13/C14 | U6 local bypass | 100nF + 4.7–10µF | 1 set | Preliminary |
| C15 | Pump bulk | 470µF/25V Low-ESR | 1 | Preliminary |
| C16 | Pump HF bypass | 100nF/50V | 1 | Preliminary |
| C17 | Resistance ADC filter | 100nF | 1 | Preliminary |
| C18/C19 | Optional sensor filtering | DNP/TBD | — | Not populated |
| J1–J20 | Power, UI, load, relay and sensor connectors | Details in GLOBAL_REFDES_PLAN_REV2.md | 20 positions | Verify exact rating/pitch |
| JP1 | USB/External 5V isolation jumper | 2-pin 2.54mm | 1 | Required |

## قطعات ارزان/رایج مورد انتظار
ترانزیستورهای BC547B/BC337، مقاومت‌ها، خازن‌های عمومی، 1N4007 و قطعات پایه‌دار TO-220/PDIP ترجیح داده شده‌اند. در قطعات قدرت، موجودی و اصالت از قیمت به‌تنهایی مهم‌تر است.

## موارد باز پیش از خرید
1. Vmax منبع 12V و مقدار نهایی D1.
2. جریان واقعی پمپ در Start/Run/Stall.
3. قیمت و موجودی واقعی IRF4905، IRL540N، IRLZ44N و TC4426EPA.
4. ظرفیت حرارتی هیت‌سینک/PCB برای آرایه 4×IRF4905 و Q9/D7.
5. مدل دقیق رله‌ها با DC rating و suppression داخلی.
6. footprint واقعی ESP32 DevKit و کانکتورهای قدرت.
7. اجرای ERC/DRC و نهایی‌سازی CAD.

**یادآوری:** این جدول تخمینی است؛ هنوز پروژه KiCad و گزارش ERC/DRC ساخته نشده‌اند.


## یادداشت تکمیلی ایمنی رله‌ها
راهنمای سازنده Omron هشدار می‌دهد دیود ساده موازی بوبین می‌تواند زمان release را طولانی کند. در مدار E-STOP، D11 و D12 برای بوبین K1/K3 به‌صورت 1N4007 نصب پیش‌فرض ندارند. نوع clamp بعد از انتخاب مدل رله و اندازه‌گیری زمان افت کنتاکت تعیین می‌شود. برای K2 رله تغییر مسیر هم suppression داخلی و زمان برگشت 30↔87a باید آزموده شود.
مرجع: https://omronfs.omron.com/en_US/ecb/products/pdf/auto_precautions.pdf
