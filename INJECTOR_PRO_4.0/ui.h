#pragma once

// calIdle() is implemented in ble.h, which is included after this UI header.
static bool calIdle();
// inj_ui.h : صفحه‌ها، منو، آزمون‌ها (شستشو، تست‌ها، Ultra Max) به‌همراه صفحه‌های جدید
Btn btnNext = {PIN_NEXT, false, 0};
Btn btnPrev = {PIN_PREV, false, 0};
Btn btnBack = {PIN_BACK, false, 0};
Btn btnOk   = {PIN_OK,     false, 0};
Btn btnPUp  = {PIN_P_UP,   false, 0};
Btn btnPDn  = {PIN_P_DN,   false, 0};
bool btnPressed(Btn &b) {
 bool raw = (digitalRead(b.pin) == LOW);
 uint32_t now = millis();
 if (raw != b.state && now - b.t > 30) {
  b.t = now; b.state = raw;
  if (raw) return true;
 }
 return false;
}
// صف بوق غیرمسدودکننده؛ تولید فرکانس با PWM سخت‌افزاری LEDC، نه حلقه‌ی delayMicroseconds.
struct BeepItem { uint16_t freq, ms; };
static BeepItem beepQueue[8];
static uint8_t beepHead = 0, beepTail = 0;
static bool beepActive = false;
static uint32_t beepStartedAt = 0;
static uint16_t beepDurationMs = 0;
static const uint8_t BUZ_CH = 1; // کانال جدا از PWM پمپ (کانال 0 در Core 2.x)
void beepInit() {
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
 ledcAttach(PIN_BUZ, 2000, 8);
 ledcWriteTone(PIN_BUZ, 0);
#else
 ledcSetup(BUZ_CH, 2000, 8);
 ledcAttachPin(PIN_BUZ, BUZ_CH);
 ledcWriteTone(BUZ_CH, 0);
#endif
}
static void beepTone(uint16_t freq) {
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
 ledcWriteTone(PIN_BUZ, freq);
#else
 ledcWriteTone(BUZ_CH, freq);
#endif
}
void beep(uint16_t freq, uint16_t ms) {
 if (!freq || !ms) return;
 uint8_t next = (uint8_t)((beepHead + 1U) & 7U);
 if (next == beepTail) return;
 beepQueue[beepHead] = {freq, ms}; beepHead = next;
}
void beepTick() {
 uint32_t now = millis();
 if (beepActive && (uint32_t)(now - beepStartedAt) >= beepDurationMs) {
  beepTone(0); beepActive = false;
 }
 if (!beepActive && beepTail != beepHead) {
  BeepItem item = beepQueue[beepTail]; beepTail = (uint8_t)((beepTail + 1U) & 7U);
  beepDurationMs = item.ms; beepStartedAt = now; beepActive = true;
  beepTone(item.freq);
 }
}
void drawFa(const FaImg &im, int16_t xRight, int16_t y, uint16_t col = WHITE) {
 display.drawBitmap(xRight - im.w + 1, y, im.data, im.w, im.h, col);
}
void drawFaCenter(const FaImg &im, int16_t y, uint16_t col = WHITE) {
 display.drawBitmap((128 - im.w) / 2, y, im.data, im.w, im.h, col);
}
int numWidth(long v) { char b[12]; snprintf(b, sizeof(b), "%ld", v); return strlen(b) * FA_DIGIT_W; }
void drawNum(int16_t x, int16_t y, long v, uint16_t col = WHITE) {
 char b[12]; snprintf(b, sizeof(b), "%ld", v);
 for (char *p = b; *p; p++) {
  if (*p >= '0' && *p <= '9') display.drawBitmap(x, y, FA_DIGITS[*p - '0'], FA_DIGIT_W, 16, col);
  x += FA_DIGIT_W;
 }
}
static inline void drawPixel2xFast(uint8_t *fb, int16_t x, int16_t y, uint16_t col) {
 for (int8_t dy = 0; dy < 2; dy++) for (int8_t dx = 0; dx < 2; dx++) {
  int16_t px = x + dx, py = y + dy;
  if (px < 0 || px >= 128 || py < 0 || py >= 64) continue;
  uint16_t index = (uint16_t)(py >> 3) * 128U + (uint16_t)px;
  uint8_t bit = (uint8_t)(1U << (py & 7));
  if (col == WHITE) fb[index] |= bit; else fb[index] &= (uint8_t)~bit;
 }
}
void drawNumBig(int16_t x, int16_t y, long v, uint16_t col = WHITE) {
 char b[12]; snprintf(b, sizeof(b), "%ld", v);
 uint8_t *fb = display.getBuffer();
 if (!fb) return;
 for (char *p = b; *p; p++) {
  if (*p >= '0' && *p <= '9') {
   for (int j = 0; j < 16; j++) {
    uint8_t row = FA_DIGITS[*p - '0'][j];
    for (int i = 0; i < FA_DIGIT_W; i++)
     if (row & (0x80 >> i)) drawPixel2xFast(fb, x + i * 2, y + j * 2, col);
   }
  }
  x += FA_DIGIT_W * 2;
 }
}
int big1Width(uint16_t t) { return numWidth(t / 10) * 2 + 6 + FA_DIGIT_W * 2; }
void drawNum1Big(int16_t x, int16_t y, uint16_t t, uint16_t col = WHITE) {
 drawNumBig(x, y, t / 10, col);
 x += numWidth(t / 10) * 2;
 display.fillRect(x + 2, y + 18, 4, 4, col);
 drawNumBig(x + 6, y, t % 10, col);
}
int num1Width(uint16_t t) { return numWidth(t / 10) + 3 + FA_DIGIT_W; }
void drawNum1(int16_t x, int16_t y, uint16_t t, uint16_t col = WHITE) {
 drawNum(x, y, t / 10, col);
 x += numWidth(t / 10);
 display.fillRect(x + 1, y + 9, 2, 2, col);
 drawNum(x + 3, y, t % 10, col);
}
void drawSmall(int16_t x, int16_t y, const char *s, uint16_t col = WHITE) {
 display.setTextSize(1); display.setTextColor(col); display.setCursor(x, y + 4); display.print(s);
}
uint32_t animF = 0;
const float DEG = 0.0174533f;
void drawGear(int cx, int cy, int r, int teeth, int angDeg) {
 display.drawCircle(cx, cy, r, WHITE);
 display.drawCircle(cx, cy, r / 3, WHITE);
 int len = r / 3 + 2;
 for (int t = 0; t < teeth; t++) {
  float a = (angDeg + t * 360.0f / teeth) * DEG;
  float c = cosf(a), s = sinf(a);
  int x1 = cx + (int)lroundf(c * r),         y1 = cy + (int)lroundf(s * r);
  int x2 = cx + (int)lroundf(c * (r + len)), y2 = cy + (int)lroundf(s * (r + len));
  int px = (int)lroundf(-s), py = (int)lroundf(c);
  display.drawLine(x1, y1, x2, y2, WHITE);
  display.drawLine(x1 + px, y1 + py, x2 + px, y2 + py, WHITE);
 }
}
void drawInjV(int cx, int f) {
 display.fillRect(cx - 5, 0, 3, 3, WHITE); display.fillRect(cx + 2, 0, 3, 3, WHITE);
 display.drawRect(cx - 8, 3, 16, 7, WHITE);
 display.drawRoundRect(cx - 10, 10, 20, 26, 3, WHITE);
 for (int y = 14; y <= 32; y += 4) display.drawFastHLine(cx - 7, y, 14, WHITE);
 display.drawFastHLine(cx - 9, 38, 18, WHITE); display.drawFastHLine(cx - 9, 40, 18, WHITE);
 display.drawRect(cx - 5, 42, 10, 5, WHITE);
 display.drawLine(cx - 5, 47, cx - 2, 51, WHITE); display.drawLine(cx + 5, 47, cx + 2, 51, WHITE);
 display.drawFastHLine(cx - 2, 51, 5, WHITE);
 int ln = 2 + (f % 6) * 2;
 const int8_t dxs[5] = {-9, -4, 0, 4, 9};
 for (int k = 0; k < 5; k++)
  for (int t = 2; t <= ln; t += 2)
   display.drawPixel(cx + dxs[k] * t / 12, 53 + t, WHITE);
}
void drawCardIcon(uint8_t act, int f);
void drawDropShape(int x, int y) {
 display.fillCircle(x, y, 3, WHITE);
 display.fillTriangle(x, y - 7, x - 3, y - 1, x + 3, y - 1, WHITE);
}
// منوی اصلی: شستشو، دستی، اولترا، مقاومت، نشتی، دبی، شستشوی حرفه‌ای، تک‌انژکتور، کویل، تنظیمات.
enum MenuAct : uint8_t { ACT_CLEAN, ACT_MANUAL, ACT_ULTRA, ACT_RES, ACT_LEAK, ACT_FULL, ACT_UMAX, ACT_SINGLE, ACT_COIL, ACT_SETTINGS, ACT_COUNT };
void drawCardIcon(uint8_t act, int f) {
 switch (act) {
  case ACT_COIL:
   for (int i = 0; i < 4; i++) { int x = 29 + i * 23; display.drawRoundRect(x, 12, 14, 25, 3, WHITE); display.drawFastHLine(x + 3, 18, 8, WHITE); display.drawFastHLine(x + 3, 24, 8, WHITE); display.drawFastHLine(x + 3, 30, 8, WHITE); display.drawFastVLine(x + 7, 37, 8, WHITE); }
   break;
  case ACT_SETTINGS:
   drawGear(50, 29, 11, 8, f * 9);
   drawGear(80, 21, 7, 6, 18 - f * 12);
   break;
  case ACT_CLEAN:
   display.fillCircle(64, 31, 6, WHITE);
   display.fillTriangle(64, 17, 58, 29, 70, 29, WHITE);
   for (int k = 0; k < 8; k++) {
    float a = (f * 14 + k * 45) * DEG;
    int x = 64 + (int)(18 * cosf(a)), y = 27 + (int)(17 * sinf(a));
    if (k < 3) display.fillCircle(x, y, 2, WHITE); else display.drawPixel(x, y, WHITE);
   }
   break;
  case ACT_RES: {
   static const int8_t zx[10] = {18, 34, 40, 50, 60, 70, 80, 90, 94, 110};
   static const int8_t zy[10] = {32, 32, 24, 40, 24, 40, 24, 40, 32, 32};
   for (int i = 0; i < 9; i++) display.drawLine(zx[i], zy[i], zx[i + 1], zy[i + 1], WHITE);
   float u = (f % 24) / 24.0f * 9.0f;
   int sg2 = (int)u; float fr = u - sg2;
   int px = zx[sg2] + (int)((zx[sg2 + 1] - zx[sg2]) * fr), py = zy[sg2] + (int)((zy[sg2 + 1] - zy[sg2]) * fr);
   display.fillCircle(px, py, 2, WHITE);
   display.setTextSize(2); display.setTextColor(WHITE); display.setCursor(58, 6); display.write(0xEA);
   display.setTextSize(1);
  } break;
  case ACT_LEAK: {
   display.fillRect(58, 6, 12, 6, WHITE);
   display.drawFastHLine(54, 12, 20, WHITE);
   display.drawFastHLine(30, 44, 68, WHITE);
   int p = f % 16;
   if (p < 4)       display.fillCircle(64, 14 + p / 2, p / 2 + 1, WHITE);
   else if (p < 12) drawDropShape(64, 14 + (p - 4) * 3);
   else { int r = (p - 11) * 7; display.drawFastHLine(64 - r, 42, 2 * r, WHITE); }
  } break;
  case ACT_MANUAL: {
   display.drawCircle(64, 27, 15, WHITE);
   for (int a = -120; a <= 120; a += 40) {
    float r = (a - 90) * DEG;
    display.drawLine(64 + (int)(15 * cosf(r)), 27 + (int)(15 * sinf(r)), 64 + (int)(19 * cosf(r)), 27 + (int)(19 * sinf(r)), WHITE);
   }
   int ph = f % 24; float t = (ph < 12) ? ph / 12.0f : (24 - ph) / 12.0f;
   float ang = (-120 + 240 * t - 90) * DEG;
   display.drawLine(64, 27, 64 + (int)(11 * cosf(ang)), 27 + (int)(11 * sinf(ang)), WHITE);
   display.fillCircle(64, 27, 2, WHITE);
  } break;
  case ACT_SINGLE: {
   display.fillRect(60, 5, 3, 4, WHITE); display.fillRect(66, 5, 3, 4, WHITE);
   display.drawRect(56, 9, 16, 15, WHITE);
   display.drawRect(60, 24, 8, 4, WHITE);
   display.drawLine(60, 28, 63, 31, WHITE); display.drawLine(68, 28, 65, 31, WHITE);
   int ln = 2 + (f % 6) * 2;
   const int8_t dxs[5] = {-6, -3, 0, 3, 6};
   for (int k = 0; k < 5; k++)
    for (int t = 2; t <= ln; t += 2) display.drawPixel(64 + dxs[k] * t / 12, 33 + t, WHITE);
   int o = (f % 4 < 2) ? 0 : 2;
   int x1 = 42 + o, x2 = 86 - o, y1 = 6 + o, y2 = 44 - o;
   display.drawFastHLine(x1, y1, 6, WHITE);     display.drawFastVLine(x1, y1, 6, WHITE);
   display.drawFastHLine(x2 - 5, y1, 6, WHITE); display.drawFastVLine(x2, y1, 6, WHITE);
   display.drawFastHLine(x1, y2, 6, WHITE);     display.drawFastVLine(x1, y2 - 5, 6, WHITE);
   display.drawFastHLine(x2 - 5, y2, 6, WHITE); display.drawFastVLine(x2, y2 - 5, 6, WHITE);
  } break;
 break;
  case ACT_ULTRA:
   display.fillRect(54, 43, 20, 4, WHITE);
   for (int k = 0; k < 3; k++) {
    int r = (f * 2 + k * 11) % 33;
    if (r > 5) display.drawCircle(64, 46, r, WHITE);
   }
   break;
  case ACT_UMAX: {
   for (int c = 0; c < 3; c++) {
    int x0 = 14 + c * 34;
    display.drawLine(x0, 44, x0 + 22, 12, WHITE);
    display.drawLine(x0 + 22, 12, x0 + 22, 44, WHITE);
    display.drawFastHLine(x0 + 22, 44, 12, WHITE);
   }
   int u = (f * 3) % 102, l = u % 34;
   int y = (l < 22) ? 44 - l * 32 / 22 : 44;
   display.fillCircle(14 + u, y, 3, WHITE);
  } break;
 break;
  case ACT_FULL: {
   for (int d = 180; d >= 0; d -= 3) display.drawPixel(64 + (int)(20 * cosf(d * DEG)), 40 - (int)(20 * sinf(d * DEG)), WHITE);
   for (int d = 180; d >= 0; d -= 15) {
    int r1 = (d < 45) ? 13 : 16;
    display.drawLine(64 + (int)(r1 * cosf(d * DEG)), 40 - (int)(r1 * sinf(d * DEG)), 64 + (int)(20 * cosf(d * DEG)), 40 - (int)(20 * sinf(d * DEG)), WHITE);
   }
   int ang = 20 + (int)(7 * sinf(f * 1.9f));
   display.drawLine(64, 40, 64 + (int)(17 * cosf(ang * DEG)), 40 - (int)(17 * sinf(ang * DEG)), WHITE);
   display.fillCircle(64, 40, 3, WHITE);
  } break;
 }
}
void drawMiniIcon(int8_t kind, int f) {
 if (kind == 0) drawGear(32, 8, 3, 6, f * 15);
 else if (kind == 5) {
  for (int i = 0; i < 4; i++) {
   int h = 2 + (f + i * 3) % 12;
   display.fillRect(25 + i * 4, 14 - h, 3, h, WHITE);
  }
 }
}
uint8_t drawListFrame(const FaImg &title, uint8_t n, uint8_t sel, int8_t icon) {
 display.clearDisplay();
 drawFa(title, 124, 0);
 display.drawFastHLine(0, 15, 128, WHITE);
 uint8_t pages = (n + 2) / 3, page = sel / 3;
 if (pages > 1) {
  drawNum(2, 0, page + 1);
  drawSmall(10, 0, "/");
  drawNum(17, 0, pages);
 }
 if (icon >= 0) drawMiniIcon(icon, (int)(animF % 100000));
 return page * 3;
}
void rowBg(uint8_t row, bool sel) { if (sel) display.fillRect(3, 16 * (row + 1), 125, 16, WHITE); }
static uint8_t bufOld[1024], bufNew[1024];
static bool flipAnimActive = false;
static int8_t flipAnimDir = 1;
static uint8_t flipAnimFrame = 0;
static uint32_t flipAnimLastAt = 0;
// شروع انیمیشن فقط state را تنظیم می‌کند؛ انتقال فریم‌ها در loop انجام می‌شود.
void flipAnimate(int8_t dir) {
 flipAnimDir = dir; flipAnimFrame = 0; flipAnimLastAt = 0; flipAnimActive = true;
}
void flipAnimateTick() {
 if (!flipAnimActive || (uint32_t)(millis() - flipAnimLastAt) < 18U) return;
 flipAnimLastAt = millis();
 uint8_t *b = display.getBuffer();
 if (flipAnimFrame >= 3) {
  memcpy(b, bufNew, 1024); displayFlushMeasured(); flipAnimActive = false; return;
 }
 int s = 40 * (flipAnimFrame + 1);
 for (int pg = 0; pg < 8; pg++) {
  const uint8_t *o = bufOld + pg * 128, *n = bufNew + pg * 128;
  uint8_t *dst = b + pg * 128;
  for (int x = 0; x < 128; x++) {
   if (flipAnimDir > 0) { int sx = x + s; dst[x] = (sx < 128) ? o[sx] : n[sx - 128]; }
   else { int sx = x - s; dst[x] = (sx >= 0) ? o[sx] : n[sx + 128]; }
  }
 }
 int edge = (flipAnimDir > 0) ? 128 - s : s;
 if (edge >= 0 && edge < 128) for (int pg = 0; pg < 8; pg++) b[pg * 128 + edge] = 0xFF;
 displayFlushMeasured(); flipAnimFrame++;
}
enum TestId : uint8_t { TST_FULL, TST_LEAK, TST_CLEAN, TST_MANUAL, TST_ULTRA, TST_SINGLE, TST_UMAX, TST_COUNT };
const FaImg *testNames[TST_COUNT] = {
 &FA_T_FULL, &FA_T_LEAK, &FA_T_CLEAN, &FA_T_MANUAL, &FA_C_ULTRA, &FA_T_SINGLE, &FA_C_ULTRA
};
void drawTestTitle(uint8_t t, int16_t xRight, int16_t y, bool withNum) {
 (void)withNum;
 drawFa(*testNames[t], xRight, y);
}
void profile(uint8_t t, uint32_t el, uint32_t tot, uint32_t &rpm, uint32_t &pulse, bool &inject) {
 inject = true;
 switch (t) {
  case TST_FULL: {
   uint32_t slot = UM_FLOW_MS / 5U;
   uint8_t k = (uint8_t)min((uint32_t)4, (el % UM_FLOW_MS) / slot);
   rpm = UM_FLOW_PROFILE[k].rpm; pulse = UM_FLOW_PROFILE[k].pulse;
  } break;
 break;
  case TST_LEAK:   inject = false; rpm = 0; pulse = 0; break;
  case TST_CLEAN:
   if (el < LEAK_PHASE_MS) { inject = false; rpm = 0; pulse = 0; }
   else {
    uint32_t k = (el - LEAK_PHASE_MS) / CLEAN_STEP_MS;
    if (k >= CLEAN_STEPS) k = CLEAN_STEPS - 1;
    rpm = CLEAN_TABLE[k].rpm;
    pulse = CLEAN_TABLE[k].pulse;
    if (pulse > CLEAN_MAX_PULSE_US) pulse = CLEAN_MAX_PULSE_US;
   }
   break;
  case TST_MANUAL: rpm = man.rpm; pulse = man.pulse; break;
  case TST_ULTRA:  rpm = ULTRA_RPM; pulse = ULTRA_PULSE_US; break;
  case TST_SINGLE: rpm = sg.rpm; pulse = sg.pulse; break;
 break;
  default: rpm = 0; pulse = 0; inject = false;
 }
}
enum ParamId : uint8_t { P_MAN_RPM, P_MAN_PULSE, P_MAN_SEC, P_SG_INJ, P_SG_RPM, P_SG_PULSE, P_SG_SEC, P_UL_SEC, P_CFG_CYL, P_CFG_TIME };
long pGet(uint8_t id) {
 switch (id) {
  case P_MAN_RPM: return man.rpm;   case P_MAN_PULSE: return man.pulse;   case P_MAN_SEC: return man.timeSec;
  case P_SG_INJ: return sg.mask;    case P_SG_RPM: return sg.rpm;         case P_SG_PULSE: return sg.pulse;   case P_SG_SEC: return sg.sec;
  case P_UL_SEC: return ultraSec;   case P_CFG_CYL: return cfg.cyl;       case P_CFG_TIME: return cfg.timeSec;
 }
 return 0;
}
void pRange(uint8_t id, long &mn, long &mx, long &st) {
 switch (id) {
  case P_MAN_RPM:       mn = 300; mx = 6500;  st = 100; break;
  case P_SG_RPM:        mn = 300; mx = 6500;  st = 50;  break;
  case P_MAN_PULSE:     mn = 500; mx = 20000; st = 500; break;
  case P_SG_PULSE:      mn = 500; mx = 20000; st = 100; break;
  case P_MAN_SEC: case P_SG_SEC:                     mn = 10;  mx = 900;   st = 10;  break;
  case P_SG_INJ:   mn = 1;  mx = (1L << cfg.cyl) - 1; st = 1; break;
  case P_UL_SEC:   mn = 10; mx = 1800;       st = 10; break;
  case P_CFG_CYL:  mn = 1;  mx = 4;          st = 1;  break;
  case P_CFG_TIME: mn = 10; mx = 600;        st = 10; break;
  default:         mn = 0;  mx = 100;        st = 1;
 }
}
void pSet(uint8_t id, long v) {
 long mn, mx, st; pRange(id, mn, mx, st);
 if (v < mn) v = mn;
 if (v > mx) v = mx;
 switch (id) {
  case P_MAN_RPM: man.rpm = v; break;     case P_MAN_PULSE: man.pulse = v; break;   case P_MAN_SEC: man.timeSec = v; break;
  case P_SG_INJ: sg.mask = (uint8_t)v & (uint8_t)((1U << cfg.cyl) - 1U); if (!sg.mask) sg.mask = 1; for (uint8_t i = 0; i < cfg.cyl; i++) if (sg.mask & (1U << i)) { sg.inj = i + 1; break; } break;
  case P_SG_RPM: sg.rpm = v; break;         case P_SG_PULSE: sg.pulse = v; break;   case P_SG_SEC: sg.sec = v; break;
  case P_UL_SEC: ultraSec = v; break;     case P_CFG_CYL: cfg.cyl = v; break;       case P_CFG_TIME: cfg.timeSec = v; break;
 }
}

