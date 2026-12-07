# فهرست نسخه‌های بازبینی‌شده شماتیک — Rev1

**شاخه:** development  
**تاریخ:** 2026-12-08  
**وضعیت کلی:** پیش‌نویس؛ Not for Fabrication.

## نسخه‌های مستقل Rev1
- [Sheet 01R — ورودی 12V و حفاظت پلاریته](SHEETS/01_INPUT_POWER_REV1.md)
- [نقشه Sheet 01R](SHEETS/01_INPUT_POWER_REV1.svg)
- [Sheet 05R — چهار درایور انژکتور با TC4426 و رابط NPN](SHEETS/05_INJECTOR_DRIVERS_REV1.md)
- [نقشه Sheet 05R](SHEETS/05_INJECTOR_DRIVERS_REV1.svg)
- [Sheet 06R — درایور پمپ با TC4426 و رابط NPN](SHEETS/06_PUMP_DRIVER_REV1.md)
- [نقشه Sheet 06R](SHEETS/06_PUMP_DRIVER_REV1.svg)

## بازبینی‌های توضیحی
- [بازبینی حفاظت پلاریته و گزینه‌های قطعه](SHEETS/01_REVERSE_POLARITY_REVIEW.md)
- [بازبینی ایزولاسیون ورودی TC442x](SHEETS/05_GATE_INPUT_ISOLATION_REVIEW.md)
- [BOM مقدماتی Rev1](BOM_PRELIMINARY_REV1.md)

## قواعد استفاده از نسخه‌ها
1. Sheetهای 01_INPUT_POWER_REV1، 05_INJECTOR_DRIVERS_REV1 و 06_PUMP_DRIVER_REV1 نسخه‌های تازه‌تر برای بخش‌های اصلاح‌شده‌اند.
2. اسناد قدیمی‌تر حذف نشده‌اند تا سابقه تصمیم‌ها باقی بماند.
3. Firmware تغییر نکرده است؛ BLE/RMT و pin mapping فعلی بدون دست‌کاری باقی مانده‌اند.
4. هیچ پروژه KiCad، ERC/DRC یا Gerber از این اسناد تولید نشده است.
5. پیش از ساخت، BOM، footprintها، ابعاد برد، دمای قطعات، شکل موج و رفتار USB-only باید بررسی شوند.
