# فهرست مرجع بسته طراحی سخت‌افزار INJECTOR PRO — Rev3

**شاخه:** development  
**وضعیت طراحی:** PRE-CAD / NOT FOR FABRICATION / NOT APPROVED FOR LIVE LOAD

## 1) مرجع یکپارچه
- [برنامه شماره‌گذاری سراسری قطعات Rev3](GLOBAL_REFDES_PLAN_REV3.md)
- [BOM مقدماتی با شماره‌گذاری سراسری Rev3](BOM_PRELIMINARY_REV3.md)
- [جدول Net و اتصال بین Sheetها Rev2](NET_SCHEDULE_REV2.md)
- [برنامه اعتبارسنجی مرحله‌ای سخت‌افزار Rev2](VALIDATION_PLAN_REV2.md)
- [برنامه انتقال به KiCad و وضعیت ابزارها](CAD_MIGRATION_PLAN_REV2.md)
- [بازبینی زمان رهاشدن رله‌های E-STOP](SHEETS/07_RELAY_COIL_RELEASE_REVIEW.md)

## 2) مدارهای اصلاح‌شده Rev1
- [Sheet 01R — ورودی 12V و حفاظت پلاریته](SHEETS/01_INPUT_POWER_REV1.md)
- [SVG Sheet 01R](SHEETS/01_INPUT_POWER_REV1.svg)
- [Sheet 05R — چهار درایور انژکتور با رابط NPN/TC4426](SHEETS/05_INJECTOR_DRIVERS_REV1.md)
- [SVG Sheet 05R](SHEETS/05_INJECTOR_DRIVERS_REV1.svg)
- [Sheet 06R — درایور PWM پمپ با رابط NPN/TC4426](SHEETS/06_PUMP_DRIVER_REV1.md)
- [SVG Sheet 06R](SHEETS/06_PUMP_DRIVER_REV1.svg)

## 3) بازبینی‌های فنی پشتیبان
- [بازبینی حفاظت پلاریته](SHEETS/01_REVERSE_POLARITY_REVIEW.md)
- [بازبینی ورودی Gate Driver در حالت USB-only](SHEETS/05_GATE_INPUT_ISOLATION_REVIEW.md)

## 4) Sheetهای پایه
در پوشه SHEETS، مدارهای مفهومی اولیه برای ورودی، DC/DC، ESP32/UI، تست مقاومت، درایور انژکتور، پمپ، E-STOP، حسگرهای اختیاری، کانکتورها و یکپارچه‌سازی نگهداری شده‌اند. برای بخش‌هایی که Rev1 مستقل دارند، فایل‌های جدیدتر بالا مرجع بازبینی هستند؛ فایل‌های اصلی حذف نشده‌اند تا سابقه و تفاوت نسخه‌ها حفظ شوند.

## 5) مهم‌ترین تصمیمات Rev3
1. سه TC4426 دوکاناله برای چهار انژکتور و یک پمپ؛ رابط هر GPIO با NPN BC547B، Base resistor و Base pull-down. این معماری ورودی TC4426 را از GPIO 3.3V در وضعیت +5V_DRV=0 جدا می‌کند.
2. حفاظت پلاریته: چهار IRF4905 موازی فقط کاندید پایه‌دار و قابل آزمایش است؛ تلفات، تقسیم جریان، هیت‌سینک و تب‌های متصل به VIN_FUSED باید بررسی شوند.
3. رله‌های E-STOP: دیود 1N4007 برای بوبین K1/K3 پیش‌فرض نصب نیست؛ زمان release باید اندازه‌گیری و clamp مناسب بر اساس رله واقعی انتخاب شود.
4. NTC و سنجش ولتاژ اختیاری و DNP باقی می‌مانند؛ مدار تست مقاومت انژکتورها ضروری است.
5. Firmware هنوز تغییر نکرده است؛ Pin remap پیشنهادی در اسناد سخت‌افزاری هنوز در کد اعمال نشده است.

## 6) وضعیت CAD
در محیط فعلی `kicad-cli` و `eeschema` در دسترس نیستند. پروژه Native KiCad، ERC/DRC و PDF یکپارچه هنوز تولید نشده‌اند. SVG/Markdownهای مخزن، پیش‌نویس و مستندات طراحی هستند و نباید به‌عنوان شماتیک CAD قابل ویرایش یا نقشه آماده ساخت معرفی شوند.

## 7) گیت‌های باز پیش از ساخت
- مشخصات حداکثر ولتاژ منبع 12V/20A.
- جریان واقعی پمپ در Start/Run/Stall.
- ریتینگ واقعی کنتاکت K1/K2/K3 و suppression داخلی بوبین.
- تست thermal/current-sharing چهار IRF4905.
- تست USB-only و VDD=0 برای سه TC4426 interface.
- تعیین نهایی TVS انژکتورها با شکل موج و انرژی کویل.
- footprint واقعی DevKit، رله‌ها و کانکتورهای قدرت.
- اجرای CAD/ERC/DRC و تست الکتریکی/حرارتی.

**وضعیت ساخت:** NOT APPROVED. تا عبور از تست‌ها و تأیید نهایی، Gerber/Drill و دستور ساخت PCB صادر نمی‌شود.