const FaImg *pLabel(uint8_t id) {
 switch (id) {
  case P_MAN_RPM: case P_SG_RPM:       return &FA_L_RPM;
  case P_MAN_PULSE: case P_SG_PULSE: return &FA_L_PULSE;
  case P_MAN_SEC: case P_SG_SEC: case P_UL_SEC: return &FA_C_TIMES;
  case P_SG_INJ:   return &FA_L_INJ;
  case P_CFG_CYL:  return &FA_S_CYL;
  case P_CFG_TIME: return &FA_S_TIME;
  default:         return &FA_C_STEP;
 }
}
bool pIsPulse(uint8_t id) { return id == P_MAN_PULSE || id == P_SG_PULSE; }
const uint8_t SEQ_MAN[3] = { P_MAN_RPM, P_MAN_PULSE, P_MAN_SEC };
const uint8_t SEQ_SG[4]  = { P_SG_INJ, P_SG_RPM, P_SG_PULSE, P_SG_SEC };
const uint8_t SEQ_UL[1]  = { P_UL_SEC };
uint8_t        oneSeq[1] = { 0 };
const uint8_t *wizSeq = SEQ_MAN;
uint8_t        wizLen = 3, wizIdx = 0, wizKind = 1, paramRet = SCR_MAIN;
uint16_t resTenths[4] = {0, 0, 0, 0};
uint8_t  resStatus[4] = {RS_OPEN, RS_OPEN, RS_OPEN, RS_OPEN};
bool     resAllOk = false;
bool     resFromWash = false;
uint32_t resShownAt = 0;
enum ResPhase : uint8_t { RES_PHASE_IDLE = 0, RES_PHASE_DWELL };
static uint8_t resPhase = RES_PHASE_IDLE, resOwner = RES_OWNER_NONE;
static uint8_t resRequestedMask = 0, resNewEnableMask = 0;
static uint8_t resChannel = 0, resOrdinal = 0, resCount = 0, resSampleCount = 0;
static uint16_t resLiveTenths = 0;
static uint32_t resSessionAt = 0, resChannelAt = 0, resSampleAt = 0, resUiAt = 0;
static uint32_t resSampleSumMv = 0;
const FaImg *mainItems[ACT_COUNT] = {
 &FA_T_CLEAN, &FA_T_MANUAL, &FA_C_ULTRA, &FA_T_RES, &FA_T_LEAK, &FA_T_FULL, &FA_C_ULTRA, &FA_T_SINGLE, &FA_T_COIL, &FA_M_SETTINGS
};
const uint8_t cardNum[ACT_COUNT] = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
const int8_t actTest[ACT_COUNT] = { TST_CLEAN, -1, -1, -1, TST_LEAK, TST_FULL, -1, -1, -1, -1 };
const FaImg *setItems[6] = { &FA_S_CYL, &FA_S_TIME, &UM_C_TITLE, &NB_PUMPCTL, &NB_FACTORY, &FA_S_BACK };
const FaImg *rsText[4]   = { &FA_R_OK, &FA_R_BAD, &FA_R_OPEN, &FA_R_SHORT };
void gotoScreen(uint8_t s, int8_t dir) { screen = s; flipDir = dir; dirty = true; }
void moveCard(uint8_t &idx, uint8_t n, int d) {
 idx = (idx + n + (d % (int)n)) % n;
 flipDir = (d > 0) ? 1 : -1;
 dirty = true;
}
void moveSel(uint8_t &idx, uint8_t n, int d) {
 uint8_t before = idx;
 idx = (idx + n + (d % (int)n)) % n;
 if (idx / 3 != before / 3) flipDir = (d > 0) ? 1 : -1;
 dirty = true;
}
void setWizard(uint8_t kind) {
 wizKind = kind;
 if (kind == 1)      { wizSeq = SEQ_MAN; wizLen = 3; }
 else if (kind == 2) { wizSeq = SEQ_SG;  wizLen = 4; sgSelectIdx = 0; if (!sg.mask) sg.mask = 1; }
 else                { wizSeq = SEQ_UL;  wizLen = 1; }
}
void startWizard(uint8_t kind) { setWizard(kind); wizIdx = 0; gotoScreen(SCR_PARAM, 1); }
void wizardResume(uint8_t kind) { setWizard(kind); wizIdx = wizLen - 1; gotoScreen(SCR_PARAM, -1); }
void startOneParam(uint8_t id, uint8_t ret) {
 oneSeq[0] = id; wizSeq = oneSeq; wizLen = 1; wizIdx = 0; wizKind = 0; paramRet = ret;
 gotoScreen(SCR_PARAM, 1);
}
uint32_t leakPhaseMs() {
 if (curTest == TST_CLEAN)  return LEAK_PHASE_MS;
 return 0;
}
uint32_t nextBoundary(uint32_t el) {
 if (curTest == TST_CLEAN) {
  for (uint8_t k = 0; k <= CLEAN_STEPS; k++) {
   uint32_t b = LEAK_PHASE_MS + (uint32_t)k * CLEAN_STEP_MS;
   if (b > el) return b;
  }
  return testTotal;
 }
 return 0;
}
void stepInfo(uint32_t el) {
 runStepTot = 0; runStepNo = 0;
 if (curTest == TST_CLEAN) {
  runStepTot = CLEAN_STEPS;
  if (el >= LEAK_PHASE_MS) { uint32_t k = 1 + (el - LEAK_PHASE_MS) / CLEAN_STEP_MS; runStepNo = (k > CLEAN_STEPS) ? CLEAN_STEPS : k; }
 }
}
enum PrepOwner : uint8_t { PREP_OWNER_NONE = 0, PREP_OWNER_TEST = 1, PREP_OWNER_UMAX = 2 };
bool testPrepActive = false;
uint8_t testPrepStage = 0, testPrepOwner = PREP_OWNER_NONE, testPrepMask = 0, testPrepRunMask = 0, testPrepReturnMode = PM_OFF;
uint32_t testPrepAt = 0, testPrepOpenAt = 0, testPrepDrawAt = 0;
static bool washDrainActive = false, washDrainTimingStarted = false, washDrainResult = false;
static uint8_t washDrainOwner = PREP_OWNER_NONE;
static uint32_t washDrainAt = 0, washDrainDrawAt = 0;
void stopAll() {
 testPrepActive = false; testPrepStage = 0; testPrepOwner = PREP_OWNER_NONE; testPrepMask = 0; testPrepRunMask = 0;
 washDrainActive = false; washDrainTimingStarted = false; washDrainOwner = PREP_OWNER_NONE;
 // ابتدا توان پمپ و ریل قطع می‌شود تا انتظار احتمالی RMT، خاموشی پمپ را عقب نیندازد.
 pumpHardOff();
 digitalWrite(PIN_RAIL, RELAY_OFF);
 injStop();
 injOn = false;
 pumpSaveLast();   // آخرین توان پمپ (فقط اگر تغییر کرده باشد) در حافظه
}
// تخلیه فشار پایان شستشو: پمپ خاموش، پالس با آخرین RPM و Pulse همان مرحله.
bool washDrainStart(uint8_t owner, bool result) {
 if ((owner != PREP_OWNER_TEST && owner != PREP_OWNER_UMAX) ||
     washDrainActive || testPrepActive || resBusy ||
     !injRmtCoreReady || injRmtFault ||
     alarmOverLatch || voltageLowLatch || ntcFaultShutdown || deadTripped) return false;
 uint8_t safeMask = 0;
 uint8_t requested = (uint8_t)(((1U << cfg.cyl) - 1U) & injEnMask & 0x0F); // rail bleed uses every resistance-approved injector, including after a single-injector test
 for (uint8_t i = 0; i < cfg.cyl && i < 4; i++) {
  uint8_t bit = (uint8_t)(1U << i);
  if ((requested & bit) && resStatus[i] == RS_OK && resTenths[i] >= 90 && resTenths[i] <= 170) safeMask |= bit;
 }
 if (!safeMask || !injRmtCoreReady || injRmtFault ||
     alarmOverLatch || voltageLowLatch || ntcFaultShutdown || deadTripped) return false;
 pumpHardOff(); pumpMode = PM_OFF; pumpOfsLock = false;
 injStop(); injOn = false; digitalWrite(PIN_RAIL, RELAY_OFF);
 g_mask = safeMask; injOn = true; injStart();
 washDrainOwner = owner; washDrainResult = result;
 washDrainAt = 0; washDrainDrawAt = 0; washDrainTimingStarted = false; washDrainActive = true;
 return true;
}
void washDrainFinish(bool ok) {
 washDrainActive = false; washDrainTimingStarted = false; washDrainDrawAt = 0;
 pumpHardOff(); injStop(); injOn = false; digitalWrite(PIN_RAIL, RELAY_OFF);
 doneOk = ok;
 if (washDrainOwner == PREP_OWNER_UMAX) { bleSendf("UM_END,%u", ok ? 1 : 0); umNeedsDrain = false; }
 washDrainOwner = PREP_OWNER_NONE;
 testNeedsDrain = false;
 if (ok) { beep(2000, 100); beep(2500, 160); } else beep(700, 200);
 screen = SCR_DONE; flipDir = 0; dirty = true;
}
void drawWashMotion(bool drain);
void washDrainTick(bool back) {
 if (!washDrainActive) return;
 if (back || bleStopPending || !injRmtCoreReady || injRmtFault || !injOn ||
     alarmOverLatch || voltageLowLatch || ntcFaultShutdown || deadTripped) {
  washDrainFinish(false); return;
 }
 if (!washDrainTimingStarted) {
  if (g_run) { washDrainAt = millis(); washDrainTimingStarted = true; }
  else if (!injStartPending) { washDrainFinish(false); return; }
 }
 if (!washDrainDrawAt || (uint32_t)(millis() - washDrainDrawAt) >= 120U) { washDrainDrawAt = millis(); drawWashMotion(true); }
 if (washDrainTimingStarted && (uint32_t)(millis() - washDrainAt) >= 2000U) washDrainFinish(washDrainResult);
}
bool testPrepStart(uint8_t mask, uint8_t returnMode, uint8_t owner) {
 if ((owner != PREP_OWNER_TEST && owner != PREP_OWNER_UMAX) ||
     testPrepActive || washDrainActive || resBusy ||
     !injRmtCoreReady || injRmtFault || !pumpPwmReady ||
     alarmOverLatch || voltageLowLatch || ntcFaultShutdown || deadTripped) return false;
 uint8_t runMask = (uint8_t)(g_mask & injEnMask & 0x0F);
 mask &= (uint8_t)(injEnMask & 0x0F);
 if (!mask || !runMask) return false;
 stopAll();
 testPrepMask = mask; testPrepRunMask = runMask; g_mask = mask;
 for (uint8_t i = 0; i < 4; i++) { pinMode(INJ_PINS[i], OUTPUT); digitalWrite(INJ_PINS[i], LOW); }
 // ریل از ابتدا فعال می‌شود تا رله پیش از بازشدن انژکتورها فرصت وصل‌شدن داشته باشد.
 digitalWrite(PIN_RAIL, RELAY_ON);
 pumpMode = PM_MANUAL; pumpManualPct = 100.0f; pumpPrepFullDuty = true; pumpOfs = 0; pumpOfsLock = true;
 testPrepReturnMode = returnMode; testPrepOwner = owner;
 testPrepAt = millis(); testPrepDrawAt = 0; testPrepStage = 1; testPrepActive = true;
 if (owner == PREP_OWNER_UMAX) umNeedsDrain = true;
 return true;
}
// تکرار خودکار دکمه با نگه داشتن
static bool heldRepeat(Btn &b, uint32_t &tNext) {
 if (btnPressed(b)) { tNext = millis() + 450; return true; }
 if (b.state && millis() > tNext) { tNext = millis() + 120; return true; }
 return false;
}
// در حالت کالیبراسیون خودکار، دکمه‌ها آفست محدود ±30 را تغییر می‌دهند.
// در حالت دستیِ هشدار‌دار، مقدار PWM مستقیماً از 0 تا 100 درصد تنظیم می‌شود.
void pumpButtons() {
 bool up = btnPressed(btnPUp), dn = btnPressed(btnPDn);
 if (!up && !dn) return;
 if (!pumpCtl) { beep(800, 20); return; } // کنترل خاموش = فرمان ثابت 100%
 if (pumpManualFallbackActive() && pumpMode != PM_OFF &&
     pumpMode != PM_MANUAL && pumpMode != PM_LEAKCAL) {
  float next = pumpFallbackPct + (up ? PUMP_FALLBACK_STEP : 0.0f) -
               (dn ? PUMP_FALLBACK_STEP : 0.0f);
  next = constrain(next, 0.0f, 100.0f);
  if (fabsf(next - pumpFallbackPct) > 0.01f) {
   pumpFallbackPct = next; pumpOfs = 0; beep(2400, 8);
  } else beep(800, 20);
  lastSig = 0xFFFFFFFF; dirty = true;
  return; // در حالت دستی قفل آفست مراحل نباید تنظیم 0..100 را مسدود کند.
 }
 if (pumpOfsLock) { beep(800, 20); return; }
 int o = (int)pumpOfs + (up ? PUMP_OFS_STEP : 0) - (dn ? PUMP_OFS_STEP : 0);
 o = constrain(o, -(int)PUMP_OFS_MAX, (int)PUMP_OFS_MAX);
 if (o != pumpOfs) { pumpOfs = (int8_t)o; beep(2400, 8); } else beep(800, 20);
 lastSig = 0xFFFFFFFF; dirty = true;
}
void drawMeasuring(uint8_t idx, uint8_t ord, uint8_t cnt, uint16_t tenths, uint32_t elapsed) {
 display.clearDisplay();
 display.cp437(true);
 drawFaCenter(FA_M_MEAS, 0);
 drawNum(118, 20, idx + 1);
 drawFa(FA_L_INJ, 116, 20);
 drawNum1(10, 20, tenths);
 display.setTextSize(1); display.setTextColor(WHITE);
 display.setCursor(10 + num1Width(tenths) + 2, 24); display.write(0xEA);
 uint32_t part = (elapsed > RES_DWELL_MS) ? RES_DWELL_MS : elapsed;
 int w = (int)(100UL * ((uint32_t)ord * RES_DWELL_MS + part) / ((uint32_t)cnt * RES_DWELL_MS));
 display.drawRect(14, 46, 100, 10, WHITE);
 display.fillRect(14, 46, w, 10, WHITE);
}
// موتور تست مقاومت: هر tick فقط یک نمونه/مرحله انجام می‌دهد؛ هیچ حلقه‌ی انتظار یا delay ندارد.
bool resStart(uint8_t mask, uint8_t owner) {
 const uint8_t full = (uint8_t)((1U << cfg.cyl) - 1U);
 mask &= (uint8_t)(full & 0x0F);
 if (!mask || resBusy || owner == RES_OWNER_NONE || owner > RES_OWNER_CAL) return false;
 if (alarmOverLatch || voltageLowLatch || ntcFaultShutdown || deadTripped || injRmtFault) return false;

 stopAll();
 if (injRmtFault) return false;

 resAbort = false;
 resBusy = true;
 resMeasured = false;
 resAllOk = true;
 resOwner = owner;
 resPhase = RES_PHASE_DWELL;
 resRequestedMask = mask;
 resNewEnableMask = 0;
 resCount = (uint8_t)__builtin_popcount(mask);
 resOrdinal = 0;
 resSampleCount = 0;
 resSampleSumMv = 0;
 resSessionAt = millis();
 resChannelAt = resSessionAt;
 resSampleAt = 0;
 resUiAt = 0;
 resLiveTenths = 0;

 injEnMask &= (uint8_t)~mask; // لغو مجوز قبلی پیش از شروع؛ هیچ مسیر خطایی آن را برنمی‌گرداند.
 for (uint8_t i = 0; i < 4; i++) {
  if (mask & (1U << i)) { resTenths[i] = 0; resStatus[i] = RS_OPEN; }
  pinMode(INJ_PINS[i], OUTPUT);
  digitalWrite(INJ_PINS[i], LOW);
 }
 resChannel = 0;
 while (resChannel < cfg.cyl && !(mask & (1U << resChannel))) resChannel++;
 if (resChannel >= cfg.cyl) {
  resBusy = false; resPhase = RES_PHASE_IDLE; resOwner = RES_OWNER_NONE;
  return false;
 }
 digitalWrite(INJ_PINS[resChannel], HIGH);

 if (owner == RES_OWNER_COIL) { screen = SCR_COIL; flipDir = 0; }
 else if (owner == RES_OWNER_UMAX) { screen = SCR_UMAX; flipDir = 0; }
 else { screen = SCR_RES; flipDir = 0; }
 dirty = true;
 return true;
}
bool resCancel(uint8_t owner) {
 if (!resBusy || resOwner != owner) return false;
 resAbort = true;
 return true;
}
uint8_t resCurrentOwner() { return resOwner; }
static bool resAdvanceChannel() {
 digitalWrite(INJ_PINS[resChannel], LOW);
 for (uint8_t i = (uint8_t)(resChannel + 1U); i < cfg.cyl; i++) {
  if (resRequestedMask & (1U << i)) {
   resChannel = i;
   resOrdinal++;
   resChannelAt = millis();
   resSampleAt = 0;
   resSampleCount = 0;
   resSampleSumMv = 0;
   resLiveTenths = 0;
   resPhase = RES_PHASE_DWELL;
   digitalWrite(INJ_PINS[resChannel], HIGH);
   return true;
  }
 }
 return false;
}
static void resComplete(bool ok);

