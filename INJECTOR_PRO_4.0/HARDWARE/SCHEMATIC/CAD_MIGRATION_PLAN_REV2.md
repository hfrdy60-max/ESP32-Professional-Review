# برنامه انتقال Rev2 به پروژه بومی KiCad

**وضعیت: CAD NOT GENERATED — toolchain unavailable in current environment**

## آنچه اکنون آماده است
- Sheetهای متنی و نقشه‌های SVG برای بخش‌های اصلی.
- شماره‌گذاری سراسری Rev2.
- BOM اولیه با RefDes سراسری.
- جدول Net/Connector بین Sheetها.
- برنامه آزمون الکتریکی، حرارتی و ایمنی.
- سوابق تصمیمات و موارد باز.

## محدودیت فعلی محیط
در محیط اجرایی این نشست، فایل اجرایی `kicad-cli`، `eeschema` و ماژول‌های KiCad در دسترس نیستند. به‌روزرسانی فهرست بسته‌های سیستم نیز در محیط فعلی به پایان نرسید. بنابراین این مرحله هنوز فایل بومی معتبر `.kicad_pro`، `.kicad_sch` و `.kicad_pcb` ایجاد/بازبینی نکرده است.

KiCad از فایل‌های S-expression با پسوند `.kicad_sch` استفاده می‌کند؛ برای تحویل پروژه قابل ویرایش باید فایل‌های پروژه، شماتیک چندبرگه‌ای، نمادها/Footprintها و در صورت وجود layout همگی سازگار باشند. صرف تغییر نام SVG به پسوند KiCad پذیرفتنی نیست.

## ساختار پیشنهادی پروژه CAD

```
INJECTOR_PRO_KICAD/
├── INJECTOR_PRO.kicad_pro
├── INJECTOR_PRO.kicad_sch
├── INJECTOR_PRO.kicad_pcb
├── INJECTOR_PRO-cache.lib
├── INJECTOR_PRO-rescue.lib
├── BOM/
│   ├── BOM_PRELIMINARY_REV2.csv
│   └── BOM_RELEASE.csv
├── DOCUMENTS/
│   ├── NET_SCHEDULE_REV2.md
│   ├── VALIDATION_PLAN_REV2.md
│   └── DESIGN_DECISIONS.md
└── SHEETS/
    ├── 01_INPUT_PROTECTION.kicad_sch
    ├── 02_LOGIC_DC_DC.kicad_sch
    ├── 03_ESP32_UI.kicad_sch
    ├── 04_RESISTANCE_TEST.kicad_sch
    ├── 05_INJECTOR_DRIVERS.kicad_sch
    ├── 06_PUMP_DRIVER.kicad_sch
    ├── 07_ESTOP.kicad_sch
    ├── 08_OPTIONAL_SENSORS.kicad_sch
    └── 09_CONNECTORS.kicad_sch
```

## ترتیب تولید CAD
1. ایجاد project root و symbol/footprint library references.
2. انتقال هر Sheet با global RefDes Rev2 و نام Net یکسان.
3. ایجاد power symbols و global labels/hierarchical sheet pins.
4. تطبیق pinout قطعات واقعی از دیتاشیت و تعیین footprint.
5. اجرای ERC و رفع خطاها؛ هشدارهای پذیرفته‌شده در سند ثبت شوند.
6. انتقال به PCB، تعیین ضخامت مس، عرض مسیرهای قدرت و keepout آنتن.
7. اجرای DRC و بررسی حرارتی/فاصله‌ها.
8. خروجی PDF شماتیک و BOM.
9. Gerber و Drill فقط پس از تأیید نهایی.
 
## شرط تحویل
پروژه فقط وقتی «قابل‌ویرایش KiCad و آماده ساخت» نامیده می‌شود که خود KiCad آن را باز کند، ERC/DRC اجرا شود و footprintها با قطعات منتخب تطبیق داده شوند. در وضعیت فعلی، چنین ادعایی درست نیست.
