# نگاشت پایه‌های Firmware به PCB

| کارکرد | GPIO | Net |
|---|---:|---|
| OLED SDA | 21 | I2C_SDA |
| OLED SCL | 22 | I2C_SCL |
| NEXT | 18 | BTN_NEXT |
| PREV | 19 | BTN_PREV |
| BACK | 33 | BTN_BACK |
| OK | 4 | BTN_OK |
| افزایش تنظیم دستی | 16 | BTN_P_UP |
| کاهش تنظیم دستی | 17 | BTN_P_DN |
| Injector 1 | 25 | INJ1_CMD |
| Injector 2 | 26 | INJ2_CMD |
| Injector 3 | 27 | INJ3_CMD |
| Injector 4 | 14 | INJ4_CMD |
| Pump PWM | 32 | PUMP_CMD |
| Buzzer | 13 | BUZZER_CMD |
| Rail relay | 23 | RAIL_RELAY_CMD |
| Resistance ADC | 34 | RES_ADC |
| Voltage ADC | 36 / VP | VSENS_ADC |
| NTC | 35 | NOT_FITTED |

GPIO16 و GPIO17 در Firmware ورودی کلیدهای افزایش/کاهش هستند؛ سنسور فشار نیستند. GPIO34 و GPIO36 فقط ورودی ADC هستند.

## کانکتورها
- J_ESP32: دو ردیف سوکت مادگی 2×19، گام 2.54mm؛ فاصله دو ردیف از روی DevKit واقعی اندازه‌گیری شود.
- J_OLED: هدر 1×4، ترتیب دقیق GND/3V3/SDA/SCL با ماژول واقعی تطبیق داده شود.
- J_KEYS: شش خط کلید + GND مشترک؛ کلیدها به زمین وصل شوند.
- J_PUMP: دو سیمه، ریتینگ DC حداقل 10A (بعد از اندازه‌گیری جریان).
- J_INJ1..4: هرکدام دو پین؛ پین1 ریل مشترک، پین2 خروجی low-side همان کانال.