void sendRes(uint8_t phase, uint8_t mask);
// آزمون مستقل سلامت سیم‌پیچ: اندازه‌گیری اولیه، دو پله تحریک گروهی و اندازه‌گیری مجدد تکی.
static const uint32_t COIL_TEST_STAGE_MS = 10000; // هر پله 10 ثانیه
static bool coilTaskActive = false, coilPulseActive = false, coilPulseAborted = false;
static volatile bool coilCancelRequested = false;
static uint8_t coilTaskStage = 0, coilTaskMask = 0, coilTaskPct = 0;
static uint32_t coilPulseAt = 0, coilPulseDrawAt = 0, coilStageOffAt = 0;
static bool coilStageSettling = false;
static const uint32_t COIL_SETTLE_MS = 250;
static bool coilPulseStart(uint8_t mask, uint32_t pulseUs, uint8_t pct, uint32_t rpm) {
 // قفل ایمنی مستقل: فقط کانال‌های مجاز با نتیجه RS_OK و مقاومت 9.0 تا 17.0 اهم پالس می‌گیرند.
 uint8_t safeMask = 0;
 for (uint8_t i = 0; i < cfg.cyl && i < 4; i++) {
  uint8_t bit = (uint8_t)(1U << i);
  if ((mask & injEnMask & bit) && resStatus[i] == RS_OK && resTenths[i] >= 90 && resTenths[i] <= 170) safeMask |= bit;
 }
 mask &= safeMask;
 if (!mask) return false;
 stopAll(); pumpMode = PM_OFF; pumpHardOff();
 g_mask = mask; g_rpm = rpm; g_pulseUs = pulseUs;
 injOn = true; injStart();
 if (injRmtFault || (!g_run && !injStartPending)) { injOn = false; injStop(); digitalWrite(PIN_RAIL, RELAY_OFF); return false; }
 coilTaskMask = mask; coilTaskPct = pct; coilPulseAt = millis(); coilPulseDrawAt = 0;
 coilPulseActive = true; coilPulseAborted = false; coilStageSettling = false; dirty = true;
 return true;
}
static void drawCoilProgress() {
 display.clearDisplay(); drawFaCenter(FA_T_COIL, 0); display.drawFastHLine(0, 15, 128, WHITE);
 drawSmall(4, 20, coilTaskPct == 40 ? "DUTY 40%" : (coilTaskPct == 60 ? "DUTY 60%" : "DUTY 80%"));
 uint32_t elapsed = min((uint32_t)(millis() - coilPulseAt), COIL_TEST_STAGE_MS);
 int w = (int)(100UL * elapsed / COIL_TEST_STAGE_MS);
 display.drawRect(14, 43, 100, 9, WHITE); display.fillRect(15, 44, min(w, 98), 7, WHITE);
 drawSmall(4, 54, "BACK = CANCEL");
}
static bool coilPulseTick() {
 if (!coilPulseActive) return true;
 bool back = btnPressed(btnBack) || blePressBack; blePressBack = false;
 if (coilCancelRequested || bleStopPending || back || injRmtFault || (!g_run && !injStartPending) || !injOn ||
     alarmOverLatch || voltageLowLatch || ntcFaultShutdown || deadTripped) {
  coilPulseAborted = true; coilPulseActive = false;
  injStop(); injOn = false; pumpHardOff(); digitalWrite(PIN_RAIL, RELAY_OFF);
  return true;
 }
 uint32_t now = millis();
 if ((uint32_t)(now - coilPulseAt) >= COIL_TEST_STAGE_MS) {
  coilPulseActive = false; injStop(); injOn = false; pumpHardOff(); digitalWrite(PIN_RAIL, RELAY_OFF);
  coilStageOffAt = millis(); coilStageSettling = true;
  dirty = true; return true;
 }
 if (!coilPulseDrawAt || (uint32_t)(now - coilPulseDrawAt) >= 120U) {
  coilPulseDrawAt = now; dirty = true;
 }
 return false;
}
static void coilTaskFail() {
 coilPulseActive = false; coilTaskActive = false; coilCancelRequested = false; bleStopPending = false;
 injStop(); injOn = false; pumpHardOff(); digitalWrite(PIN_RAIL, RELAY_OFF);
 resFromWash = false; gotoScreen(SCR_MAIN, -1); beep(700, 250);
}
static void coilResultFinish() {
 resAllOk = true;
 for (uint8_t i = 0; i < cfg.cyl; i++) if (resStatus[i] != RS_OK) resAllOk = false;
 sendRes(0, (uint8_t)((1U << cfg.cyl) - 1U));
 resFromWash = false;
 coilTaskActive = false;
 coilCancelRequested = false;
 screen = SCR_RES; flipDir = 1; dirty = true;
}
static void coilResistanceComplete(bool ok) {
 if (!coilTaskActive) return;
 if (!ok) { coilTaskFail(); return; }
 const uint8_t configuredMask = (uint8_t)((1U << cfg.cyl) - 1U);
 if (coilTaskStage == 0) {
  coilTaskMask = (uint8_t)(injEnMask & configuredMask);
  if (!coilTaskMask) {
   resAllOk = false;
   coilResultFinish();
   return;
  }
  coilTaskStage = 1;
  if (!coilPulseStart(coilTaskMask, 16000, 40, 3000)) coilTaskFail();
  return;
 }
 if (coilTaskStage == 1) {
  coilTaskMask &= injEnMask;
  if (!coilTaskMask) { coilTaskStage = 4; coilResultFinish(); return; }
  coilTaskStage = 2;
  if (!coilPulseStart(coilTaskMask, 18000, 60, 4000)) coilTaskFail();
  return;
 }
 if (coilTaskStage == 2) {
  coilTaskMask &= injEnMask;
  if (!coilTaskMask) { coilTaskStage = 4; coilResultFinish(); return; }
  coilTaskStage = 3;
  if (!coilPulseStart(coilTaskMask, 19200, 80, 5000)) coilTaskFail();
  return;
 }
 if (coilTaskStage == 3 || coilTaskStage == 4) coilResultFinish();
}
void coilHealthRun() {
 const uint8_t configuredMask = (uint8_t)((1U << cfg.cyl) - 1U);
 if (alarmOverLatch || voltageLowLatch || ntcFaultShutdown || deadTripped || !injRmtCoreReady || injRmtFault || coilTaskActive || resBusy) { beep(600, 300); return; }
 resFromWash = false; coilCancelRequested = false;
 coilTaskStage = 0; coilTaskActive = true; coilTaskMask = configuredMask;
 screen = SCR_COIL; flipDir = 0; dirty = true;
 if (!resStart(configuredMask, RES_OWNER_COIL)) { coilTaskFail(); return; }
}
void coilHealthTick() {
 if (!coilTaskActive) return;
 if (coilCancelRequested || bleStopPending || injRmtFault || alarmOverLatch ||
     voltageLowLatch || ntcFaultShutdown || deadTripped) {
  if (resBusy && resCurrentOwner() == RES_OWNER_COIL) { resAbort = true; return; }
  coilTaskFail();
  return;
 }
 if (resBusy && resCurrentOwner() == RES_OWNER_COIL) return;
 if (coilPulseActive) {
  if (!coilPulseTick()) return;
  if (coilPulseAborted) { coilTaskFail(); return; }
  return;
 }
 if (coilStageSettling) {
  if ((uint32_t)(millis() - coilStageOffAt) < COIL_SETTLE_MS) return;
  coilStageSettling = false;
  if (!resStart(coilTaskMask, RES_OWNER_COIL)) coilTaskFail();
 }
}

