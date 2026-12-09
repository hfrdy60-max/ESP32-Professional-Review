// نسخه توسعه 4.1؛ بهینه‌سازی زمان‌بندی، BLE، RMT و مدیریت منابع بر پایه 4.0.
// تخلیه فشار UMAX نیز از تمام انژکتورهای مجاز استفاده می‌کند؛ زمان‌بندی در ui.h غیرمسدودکننده است.
// این نسخه هنوز برای اتصال به سخت‌افزار یا کار عملیاتی تأیید نشده است.
// ============================================================================
//  INJECTOR_PRO_4.0.ino : Firmware 4.1
//  فایل‌ها: inj_config.h  inj_store.h  inj_pump.h  inj_calib.h  inj_ui.h  inj_ble.h  (+ fa_bitmaps.h fa_extra.h fa_umax.h)
// ============================================================================
#include "config.h"
#include "storage.h"
#include "pump.h"
#include "calibration.h"
#include "ui.h"
#include "ble.h"

// Larger stack for the PCHIP calibration rebuild path on ESP32-WROOM.
SET_LOOP_TASK_STACK_SIZE(12 * 1024);

// Diagnostic counters: max loop time and OLED transfer time are reported periodically.
static uint32_t g_loopMaxUs = 0;
static uint32_t g_displayLastUs = 0, g_displayMaxUs = 0;
static uint8_t g_lastDisplayFrame[1024];
static bool g_displayFrameValid = false;
extern bool displayReady;
static uint8_t i2cFaultStreak = 0;
static bool i2cRecoverBus() {
 Wire.end();
 pinMode(PIN_SDA, INPUT_PULLUP); pinMode(PIN_SCL, INPUT_PULLUP);
 for (uint8_t i = 0; i < 9 && digitalRead(PIN_SDA) == LOW; i++) {
  pinMode(PIN_SCL, OUTPUT); digitalWrite(PIN_SCL, LOW); delayMicroseconds(5);
  pinMode(PIN_SCL, INPUT_PULLUP); delayMicroseconds(5);
 }
 pinMode(PIN_SDA, OUTPUT); digitalWrite(PIN_SDA, LOW); delayMicroseconds(5);
 pinMode(PIN_SCL, INPUT_PULLUP); delayMicroseconds(5);
 pinMode(PIN_SDA, INPUT_PULLUP); delayMicroseconds(5);
 Wire.begin(PIN_SDA, PIN_SCL); Wire.setClock(400000); Wire.setTimeOut(20);
 return digitalRead(PIN_SDA) == HIGH && digitalRead(PIN_SCL) == HIGH;
}
void displayFlushMeasured() {
 const uint8_t *frame = display.getBuffer();
 if (!frame) return;
 if (g_displayFrameValid && memcmp(frame, g_lastDisplayFrame, sizeof(g_lastDisplayFrame)) == 0) {
  g_displayLastUs = 0;
  return; // no I2C traffic when the framebuffer is unchanged
 }
 uint32_t t0 = micros();
 display.display();
 g_displayLastUs = micros() - t0;
 memcpy(g_lastDisplayFrame, frame, sizeof(g_lastDisplayFrame));
 g_displayFrameValid = true;
 if (digitalRead(PIN_SDA) == LOW || digitalRead(PIN_SCL) == LOW) {
  if (i2cFaultStreak < 255) i2cFaultStreak++;
  bool recovered = i2cRecoverBus();
  if (!recovered || i2cFaultStreak >= 3) {
   displayReady = false;
   pumpHardOff(); digitalWrite(PIN_RAIL, RELAY_OFF); injStop();
  }
 } else i2cFaultStreak = 0;
 if (g_displayLastUs > g_displayMaxUs) g_displayMaxUs = g_displayLastUs;
 if (g_displayLastUs == 0) g_displayLastUs = 1;
}

