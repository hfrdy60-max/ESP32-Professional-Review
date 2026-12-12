# INJECTOR PRO V6.0-LAB (Core 3.x)

این فایل برای محیط‌هایی مثل Arduino Lab ساخته شده که کامپایل ابری دارند و از Arduino-ESP32 Core 3.x استفاده می‌کنند.

## فایل اصلی
`INJECTOR_PRO_V6_LAB_SINGLE.ino`

## هدف ساخت
- ESP32-WROOM-32 / ESP32 Dev Module
- Arduino-ESP32 Core 3.x
- RMT API نسل جدید: `driver/rmt_tx.h`
- LEDC API نسخه 3.x
- BLE protocol version: 2

## کتابخانه‌های خارجی
- Adafruit GFX Library
- Adafruit SSD1306

BLE، Wire، Preferences، RMT، LEDC، ESP Timer و FreeRTOS از بسته ESP32 core می‌آیند و جداگانه نصب نمی‌شوند.

## نکته مهم
Arduino Lab در توضیحات فروشگاه خود کامپایل ابری و تشخیص خودکار کتابخانه از روی includeها را اعلام کرده است؛ اما نسخه دقیق Arduino-ESP32 Core مورد استفاده در کامپایل ابری در توضیحات منتشرشده مشخص نشده است. این فایل مخصوص Core 3.x است و در Core 2.x عمداً با خطای نسخه متوقف می‌شود.

**وضعیت اعتبارسنجی:** فایل از نظر ساختار و APIهای Core 3.x بررسی ایستا شده؛ کامپایل واقعی در سرور Arduino Lab و تست سخت‌افزاری هنوز انجام نشده است. قبل از اتصال پمپ، ریل سوخت یا انژکتورها، ابتدا فقط کامپایل را انجام بده.