void launchTest() {
 washStopBeepActive = false;
 pumpFallbackPct = PUMP_DEF_WORK; // هر آزمون جدیدِ حالت دستی از 50% شروع می‌شود.
 if (startBlocked()) { gotoScreen(SCR_MAIN, -1); return; }
 if (!resMeasured) { beep(600, 300); gotoScreen(SCR_MAIN, -1); return; }
 if (curTest == TST_LEAK && pumpCtl && pumpAutoCalibrationReady() &&
     (!leak5BarCalibrated || leak5BarDuty > cset.pctMax)) { beep(600, 350); gotoScreen(SCR_MAIN, -1); return; }
 if (curTest == TST_CLEAN)       testTotal = CLEAN_TOTAL_MS;
 else if (curTest == TST_LEAK)   testTotal = LEAK_TOTAL_MS;
 else if (curTest == TST_MANUAL) testTotal = (uint32_t)man.timeSec * 1000UL;
 else if (curTest == TST_ULTRA)  testTotal = (uint32_t)ultraSec * 1000UL;
 else if (curTest == TST_SINGLE) testTotal = (uint32_t)sg.sec * 1000UL;
 else                            testTotal = (uint32_t)cfg.timeSec * 1000UL;
 g_mask = (curTest == TST_SINGLE) ? sg.mask : (uint8_t)((1 << cfg.cyl) - 1);
 g_mask = (uint8_t)(g_mask & injEnMask);   // فقط انژکتورهایی که تست مقاومت اجازه داده (قطع، اتصال کوتاه یا ردشده پالس نمی‌گیرند و پمپ مصرفشان را حساب نمی‌کند)
 if (g_mask == 0) { beep(600, 400); gotoScreen(SCR_MAIN, -1); return; }
 injOn = false;
 beep(1800, 80);
 pumpOfs = 0; pumpOfsLock = true;
 uint8_t returnMode = PM_OFF;
 if (curTest == TST_LEAK) returnMode = PM_LEAK5;
 else if (curTest != TST_ULTRA) {
  uint32_t r0, p0; bool i0;
  profile(curTest, 0, testTotal, r0, p0, i0);
  returnMode = i0 ? PM_WORK : PM_LEAK;
 }
 testNeedsDrain = (curTest != TST_ULTRA);
 bool needsPurge = (curTest == TST_CLEAN || curTest == TST_LEAK);
 if (needsPurge) {
  uint8_t purgeMask = (uint8_t)(((1U << cfg.cyl) - 1U) & injEnMask);
  if (!testPrepStart(purgeMask, returnMode, PREP_OWNER_TEST)) { beep(600, 400); gotoScreen(SCR_MAIN, -1); return; }
  testStart = 0;
 } else {
  pumpMode = (curTest == TST_ULTRA) ? (uint8_t)PM_OFF : returnMode;
  if (curTest != TST_ULTRA) pumpPrime();
  testStart = millis();
 }
 lastSig = 0xFFFFFFFF;
 screen = SCR_RUN; flipDir = 0; dirty = true;
}
void beginTest() {
 // تست نشتی عمداً تست مقاومت جدید اجرا نمی‌کند؛ فقط به مجوز قبلیِ انژکتورهای سالم نیاز دارد.
 if (curTest == TST_LEAK) {
  uint8_t expected = (uint8_t)((1U << cfg.cyl) - 1U);
  if ((pumpCtl && pumpAutoCalibrationReady() && (!leak5BarCalibrated || leak5BarDuty > cset.pctMax)) ||
       !resMeasured || !(injEnMask & expected)) {
   beep(600, 400); resFromWash = false; gotoScreen(SCR_MAIN, -1); return;
  }
  resFromWash = false;
  launchTest();
  return;
 }
 // همه‌ی مسیرهای دیگر از یک تست مقاومت غیرمسدودکننده عبور می‌کنند.
 resFromWash = false;
 if (!resStart((uint8_t)((1U << cfg.cyl) - 1U), RES_OWNER_TEST)) {
  gotoScreen(SCR_MAIN, -1);
 }
}
void pauseRun(uint32_t el) {
 testNeedsDrain = testNeedsDrain || pumpMode != PM_OFF || pumpCur > 0.5f;
 lastEl = el;
 pausedAt = millis();
 stopAll();
 if (testNeedsDrain && curTest != TST_ULTRA) digitalWrite(PIN_RAIL, RELAY_ON);
 beep(1200, 60);
 pauseBeepAt = millis();
 screen = SCR_PAUSE; flipDir = 0; dirty = true;
}

