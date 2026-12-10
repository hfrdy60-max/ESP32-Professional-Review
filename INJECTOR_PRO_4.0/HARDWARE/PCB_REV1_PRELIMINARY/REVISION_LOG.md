# Revision Log — PCB Rev1 Preliminary

- مبنای پایه‌ها از config.h نسخه Firmware 4.1.1-dev خوانده شد.
- GPIO16/17 به‌عنوان کلیدهای افزایش/کاهش ثبت شدند، نه سنسور فشار.
- سنسور فشار الکترونیکی حذف؛ NTC مایع در Firmware فعلی غیرفعال؛ سنسور ولتاژ GPIO36 فعال باقی می‌ماند.
- جهت P-MOSFETهای حفاظت پلاریته مطابق آرایش استاندارد P-channel high-side تصحیح شد: Source pin3 به VIN_FUSED بعد از F1؛ Drain pin2 و تب فلزی به VIN_PROTECTED سمت بار. D1 روی VIN_PROTECTED به PGND است.
- شماتیک‌ها و جانمایی SVG مفهومی‌اند؛ Native KiCad، Footprint assignment، copper routing، ERC/DRC و Gerber هنوز موجود نیستند.
- ریسک باز: تماس NC رله K2 در جریان پایین تست مقاومت؛ آستانه گسسته Q17/Q18؛ شکل موج TVS انژکتور؛ جریان واقعی استارت/گیرپاژ پمپ.
