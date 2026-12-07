# فهرست مرجع بسته طراحی سخت‌افزار — Rev2

**شاخه:** development  
**وضعیت کلی:** پیش‌نویس مهندسی؛ Not for Fabrication.

## شماتیک‌ها و مستندات اصلی
- [نقشه راه کل دستگاه](MASTER_PLAN_FA.md)
- [فهرست طراحی شماتیک](README_FA.md)
- [دفتر تصمیمات طراحی](DECISIONS_LOG_FA.md)
- [برنامه شماره‌گذاری سراسری Rev2](GLOBAL_REFDES_PLAN_REV2.md)
- [BOM مقدماتی با شناسه‌های سراسری Rev2](BOM_PRELIMINARY_REV2.md)
- [جدول اتصال نت‌های بین Sheetها Rev2](NET_SCHEDULE_REV2.md)

## نسخه‌های اصلاح‌شده برای بخش‌های کلیدی
- [Sheet 01R — ورودی و حفاظت پلاریته 12V](SHEETS/01_INPUT_POWER_REV1.md)
- [نقشه Sheet 01R](SHEETS/01_INPUT_POWER_REV1.svg)
- [Sheet 05R — درایورهای چهارگانه انژکتور با رابط NPN/TC4426](SHEETS/05_INJECTOR_DRIVERS_REV1.md)
- [نقشه Sheet 05R](SHEETS/05_INJECTOR_DRIVERS_REV1.svg)
- [Sheet 06R — درایور PWM پمپ با رابط NPN/TC4426](SHEETS/06_PUMP_DRIVER_REV1.md)
- [نقشه Sheet 06R](SHEETS/06_PUMP_DRIVER_REV1.svg)

## بازبینی‌های ایمنی و طراحی
- [بازبینی حفاظت پلاریته](SHEETS/01_REVERSE_POLARITY_REVIEW.md)
- [بازبینی ورودی Gate Driver در USB-only](SHEETS/05_GATE_INPUT_ISOLATION_REVIEW.md)
- [بازبینی زمان رهاشدن رله‌های E-STOP](SHEETS/07_RELAY_COIL_RELEASE_REVIEW.md)

## اسناد پایه سایر بخش‌ها
Sheetهای 00 تا 10 در پوشه `SHEETS/` نگهداری می‌شوند؛ مواردی که Rev1 مستقل ندارند همچنان پیش‌نویس‌های قبلی و نیازمند انتقال/هماهنگ‌سازی با شماره‌گذاری سراسری هستند.

## تفاوت با نسخه‌های قبلی
- Rev1 ورودی، چهار درایور انژکتور و درایور پمپ در فایل‌های جداگانه ذخیره شده‌اند تا با نسخه قبلی اشتباه نشوند.
- TC4427 مستقیم از GPIO در مسیر قدرت استفاده نمی‌شود؛ رابط پیشنهادی Rev1 از NPN و TC4426 است.
- مقاومت سری GPIO تنها به‌عنوان حفاظت USB-only پذیرفته نشده؛ معماری رابط جدید ورودی IC را از GPIO جدا می‌کند.
- زمان رهاشدن رله به‌عنوان آزمون E-STOP اضافه شده است؛ 1N4007 برای K1/K3 پیش‌فرض نصب نیست.
- Firmware تغییر نکرده است.

## وضعیت CAD و آزمون
- KiCad CLI / Eeschema در محیط کاری فعلی نصب/قابل اجرا نیست؛ بنابراین پروژه بومی KiCad، ERC/DRC و PDF شماتیک از این محیط تولید نشده‌اند.
- فایل‌های SVG/Markdown و جدول Net/BOM موجودند؛ هنوز شماتیک Native CAD محسوب نمی‌شوند.
- هیچ اندازه‌گیری جریان، آزمون حرارتی، waveform، تست فشار یا کار با مایع واقعی انجام نشده است.
- ساخت PCB و اجرای بار زنده تأیید نیست؛ Gerber صادر نشده است.

**گیت بعدی:** تأیید مشخصات منبع 12V، جریان پمپ، مدل رله‌ها، footprint و آزمون رابط Gate Driver؛ پس از آن انتقال همه Sheetها به CAD و اجرای ERC/DRC.