void resumeRun() {
 washStopBeepActive = false;
 if (curTest != TST_ULTRA) {
  uint32_t r0, p0; bool i0;
  profile(curTest, lastEl, testTotal, r0, p0, i0);
  pumpMode = (curTest == TST_LEAK && lastEl < LEAK_PUMP_ON_MS) ? PM_LEAK5 : (i0 ? PM_WORK : PM_OFF);
  pumpOfsLock = (curTest == TST_LEAK);
  if (pumpMode != PM_OFF) pumpPrime();
 }
 testStart += millis() - pausedAt;
 injOn = false;
 lastSig = 0xFFFFFFFF;
 beep(1800, 60);
 screen = SCR_RUN; flipDir = 0; dirty = false;
}
void finishTest(bool ok, uint32_t elMs) {
 (void)elMs;
 bool needDrain = testNeedsDrain || pumpMode != PM_OFF || pumpCur > 0.5f || testPrepActive;
 if (!ok && curTest != TST_ULTRA) washStopBeepActive = true;
 stopAll();
 if (curTest != TST_ULTRA && needDrain && washDrainStart(PREP_OWNER_TEST, ok)) {
  screen = SCR_RUN; flipDir = 0; dirty = true; return;
 }
 testNeedsDrain = false;
 doneOk = ok;
 if (ok) { beep(2000, 100); beep(2500, 160); } else beep(700, 200);
 screen = SCR_DONE; flipDir = 0; dirty = true;
}
void drawMain() {
 display.clearDisplay();
 drawCardIcon(mainIdx, (int)(animF % 100000));
 display.fillRect(0, 47, 128, 17, BLACK);
 display.drawFastHLine(20, 47, 88, WHITE);
 const FaImg &t = *mainItems[mainIdx];
 if (mainIdx == ACT_UMAX) {
  drawFaCenter(UM_TITLE, 48);
 } else if (mainIdx == ACT_ULTRA) {
  drawSmall(28, 53, "ULTRASONIC");
 } else if (cardNum[mainIdx]) {
  int xr = 64 + (t.w + 8) / 2 - 1;
  drawFa(t, xr, 48);
  drawNum(xr - t.w - 6, 48, cardNum[mainIdx]);
 } else drawFaCenter(t, 48);
 int x0 = 64 - (ACT_COUNT - 1) * 4;
 for (uint8_t i = 0; i < ACT_COUNT; i++) {
  int x = x0 + i * 8;
  if (i == mainIdx) display.fillRect(x - 2, 1, 5, 3, WHITE); else display.drawPixel(x, 2, WHITE);
 }
 if (bleConnected) {
  display.setTextSize(1); display.setTextColor(WHITE);
  display.setCursor(0, 0); display.print("B");
 }
 int nudge = (animF % 8 < 4) ? 0 : 1;
 display.fillTriangle(3 + nudge, 26, 8 + nudge, 22, 8 + nudge, 30, WHITE);
 display.fillTriangle(124 - nudge, 26, 119 - nudge, 22, 119 - nudge, 30, WHITE);
}
void drawParam() {
 display.clearDisplay();
 uint8_t id = wizSeq[wizIdx];
 long v = pGet(id), mn, mx, st; pRange(id, mn, mx, st);
 if (id == P_SG_INJ) {
  drawSmall(4, 8, "SELECT CYLINDERS");
  for (uint8_t i = 0; i < cfg.cyl; i++) {
   int x = 12 + i * 28;
   if (i == sgSelectIdx) display.drawCircle(x + 7, 31, 12, WHITE);
   if (sg.mask & (1U << i)) display.fillCircle(x + 7, 31, 7, WHITE);
   drawNum(x + 3, 48, i + 1, WHITE);
  }
  drawSmall(4, 56, "HOLD OK = NEXT");
  return;
 }
 if (wizLen > 1) {
  int x0 = 64 - (wizLen - 1) * 4;
  for (uint8_t i = 0; i < wizLen; i++) {
   int x = x0 + i * 8;
   if (i == wizIdx) display.fillRect(x - 2, 1, 5, 3, WHITE); else display.drawPixel(x, 2, WHITE);
  }
 }
 bool ms = pIsPulse(id);
 int w = ms ? big1Width(usToTenthsMs(v)) : numWidth(v) * 2;
 int x = (128 - w) / 2 - (ms ? 8 : 0);
 if (ms) drawNum1Big(x, 7, usToTenthsMs(v)); else drawNumBig(x, 7, v);
 if (ms) drawSmall(x + w + 3, 22, "ms");
 int nudge = (animF % 8 < 4) ? 0 : 1;
 display.fillTriangle(3 + nudge, 23, 8 + nudge, 19, 8 + nudge, 27, WHITE);
 display.fillTriangle(124 - nudge, 23, 119 - nudge, 19, 119 - nudge, 27, WHITE);
 display.drawFastHLine(14, 42, 100, WHITE);
 int kx = 14 + (int)((v - mn) * 100 / ((mx > mn) ? (mx - mn) : 1));
 display.fillRect(kx - 2, 39, 5, 7, WHITE);
 display.drawFastHLine(20, 47, 88, WHITE);
 drawFaCenter(*pLabel(id), 48);
}
// ===================== ظاهر کارتی (ورقه‌ای) تنظیمات و کالیبراسیون =====================
void drawCardChrome(uint8_t idx, uint8_t n) {
 display.fillRect(0, 47, 128, 17, BLACK);
 display.drawFastHLine(20, 47, 88, WHITE);
 int x0 = 64 - (n - 1) * 4;
 for (uint8_t i = 0; i < n; i++) {
  int x = x0 + i * 8;
  if (i == idx) display.fillRect(x - 2, 1, 5, 3, WHITE); else display.drawPixel(x, 2, WHITE);
 }
 int nudge = (animF % 8 < 4) ? 0 : 1;
 display.fillTriangle(3 + nudge, 26, 8 + nudge, 22, 8 + nudge, 30, WHITE);
 display.fillTriangle(124 - nudge, 26, 119 - nudge, 22, 119 - nudge, 30, WHITE);
}
void drawCardTitle(const FaImg &t) { drawFaCenter(t, 48); }
void drawCardTitleNum(const FaImg &t, long num) {
 int nw = numWidth(num), total = nw + 4 + t.w, left = 64 - total / 2;
 drawNum(left, 48, num);
 drawFa(t, left + total - 1, 48);
}
void drawCardTitleNum1(const FaImg &t, uint16_t tenths) {
 int nw = num1Width(tenths), total = nw + 4 + t.w, left = 64 - total / 2;
 drawNum1(left, 48, tenths);
 drawFa(t, left + total - 1, 48);
}
void drawSetIcon(uint8_t i, int f) {
 switch (i) {
  case 0: {   // سیلندرها
   int n = cfg.cyl, w = 14, g = 5, tot = n * w + (n - 1) * g, x0 = 64 - tot / 2;
   for (int k = 0; k < n; k++) {
    int x = x0 + k * (w + g);
    display.drawRect(x, 10, w, 30, WHITE);
    int ph = (f + k * 4) % 16, hg = (ph < 8) ? ph : 16 - ph;
    display.fillRect(x + 2, 14 + hg, w - 4, 8, WHITE);
    display.drawFastVLine(x + w / 2, 22 + hg, 18 - hg, WHITE);
   }
   display.drawFastHLine(x0 - 3, 42, tot + 6, WHITE);
  } break;
  case 1: {   // ساعت
   display.drawCircle(64, 25, 19, WHITE);
   for (int a = 0; a < 12; a++) {
    float r = a * 30 * DEG;
    display.drawLine(64 + (int)(16 * sinf(r)), 25 - (int)(16 * cosf(r)), 64 + (int)(19 * sinf(r)), 25 - (int)(19 * cosf(r)), WHITE);
   }
   float am = f * 18 * DEG, ah = f * 1.5f * DEG;
   display.drawLine(64, 25, 64 + (int)(15 * sinf(am)), 25 - (int)(15 * cosf(am)), WHITE);
   display.drawLine(64, 25, 64 + (int)(9 * sinf(ah)), 25 - (int)(9 * cosf(ah)), WHITE);
   display.fillCircle(64, 25, 2, WHITE);
  } break;
  case 4: {   // گیج کالیبراسیون
   for (int d = 180; d >= 0; d -= 3) display.drawPixel(64 + (int)(22 * cosf(d * DEG)), 40 - (int)(22 * sinf(d * DEG)), WHITE);
   for (int d = 180; d >= 0; d -= 30) {
    display.drawLine(64 + (int)(17 * cosf(d * DEG)), 40 - (int)(17 * sinf(d * DEG)), 64 + (int)(22 * cosf(d * DEG)), 40 - (int)(22 * sinf(d * DEG)), WHITE);
   }
   int ang = 90 + (int)(65 * sinf(f * 0.25f));
   display.drawLine(64, 40, 64 + (int)(18 * cosf(ang * DEG)), 40 - (int)(18 * sinf(ang * DEG)), WHITE);
   display.fillCircle(64, 40, 3, WHITE);
  } break;
  case 6: {   // کنترل پمپ: پروانه‌ی چرخان (کنترل خاموش = ثابت با خط ضربدر)
   display.drawCircle(64, 24, 16, WHITE);
   display.fillCircle(64, 24, 3, WHITE);
   int ang = pumpCtl ? f * 25 : 0;
   for (int k = 0; k < 3; k++) {
    float a = (ang + k * 120) * DEG;
    display.drawLine(64, 24, 64 + (int)(13 * cosf(a)), 24 + (int)(13 * sinf(a)), WHITE);
   }
   display.drawFastHLine(30, 24, 18, WHITE); display.drawFastHLine(80, 24, 18, WHITE);
   if (!pumpCtl) { display.drawLine(44, 6, 84, 42, WHITE); display.drawLine(45, 6, 85, 42, WHITE); }
  } break;
  case 7: {   // تنظیمات کارخانه: سطل زباله با درب بازشونده
   int o = (f % 10 < 5) ? 0 : 3;
   display.drawRect(50, 18, 28, 26, WHITE);
   for (int x = 57; x <= 71; x += 7) display.drawFastVLine(x, 22, 18, WHITE);
   display.drawFastHLine(46, 14 - o, 36, WHITE);
   display.drawFastHLine(58, 11 - o, 12, WHITE);
   display.drawFastVLine(58, 11 - o, 3, WHITE); display.drawFastVLine(69, 11 - o, 3, WHITE);
  } break;
  default: {   // بازگشت
   int o = (f % 8 < 4) ? 0 : 3;
   display.fillTriangle(40 + o, 25, 62 + o, 8, 62 + o, 42, WHITE);
   display.fillRect(62 + o, 18, 28, 14, WHITE);
  } break;
 }
}
void drawCardTitleState(const FaImg &t, const FaImg &st) {
 int total = t.w + 8 + st.w, left = 64 - total / 2;
 drawFa(st, left + st.w - 1, 48);
 drawFa(t, left + total - 1, 48);
}
const uint8_t SET_N = 6;   // 0 سیلندر | 1 زمان | 2 کنترل پمپ | 3 کالیبراسیون | 4 تنظیمات کارخانه | 5 بازگشت
void drawSettings() {
 display.clearDisplay();
 static const uint8_t icn[SET_N] = {0, 1, 6, 4, 7, 5};
 drawSetIcon(icn[setIdx], (int)(animF % 100000));
 drawCardChrome(setIdx, SET_N);
 switch (setIdx) {
  case 0:  drawCardTitleNum(FA_S_CYL, cfg.cyl); break;
  case 1:  drawCardTitleNum(FA_S_TIME, cfg.timeSec); break;
  case 2:  drawCardTitleState(NB_PUMPCTL, pumpCtl ? FA_V_ON : NB_OFF); break;
  case 3:  drawCardTitle(UM_C_TITLE); break;
  case 4:  drawCardTitle(NB_FACTORY); break;
  default: drawCardTitle(FA_S_BACK); break;
 }
}
// تنظیمات کارخانه: نگه داشتن OK به مدت 2 ثانیه کالیبراسیون را پاک می‌کند
static bool facMessageActive = false;
static bool facMessageOk = true;
static uint32_t facMessageAt = 0;
void drawFactory() {
 display.clearDisplay();
 if (facMessageActive) {
  drawFaCenter(facMessageOk ? NB_CLRD : NB_CLRQ, 24);
  return;
 }
 drawFaCenter(NB_CLRQ, 4);
 drawFaCenter(NB_HOLD, 24);
 display.drawRect(14, 46, 100, 10, WHITE);
 if (facHold && facArmed) {
  int p = (int)((millis() - facHold) * 98UL / 2000UL);
  if (p > 98) p = 98;
  if (p > 0) display.fillRect(15, 47, p, 8, WHITE);
 }
}
// ===================== صفحه‌های جدید: رمز، کالیبراسیون روی دستگاه، چک سریع، تست افت فشار، هشدار =====================
int num2Width(int v100) { if (v100 < 0) v100 = -v100; return numWidth(v100 / 100) + 3 + 2 * FA_DIGIT_W; }
void drawNum2(int16_t x, int16_t y, int v100, uint16_t col = WHITE) {   // دو رقم اعشار (فشار bar)
 if (v100 < 0) { display.fillRect(x, y + 8, 4, 2, col); x += 6; v100 = -v100; }
 drawNum(x, y, v100 / 100, col); x += numWidth(v100 / 100);
 display.fillRect(x + 1, y + 9, 2, 2, col); x += 3;
 drawNum(x, y, (v100 % 100) / 10, col); drawNum(x + FA_DIGIT_W, y, v100 % 10, col);
}
// ---- رمز
enum { PA_NONE = 0, PA_CAL, PA_FAC, PA_PUMPCTL };
uint8_t pinStage = 0, pinAction = PA_NONE, pinCur = 0, pinLen = 0, pinMsg = 0;
char pinBuf[8], pinFirst[8];
uint32_t pinMsgAt = 0;
void runPinAction(uint8_t a) {
 if (a == PA_CAL) { calStage = 0; calMenu = 0; gotoScreen(SCR_CAL, 1); }
 else if (a == PA_FAC) { facHold = 0; facArmed = false; gotoScreen(SCR_FACTORY, 1); }
 else if (a == PA_PUMPCTL) {
  pumpCtl = !pumpCtl; pumpFallbackPct = PUMP_DEF_WORK; pumpOfs = 0;
  saveCfg(); beep(pumpCtl ? 2600 : 1100, 40); gotoScreen(SCR_SETTINGS, 0);
 }
 else gotoScreen(SCR_SETTINGS, -1);
}
void startPinFlow(uint8_t action) {
 if (authOk(0)) { authTouch(0); runPinAction(action); return; }
 pinAction = action; pinStage = pinIsSet() ? 0 : 1; pinLen = 0; pinCur = 0; pinBuf[0] = 0; pinMsg = 0;
 gotoScreen(SCR_PIN, 1);
}
void pinUiLoop(int d, bool ok, bool back) {
 if (pinLockLeftSec()) { dirty = true; if (back || ok) { beep(1500, 20); gotoScreen(SCR_SETTINGS, -1); } return; }
 if (d) { pinCur = (uint8_t)((pinCur + 11 + (d % 11)) % 11); dirty = true; }
 if (pinMsg && millis() - pinMsgAt > 1500) { pinMsg = 0; dirty = true; }
 if (ok) {
  if (pinCur < 10) { if (pinLen < 6) { pinBuf[pinLen++] = (char)('0' + pinCur); pinBuf[pinLen] = 0; pinCur = 0; beep(2200, 10); dirty = true; } }
  else {
   if (!pinValidFormat(pinBuf, pinStage == 0 ? 4 : PIN_MIN_TECH)) { pinMsg = 1; pinMsgAt = millis(); beep(600, 150); pinLen = 0; pinBuf[0] = 0; dirty = true; }
   else if (pinStage == 0) {
    uint8_t lv = 0, r = pinTry(pinBuf, &lv);
    if (r == 0 && lv == AUTH_TECH) { authGrant(AUTH_DEV, AUTH_TECH); beep(2200, 60); runPinAction(pinAction); }   // صفحه‌ی دستگاه فقط رمز تکنسین را می‌پذیرد
    else { pinMsg = 1; pinMsgAt = millis(); beep(600, 250); }
    pinLen = 0; pinBuf[0] = 0; dirty = true;
   } else if (pinStage == 1) { strcpy(pinFirst, pinBuf); pinStage = 2; pinLen = 0; pinBuf[0] = 0; dirty = true; beep(2200, 30); }
   else {
    if (!strcmp(pinFirst, pinBuf) && pinStore(pinBuf, AUTH_TECH)) { authGrant(AUTH_DEV, AUTH_TECH); beep(2200, 60); runPinAction(pinAction); }
    else { pinMsg = 1; pinMsgAt = millis(); beep(600, 250); pinStage = 1; pinLen = 0; pinBuf[0] = 0; dirty = true; }
   }
  }
 }
 if (back) {
  if (pinLen > 0) { pinBuf[--pinLen] = 0; dirty = true; beep(1500, 10); }
  else { beep(1500, 20); gotoScreen(SCR_SETTINGS, -1); }
 }
}
void drawPin() {
 display.clearDisplay();
 const FaImg &t = (pinStage == 0) ? NC_PIN : (pinStage == 1) ? NC_PIN_NEW : NC_PIN_REP;
 drawFa(t, 124, 0);
 display.drawFastHLine(0, 15, 128, WHITE);
 if (pinLockLeftSec()) { drawFaCenter(NC_PIN_LOCK, 20); drawNum(58, 40, pinLockLeftSec()); return; }
 if (pinMsg) { drawFaCenter(NC_PIN_BAD, 20); return; }
 int x0 = 64 - (int)pinLen * 5;
 for (uint8_t i = 0; i < pinLen; i++) display.fillCircle(x0 + i * 10 + 3, 22, 3, WHITE);
 if (pinLen == 0) display.drawFastHLine(54, 24, 20, WHITE);
 if (pinCur < 10) drawNumBig(58, 30, pinCur);
 else { display.drawLine(52, 46, 60, 56, WHITE); display.drawLine(53, 46, 61, 56, WHITE); display.drawLine(61, 56, 76, 32, WHITE); display.drawLine(62, 56, 77, 32, WHITE); }
 int nudge = (animF % 8 < 4) ? 0 : 1;
 display.fillTriangle(3 + nudge, 44, 8 + nudge, 40, 8 + nudge, 48, WHITE);
 display.fillTriangle(124 - nudge, 44, 119 - nudge, 40, 119 - nudge, 48, WHITE);
}
// ---- صفحه‌ی کالیبراسیون روی دستگاه (کار اصلی از گوشی است؛ اینجا وضعیت زنده و کنترل ساده)
uint8_t calMsgRc = 0; uint32_t calMsgAt = 0;
const FaImg *rcImg(uint8_t rc) {
 switch (rc) {
  case RC_WINDOW: case RC_VOLT: return &NC_W_WIN;
  case RC_TUNST: return &NC_W_TUNS;
  case RC_SENSOR: return &NC_ALM_SENS;
  case RC_HOT: return &NC_ALM_HOT;
  case RC_DOWN: return &NC_W_DOWN2;
  case RC_DEAD: return &NC_ALM_DEAD;
  case RC_FULL: case RC_NOTBL: return &NC_W_NOCAL;
  case RC_PAUSED: return &NC_PAUSED;
  default: return nullptr;
 }
}
void drawCalMenu(int f) {
 if (calMenu == 3) { drawSetIcon(5, f); drawCardChrome(calMenu, 4); drawCardTitle(UM_C_EXIT); return; }
 if (calMenu == 0) {
  drawSetIcon(4, f);
  uint8_t dn = 0; for (uint8_t i = 0; i < calNSteps; i++) if (calIsDone(i)) dn++;
  int w = numWidth(dn) + 8 + numWidth(calNSteps);
  int x = 100; drawNum(x, 2, dn); drawSmall(x + numWidth(dn) + 1, 2, "/"); drawNum(x + numWidth(dn) + 8, 2, calNSteps);
  (void)w;
  drawCardChrome(calMenu, 4); drawCardTitle(NC_CALMENU);
 } else if (calMenu == 1) { drawCardIcon(ACT_FULL, f); drawCardChrome(calMenu, 4); drawCardTitle(NC_QCHK); }
 else { drawCardIcon(ACT_LEAK, f); drawCardChrome(calMenu, 4); drawCardTitle(FA_T_LEAK); }
 if ((calMenu == 0 || calMenu == 1) && !pumpSensorCalibrationReady())
  drawSmall(2, 52, "NEED CALIBRATED V + T SENSORS");
}
void drawCalRun() {
 uint8_t si = calMapped();
 const CalStepDef &st = calSteps[si];
 display.clearDisplay();
 bool grid = (cs.mode == CM_GRID);
 drawFa(grid ? UM_C_TEMP : NC_STEPN, 124, 0);
 display.drawFastHLine(0, 15, 128, WHITE);
 int xl = 2;
 uint8_t cur = grid ? cs.gn + 1 : si + 1, tot = grid ? 3 : calNSteps;
 drawNum(xl, 0, cur); xl += numWidth(cur); drawSmall(xl + 1, 0, "/"); xl += 8; drawNum(xl, 0, tot); xl += numWidth(tot);
 if (!grid && calIsDone(si)) drawSmall(xl + 2, 0, "*");
 char ts[8], vs[16], sb[32];
 if (tempOk) snprintf(ts, sizeof(ts), "%d", (int)lroundf(tempC)); else strcpy(ts, "--");
 if (voltOk) { int v10 = (int)lroundf(supplyV * 10.0f); snprintf(vs, sizeof(vs), "%d.%d", v10 / 10, v10 % 10); } else strcpy(vs, "--");
 snprintf(sb, sizeof(sb), "%sC %sV", ts, vs);
 drawSmall(max(xl + 12, 46), 0, sb);
 // ردیف 1: توان پمپ + جهت آخرین حرکت + Q_total
 uint16_t d10 = (uint16_t)(cs.pct * 10.0f + 0.5f);
 drawFa(UM_C_DUTY, 124, 16); drawNum1(4, 16, d10); drawSmall(4 + num1Width(d10) + 3, 16, "%");
 int ax = 4 + num1Width(d10) + 14;
 if (cs.lastDir > 0) display.fillTriangle(ax, 27, ax + 8, 27, ax + 4, 19, WHITE);
 else if (cs.lastDir < 0) display.fillTriangle(ax, 19, ax + 8, 19, ax + 4, 27, WHITE);
 float q = calStepQ(st, supplyV);
 uint8_t nAct = (uint8_t)__builtin_popcount(calEffMask(st));   // تعداد انژکتور فعال (از تست مقاومت)
 if (q < 100) snprintf(sb, sizeof(sb), "Q%d.%d n%u", (int)q, (int)(q * 10.0f) % 10, nAct); else snprintf(sb, sizeof(sb), "Q%d n%u", (int)q, nAct);
 drawSmall(ax + 12, 16, sb);
 // ردیف 2: دور و پالس
 if (st.rpm == 0) drawFa(FA_L_CLOSED, 124, 32);
 else {
  uint32_t rpm = st.rpm; uint16_t pt = usToTenthsMs(st.pulse);
  drawFa(FA_L_RPM, 124, 32); drawNum(73 - numWidth(rpm), 32, rpm);
  drawNum1(2, 32, pt); drawSmall(2 + num1Width(pt) + 3, 32, "ms");
 }
 // ردیف 3: شمارنده پایداری / هشدارها (چرخشی)
 const FaImg *w[8]; uint8_t nw = 0;
 if (alarmFlags & AL_OVER) w[nw++] = &NC_ALM_HOT;
 if (alarmFlags & AL_SENSOR) w[nw++] = &NC_ALM_SENS;
 if (alarmFlags & AL_DEAD) w[nw++] = &NC_ALM_DEAD;
 if (cs.paused) w[nw++] = &NC_PAUSED;
 uint8_t wm = calWarnMask();
 if (wm & CW_DOWN) w[nw++] = &NC_W_DOWN;
 if (wm & CW_VOLT) w[nw++] = &NC_W_VOLT;
 if (wm & CW_WIN)  w[nw++] = &NC_W_WIN;
 if (wm & CW_TUNS) w[nw++] = &NC_W_TUNS;
 if (cs.savedAt && millis() - cs.savedAt < 1200) { drawFaCenter(UM_C_SAVED, 48); return; }   // «ذخیره شد»
 bool forceCounter = false;
 if (calMsgRc && millis() - calMsgAt < 1500) { const FaImg *m = rcImg(calMsgRc); if (m) { drawFaCenter(*m, 48); return; } forceCounter = true; }
 uint8_t slot = forceCounter ? nw : (uint8_t)((animF / 25) % (nw + 1));
 if (slot < nw) { drawFaCenter(*w[slot], 48); return; }
 uint32_t sec = calStabSec();
 drawFa(NC_STAB, 124, 48);
 drawNum(2, 48, min(sec, (uint32_t)99));
 int bw = (int)min(sec * 1000UL, calSettleMs()) * 56 / (int)calSettleMs();
 display.drawRect(16, 52, 58, 8, WHITE);
 display.fillRect(17, 53, bw, 6, WHITE);
 if (sec * 1000UL >= calSettleMs() && nw == 0 && (animF / 6) % 2 == 0) display.fillRect(76, 52, 4, 8, WHITE);
}
// کنترل با دستگاه: NEXT/PREV = ±0.5% ، +/- = ±5% ، فشار کوتاه SELECT = ثبت ، نگه‌داشتن SELECT = مرحله‌ی بعد ، BACK = قبلی (نگه‌داشتن = خروج بدون ذخیره) ،
// نگه‌داشتن هم‌زمان +/- = تکرار مرحله
static void calTryRecord() {
 uint32_t now = millis();
 if (cs.paused) { calResume(); return; }
 uint8_t rc = calRecord(cs.dirAsk && now - cs.dirAskT < 5000);
 if (rc == RC_DOWN) { cs.dirAsk = true; cs.dirAskT = now; }
 if (rc != RC_OK) { calMsgRc = rc; calMsgAt = now; beep(rc == RC_SETTLE ? 1000 : 600, 120); dirty = true; }
}
void calRunLoop(int d, bool okBtn, bool back) {
 static uint32_t cu = 0, cd = 0, bothT = 0, backT = 0, okT = 0;
 static bool okLong = false;
 static bool repDone = false;
 uint32_t now = millis();
 if (d) calAdjust((float)d * PCT_FINE, 0);
 if (heldRepeat(btnPUp, cu)) calAdjust(PCT_COARSE, 0);
 if (heldRepeat(btnPDn, cd)) calAdjust(-PCT_COARSE, 0);
 if (!calSessActive()) return;
 if (btnPUp.state && btnPDn.state) {
  if (!bothT) bothT = now;
  else if (!repDone && now - bothT > 600) { repDone = true; beep(1200, 30); calRepeat(0); return; }
 } else { bothT = 0; repDone = false; }
 // فشار کوتاه OK = ثبت؛ نگه‌داشتن OK (۰٫۷ ثانیه) = مرحله‌ی بعد
 if (okBtn) { if (btnOk.state) { okT = now; okLong = false; } else { calTryRecord(); return; } }
 if (okT) {
  if (!btnOk.state) { okT = 0; if (!okLong) calTryRecord(); return; }
  if (!okLong && now - okT > 700) { okLong = true; if (cs.paused) calResume(); else if (!calNext(0)) beep(800, 40); else beep(2200, 20); return; }
 }
 if (back) { if (btnBack.state) backT = now; else { if (!calPrev(0)) beep(800, 40); return; } }
 if (backT) {
  if (!btnBack.state) { backT = 0; if (!calPrev(0)) beep(800, 40); return; }
  if (now - backT > 800) { backT = 0; beep(1500, 20); calSessStop(); return; }
 }
 dirty = true;
}
void leakCalBegin();
void calMenuLoop(int d, bool ok, bool back) {
 if (d) moveCard(calMenu, 4, d);
 if (ok) {
  if ((calMenu == 0 || calMenu == 1) && !pumpSensorCalibrationReady()) {
   calMsgRc = RC_SENSOR; calMsgAt = millis(); beep(600, 350); dirty = true; return;
  }
  if (calMenu == 3) { beep(1500, 20); gotoScreen(SCR_SETTINGS, -1); }
  else if (calMenu == 2) { beep(2200, 20); leakCalBegin(); }
  else if (calMenu == 1) { beep(2200, 20); qcBegin(); }
  else { beep(2200, 20); calSessBegin(CM_MAIN, calCur, 0, 0, 0); }
 }
 if (back) { beep(1500, 20); gotoScreen(SCR_SETTINGS, -1); }
}
// ---- چک سریع
void drawQC() {
 display.clearDisplay();
 drawFa(NC_QCHK, 124, 0);
 display.drawFastHLine(0, 15, 128, WHITE);
 if (qc.st == QC_RUN) {
  uint16_t d10 = (uint16_t)(pumpCur * 10.0f + 0.5f);
  drawFa(UM_C_DUTY, 124, 16); drawNum1(4, 16, d10); drawSmall(4 + num1Width(d10) + 3, 16, "%");
  const CalStepDef &s = calSteps[qc.step];
  drawFa(FA_L_RPM, 124, 32); drawNum(73 - numWidth(s.rpm), 32, s.rpm);
  drawNum1(2, 32, usToTenthsMs(s.pulse)); drawSmall(2 + num1Width(usToTenthsMs(s.pulse)) + 3, 32, "ms");
  drawFa(NC_P_GAUGE, 124, 48); drawSmall(4, 48, "OK >");
  return;
 }
 drawFa(NC_P_TARGET, 124, 16); drawNum2(4, 16, cset.pTarget);
 bool ed = (qc.st == QC_ENTER);
 if (ed) display.fillRect(0, 32, 128, 16, WHITE);
 drawFa(NC_P_GAUGE, 124, 32, ed ? BLACK : WHITE); drawNum2(4, 32, qc.reading, ed ? BLACK : WHITE);
 if (qc.st == QC_RES) {
  drawSmall(2, 0, "d"); drawNum2(10, 0, qc.diff);
  if (qc.bad) drawFaCenter(NC_RECAL, 48); else drawFaCenter(NC_PASS, 48);
 } else drawSmall(4, 52, "OK >");
}
// ---- تست افت فشار
void drawLeakT() {
 display.clearDisplay();
 drawFa(FA_T_LEAK, 124, 0);
 display.drawFastHLine(0, 15, 128, WHITE);
 if (lk.st == LK_TIMER) {
  drawFa(FA_L_REMAIN, 124, 16); drawNum(4, 16, lkRemainSec());
  display.fillRect(0, 32, 128, 16, WHITE);
  drawFa(NC_P1, 124, 32, BLACK); drawNum2(4, 32, lk.p1, BLACK);
  display.drawRect(14, 54, 100, 8, WHITE);
  display.fillRect(15, 55, (int)(98UL * min((uint32_t)LEAK_HOLD_MS, (uint32_t)(millis() - lk.t0)) / LEAK_HOLD_MS), 6, WHITE);
 } else {
  bool ed = (lk.st == LK_P2);
  drawFa(NC_P1, 124, 16); drawNum2(4, 16, lk.p1);
  if (ed) display.fillRect(0, 32, 128, 16, WHITE);
  drawFa(NC_P2, 124, 32, ed ? BLACK : WHITE); drawNum2(4, 32, lk.p2, ed ? BLACK : WHITE);
  if (lk.st == LK_RES) {
   int drop = max(0, lk.p1 - lk.p2);
   drawFa(NC_DROP, 124, 48); drawNum2(4, 48, drop);
   drawFa(lk.pass ? NC_PASS : NC_FAIL, 60, 0);
  } else drawSmall(4, 52, "OK >");
 }
}
void leakLoop(int d, bool ok, bool back) {
 if (lk.st == LK_TIMER) { lkTick(); if (d) lkSetP1(lk.p1 + d * 5); }
 else if (lk.st == LK_P2 && d) lkSetP2(lk.p2 + d * 5);
 if (ok) lkOk();
 if (back) { beep(1500, 20); lkEnd(); }
 if (lk.st == LK_TIMER) dirty = true;
}
void qcLoop(int d, bool ok, bool back) {
 if (qc.st != QC_RES && millis() - qc.t0 > QC_MAX_MS) { beep(600, 300); qcEnd(); return; }   // سقف زمان چک سریع
 if (qc.st == QC_ENTER && d) qcSetReading(qc.reading + d * 5);
 if (ok) qcOk();
 if (back) { beep(1500, 20); qcEnd(); }
 dirty = true;
}
// ---- هشدارهای عمومی (روی همه‌ی صفحه‌ها، چشمک‌زن) + بوق دوره‌ای
void drawAlarmOverlay() {
 if (!alarmFlags || (screen == SCR_CAL && calStage == 1)) return;
 if ((animF / 12) % 2 != 0) return;
 const FaImg *w[6]; uint8_t n = 0;
 if (alarmFlags & AL_OVER) w[n++] = &NC_ALM_HOT;
 if (alarmFlags & AL_SENSOR) w[n++] = &NC_ALM_SENS;
 if (alarmFlags & AL_DEAD) w[n++] = &NC_ALM_DEAD;
 if (alarmFlags & AL_LOWV) w[n++] = &NC_ALM_SENS;
 if (screen == SCR_RUN || screen == SCR_UMAX) { if (alarmFlags & AL_OOR) w[n++] = &NC_W_RANGE; if (alarmFlags & AL_NOCAL) w[n++] = &NC_W_NOCAL; }
 if (!n) return;
 display.fillRect(0, 47, 128, 17, BLACK);
 display.drawFastHLine(0, 47, 128, WHITE);
 drawFaCenter(*w[(animF / 24) % n], 48);
 if (alarmFlags & AL_LOWV) { display.setTextSize(1); display.setTextColor(WHITE); display.setCursor(2, 56); display.print("LOW V"); }
}
void alarmBeepTick() {
 static uint32_t lastB = 0;
 uint8_t soundFlags = alarmFlags & (AL_OVER | AL_DEAD | AL_LOWV);
 // During a running manual-PWM fallback, AL_SENSOR has its own exact 3-second warning.
 if ((alarmFlags & AL_SENSOR) && !(pumpCtl && pumpMode != PM_OFF)) soundFlags |= AL_SENSOR;
 if (!soundFlags) { lastB = 0; return; }
 if (millis() - lastB > 4000) { lastB = millis(); beep(900, 120); }
}

