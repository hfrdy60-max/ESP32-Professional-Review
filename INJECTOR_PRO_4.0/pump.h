#pragma once
// inj_pump.h : تایمر دقیق انژکتور، سنسورها (DS18B20 و ولتاژ)، پمپ PWM و ایمنی
volatile bool     g_run     = false;
volatile uint32_t g_rpm     = 800;
volatile uint32_t g_pulseUs = 2500;
volatile uint8_t  g_mask    = 0x0F;
static esp_timer_handle_t injTimer = nullptr;
static portMUX_TYPE injMux = portMUX_INITIALIZER_UNLOCKED;
static bool     injOpen[4]  = {false, false, false, false};
static uint32_t injNext[4]  = {0, 0, 0, 0};
static uint32_t injClose[4] = {0, 0, 0, 0};
static bool     injStarted  = false;

// وضعیت سنسورها و تایمرهای ایمنی — تعریف سراسری
float tempC = 25.0f;
float supplyV = 12.0f;
bool tempOk = false;
bool voltOk = false;
uint8_t tempBad = 0;
uint32_t tempSampleAt = 0;
uint32_t ntcFaultAt = 0;
bool ntcFaultShutdown = false;
bool voltageLowLatch = false;
uint32_t voltageLowAt = 0;
float tHistT[13];
uint32_t tHistMs[13];
uint8_t tHistN = 0;
uint32_t tHistAt = 0;

