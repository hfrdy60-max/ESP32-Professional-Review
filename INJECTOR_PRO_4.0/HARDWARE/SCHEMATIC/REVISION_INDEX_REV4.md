# INJECTOR PRO — فهرست مرجع سخت‌افزار Rev4

**شاخه:** development  
**Firmware هم‌نسخه:** 4.1-dev  
**وضعیت:** PRE-CAD / NOT FOR FABRICATION / NOT APPROVED FOR LIVE-LOAD OPERATION

## مرجع‌های لازم برای طراحی بعدی

1. [تصمیمات یکپارچه قطعات و معماری Rev4](REV4_COMPONENT_DECISIONS.md) — قطعات، مبانی طراحی، جریان‌ها، پین‌ها و الزامات PCB.
2. [BOM مقدماتی Rev4](BOM_PRELIMINARY_REV4.md) — فهرست قطعات با تعداد، مشخصات و شماره‌قطعه.
3. [جدول Net و اتصالات بین Sheetها](NET_SCHEDULE_REV2.md) — فایل قدیمی Rev2؛ قبل از انتقال CAD باید با Rev4 همسان‌سازی نهایی شود.
4. [راهنمای سیم‌کشی Rev4](../../HARDWARE_WIRING.md) — مرجع فعلی پین‌ها و مدارهای اندازه‌گیری.
5. [Sheet 04R — مدار تست مقاومت و رله K2](SHEETS/04_RESISTANCE_TEST_REV4.md) — مرجع Rev4؛ Sheet 04 قدیمی فقط سابقه است.
6. [Sheet 08R — NTC و ADC ولتاژ](SHEETS/08_REQUIRED_SENSORS_REV4.md) — مرجع Rev4؛ اسناد DNP قبلی superseded هستند.
7. [برنامه آزمون سخت‌افزار](VALIDATION_PLAN_REV2.md) — ترتیب Gateها و معیارهای قبولی؛ پیش‌نویس آزمون است.
8. [برنامه انتقال به KiCad](CAD_MIGRATION_PLAN_REV2.md) — پروژه بومی KiCad هنوز تولید نشده است.

## Revisionهای پشتیبان

- [Sheet 01R — ورودی 12V و حفاظت پلاریته](SHEETS/01_INPUT_POWER_REV1.md)
- [Sheet 04 — تست مقاومت](SHEETS/04_RESISTANCE_TEST.md)
- [Sheet 05R — چهار درایور انژکتور با NPN/TC4426](SHEETS/05_INJECTOR_DRIVERS_REV1.md)
- [Sheet 06R — درایور پمپ با NPN/TC4426](SHEETS/06_PUMP_DRIVER_REV1.md)
- [بازبینی حفاظت پلاریته](SHEETS/01_REVERSE_POLARITY_REVIEW.md)
- [بازبینی ایزولاسیون ورودی Gate Driver](SHEETS/05_GATE_INPUT_ISOLATION_REVIEW.md)
- [بازبینی زمان رهاشدن رله](SHEETS/07_RELAY_COIL_RELEASE_REVIEW.md)

## تغییرهای قطعی Rev4 نسبت به اسناد قدیمی

- BACK/STOP: GPIO5 → GPIO33.
- کنترل رله ریل: GPIO15 → GPIO23.
- ADC ولتاژ: GPIO33 قدیمی → GPIO36/VP.
- تقسیم ولتاژ: 39k/10k → 100k/10k با نسبت نرم‌افزاری 11.0، مقاومت سری 1k، خازن 100nF و زنر 3.3V.
- تست افت فشار: 60 ثانیه.
- انکودر حذف شده و چهار دکمه مستقل فعال‌اند.
- NTC و ADC ولتاژ در baseline Rev4 نصب‌شونده‌اند؛ فایل‌های قدیمی که آن‌ها را DNP/اختیاری می‌دانند superseded هستند، زیرا Firmware با CAL_STRICT=1 به این ورودی‌ها وابسته است.
- رله‌های K1/K2/K3 به مدل‌های Omron G8JN با suppression resistor داخلی انتخاب شده‌اند؛ suppression خارجی 1N4007 به‌صورت پیش‌فرض نصب نمی‌شود.
- آرایش Gate Driver: سه TC4426EPA به همراه پنج BC547B رابط؛ طرح‌های قدیمی که TC4427 مستقیم به GPIO وصل می‌کنند superseded هستند.

## وضعیت CAD و ساخت

در محیط فعلی پروژه Native KiCad، ERC و DRC تولید/اجرا نشده‌اند. SVG/Markdownهای قبلی فایل CAD قابل ویرایش نیستند. ابعاد برد و footprint سوکت DevKit تا مشاهده/اندازه‌گیری DevKit واقعی 30 یا 38 پین نهایی نمی‌شود.

**ممنوعیت:** هیچ Gerber/Drill صادر نشده است. این Rev4 برای خرید عمده قطعات قدرت، ساخت PCB، اتصال پمپ یا آزمون انژکتور واقعی تأیید نیست. ابتدا باید CAD واقعی تولید شود و سپس آزمون‌های الکتریکی/حرارتی و E-STOP اجرا شوند.


## PCB update — 2026-12-10

- Active PCB design package: [PCB_REV4_10A](../PCB_REV4_10A/README.md).
- The pump branch is now designed for an approximately 10A locked-rotor peak, not 6A. This supersedes older 6A statements for the pump path only.
- See [pump-stage 10A stall update](../PCB_REV4_10A/PUMP_STAGE_10A_STALL.md) and [placement/routing plan](../PCB_REV4_10A/PLACEMENT_AND_ROUTING_PLAN.md).
- Native KiCad, ERC/DRC, board outline, exact DevKit socket footprint and Gerber remain open; the package is not approved for fabrication.