// ---- رمز جفت‌سازی بلوتوث روی OLED (فقط هنگام جفت‌شدن گوشی)
bool passkeyActive() { return blePassKey && millis() - blePassAt < 90000UL; }
void drawPasskey() {
 display.clearDisplay();
 drawFa(NC_PASSKEY, 124, 0);
 display.drawFastHLine(0, 15, 128, WHITE);
 uint32_t k = blePassKey;
 for (int i = 5; i >= 0; i--) { drawNumBig(22 + i * 14, 24, (uint8_t)(k % 10)); k /= 10; }
}
// ===================== Ultra Max + Bluetooth =====================
enum UmPhase : uint8_t {
 UP_OFF = 0, UP_R1, UP_DELAY, UP_LEAK, UP_FLOW1, UP_NORMAL, UP_WASH_A, UP_R2, UP_WASH_B,
 UP_VALVE, UP_FLOW2, UP_ASK, UP_RW_A, UP_RW_B, UP_R3, UP_VALVE3, UP_FLOW3, UP_END, UP_COUNT
};
const FaImg *const UM_IMGS[UP_COUNT] = {
 nullptr, &UM_N_R1, &UM_N_LEAK, &UM_N_LEAK, &UM_N_FLOW1, &UM_N_NORMAL, &UM_N_WASH_A, &UM_N_R2, &UM_N_WASH_B,
 &UM_N_VALVE, &UM_N_FLOW2, &UM_N_ASK, &UM_N_RW_A, &UM_N_RW_B, &UM_N_R3, &UM_N_VALVE, &UM_N_FLOW3, &UM_N_END
};
uint8_t  umPhase = UP_OFF, umMask = 0x0F, umDirty = 0;
bool     umNext = false, umGotDirty = false;
uint32_t umStart = 0, umDur = 0, umT0 = 0;
static bool umResPending = false;
static uint8_t umResPhase = UP_OFF, umResMask = 0;
   // لینک سریال (برای تست در Wokwi)، تله‌متری، ذخیره معوق
// ---- Ultra Max logic
void umPump(bool on, uint8_t mode = PM_WORK) {
 if (on && !umPumpOn) { pumpMode = mode; pumpPrime(); }   // استارت نرم
 else if (on) pumpMode = mode;
 else pumpHardOff();
 if (on) umNeedsDrain = true;
 umPumpOn = on;
}