// لبه‌های انژکتور دقیق: تایمر چند µs زودتر بیدار می‌شود و تا لحظه‌ی دقیق منتظر می‌ماند
const uint32_t INJ_SPIN_US = 120;
static void injCb(void *) {
 for (uint8_t guard = 0; guard < 6; guard++) {
  bool rearm = false;
  int32_t minDelta = 20000;
  uint32_t now = 0;
  portENTER_CRITICAL(&injMux);
  if (g_run) {
   now = (uint32_t)esp_timer_get_time();
   uint32_t rpm = g_rpm;  if (rpm < 100) rpm = 100;
   uint8_t  mask = g_mask;
   uint32_t period = 120000000UL / rpm;
   uint32_t pulse  = g_pulseUs;
   uint32_t maxPulse = (period / 10) * 8;
   if (pulse > maxPulse) pulse = maxPulse;
   if (!injStarted) {
    int n = 0;
    for (int i = 0; i < 4; i++) if ((mask >> i) & 1) n++;
    if (n < 1) n = 1;
    int k = 0;
    for (int i = 0; i < 4; i++) {
     injOpen[i] = false;
     if ((mask >> i) & 1) { injNext[i] = now + 2000 + (uint32_t)((uint64_t)period * k / n); k++; }
    }
    injStarted = true;
   }
   for (int i = 0; i < 4; i++) {
    if (!((mask >> i) & 1)) { digitalWrite(INJ_PINS[i], LOW); injOpen[i] = false; continue; }
    if (injOpen[i] && (int32_t)(now - injClose[i]) >= 0) { digitalWrite(INJ_PINS[i], LOW); injOpen[i] = false; }
    if (!injOpen[i] && (int32_t)(now - injNext[i]) >= 0) {
     digitalWrite(INJ_PINS[i], HIGH);
     injOpen[i] = true;
     injClose[i] = now + pulse;
     injNext[i] += period;
     if ((int32_t)(now - injNext[i]) > 0) injNext[i] = now + period;
    }
    uint32_t tt = injOpen[i] ? injClose[i] : injNext[i];
    int32_t dl = (int32_t)(tt - now);
    if (dl < minDelta) minDelta = dl;
   }
   if (minDelta < 20) minDelta = 20;
   rearm = true;
  }
  portEXIT_CRITICAL(&injMux);
  if (!rearm) return;
  if (minDelta > (int32_t)INJ_SPIN_US + 40) { esp_timer_start_once(injTimer, (uint64_t)(minDelta - INJ_SPIN_US)); return; }
  uint32_t tEvt = now + (uint32_t)minDelta;
  while ((int32_t)(tEvt - (uint32_t)esp_timer_get_time()) > 0) { }
 }
 esp_timer_start_once(injTimer, 20);
}
void injStart() {
 digitalWrite(PIN_RAIL, RELAY_ON);
 delay(40);
 esp_timer_stop(injTimer);
 portENTER_CRITICAL(&injMux);
 injStarted = false;
 g_run = true;
 portEXIT_CRITICAL(&injMux);
 esp_timer_start_once(injTimer, 200);
}
void injStop() {
 esp_timer_stop(injTimer);
 portENTER_CRITICAL(&injMux);
 g_run = false; injStarted = false;
 for (int i = 0; i < 4; i++) { digitalWrite(INJ_PINS[i], LOW); injOpen[i] = false; }
 portEXIT_CRITICAL(&injMux);
}
// ===================== سنسورها: دما (DS18B20) و ولتاژ تغذیه =====================
bool calibrationValid();
float calcQ(uint32_t rpm, uint32_t pulseUs, uint8_t nAct, float v);
float calPumpPct(float q, bool leak, bool *oor, bool *have);
// ===================== NTC 10K B3950 و پایش دما =====================
// مدار مورد انتظار: 3.3V -- مقاومت ثابت 10K -- GPIO35 -- NTC 10K B3950 -- GND
void tempInit() {
 pinMode(PIN_NTC, INPUT);
 tempOk = false; tempBad = 0; tempSampleAt = 0;
 ntcFaultAt = 0; ntcFaultShutdown = false; tHistN = 0;
}
void tempTick() {
 uint32_t now = millis();
 if (now - tempSampleAt >= 500) {
  tempSampleAt = now;
  uint32_t sum = 0;
  for (uint8_t i = 0; i < 8; i++) sum += analogReadMilliVolts(PIN_NTC);
  float mv = sum / 8.0f;
  bool bad = (mv < 30.0f || mv > 3100.0f);
  if (!bad) {
   float rNtc = 10000.0f * mv / (3300.0f - mv);
   float invK = (1.0f / 298.15f) + (logf(rNtc / 10000.0f) / 3950.0f);
   float t = (1.0f / invK) - 273.15f;
   if (!(t >= -40.0f && t <= 150.0f)) bad = true;
   else { tempC = t; tempOk = true; tempBad = 0; }
  }
  if (bad) {
   if (tempBad < 3) tempBad++;
   if (tempBad >= 3) { tempOk = false; tHistN = 0; }
  }
 }
 if (!tempOk) {
  if (!ntcFaultAt) ntcFaultAt = now;
  if (now - ntcFaultAt >= 300000UL) ntcFaultShutdown = true;
 } else {
  ntcFaultAt = 0; ntcFaultShutdown = false;
 }
 if (tempOk && now - tHistAt >= 5000) {
  tHistAt = now;
  if (tHistN == 13) { for (uint8_t i = 0; i < 12; i++) { tHistT[i] = tHistT[i + 1]; tHistMs[i] = tHistMs[i + 1]; } tHistN = 12; }
  tHistT[tHistN] = tempC; tHistMs[tHistN] = now; tHistN++;
 }
}
// پایدار = شیب دما کمتر از 0.2 درجه در دقیقه. شیب با کمترین مربعات روی نمونه‌های 5 ثانیه‌ای حساب می‌شود
// (برای کاهش اثر نویز ADC در اندازه‌گیری NTC). حداقل 25 ثانیه داده لازم است.
bool tempStable() {
 if (!tempOk || tHistN < 6) return false;
 float span = (tHistMs[tHistN - 1] - tHistMs[0]) / 60000.0f;
 if (span < 0.4f) return false;
 float sx = 0, sy = 0, sxx = 0, sxy = 0;
 for (uint8_t i = 0; i < tHistN; i++) { float x = (tHistMs[i] - tHistMs[0]) / 60000.0f, y = tHistT[i]; sx += x; sy += y; sxx += x * x; sxy += x * y; }
 float den = tHistN * sxx - sx * sx;
 if (den < 1e-6f) return false;
 float slope = (tHistN * sxy - sx * sy) / den;
 return fabsf(slope) < CAL_TSLOPE_MAX;
}
float vBuf[16]; uint8_t vN = 0, vI = 0; uint32_t vAt = 0;
void voltSample() {
 uint32_t s = 0;
 for (int i = 0; i < 4; i++) s += analogReadMilliVolts(PIN_VSENS);
 float mv = s / 4.0f, v;
#if SIM_ANALOG
 v = 8.0f + (mv / 3300.0f) * 8.0f;
#else
 v = mv / 1000.0f * VSENS_K * cset.vk;
#endif
 vBuf[vI] = v; vI = (vI + 1) & 15; if (vN < 16) vN++;
 float a = 0; for (uint8_t i = 0; i < vN; i++) a += vBuf[i];
 supplyV = a / vN; voltOk = (supplyV >= V_MIN_VALID);
}
void voltTick() { uint32_t n = millis(); if (n - vAt < 40) return; vAt = n; voltSample(); }   // میانگین متحرک 16 نمونه؛ پمپ روشن = ولتاژ زیر بار
// ===================== پمپ: PWM آزاد (feedforward) =====================
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
#define PUMP_ATTACH() ledcAttach(PIN_PUMP, PUMP_PWM_HZ, PUMP_PWM_BITS)
#define PUMP_WRITE(d) ledcWrite(PIN_PUMP, (d))
#else
#define PUMP_ATTACH() do { ledcSetup(PUMP_CH, PUMP_PWM_HZ, PUMP_PWM_BITS); ledcAttachPin(PIN_PUMP, PUMP_CH); } while (0)
#define PUMP_WRITE(d) ledcWrite(PUMP_CH, (d))
#endif
uint8_t pumpMode = PM_OFF;
float   pumpCur = 0.0f, pumpManualPct = 0.0f, pumpBase = 0.0f, pumpOutPct = 0.0f, pumpQ = 0.0f;
int8_t  pumpOfs = 0;
bool    pumpOfsLock = false, pumpOor = false, pumpHaveTbl = true;
uint8_t alarmFlags = 0;
bool    alarmOverLatch = false, deadTripped = false, phoneLostFlag = false;
uint32_t deadStart = 0, pumpPrimeUntil = 0, pumpLastT = 0;
float pumpQNow() {
 if (!injOn || !g_run) return 0.0f;
 return calcQ(g_rpm, g_pulseUs, (uint8_t)__builtin_popcount(g_mask & 0x0F), voltOk ? supplyV : cset.vref);
}
// درصد فرمان پمپ (قبل از جبران ولتاژ): جدول(Q) × ضریب(V,T) + آفست دکمه‌ها
float pumpCompute() {
 pumpOor = false;
 pumpQ = pumpQNow();
 if (pumpMode == PM_OFF) return 0.0f;
 if (pumpMode == PM_MANUAL) { pumpBase = pumpManualPct; pumpHaveTbl = true; return constrain(pumpManualPct, 0.0f, 100.0f); }
 float pct;
 if (!pumpCtl) { pct = pumpLastDuty; pumpHaveTbl = true; }
 else pct = calPumpPct(pumpMode == PM_LEAK ? 0.0f : pumpQ, pumpMode == PM_LEAK, &pumpOor, &pumpHaveTbl);
 pumpBase = pct;
 return constrain(pct + (pumpOfsLock ? 0 : (int)pumpOfs), 0.0f, 100.0f);
}
void pumpHardOff() { pumpMode = PM_OFF; pumpCur = 0.0f; pumpOutPct = 0.0f; PUMP_WRITE(0); }
void pumpTick();
void pumpPrime() {   // استارت نرم (مثل نسخه‌ی قبل: کوتاه و بلوکه‌کننده)
 pumpPrimeUntil = millis() + PUMP_PRIME_MS + 200; deadStart = 0;
 uint32_t t0 = millis();
 while (millis() - t0 < PUMP_PRIME_MS) { pumpTick(); delay(5); }
}
void pumpInit() {
 PUMP_ATTACH(); PUMP_WRITE(0);
 for (int i = 0; i < 16; i++) voltSample();
 tempInit();
}
void pumpTick() {
 uint32_t now = millis();
 float dt = pumpLastT ? (now - pumpLastT) / 1000.0f : 0.01f;
 if (dt > 0.2f) dt = 0.2f;
 pumpLastT = now;
 tempTick(); voltTick();
 // افت ولتاژ: زیر 9.0V به مدت پیوسته 3s توقف؛ بازیابی فقط بالاتر از 9.5V
 if (supplyV < 9.0f) {
  if (!voltageLowAt) voltageLowAt = now;
  if (now - voltageLowAt >= 3000UL) voltageLowLatch = true;
 } else if (!voltageLowLatch) {
  voltageLowAt = 0;
 }
 if (voltageLowLatch && supplyV > 9.5f) { voltageLowLatch = false; voltageLowAt = 0; }
 // ---- ایمنی: دمای بالا (قفل تا تأیید و خنک‌شدن)، سنسور دما، بن‌بست
 if (tempOk && tempC >= cset.tmax) alarmOverLatch = true;
 else if (alarmOverLatch && tempOk && tempC < cset.tmax - 3.0f) alarmOverLatch = false;   // قفل دمای بالا: خودکار بعد از خنک‌شدن باز می‌شود (تست متوقف‌شده خودش شروع نمی‌شود)
 bool dh = (pumpMode != PM_OFF && pumpCur > 1.0f && !injOn && now > pumpPrimeUntil);
 if (!dh) deadStart = 0;
 else if (!deadStart) deadStart = now;
 else {
  // سقف قطعی بدون مصرف: 30s در حالت عادی و 60s در تست نشتی؛ تنظیم کالیبراسیون فقط می‌تواند کوتاه‌تر کند.
  uint32_t hardLimitSec = (pumpMode == PM_LEAK) ? 60UL : 30UL;
  uint32_t configuredSec = cset.deadheadSec;
  uint32_t effectiveLimitSec = (configuredSec < hardLimitSec) ? configuredSec : hardLimitSec;
  if (now - deadStart >= effectiveLimitSec * 1000UL) deadTripped = true;
 }
 if (pumpMode == PM_OFF) { deadTripped = false; deadStart = 0; }
 float target = pumpCompute();
 uint8_t a = 0;
 if (alarmOverLatch) a |= AL_OVER;
 if (!tempOk && now > 6000) a |= AL_SENSOR;             // بی‌صدا به ضریب 1 برنگرد: هشدار دائمی
 if (deadTripped) a |= AL_DEAD;
 if (supplyV < 9.0f || voltageLowLatch) a |= AL_LOWV;
 if (pumpMode != PM_OFF && pumpOor) a |= AL_OOR;
 if (pumpMode != PM_OFF && pumpMode != PM_MANUAL && pumpCtl && !pumpHaveTbl) a |= AL_NOCAL;
 if (phoneLostFlag) a |= AL_PHONE;
 alarmFlags = a;
 if (alarmOverLatch || deadTripped || voltageLowLatch || ntcFaultShutdown) { target = 0.0f; pumpCur = 0.0f; }
 if (target > 0.5f && pumpCur < 0.5f) pumpCur = min(cset.pctMinStart, target);   // استارت با حداقل duty
 if (target > pumpCur) { pumpCur += PUMP_RAMP_UP * dt; if (pumpCur > target) pumpCur = target; }
 else if (target < pumpCur) { pumpCur -= PUMP_RAMP_DN * dt; if (pumpCur < target) pumpCur = target; }
 if (pumpCur < 0.01f) pumpCur = 0.0f;
 if (pumpCtl && pumpMode == PM_WORK && pumpCur > 0.0f) pumpLastDuty = constrain(pumpCur - (pumpOfsLock ? 0 : pumpOfs), 0.0f, 100.0f);
 float vs = voltOk ? supplyV : cset.vref;
 float duty = pumpCur / 100.0f * cset.vref / vs;               // جبران ولتاژ تغذیه
 duty = constrain(duty, 0.0f, 1.0f);
 float cap = cset.pctMax / 100.0f;                              // سقف توان در سمت دستگاه
 if (duty > cap) duty = cap;
 pumpOutPct = duty * 100.0f;
 PUMP_WRITE((uint32_t)(duty * ((1UL << PUMP_PWM_BITS) - 1) + 0.5f));
}
// تا وقتی دما بالاست هیچ تستی شروع نمی‌شود
bool alarmAckOver() { return !alarmOverLatch; }
bool startBlocked() {
 if (alarmOverLatch || voltageLowLatch || ntcFaultShutdown) { beep(600, 300); return true; }
 if (!calibrationValid()) { Serial.println("START BLOCKED: valid pump calibration required"); beep(600, 300); return true; }
 return false;
}