bool displayReady = false;
bool storageCanWriteNow() {
 return pumpMode == PM_OFF && !injOn && !g_run && !resBusy && !calSessActive();
}
static void memoryDiagTick() {
#if INJ_MEM_DEBUG
 static uint32_t lastAt = 0;
 uint32_t now = millis();
 if (!serialLink && (uint32_t)(now - lastAt) >= 10000U) {
  lastAt = now;
  if (Serial.availableForWrite() < 160) return; // لاگ منابع نباید loop را به‌خاطر UART متوقف کند.
  UBaseType_t stackWords = uxTaskGetStackHighWaterMark(NULL);
  Serial.printf("[MEM] free=%u min=%u largest=%u stack_hw=%u loop_max_us=%lu oled_last_us=%lu oled_max_us=%lu txDropped=%u reset=%d cfgSaveFault=%u blobSaveFault=%u authStorageFault=%u\\n",
   (unsigned)heap_caps_get_free_size(MALLOC_CAP_8BIT),
   (unsigned)heap_caps_get_minimum_free_size(MALLOC_CAP_8BIT),
   (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT),
   (unsigned)stackWords, (unsigned long)g_loopMaxUs,
   (unsigned long)g_displayLastUs, (unsigned long)g_displayMaxUs,
#if ENABLE_BLE
   (unsigned)txDropped,
#else
   0U,
#endif
   (int)esp_reset_reason(), cfgSaveFault ? 1U : 0U, blobSaveFault ? 1U : 0U, authStorageFault ? 1U : 0U);
 }
#endif
}
void setup() {
 Serial.setTxBufferSize(1024);
 Serial.begin(115200);
 enableLoopWDT();
 g_loopBeatMs = millis();
 const esp_reset_reason_t bootResetReason = esp_reset_reason();
 Serial.printf("[BOOT] reset_reason=%d\n", (int)bootResetReason);
 analogSetPinAttenuation(PIN_RES, ADC_11db);
#if ENABLE_VOLTAGE_SENSOR
 analogSetPinAttenuation(PIN_VSENS, ADC_11db);
#endif
#if ENABLE_LIQUID_TEMP_SENSOR
 analogSetPinAttenuation(PIN_NTC, ADC_11db);
#endif
 for (int i = 0; i < 4; i++) { pinMode(INJ_PINS[i], OUTPUT); digitalWrite(INJ_PINS[i], LOW); }
 pinMode(PIN_PUMP, OUTPUT);  digitalWrite(PIN_PUMP, RELAY_OFF);
 pinMode(PIN_RAIL, OUTPUT);  digitalWrite(PIN_RAIL, RELAY_OFF);
 pinMode(PIN_BUZ, OUTPUT);   digitalWrite(PIN_BUZ, LOW);
 beepInit();
 pinMode(PIN_NEXT, INPUT_PULLUP);
 pinMode(PIN_PREV, INPUT_PULLUP);
 pinMode(PIN_BACK, INPUT_PULLUP);
 pinMode(PIN_OK, INPUT_PULLUP);
 pinMode(PIN_P_UP, INPUT_PULLUP);
 pinMode(PIN_P_DN, INPUT_PULLUP);
 Wire.begin(PIN_SDA, PIN_SCL);
 Wire.setClock(400000);
 Wire.setTimeOut(20);
 displayReady = display.begin(SSD1306_SWITCHCAPVCC, 0x3C);
 if (!displayReady) Serial.println("FATAL: OLED not found; outputs locked OFF, BLE/serial diagnostics remain available.");
 if (displayReady) display.cp437(true);
 // پاک‌سازی کالیبراسیون و PIN فقط پس از ریست ناشی از خطای داخلی؛ روشن‌شدن عادی اطلاعات را نگه می‌دارد.
 const bool faultReset =
     bootResetReason == ESP_RST_SW ||
     bootResetReason == ESP_RST_PANIC ||
     bootResetReason == ESP_RST_INT_WDT ||
     bootResetReason == ESP_RST_TASK_WDT ||
     bootResetReason == ESP_RST_WDT ||
     bootResetReason == ESP_RST_BROWNOUT;
 if (faultReset) {
  const bool calCleared = calFactoryReset();
  const bool pinsCleared = authFactoryClear();
  Serial.printf("[BOOT] fault-reset safety clear: calibration=%s pins=%s\n",
                calCleared ? "OK" : "FAIL", pinsCleared ? "OK" : "FAIL");
 }
 loadCfg();
 authLoad();
 calLoadAll();     // تنظیمات، نقاط، مرحله‌ها و جدول ضرایب از NVS؛ جدول ریز PCHIP یک‌بار ساخته می‌شود
 pumpInit();
 if (!injRmtInit()) Serial.println("RMT INIT FAILED: injector outputs will remain disabled");
 bleInit();
 if (displayReady) {
  for (uint8_t f = 0; f < 16; f++) {
   display.clearDisplay(); drawInjV(34, f); drawInjV(94, f + 3); display.display();
   if (f == 0) beep(2000, 60);
   delay(20);
  }
 }
 screen = SCR_MAIN;
 flipDir = 1;
}
void loop() {
 const uint32_t loopStartUs = micros();
 g_loopBeatMs = millis();
 feedLoopWDT();
 static bool voltageStopHandled = false, ntcStopHandled = false, deadStopHandled = false, injFaultHandled = false;
 pumpTick();
 beepTick();
 memoryDiagTick();
 injRmtUpdate();
 if (injRmtFault && !injFaultHandled) { injFaultHandled = true; emergencyStop(); }
 if (!injRmtFault) injFaultHandled = false;
 if (voltageLowLatch && !voltageStopHandled) { voltageStopHandled = true; emergencyStop(); }
 if (!voltageLowLatch) voltageStopHandled = false;
 if (ntcFaultShutdown && !ntcStopHandled) { ntcStopHandled = true; emergencyStop(); }
 if (!ntcFaultShutdown) ntcStopHandled = false;
 if (deadTripped && !deadStopHandled) { deadStopHandled = true; emergencyStop(); }
 if (!deadTripped) deadStopHandled = false;
 if (pumpOor && (screen == SCR_RUN || screen == SCR_UMAX)) emergencyStop();  // خارج از محدوده جدول: توقف کامل، نه استفاده از مقدار لبه
 if (alarmOverLatch) { if (!overHandled) { overHandled = true; emergencyStop(); } } else overHandled = false;   // دمای بالا: توقف کامل تا خنک‌شدن
 serialPoll();
 if (displayReady) bleProcess(); // بدون OLED هیچ فرمانی که بتواند خروجی را فعال کند پذیرفته نمی‌شود.
 if (!displayReady) {
  pumpHardOff(); digitalWrite(PIN_RAIL, RELAY_OFF); injStop();
  // خرابی OLED نباید موتور مقاومت را در حالت نیمه‌فعال رها کند.
  if (resBusy) { resAbort = true; resTick(); }
  bleTxService(); delay(10); return;
 }
 calSafetyTick(ENABLE_BLE && bleConnected);
 lkTick();
 alarmBeepTick();
 static uint32_t washStopBeepAt = 0;
 if ((washStopBeepActive || screen == SCR_PAUSE) && curTest != TST_ULTRA &&
     (uint32_t)(millis() - washStopBeepAt) >= 2000U) { washStopBeepAt = millis(); beep(1000, 80); }
 bool nextStep = btnPressed(btnNext);
 bool prevStep = btnPressed(btnPrev);
 int d = (nextStep ? 1 : 0) - (prevStep ? 1 : 0);
 bool okBtn = btnPressed(btnOk) || blePressOK;
 bool ok = okBtn;
 bool back     = btnPressed(btnBack) || blePressBack;
 blePressOK = false; blePressBack = false;
 if (ok || back || d) authTouch(0);
 static uint32_t lastDraw = 0, lastAnim = 0;
 switch (screen) {
  case SCR_MAIN:
   if (d) moveCard(mainIdx, ACT_COUNT, d);
   if (ok) {
    beep(2200, 20);
    switch (mainIdx) {
     case ACT_SETTINGS: setIdx = 0; gotoScreen(SCR_SETTINGS, 1); break;
     case ACT_RES:
      resFromWash = false;
      if (!resStart(0x0F, RES_OWNER_MENU)) { gotoScreen(SCR_MAIN, -1); beep(600, 120); }
      break;
     case ACT_COIL: coilHealthRun(); break;
     case ACT_MANUAL:   startWizard(1); break;
     case ACT_SINGLE:   if (!sg.mask) sg.mask = (uint8_t)(1U << (sg.inj - 1)); sg.mask &= (uint8_t)((1U << cfg.cyl) - 1U); sgSelectIdx = 0; startWizard(2); break;
     case ACT_ULTRA:    startWizard(3); break;
     case ACT_UMAX:     umaxBegin(); break;
     default:           curTest = actTest[mainIdx]; gotoScreen(SCR_CONFIRM, 1); break;
    }
   }
   break;
  case SCR_PARAM: {
   uint8_t id = wizSeq[wizIdx];
   static uint32_t sgHoldAt = 0, manualRepeatAt = 0;
   static bool sgHoldAdvanced = false;
   uint32_t now = millis();
   if (id == P_SG_INJ) {
    if (d) { sgSelectIdx = (uint8_t)((sgSelectIdx + cfg.cyl + d) % cfg.cyl); dirty = true; }
    if (ok) {
     uint8_t bit = (uint8_t)(1U << sgSelectIdx);
     if (sg.mask & bit) {
      if ((sg.mask & (uint8_t)~bit) != 0) sg.mask &= (uint8_t)~bit;
      else beep(700, 80);
     } else sg.mask |= bit;
     for (uint8_t i = 0; i < cfg.cyl; i++) if (sg.mask & (1U << i)) { sg.inj = i + 1; break; }
     dirty = true;
    }
    if (btnOk.state) {
     if (!sgHoldAt) sgHoldAt = now;
     else if (!sgHoldAdvanced && now - sgHoldAt >= 800U) {
      sgHoldAdvanced = true;
      if (wizIdx + 1 < wizLen) { wizIdx++; flipDir = 1; dirty = true; }
     }
    } else { sgHoldAt = 0; sgHoldAdvanced = false; }
    if (back) {
     beep(1500, 20);
     if (wizIdx > 0) { wizIdx--; flipDir = -1; dirty = true; }
     else { saveAll(); gotoScreen(SCR_MAIN, -1); }
    }
    break;
   }
   if (d) { long mn, mx, st; pRange(id, mn, mx, st); pSet(id, pGet(id) + (long)d * st); dirty = true; }
   if (wizKind == 1 && (id == P_MAN_RPM || id == P_MAN_PULSE)) {
    long mn, mx, st; pRange(id, mn, mx, st);
    int dir = btnNext.state ? 1 : (btnPrev.state ? -1 : 0);
    if (dir && (uint32_t)(now - (dir > 0 ? btnNext.t : btnPrev.t)) >= 2000U &&
        (!manualRepeatAt || (uint32_t)(now - manualRepeatAt) >= 250U)) {
     pSet(id, pGet(id) + (long)dir * st);
     manualRepeatAt = now; dirty = true;
    } else if (!dir) manualRepeatAt = 0;
   } else manualRepeatAt = 0;
   if (ok) {
    beep(2200, 20);
    if (wizIdx + 1 < wizLen) { wizIdx++; flipDir = 1; dirty = true; }
    else {
     saveAll();
     if (wizKind == 0) gotoScreen(paramRet, -1);
     else { curTest = (wizKind == 1) ? TST_MANUAL : (wizKind == 2) ? TST_SINGLE : TST_ULTRA; gotoScreen(SCR_CONFIRM, 1); }
    }
   }
   if (back) {
    beep(1500, 20);
    if (wizIdx > 0) { wizIdx--; flipDir = -1; dirty = true; }
    else { saveAll(); gotoScreen((uint8_t)(wizKind == 0 ? paramRet : (uint8_t)SCR_MAIN), -1); }
   }
  } break;
  case SCR_SETTINGS:
   if (d) moveCard(setIdx, SET_N, d);
   if (ok) {
    beep(2200, 20);
    if (setIdx == 0)      startOneParam(P_CFG_CYL, SCR_SETTINGS);
    else if (setIdx == 1) startOneParam(P_CFG_TIME, SCR_SETTINGS);
    else if (setIdx == 2) startPinFlow(PA_PUMPCTL);   // «کنترل پمپ» فعال/غیرفعال: با رمز؛ همان لحظه در حافظه ثبت می‌شود
    else if (setIdx == 3) startPinFlow(PA_CAL);       // کالیبراسیون: با رمز
    else if (setIdx == 4) startPinFlow(PA_FAC);       // تنظیمات کارخانه: با رمز
    else { saveAll(); gotoScreen(SCR_MAIN, -1); }
   }
   if (back) { beep(1500, 20); saveAll(); gotoScreen(SCR_MAIN, -1); }
   break;
  case SCR_PIN:
   pinUiLoop(d, ok, back);
   break;
  case SCR_CONFIRM:
   if (ok) beginTest();
   else if (back) {
    beep(1500, 20);
    if (curTest == TST_MANUAL) wizardResume(1);
    else if (curTest == TST_SINGLE) wizardResume(2);
    else if (curTest == TST_ULTRA) wizardResume(3);
    else gotoScreen(SCR_MAIN, -1);
   }
   break;
  case SCR_RES: {
   // در زمان اندازه‌گیری، OK پنجره‌ی 100ms را قطع نمی‌کند؛ BACK فقط لغو را علامت می‌زند.
   if (resBusy) {
    if (back) resAbort = true;
    break;
   }
   // شستشوی خودکار: OK (تأیید) در هر حالت شستشو را شروع می‌کند، حتی اگر انژکتوری قطع/خراب باشد
   bool autoGo = resFromWash;
   if (resFromWash && (uint32_t)(millis() - resShownAt) >= 1000U) {
    resFromWash = false;
    if (injEnMask) launchTest(); else { beep(600, 350); gotoScreen(SCR_MAIN, -1); }
   } else if (back && !resFromWash) { beep(1500, 20); gotoScreen(SCR_MAIN, -1); }
   else if (autoGo && millis() - lastDraw >= 100) { dirty = true; lastDraw = millis(); }
  } break;
  case SCR_RUN: {
   if (washDrainActive) { washDrainTick(false); break; }
   if (testPrepActive) { testPrepTick(back); break; }
   uint32_t el = millis() - testStart;
   if (back) { pauseRun(el); break; }
   if (ok) {
    if (curTest == TST_CLEAN) { beep(800, 40); break; }
    if (curTest == TST_LEAK) {
     if (el >= LEAK_PUMP_ON_MS && el < LEAK_TOTAL_MS) {
      uint32_t jump = min(10000UL, LEAK_TOTAL_MS - el);
      testStart -= jump; beep(1500, 20);
     } else beep(800, 40);
     break;
    }
    uint32_t nb = nextBoundary(el);
    if (nb == 0) beep(800, 40);
    else if (nb >= testTotal) { finishTest(true, testTotal); break; }
    else { testStart -= (nb - el); el = nb; beep(2200, 30); lastSig = 0xFFFFFFFF; }
   }
   if (el >= testTotal) { finishTest(true, testTotal); break; }
   uint32_t rpm, pulse; bool inject;
   profile(curTest, el, testTotal, rpm, pulse, inject);
   g_rpm = rpm; g_pulseUs = pulse;
   pumpMode = (curTest == TST_ULTRA) ? PM_OFF : (curTest == TST_LEAK ? (el < LEAK_PUMP_ON_MS ? PM_LEAK5 : PM_OFF) : (inject ? PM_WORK : PM_LEAK));
   if (curTest == TST_LEAK || (curTest == TST_CLEAN && el < leakPhaseMs())) digitalWrite(PIN_RAIL, RELAY_ON);
   pumpButtons();
   if (inject != injOn) { injOn = inject; if (inject) injStart(); else injStop(); }
   bool leakPhase = (curTest == TST_LEAK) ? (el < LEAK_PUMP_ON_MS) : !inject;
   uint32_t lp = leakPhaseMs();
   uint32_t remain;
   if (lp > 0 && el < lp) remain = (lp - el + 999) / 1000;
   else remain = (testTotal - el + 999) / 1000;
   telRemain = remain;
   uint32_t rpmShown = (rpm + 5) / 10 * 10, pulseShown = usToTenthsMs(pulse);
   stepInfo(el);
   uint32_t sig = remain * 2654435761UL ^ rpmShown * 40503UL ^ pulseShown * 97UL ^ (leakPhase ? 1 : 0) ^ ((uint32_t)runStepNo << 20) ^ ((uint32_t)(pumpOfs + 64) << 12)
    ^ ((uint32_t)(pumpCur + 0.5f) << 4) ^ ((uint32_t)alarmFlags << 16) ^ ((uint32_t)((animF / 12) & 1) << 30);
   if (sig != lastSig && millis() - lastDraw >= 150) {
    drawRun(el, rpmShown, pulseShown, remain, leakPhase);
    drawAlarmOverlay();
    displayFlushMeasured();
    lastSig = sig; lastDraw = millis();
   }
   break;
  }
  case SCR_PAUSE:
   if ((curTest == TST_CLEAN || curTest == TST_UMAX) && (uint32_t)(millis() - pauseBeepAt) >= 2000U) { pauseBeepAt = millis(); beep(1000, 80); }
   if (back) finishTest(false, lastEl);
   else if (ok) resumeRun();
   break;
  case SCR_DONE:
   if (ok || back) { washStopBeepActive = false; beep(1800, 25); gotoScreen(SCR_MAIN, -1); }
   break;
  case SCR_UMAX:
   if (washDrainActive) { washDrainTick(false); break; }
   pumpButtons();
   umaxLoop(back, ok);
   break;
  case SCR_CAL:
   if (calStage == 0) calMenuLoop(d, ok, back);
   else if (calStage == 2) leakCalLoop(d, okBtn, back);
   else calRunLoop(d, okBtn, back);
   break;
  case SCR_QC:
   qcLoop(d, ok, back);
   break;
  case SCR_LEAKT:
   leakLoop(d, ok, back);
   break;
  case SCR_COIL:
   if (back) coilCancelRequested = true;
   break;
  case SCR_FACTORY: {
   if (facMessageActive) {
    if ((uint32_t)(millis() - facMessageAt) >= 900U) {
     facMessageActive = false; gotoScreen(SCR_SETTINGS, -1);
    }
    break;
   }
   bool held = btnOk.state;
   if (!held) { facArmed = true; facHold = 0; }
   else if (facArmed) {
    if (!facHold) facHold = millis();
    if ((uint32_t)(millis() - facHold) >= 2000U) {
     bool calOk = calFactoryReset();
     bool pinOk = authFactoryClear();
     facMessageOk = calOk && pinOk;
     beep(facMessageOk ? 2000 : 600, facMessageOk ? 80 : 350);
     facMessageActive = true; facMessageAt = millis();
     facHold = 0; facArmed = false; dirty = true;
     break;
    }
   }
   if (back) { beep(1500, 20); gotoScreen(SCR_SETTINGS, -1); }
   dirty = true;
  } break;
 }
 resTick();
 coilHealthTick();
 if (screen != SCR_RUN && screen != SCR_UMAX && screen != SCR_CAL && screen != SCR_QC && screen != SCR_COIL) {
  pumpMode = PM_OFF;
  digitalWrite(PIN_RAIL, RELAY_OFF);
 }
 uint32_t animIntervalMs = 60U;
 if (screen == SCR_UMAX || screen == SCR_CAL || screen == SCR_QC || screen == SCR_LEAKT) animIntervalMs = 100U;
 if (millis() - lastAnim >= animIntervalMs) {
  lastAnim = millis();
  animF++;
  if (screen == SCR_MAIN || screen == SCR_SETTINGS || screen == SCR_PARAM || screen == SCR_PIN ||
    screen == SCR_PAUSE || screen == SCR_UMAX || screen == SCR_CAL || screen == SCR_FACTORY || screen == SCR_QC || screen == SCR_LEAKT) dirty = true;
  else if ((alarmFlags && screen != SCR_RUN) || blePassKey) dirty = true;   // چشمک‌زدن هشدار / رمز جفت‌سازی
 }
 if ((d || ok || back) && flipAnimActive) flipAnimActive = false;
 flipAnimateTick();
 if (dirty && screen != SCR_RUN && !flipAnimActive) {
  if (flipDir != 0) {
   memcpy(bufOld, display.getBuffer(), 1024);
   renderCurrent();
   memcpy(bufNew, display.getBuffer(), 1024);
   flipAnimate(flipDir);
   flipDir = 0;
  } else {
   renderCurrent();
   displayFlushMeasured();
  }
  dirty = false;
 }
 if (cfgPending && !resBusy && millis() - cfgPendingAt > 2000 && screen != SCR_RUN && screen != SCR_UMAX && screen != SCR_CAL && screen != SCR_QC) { cfgPending = false; saveCfg(); }
 blobFlushTick();
 pumpSaveLastTick();
 bleTick();
 feedLoopWDT();
 delay(1);
 const uint32_t loopElapsedUs = micros() - loopStartUs;
 if (loopElapsedUs > g_loopMaxUs) g_loopMaxUs = loopElapsedUs;
}