bool umIsTimed(uint8_t p) {
 return p == UP_DELAY || p == UP_LEAK || p == UP_FLOW1 || p == UP_NORMAL || p == UP_WASH_A || p == UP_WASH_B || p == UP_FLOW2 ||
     p == UP_RW_A || p == UP_RW_B || p == UP_FLOW3;
}
void umProfile(uint8_t ph, uint32_t el, uint32_t &rpm, uint32_t &pulse) {
 if (ph == UP_FLOW1 || ph == UP_FLOW2 || ph == UP_FLOW3) {
  uint32_t slot = UM_FLOW_MS / 5U; uint8_t k = (uint8_t)min((uint32_t)4, el / slot);
  rpm = UM_FLOW_PROFILE[k].rpm; pulse = UM_FLOW_PROFILE[k].pulse; return;
 }
 if (ph == UP_DELAY || ph == UP_LEAK) { rpm = 0; pulse = 0; return; }
 if (ph == UP_NORMAL) {   // شستشوی معمولی: 6 پله اول جدول شستشوی خودکار
  uint32_t k = el / (UM_NORMAL_MS / 6); if (k > 5) k = 5;
  rpm = CLEAN_TABLE[k].rpm; pulse = CLEAN_TABLE[k].pulse;
  if (pulse > CLEAN_MAX_PULSE_US) pulse = CLEAN_MAX_PULSE_US;
  return;
 }
 if (ph == UP_WASH_A || ph == UP_RW_A) {
  uint32_t t = el % 7500;                      // چرخه 7.5 ثانیه
  if (t < 1000)      { rpm = 1000; pulse = 2000; }
  else if (t < 5000) { float q = (t - 1000) / 4000.0f; rpm = 1000 + 4000 * q; pulse = 2000 + 13000 * q; }
  else if (t < 6000) { rpm = 5000; pulse = 500; }
  else               { float q = (t - 6000) / 1500.0f; rpm = 5000 - 4000 * q; pulse = 500; }
  return;
 }
 if (ph == UP_WASH_B || ph == UP_RW_B) {
  uint32_t lvl = UM_WASH_B_MS / 4;       // 4 پله: دور 1000 تا 4000
  uint32_t k = el / lvl; if (k > 3) k = 3;
  uint32_t t = el - k * lvl;
  rpm = 1000 * (k + 1);
  pulse = 1000 + (uint32_t)(14000ULL * t / lvl);
  return;
 }
 rpm = 0; pulse = 0;
}
void umaxEnd(bool ok);
void umRunStart(uint8_t ph, uint32_t dur, uint8_t mask) {
 umPhase = ph; umDur = dur; g_mask = mask & injEnMask;
 injOn = false;
 if (ph == UP_FLOW1 || ph == UP_FLOW2 || ph == UP_FLOW3) { beep(1200, 180); beep(1200, 180); }
 umPump(true);
 umStart = millis();
}
void umaxEnd(bool ok) {
 if (resBusy && resCurrentOwner() == RES_OWNER_UMAX) { resAbort = true; return; }
 bool needDrain = ok || umNeedsDrain || umPumpOn || testPrepActive || pumpMode != PM_OFF || pumpCur > 0.5f;
 if (!ok) washStopBeepActive = true;
 umResPending = false;
 if (ok) g_mask = (uint8_t)(((1U << cfg.cyl) - 1U) & injEnMask);
 injOn = false;
 stopAll();
 umPumpOn = false;
 if (!needDrain) umNeedsDrain = false;
 umPhase = UP_OFF;
 if (needDrain && washDrainStart(PREP_OWNER_UMAX, ok)) {
  screen = SCR_UMAX; flipDir = 0; dirty = true; return;
 }
 bleSendf("UM_END,%u", ok ? 1 : 0);
 doneOk = ok;
 if (ok) { beep(2000, 100); beep(2500, 160); } else beep(700, 200);
 screen = SCR_DONE; flipDir = 0; dirty = true;
}
void drawWashMotion(bool drain) {
 display.clearDisplay();
 drawSmall(4, 0, drain ? "PRESSURE DRAIN" : "AIR PURGE");
 display.drawFastHLine(4, 15, 120, WHITE);
 drawSmall(4, 21, drain ? "PUMP OFF / RAIL BLEED" : (testPrepStage == 1 ? "PUMP FULL DUTY" : "INJECTORS OPEN"));
 display.drawFastHLine(12, 51, 104, WHITE);
 for (uint8_t i = 0; i < 6; i++) {
  int x = 14 + ((animF * 3 + i * 19) % 100);
  int y = 44 - (int)((animF + i * 3) % 18);
  display.drawCircle(x, y, 2 + (i % 2), WHITE);
 }
 uint32_t elapsed = drain ? (washDrainTimingStarted ? min(2000UL, (uint32_t)(millis() - washDrainAt)) : 0UL) : min((uint32_t)(millis() - testPrepAt), TEST_PREP_PUMP_MS + TEST_PREP_OPEN_MS);
 uint32_t total = drain ? 2000UL : TEST_PREP_PUMP_MS + TEST_PREP_OPEN_MS;
 display.drawRect(4, 56, 120, 6, WHITE);
 display.fillRect(5, 57, (int)(118UL * elapsed / total), 4, WHITE);
 displayFlushMeasured();
}
void drawTestPrep() { drawWashMotion(false); }
bool testPrepTick(bool back) {
 if (!testPrepActive) return false;
 if (back || bleStopPending || !injRmtCoreReady || injRmtFault || !pumpPwmReady ||
     alarmOverLatch || voltageLowLatch || ntcFaultShutdown || deadTripped) {
  uint8_t owner = testPrepOwner;
  if (owner == PREP_OWNER_UMAX) umaxEnd(false);
  else finishTest(false, 0);
  return true;
 }
 uint32_t elapsed = millis() - testPrepAt;
 if (testPrepStage == 1 && elapsed >= TEST_PREP_PUMP_MS) {
  for (uint8_t i = 0; i < 4; i++) if (testPrepMask & (1U << i)) digitalWrite(INJ_PINS[i], HIGH);
  testPrepStage = 2; testPrepOpenAt = millis();
 }
 if (testPrepStage == 2 && (uint32_t)(millis() - testPrepOpenAt) >= TEST_PREP_OPEN_MS) {
  for (uint8_t i = 0; i < 4; i++) digitalWrite(INJ_PINS[i], LOW);
  digitalWrite(PIN_RAIL, RELAY_OFF);
  pumpHardOff(); // در پایان ثانیه سوم پمپ واقعاً صفر می‌شود؛ حالت تست بلافاصله پس از آن فعال می‌شود.
  pumpPrepFullDuty = false;
  pumpMode = testPrepReturnMode;
  pumpOfsLock = (testPrepReturnMode == PM_LEAK5);
  pumpOfs = 0;
  uint8_t owner = testPrepOwner;
  g_mask = testPrepRunMask;
  testPrepActive = false; testPrepStage = 0; testPrepOwner = PREP_OWNER_NONE; testPrepMask = 0; testPrepRunMask = 0;
  if (owner == PREP_OWNER_UMAX) { umPumpOn = true; umStart = millis(); }
  else { testStart = millis(); lastSig = 0xFFFFFFFF; }
  dirty = true;
  return true;
 }
 if (!testPrepDrawAt || millis() - testPrepDrawAt >= 120) { testPrepDrawAt = millis(); drawWashMotion(false); }
 return true;
}
void umGoto(uint8_t ph) {
 umNext = false; umPhase = ph; telRemain = 0; dirty = true;
 switch (ph) {
  case UP_DELAY: umPump(false); umDur = 1000U; umStart = millis(); break;
  case UP_LEAK: {
   umDur = UM_LEAK_MS;
   if (!testPrepStart(umMask, PM_LEAK5, PREP_OWNER_UMAX)) { umaxEnd(false); return; }
   umPumpOn = true;
   break;
  }
  case UP_FLOW1: umRunStart(ph, UM_FLOW_MS, umMask); break;
  case UP_NORMAL: umRunStart(ph, UM_NORMAL_MS, umMask); break;
  case UP_WASH_A: umRunStart(ph, UM_WASH_A_MS, umMask); break;
  case UP_WASH_B: umRunStart(ph, UM_WASH_B_MS, umMask); break;
  case UP_FLOW2: umRunStart(ph, UM_FLOW_MS, umMask); break;
  case UP_RW_A: umRunStart(ph, UM_WASH_A_MS, umDirty); break;
  case UP_RW_B: umRunStart(ph, UM_WASH_B_MS, umDirty); break;
  case UP_FLOW3: umRunStart(ph, UM_FLOW_MS, umDirty ? umDirty : umMask); break;
  case UP_END: umaxEnd(true); return;
  case UP_ASK: umGotDirty = false; umPump(false); umDur = 0; break;
  case UP_VALVE: case UP_VALVE3: umPump(false); umDur = 0; beep(1000, 300); break;
  case UP_R1: case UP_R2: case UP_R3: umPump(false); umDur = 0; break;
  default: umPump(false); umDur = 0; break;
 }
 bleSendf("UM,%u,%lu,%u", ph, (unsigned long)umDur, (ph >= UP_RW_A) ? umDirty : umMask);
}
void umEndTimed() {
 if (umPhase == UP_FLOW1 || umPhase == UP_FLOW2 || umPhase == UP_FLOW3)   // شرایط پمپ هر تست دبی برای ثبت در گوشی
  bleSendf("PUMPINFO,%u,%u,%d,%u,%d", umPhase, (unsigned)(pumpCur * 10.0f + 0.5f), (int)(tempC * 10.0f), (unsigned)(supplyV * 10.0f + 0.5f), (int)pumpOfs);
 injOn = false; injStop();
 switch (umPhase) {
  case UP_DELAY:  umGoto(UP_LEAK); break;
  case UP_LEAK:   umPump(false); umGoto(UP_FLOW1); break;
  case UP_FLOW1:  umGoto(UP_NORMAL); break;
  case UP_NORMAL: umGoto(UP_WASH_A); break;
  case UP_WASH_A: umGoto(UP_R2); break;
  case UP_WASH_B: umGoto(UP_VALVE); break;
  case UP_FLOW2:  umGoto(UP_ASK); break;
  case UP_RW_A:   umGoto(UP_RW_B); break;
  case UP_RW_B:   umGoto(UP_R3); break;
  case UP_FLOW3:  umGoto(UP_END); break;
  default: break;
 }
}
void umTimedTick() {
 uint32_t el = millis() - umStart;
 if (el >= umDur) { umEndTimed(); return; }
 telRemain = (umDur - el + 999) / 1000;
 if (umPhase == UP_DELAY || umPhase == UP_LEAK) {
  if (injOn) { injOn = false; injStop(); }
  if (umPhase == UP_LEAK) digitalWrite(PIN_RAIL, RELAY_ON);
  pumpOfsLock = true; return;
 }
 pumpOfsLock = (umPhase == UP_FLOW1 || umPhase == UP_FLOW2 || umPhase == UP_FLOW3);   // در تست دبی آفست اعمال نمی‌شود
 uint32_t rpm, pulse;
 umProfile(umPhase, el, rpm, pulse);
 g_rpm = rpm; g_pulseUs = pulse;
 if (!injOn) { injOn = true; injStart(); }
}
void umaxBegin() {
 if (startBlocked() || resBusy) return;
 washStopBeepActive = false;
 umNeedsDrain = false;
 umResPending = false;
 if (pumpCtl && pumpAutoCalibrationReady() && (!leak5BarCalibrated || leak5BarDuty > cset.pctMax)) { beep(600, 350); return; }
 if (ENABLE_BLE && !bleConnected) {
  display.clearDisplay();
  drawFaCenter(UM_M_CONN, 24);
  displayFlushMeasured();
  beep(600, 200);
  dirty = true;
  return;
 }
 beep(1800, 80);
 pumpFallbackPct = PUMP_DEF_WORK; // شروع هر چرخه UMAX در حالت دستی از 50%
 injEnMask = 0; resMeasured = false; // UMAX نیز از مرحله مقاومت R1 شروع می‌کند؛ مجوز قبلی معتبر نیست.
 umMask = (uint8_t)((1 << cfg.cyl) - 1); umDirty = 0; umT0 = millis();
 stopAll(); umPumpOn = false;
 pumpOfs = 0; pumpOfsLock = false;
 curTest = TST_UMAX;
 screen = SCR_UMAX; flipDir = 1; dirty = true;
 bleSendf("UM_START,%u,%u,%lu,%lu", cfg.cyl, UM_FLOW_RPM, (unsigned long)UM_FLOW_PULSE_US, (unsigned long)(UM_FLOW_MS / 1000));
 umGoto(UP_R1);
}
static void umaxResistanceComplete(bool ok) {
 if (!umResPending) return;
 uint8_t ph = umResPhase;
 uint8_t m = umResMask;
 umResPending = false;
 umPumpOn = false;
 if (!ok) { umaxEnd(false); return; }
 sendRes(ph == UP_R1 ? 1 : ph == UP_R2 ? 2 : 3, m);
 if (ph == UP_R1) {
  umMask &= injEnMask;
  if (umMask == 0) { umaxEnd(false); return; }
 }
 umGoto(ph == UP_R1 ? UP_DELAY : ph == UP_R2 ? UP_WASH_B : UP_VALVE3);
}
void umaxLoop(bool back, bool ok) {
 if (testPrepActive && testPrepOwner == PREP_OWNER_UMAX) { testPrepTick(back); return; }
 if (resBusy && resCurrentOwner() == RES_OWNER_UMAX) { if (back) resAbort = true; return; }
 if (back) { umaxEnd(false); return; }
 if (ok) umNext = true;
 if (umIsTimed(umPhase)) { umTimedTick(); return; }
 switch (umPhase) {
  case UP_R1: case UP_R2: case UP_R3: {
   if (umResPending) break;
   uint8_t ph = umPhase;
   uint8_t m = (ph == UP_R3 && umDirty) ? umDirty : umMask;
   umResPhase = ph; umResMask = m; umResPending = true;
   if (!resStart(m, RES_OWNER_UMAX)) { umResPending = false; umaxEnd(false); }
  } break;
  case UP_VALVE: if (umNext) umGoto(UP_FLOW2); break;
  case UP_ASK:
   if (ok && !umGotDirty) { umDirty = 0; umGotDirty = true; }
   if (umGotDirty) {
    umDirty &= umMask;
    if (umDirty == 0) umGoto(UP_R3); else umGoto(UP_RW_A);
   }
   break;
  case UP_VALVE3: if (umNext) umGoto(UP_FLOW3); break;
  default: break;
 }
}
// نتیجه‌ی موتور مشترک مقاومت؛ هر مالک فقط پس از DONE/ABORTED وارد مرحله‌ی بعد می‌شود.
static void resComplete(bool ok) {
 uint8_t owner = resOwner;
 uint8_t mask = resRequestedMask;
 if (resChannel < 4) digitalWrite(INJ_PINS[resChannel], LOW);
 for (uint8_t i = 0; i < 4; i++) if (mask & (1U << i)) digitalWrite(INJ_PINS[i], LOW);
 if (ok) injEnMask |= (uint8_t)(resNewEnableMask & mask);
 resBusy = false;
 resPhase = RES_PHASE_IDLE;
 resOwner = RES_OWNER_NONE;
 resAbort = false;
 if (!ok) {
  resMeasured = false;
  stopAll();
  switch (owner) {
   case RES_OWNER_COIL: coilTaskFail(); break;
   case RES_OWNER_UMAX: umResPending = false; umaxEnd(false); break;
   case RES_OWNER_CAL:  calSessResistanceComplete(false); break;
   case RES_OWNER_MENU:
   case RES_OWNER_TEST:
   default:
    resFromWash = false; gotoScreen(SCR_MAIN, -1); beep(700, 120); break;
  }
  return;
 }

 resMeasured = true;
 resShownAt = millis();
 bleSendf("RESEN,%u", injEnMask);
 if (resAllOk) beep(2000, 80); else beep(600, 300);
 switch (owner) {
  case RES_OWNER_MENU:
   resFromWash = false;
   sendRes(0, mask);
   gotoScreen(SCR_RES, 0);
   break;
  case RES_OWNER_TEST:
   resFromWash = true;
   sendRes(0, mask);
   gotoScreen(SCR_RES, 1);
   break;
  case RES_OWNER_COIL:
   coilResistanceComplete(true);
   break;
  case RES_OWNER_UMAX:
   umaxResistanceComplete(true);
   break;
  case RES_OWNER_CAL:
   sendRes(0, mask);
   calSessResistanceComplete(true);
   break;
  default:
   resFromWash = false;
   gotoScreen(SCR_MAIN, -1);
   break;
 }
}
void drawUmax() {
 display.clearDisplay();
 const FaImg *nm = UM_IMGS[umPhase < UP_COUNT ? umPhase : 0];
 if (nm) drawFa(*nm, 124, 0);
 display.drawFastHLine(0, 15, 128, WHITE);
 display.setTextSize(1); display.setTextColor(WHITE);
 if (bleConnected) { display.setCursor(0, 4); display.print("BT"); }
 if (umIsTimed(umPhase)) {
  uint32_t el = millis() - umStart; if (el > umDur) el = umDur;
  if (umDur) display.fillRect(0, 14, (int)(128UL * el / umDur), 2, WHITE);
  if (umPhase == UP_DELAY) {
   drawSmall(4, 22, "WAIT BEFORE AIR PURGE");
   drawFa(FA_L_REMAIN, 124, 48); drawNum(4, 48, (umDur - el + 999) / 1000);
  } else if (umPhase == UP_LEAK) {
   drawSmall(4, 22, "LEAK CHECK / PUMP ON");
   drawFa(FA_L_REMAIN, 124, 48); drawNum(4, 48, (umDur - el + 999) / 1000);
  } else {
   uint32_t rpmS = injOn ? (g_rpm + 5) / 10 * 10 : 0;
   uint32_t pulseS = injOn ? usToTenthsMs(g_pulseUs) : 0;
   drawFa(FA_L_RPM, 124, 16);   drawNum(4, 16, rpmS);
   drawFa(FA_L_PULSE, 124, 32); drawNum1(4, 32, pulseS); drawSmall(4 + num1Width(pulseS) + 3, 32, "ms");
   drawFa(FA_L_REMAIN, 124, 48); drawNum(4, 48, (umDur - el + 999) / 1000);
  }
 } else if (umPhase == UP_VALVE || umPhase == UP_VALVE3) {
  drawSmall(4, 22, "CLOSE DRAIN VALVE");
  drawSmall(4, 40, "PRESS OK TO CONTINUE");
 } else if (umPhase == UP_R1 || umPhase == UP_R2 || umPhase == UP_R3) {
  drawFa(UM_M_MEAS, 124, 24);
 } else {
  drawFa(UM_M_WAIT, 124, 16);
  drawFa(UM_M_OK, 124, 32);
  drawFa(UM_M_BACK, 124, 48);
 }
}

void drawConfirm() {
 display.clearDisplay();
 drawTestTitle(curTest, 124, 0, true);
 display.drawFastHLine(0, 15, 128, WHITE);
 drawFa(FA_W_CHECK, 124, 16);
 drawFa(FA_W_VENT,  124, 32);
 drawFa(FA_W_START, 124, 48);
}
void drawResults() {
 display.clearDisplay();
 display.cp437(true);
 for (uint8_t i = 0; i < cfg.cyl; i++) {
  int16_t y = 16 * i;
  bool bad = (resStatus[i] != RS_OK);
  uint16_t col = bad ? BLACK : WHITE;
  if (bad) display.fillRect(0, y, 128, 16, WHITE);
  drawNum(118, y, i + 1, col);
  drawFa(FA_L_INJ, 116, y, col);
  drawNum1(2, y, resTenths[i], col);
  int16_t xo = 2 + num1Width(resTenths[i]) + 2;
  display.setTextSize(1); display.setTextColor(col);
  display.setCursor(xo, y + 4); display.write(0xEA);
  drawFa(*rsText[resStatus[i]], 78, y, col);
 }
 if (resFromWash) {
  uint32_t e = millis() - resShownAt;
  int w = (e >= 1000) ? 128 : (int)(e * 128UL / 1000UL);
  display.drawFastHLine(0, 63, w, INVERSE);
 }
}
void drawRun(uint32_t el, uint32_t rpmShown, uint32_t pulseShown, uint32_t remain, bool leakPhase) {
 display.clearDisplay();
 drawTestTitle(curTest, 124, 0, false);
 display.drawFastHLine(0, 15, 128, WHITE);
 int w = (int)(128UL * el / (testTotal ? testTotal : 1));
 display.fillRect(0, 14, w, 2, WHITE);
 if (runStepTot > 0) {
  int x = 2 + numWidth(runStepNo);
  drawNum(2, 0, runStepNo);
  drawSmall(x, 0, "/");
  drawNum(x + 6, 0, runStepTot);
 }
 { char pb[10]; snprintf(pb, sizeof(pb), "P%d%%", (int)(pumpCur + 0.5f)); drawSmall(runStepTot > 0 ? 46 : 4, 0, pb); }   // درصد زنده‌ی پمپ
 uint16_t c0 = WHITE, c1 = WHITE, c2 = WHITE;
 if (curTest == TST_LEAK) {
  drawFa(FA_L_PUMP, 124, 16);
  drawSmall(4, 20, leakPhase ? "PUMP ON" : "PUMP OFF");
  drawFa(FA_L_CLOSED, 124, 32);
 } else if (leakPhase) {
  if (curTest == TST_CLEAN) drawFa(FA_T_LEAK, 124, 16);
  else { drawFa(FA_L_PUMP, 124, 16); drawFa(FA_V_ON, 31, 16); }
  drawFa(FA_L_CLOSED, 124, 32);
 } else {
  drawFa(FA_L_RPM, 124, 16, c0);
  drawNum(4, 16, rpmShown, c0);
  drawFa(FA_L_PULSE, 124, 32, c1);
  drawNum1(4, 32, pulseShown, c1);
  drawSmall(4 + num1Width(pulseShown) + 3, 32, "ms", c1);
 }
 drawFa(FA_L_REMAIN, 124, 48, c2);
 drawNum(4, 48, remain, c2);
}
void drawPause() {
 display.clearDisplay();
 drawTestTitle(curTest, 124, 0, false);
 display.drawFastHLine(0, 15, 128, WHITE);
 int w = (int)(128UL * lastEl / (testTotal ? testTotal : 1));
 display.fillRect(0, 14, w, 2, WHITE);
 if ((animF / 5) % 2 == 0) drawFaCenter(FA_M_PAUSE, 17);
 drawFa(FA_H_RESUME, 124, 33);
 drawFa(FA_H_CANCEL, 124, 49);
}
void drawDone() {
 display.clearDisplay();
 drawFaCenter(doneOk ? FA_M_DONE : FA_M_STOPPED, 14);
 drawFa(FA_M_ANYKEY, 124, 44);
}
void drawLeakCal() {
 display.clearDisplay();
 drawFa(FA_T_LEAK, 124, 0);
 display.drawFastHLine(0, 15, 128, WHITE);
 drawSmall(4, 16, "TARGET PRESSURE");
 drawNum2(4, 28, LEAK_TARGET_X100);
 drawSmall(40, 32, "BAR");
 drawSmall(4, 46, "DUTY");
 uint16_t set10 = (uint16_t)(pumpManualPct * 10.0f + 0.5f);
 drawNum1(42, 46, set10); drawSmall(42 + num1Width(set10) + 3, 46, "%");
 drawSmall(4, 58, "OK SAVE / BACK EXIT");
}
void leakCalBegin() {
 if (alarmOverLatch || voltageLowLatch || ntcFaultShutdown || deadTripped) { beep(600, 300); return; }
 stopAll();
 injStop(); injOn = false; digitalWrite(PIN_RAIL, RELAY_OFF);
 pumpManualPct = leak5BarCalibrated ? leak5BarDuty : max(15.0f, cset.pctMinStart);
 pumpManualPct = constrain(pumpManualPct, 0.0f, min(100.0f, cset.pctMax));
 pumpMode = PM_LEAKCAL; pumpOfs = 0; pumpOfsLock = true;
 calStage = 2; screen = SCR_CAL; flipDir = 1; dirty = true;
 beep(1800, 60);
}
void leakCalCancel() {
 stopAll(); pumpOfsLock = false; calStage = 0; calMenu = 2;
 gotoScreen(SCR_CAL, -1);
}
void leakCalLoop(int d, bool okBtn, bool back) {
 static uint32_t upAt = 0, downAt = 0;
 if (back) { beep(1500, 20); leakCalCancel(); return; }
 if (alarmOverLatch || voltageLowLatch || ntcFaultShutdown || deadTripped) { leakCalCancel(); beep(600, 300); return; }
 float next = pumpManualPct + (float)d * PCT_FINE;
 if (heldRepeat(btnPUp, upAt)) next += PCT_COARSE;
 if (heldRepeat(btnPDn, downAt)) next -= PCT_COARSE;
 next = roundf(next * 2.0f) / 2.0f;
 next = constrain(next, 0.0f, min(100.0f, cset.pctMax));
 if (next != pumpManualPct) { pumpManualPct = next; dirty = true; }
 if (okBtn) {
  if (!saveLeak5BarCalibration(pumpManualPct)) {
   beep(600, 350);
   dirty = true;
   return; // Do not leave calibration or claim success when NVS rejected the write.
  }
  stopAll(); pumpOfsLock = false; calStage = 0; calMenu = 2;
  gotoScreen(SCR_CAL, -1); beep(2200, 80); return;
 }
 dirty = true;
}
void drawCal() {
 display.clearDisplay();
 if (calStage == 2) { drawLeakCal(); return; }
 if (calStage == 0 && calDoneAt && millis() - calDoneAt < 3000) {   // پایان همه‌ی مراحل: «ذخیره شد» + تعداد
  uint8_t dn = 0; for (uint8_t i = 0; i < calNSteps; i++) if (calIsDone(i)) dn++;
  drawFaCenter(UM_C_SAVED, 10);
  int w = numWidth(dn) + 8 + numWidth(calNSteps), x = 64 - w / 2;
  drawNum(x, 36, dn); drawSmall(x + numWidth(dn) + 1, 36, "/"); drawNum(x + numWidth(dn) + 8, 36, calNSteps);
  return;
 }
 if (calStage == 0) { drawCalMenu((int)(animF % 100000)); return; }
 drawCalRun();
}
void resTick() {
 if (!resBusy) return;
 const uint32_t now = millis();
 if (resAbort || bleStopPending || voltageLowLatch || ntcFaultShutdown ||
     deadTripped || alarmOverLatch || injRmtFault) {
  resComplete(false);
  return;
 }
 if ((uint32_t)(now - resSessionAt) > RES_SESSION_TIMEOUT_MS ||
     (uint32_t)(now - resChannelAt) > RES_CHANNEL_TIMEOUT_MS) {
  resComplete(false);
  return;
 }
 if (resPhase != RES_PHASE_DWELL) {
  resComplete(false);
  return;
 }

 // نمونه‌برداری در همان پنجره‌ی 100ms انجام می‌شود؛ هیچ نمونه‌ی اضافه‌ای
 // پس از پایان پنجره با خروجی فعال گرفته نمی‌شود.
 if (!resSampleAt || (uint32_t)(now - resSampleAt) >= RES_SAMPLE_INTERVAL_MS) {
  const uint16_t sampleMv = readResMv();
  resLiveTenths = adcToTenths(sampleMv);
  resSampleSumMv += sampleMv;
  if (resSampleCount < 255U) resSampleCount++;
  resSampleAt = now;
  if (resLiveTenths < 10 && (uint32_t)(now - resChannelAt) > 60U) {
   resTenths[resChannel] = resLiveTenths;
   resStatus[resChannel] = RS_SHORT;
   resAllOk = false;
   if (!resAdvanceChannel()) resComplete(true);
   dirty = true;
   return;
  }
 }

 if ((uint32_t)(now - resChannelAt) >= RES_DWELL_MS) {
  // قطع خروجی دقیقاً در اولین tick پس از انتهای پنجره‌ی 100ms.
  digitalWrite(INJ_PINS[resChannel], LOW);
  if (!resSampleCount) {
   resComplete(false);
   return;
  }
  const uint16_t averageMv = (uint16_t)(resSampleSumMv / resSampleCount);
  resTenths[resChannel] = adcToTenths(averageMv);
  resStatus[resChannel] = classify(resTenths[resChannel]);
  if (resStatus[resChannel] == RS_OK) resNewEnableMask |= (uint8_t)(1U << resChannel);
  else resAllOk = false;
  if (!resAdvanceChannel()) resComplete(true);
  dirty = true;
  return;
 }

 if (!resUiAt || (uint32_t)(now - resUiAt) >= 100U) {
  resUiAt = now;
  dirty = true;
 }
}
void renderCurrent() {
 if (passkeyActive()) { drawPasskey(); return; }
 switch (screen) {
  case SCR_MAIN:     drawMain();       break;
  case SCR_SETTINGS: drawSettings();   break;
  case SCR_PARAM:    drawParam();      break;
  case SCR_CONFIRM:  drawConfirm();    break;
  case SCR_RES:
   if (resBusy) drawMeasuring(resChannel, resOrdinal, resCount, resLiveTenths, millis() - resChannelAt);
   else drawResults();
   break;
  case SCR_PAUSE:    drawPause();      break;
  case SCR_DONE:     drawDone();       break;
  case SCR_UMAX:
   if (resBusy && resCurrentOwner() == RES_OWNER_UMAX)
    drawMeasuring(resChannel, resOrdinal, resCount, resLiveTenths, millis() - resChannelAt);
   else drawUmax();
   break;
  case SCR_CAL:      drawCal();        break;
  case SCR_FACTORY:  drawFactory();    break;
  case SCR_PIN:      drawPin();        break;
  case SCR_QC:       drawQC();         break;
  case SCR_LEAKT:    drawLeakT();      break;
  case SCR_COIL:
   if (resBusy && resCurrentOwner() == RES_OWNER_COIL)
    drawMeasuring(resChannel, resOrdinal, resCount, resLiveTenths, millis() - resChannelAt);
   else drawCoilProgress();
   break;
  default: break;
 }
 if (screen != SCR_RUN) drawAlarmOverlay();
}

 // Storage-changing BLE operations are only safe when every actuator/state-machine is idle.
bool storageMutationAllowed() {
 return calIdle() && !injOn && !resBusy && pumpMode == PM_OFF &&
        !testPrepActive && !washDrainActive && !umPumpOn &&
        screen != SCR_RUN && screen != SCR_PAUSE && screen != SCR_UMAX &&
        screen != SCR_QC && screen != SCR_LEAKT && screen != SCR_COIL &&
        screen != SCR_RES;
}
bool factoryResetAllowed() {
 return storageMutationAllowed() &&
        (screen == SCR_MAIN || screen == SCR_SETTINGS || screen == SCR_FACTORY);
}
