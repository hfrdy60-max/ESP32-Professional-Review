
#if ENABLE_VOLTAGE_SENSOR
float vBuf[16]; uint8_t vN = 0, vI = 0; uint32_t vAt = 0;
void voltSample() {
 static uint8_t invalidSamples = 0;
 uint32_t s = 0;
 for (int i = 0; i < 4; i++) s += analogReadMilliVolts(PIN_VSENS);
 float mv = s / 4.0f, v;
#if SIM_ANALOG
 v = 8.0f + (mv / 3300.0f) * 8.0f;
#else
 v = mv / 1000.0f * VSENS_K * (sensorCal.voltageCalibrated ? sensorCal.voltageScale : cset.vk);
#endif
 vBuf[vI] = v; vI = (vI + 1) & 15; if (vN < 16) vN++;
 float a = 0; for (uint8_t i = 0; i < vN; i++) a += vBuf[i];
 supplyV = a / vN;
 voltOk = isfinite(supplyV) && supplyV >= V_MIN_VALID && supplyV <= V_MAX_VALID;
 if (voltOk) invalidSamples = 0;
 else if (invalidSamples < 3) invalidSamples++;
 voltageSensorFault = (invalidSamples >= 3);
}
void voltTick() { uint32_t n = millis(); if (n - vAt < 40) return; vAt = n; voltSample(); }   

#else
// No voltage ADC is fitted: calculations use the configured nominal reference voltage.
void voltSample() { supplyV = cset.vref; voltOk = false; voltageSensorFault = false; }
void voltTick() { supplyV = cset.vref; voltOk = false; voltageSensorFault = false; }
#endif

// Automatic pump-map control is permitted only when ALL fitted sensors are
// live and individually calibrated, and the multi-point pump table is valid.
// Rev4 (voltage divider fitted, NTC not fitted): the voltage sensor alone is enough, the
// flow map is then used without temperature correction (calCorr() == 1).
bool pumpSensorCalibrationReady() {
#if ENABLE_VOLTAGE_SENSOR && ENABLE_LIQUID_TEMP_SENSOR
 return voltOk && tempOk && sensorCal.voltageCalibrated && sensorCal.tempCalibrated;
#elif ENABLE_VOLTAGE_SENSOR
 return voltOk && sensorCal.voltageCalibrated;
#else
 return false;
#endif
}
bool pumpAutoCalibrationReady() {
 return pumpCtl && pumpSensorCalibrationReady() && calibrationValid();
}
bool pumpManualFallbackActive() {
 return pumpCtl && !pumpAutoCalibrationReady();
}

static bool pumpPwmReady = false;
#define PUMP_ATTACH() (pumpPwmReady = ledcAttachChannel(PIN_PUMP, PUMP_PWM_HZ, PUMP_PWM_BITS, PUMP_CH))
#define PUMP_WRITE(d) do { if (pumpPwmReady) ledcWrite(PIN_PUMP, (d)); } while (0)
volatile uint8_t pumpMode = PM_OFF;
volatile bool pumpPrepFullDuty = false; // 1-second fuel-rail prime bypasses the normal ramp, but never bypasses shutdown interlocks.
float   pumpCur = 0.0f, pumpManualPct = 0.0f, pumpBase = 0.0f, pumpOutPct = 0.0f, pumpQ = 0.0f;
float pumpFallbackPct = PUMP_DEF_WORK;
uint32_t pumpFallbackBeepAt = 0;
int8_t  pumpOfs = 0;
bool    pumpOfsLock = false, pumpOor = false, pumpHaveTbl = true;
uint8_t alarmFlags = 0;
bool    alarmOverLatch = false, deadTripped = false, phoneLostFlag = false;
uint32_t deadStart = 0, pumpPrimeUntil = 0, pumpLastT = 0;
// Any latched condition that must stop and block actuators.
inline bool hardFault() {
 return alarmOverLatch || voltageLowLatch || ntcFaultShutdown || deadTripped ||
        voltageSensorFault || injRmtFault;
}
float pumpQNow() {
 if (!injOn || !g_run) return 0.0f;
 return calcQ(g_rpm, g_pulseUs, (uint8_t)__builtin_popcount(g_mask & 0x0F), voltOk ? supplyV : cset.vref);
}

float pumpCompute() {
 pumpOor = false;
 pumpQ = pumpQNow();
 if (pumpMode == PM_OFF) return 0.0f;
 // Explicit manual calibration screens and the mandatory rail-prime mode retain
 // their own commanded value; normal operation follows the settings switch.
 if (pumpMode == PM_LEAK5) {
  // The 5-bar mechanical-gauge calibration is independent of the optional V/T sensors
  // and must take priority over pumpCtl=false and the generic 50% fallback.
  bool validLeakDuty = leak5BarCalibrated && isfinite(leak5BarDuty) &&
                       leak5BarDuty >= 0.0f && leak5BarDuty <= cset.pctMax;
  pumpBase = validLeakDuty ? leak5BarDuty : 0.0f;
  pumpHaveTbl = validLeakDuty;
  pumpOor = !validLeakDuty;
  return validLeakDuty ? constrain(leak5BarDuty, 0.0f, 100.0f) : 0.0f;
 }
 if (pumpMode == PM_MANUAL || pumpMode == PM_LEAKCAL) {
  pumpBase = pumpManualPct; pumpHaveTbl = true;
  return constrain(pumpManualPct, 0.0f, 100.0f);
 }
 // With pump control disabled, command full PWM in ordinary work modes.
 if (!pumpCtl) { pumpBase = 100.0f; pumpHaveTbl = true; return 100.0f; }
 // Missing/uncalibrated sensors OR a missing/invalid flow map select manual PWM.
 if (pumpManualFallbackActive()) {
  pumpBase = pumpFallbackPct; pumpHaveTbl = false;
  return constrain(pumpFallbackPct, 0.0f, 100.0f);
 }
 float pct = calPumpPct(pumpMode == PM_LEAK ? 0.0f : pumpQ, &pumpOor, &pumpHaveTbl);
 pumpBase = pct;
 return constrain(pct + (pumpOfsLock ? 0 : (int)pumpOfs), 0.0f, 100.0f);
}
static void pumpFallbackWarningTick(uint32_t now) {
 bool active = pumpManualFallbackActive() && pumpMode != PM_OFF &&
               pumpMode != PM_MANUAL && pumpMode != PM_LEAKCAL && pumpCur > 0.5f;
 if (!active) { pumpFallbackBeepAt = 0; return; }
 if (!pumpFallbackBeepAt) { pumpFallbackBeepAt = now; return; }
 if ((uint32_t)(now - pumpFallbackBeepAt) >= PUMP_FALLBACK_WARN_MS) {
  beep(750, 100); pumpFallbackBeepAt = now;
 }
}
void pumpHardOff() { pumpPrepFullDuty = false; pumpMode = PM_OFF; pumpCur = 0.0f; pumpOutPct = 0.0f; if (pumpPwmReady) PUMP_WRITE(0); else { pinMode(PIN_PUMP, OUTPUT); digitalWrite(PIN_PUMP, LOW); } }
bool injRmtRecover() {
 if (!actuatorWatchdogReady) return false;
 // Recovery is permitted only while every actuator is idle. A core that failed
 // during setup must be rebuilt, not merely have its fault flag cleared.
 if (g_run || injStartPending || injOn || resBusy || pumpMode != PM_OFF) return false;
 g_run = false; injStartPending = false;
 PUMP_WRITE(0);
 digitalWrite(PIN_RAIL, RELAY_OFF);
 const bool rebuildCore = !injRmtCoreReady;
 if (!injRmtStopChannels()) return false;
 for (uint8_t i = 0; i < 4; i++) {
  if (injRmtEnabled[i] || injRmtChan[i]) return false;
  pinMode(INJ_PINS[i], OUTPUT); digitalWrite(INJ_PINS[i], LOW);
  injRmtTxErrors[i] = 0;
  injNextAt[i] = 0;
 }
 if (rebuildCore) {
  // Clean any partially-created timer/encoder resources from a failed boot init.
  for (uint8_t i = 0; i < 4; i++) {
   if (injPulseTimers[i]) {
    if (esp_timer_delete(injPulseTimers[i]) != ESP_OK) return false;
    injPulseTimers[i] = nullptr;
   }
  }
  if (!injRmtDeleteEncoders()) return false;
 }
 portENTER_CRITICAL(&injRmtMux);
 injAppliedMask = 0; injAppliedPeriodUs = 0; injAppliedPulseUs = 0;
 injAppliedRpm = 0; injAppliedPulse = 0;
 injRmtReconfiguring = false;
 portEXIT_CRITICAL(&injRmtMux);
 injRmtFault = false;
 if (rebuildCore && !injRmtInit()) {
  injRmtFault = true;
  return false;
 }
 g_loopWatchdogTrip = false;
 actuatorWatchdogTripped = false;
 return injRmtCoreReady;
}

void pumpPrime() {   
 pumpPrimeUntil = millis() + PUMP_PRIME_MS + 200;
 deadStart = 0;
}
void pumpInit() {
 PUMP_ATTACH();
 if (!pumpPwmReady) { pumpCtl = false; pumpOor = true; pinMode(PIN_PUMP, OUTPUT); digitalWrite(PIN_PUMP, LOW);  }
 PUMP_WRITE(0);
 for (int i = 0; i < 16; i++) voltSample();
 tempInit();
}
void pumpTick() {
 uint32_t now = millis();
 float dt = pumpLastT ? (now - pumpLastT) / 1000.0f : 0.01f;
 if (dt > 0.2f) dt = 0.2f;
 pumpLastT = now;
 tempTick(); voltTick();
 if (!pumpPwmReady) { pumpMode = PM_OFF; pumpCur = 0.0f; pumpOutPct = 0.0f; pumpOor = true; }
 
 if (supplyV < 9.0f) {
  if (!voltageLowAt) voltageLowAt = now;
  if (now - voltageLowAt >= 3000UL) voltageLowLatch = true;
 } else if (!voltageLowLatch) {
  voltageLowAt = 0;
 }
 if (voltageLowLatch && supplyV > 9.5f) { voltageLowLatch = false; voltageLowAt = 0; }
 
 if (tempOk && tempC >= cset.tmax) alarmOverLatch = true;
 else if (alarmOverLatch && tempOk && tempC < cset.tmax - 3.0f) alarmOverLatch = false;   
 bool dh = (pumpMode != PM_OFF && pumpCur > 1.0f && !injOn && (int32_t)(now - pumpPrimeUntil) > 0);
 if (!dh) deadStart = 0;
 else if (!deadStart) deadStart = now;
 else {
  
  bool leakMode = (pumpMode == PM_LEAK || pumpMode == PM_LEAK5 || pumpMode == PM_LEAKCAL);
  uint32_t hardLimitSec = calZeroStepDeadhead ? (CAL_SETTLE_MS / 1000UL + 30UL) : (leakMode ? 60UL : 30UL);
  uint32_t minimumSec = calZeroStepDeadhead ? (CAL_SETTLE_MS / 1000UL + 30UL) : (leakMode ? 30UL : 1UL);
  uint32_t configuredSec = cset.deadheadSec;
  uint32_t effectiveLimitSec = constrain(configuredSec, minimumSec, hardLimitSec);
  if (now - deadStart >= effectiveLimitSec * 1000UL) deadTripped = true;
 }
 if (pumpMode == PM_OFF) { deadTripped = false; deadStart = 0; }
 float target = pumpCompute();
 uint8_t a = 0;
 if (alarmOverLatch) a |= AL_OVER;
 if (pumpCtl && pumpMode != PM_OFF && !pumpSensorCalibrationReady()) a |= AL_SENSOR;   // includes live + calibrated state of every fitted sensor
 if (deadTripped) a |= AL_DEAD;
 if (supplyV < 9.0f || voltageLowLatch) a |= AL_LOWV;
 if (voltageSensorFault) a |= AL_SENSOR;
 if (pumpMode != PM_OFF && pumpOor) a |= AL_OOR;
 if (pumpMode != PM_OFF && pumpMode != PM_MANUAL && pumpMode != PM_LEAKCAL && pumpCtl && !pumpHaveTbl) a |= AL_NOCAL;
 if (phoneLostFlag) a |= AL_PHONE;
 alarmFlags = a;
 if (hardFault()) {
  target = 0.0f; pumpCur = 0.0f;
 }
 else if (pumpPrepFullDuty) { target = 100.0f; pumpCur = 100.0f; } // no ramp during the specified rail-prime window
 if (target > 0.5f && pumpCur < 0.5f) pumpCur = min(cset.pctMinStart, target);   
 if (target > pumpCur) { pumpCur += PUMP_RAMP_UP * dt; if (pumpCur > target) pumpCur = target; }
 else if (target < pumpCur) { pumpCur -= PUMP_RAMP_DN * dt; if (pumpCur < target) pumpCur = target; }
 if (pumpCur < 0.01f) pumpCur = 0.0f;
 if (pumpAutoCalibrationReady() && pumpMode == PM_WORK && pumpCur > 0.0f) pumpLastDuty = constrain(pumpCur - (pumpOfsLock ? 0 : pumpOfs), 0.0f, 100.0f);
 float vs = (pumpCtl && !pumpManualFallbackActive() && pumpSensorCalibrationReady()) ? supplyV : cset.vref; // manual fallback and control-OFF mean literal PWM
 float duty = pumpCur / 100.0f * cset.vref / vs;               
 if (!isfinite(duty) || !isfinite(pumpCur) || !isfinite(vs) || vs <= 0.0f) {
  pumpOor = true; pumpHardOff(); return;
 }
 duty = constrain(duty, 0.0f, 1.0f);
 float cap = cset.pctMax / 100.0f;                              
 if (duty > cap) duty = cap;
 pumpOutPct = duty * 100.0f;
 PUMP_WRITE((uint32_t)(duty * ((1UL << PUMP_PWM_BITS) - 1) + 0.5f));
 pumpFallbackWarningTick(now);
}

bool alarmAckOver() { return !alarmOverLatch; }
bool startBlocked() {
 if (!injRmtCoreReady || injRmtFault) { beep(600, 300); return true; }
 if (!pumpPwmReady) { beep(600, 300); return true; }
 if (hardFault()) {
  beep(600, 300); return true;
 }
 if (!calSettingsValid) {  beep(600, 300); return true; }
 // Missing sensors/calibration map are handled by the warned 50% manual fallback.
 return false;
}


// ============================== CALIBRATION ==============================
float calDeadUs(float v) {
 static const float ax[5] = {8.0f, 10.0f, 12.0f, 14.0f, 16.0f};
 if (v <= ax[0]) return cset.dead[0];
 if (v >= ax[4]) return cset.dead[4];
 for (int i = 0; i < 4; i++) if (v < ax[i + 1]) return cset.dead[i] + (float)((int)cset.dead[i + 1] - (int)cset.dead[i]) * (v - ax[i]) / (ax[i + 1] - ax[i]);
 return cset.dead[4];
}
float calcQ(uint32_t rpm, uint32_t pulseUs, uint8_t nAct, float v) {
 if (rpm < 100 || pulseUs == 0 || nAct == 0) return 0.0f;
 float period = 120000000.0f / (float)rpm, p = (float)pulseUs;
 if (p > period * 0.8f) p = period * 0.8f;            
 float eff = p - calDeadUs(v);
 if (eff < 0.0f) eff = 0.0f;
 return (float)nAct * cset.qs * eff / period;
}

// Calibration steps store the full 4-injector mask; the effective mask follows the
// configured cylinder count and the resistance-approved injectors.
const uint8_t CAL_STEP_FULL_MASK = 0x0F;
uint8_t calEffMask(const CalStepDef &s) { return (uint8_t)(s.mask & ((1U << cfg.cyl) - 1U) & injEnMask & 0x0F); }
float calStepQ(const CalStepDef &s, float v) { return calcQ(s.rpm, s.pulse, (uint8_t)__builtin_popcount(calEffMask(s)), v); }

float tblPct[TBL_N];
float tblQ0 = 0.0f, tblQ1 = 0.0f;
bool  tblOk = false;
static int sgnf(float x) { return (x > 0) - (x < 0); }
static float pchipEnd(float h0, float h1, float m0, float m1) {
 float d = ((2.0f * h0 + h1) * m0 - h0 * m1) / (h0 + h1);
 if (sgnf(d) != sgnf(m0)) return 0.0f;
 if (sgnf(m0) != sgnf(m1) && fabsf(d) > 3.0f * fabsf(m0)) return 3.0f * m0;
 return d;
}
static void pchipSlopes(const float *x, const float *y, uint8_t n, float *d) {
 if (n < 2) { d[0] = 0.0f; return; }
 float h[CAL_MAXPTS], m[CAL_MAXPTS];
 for (uint8_t k = 0; k + 1 < n; k++) { h[k] = x[k + 1] - x[k]; m[k] = (y[k + 1] - y[k]) / h[k]; }
 if (n == 2) { d[0] = d[1] = m[0]; return; }
 for (uint8_t k = 1; k + 1 < n; k++) {
  if (m[k - 1] * m[k] <= 0.0f) d[k] = 0.0f;
  else { float w1 = 2.0f * h[k] + h[k - 1], w2 = h[k] + 2.0f * h[k - 1]; d[k] = (w1 + w2) / (w1 / m[k - 1] + w2 / m[k]); }
 }
 d[0] = pchipEnd(h[0], h[1], m[0], m[1]);
 d[n - 1] = pchipEnd(h[n - 2], h[n - 3], m[n - 2], m[n - 3]);
}


static void smoothPts(float *y, uint8_t n) {
 if (n < 3) return;
 float v[CAL_MAXPTS]; int w[CAL_MAXPTS]; int m = 0;
 for (uint8_t i = 0; i < n; i++) {
  v[m] = y[i]; w[m] = 1; m++;
  while (m > 1 && v[m - 2] > v[m - 1]) { v[m - 2] = (v[m - 2] * w[m - 2] + v[m - 1] * w[m - 1]) / (w[m - 2] + w[m - 1]); w[m - 2] += w[m - 1]; m--; }
 }
 int idx = 0;
 for (int b = 0; b < m; b++) for (int j = 0; j < w[b]; j++) y[idx++] = v[b];
 float t[CAL_MAXPTS];
 for (uint8_t i = 1; i + 1 < n; i++) t[i] = 0.25f * y[i - 1] + 0.5f * y[i] + 0.25f * y[i + 1];
 for (uint8_t i = 1; i + 1 < n; i++) y[i] = t[i];
}

void calRebuildTable() {
 tblOk = false;
 for (uint16_t i = 0; i < TBL_N; i++) tblPct[i] = 0.0f;
 if (calN == 0 || calN > CAL_MAXPTS) return;
 float x[CAL_MAXPTS], y[CAL_MAXPTS], d[CAL_MAXPTS];
 for (uint8_t i = 0; i < calN; i++) {
  x[i] = calPts[i].q; y[i] = calPts[i].pct;
  if (!isfinite(x[i]) || !isfinite(y[i]) || y[i] < 0.0f || y[i] > 100.0f) return;
  if (i > 0 && !(x[i] > x[i - 1])) return;
 }
 if (cset.smooth) smoothPts(y, calN);
 for (uint8_t i = 0; i < calN; i++) if (!isfinite(y[i])) return;
 tblQ0 = x[0]; tblQ1 = x[calN - 1];
 if (calN == 1) { for (uint16_t i = 0; i < TBL_N; i++) tblPct[i] = y[0]; tblOk = true; return; }
 pchipSlopes(x, y, calN, d);
 for (uint8_t i = 0; i < calN; i++) if (!isfinite(d[i])) return;
 uint8_t k = 0;
 for (uint16_t i = 0; i < TBL_N; i++) {
  float q = tblQ0 + (tblQ1 - tblQ0) * (float)i / (float)(TBL_N - 1);
  while (k + 2 < calN && q > x[k + 1]) k++;
  float h = x[k + 1] - x[k], t = (q - x[k]) / h, t2 = t * t, t3 = t2 * t;
  float v = (2 * t3 - 3 * t2 + 1) * y[k] + (t3 - 2 * t2 + t) * h * d[k] + (-2 * t3 + 3 * t2) * y[k + 1] + (t3 - t2) * h * d[k + 1];
  if (!isfinite(v)) { for (uint16_t j = 0; j < TBL_N; j++) tblPct[j] = 0.0f; return; }
  tblPct[i] = constrain(v, 0.0f, 100.0f);
 }
 tblOk = true;
}

bool calibrationValid() {
 if (!calSettingsValid) return false; // corrupt/non-finite NVS settings require explicit correction
 if (!tblOk || calN < 2 || !(tblQ1 > tblQ0)) return false;
 for (uint8_t i = 0; i < calN; i++) {
  const float q = calPts[i].q;
  const float p = calPts[i].pct;
  if (!(q >= 0.0f && q <= 5000.0f && p >= 0.0f && p <= 100.0f)) return false;
  if (i > 0 && !(calPts[i - 1].q < q)) return false;
 }
 return true;
}

float calLookup(float q, bool *oor) {
 *oor = false;
 if (!tblOk) return -1.0f;
 float tol = max(1.0f, 0.02f * (tblQ1 - tblQ0));
 if (q <= tblQ0) { *oor = (q < tblQ0 - tol); return tblPct[0]; }
 if (q >= tblQ1) { *oor = (q > tblQ1 + tol); return tblPct[TBL_N - 1]; }
 float pos = (q - tblQ0) / (tblQ1 - tblQ0) * (float)(TBL_N - 1);
 uint16_t i = (uint16_t)pos;
 if (i >= TBL_N - 1) return tblPct[TBL_N - 1];
 float f = pos - i;
 return tblPct[i] + (tblPct[i + 1] - tblPct[i]) * f;
}

float gridFactor(float v, float t) {
 v = constrain(v, grid.vAx[0], grid.vAx[2]);
 t = constrain(t, grid.tAx[0], grid.tAx[2]);
 int i = (v <= grid.vAx[1]) ? 0 : 1, j = (t <= grid.tAx[1]) ? 0 : 1;
 float dv = grid.vAx[i + 1] - grid.vAx[i], dt = grid.tAx[j + 1] - grid.tAx[j];
 float fv = dv > 0.0f ? (v - grid.vAx[i]) / dv : 0.0f, ft = dt > 0.0f ? (t - grid.tAx[j]) / dt : 0.0f;
 return (1 - fv) * (1 - ft) * grid.f[i][j] + fv * (1 - ft) * grid.f[i + 1][j] + (1 - fv) * ft * grid.f[i][j + 1] + fv * ft * grid.f[i + 1][j + 1];
}
float calCorr() {
#if ENABLE_VOLTAGE_SENSOR && ENABLE_LIQUID_TEMP_SENSOR
 if (!tempOk || !voltOk) return 1.0f;
 return gridFactor(supplyV, tempC);
#else
 return 1.0f; // No voltage/temperature correction without the optional sensors.
#endif
}

float calPumpPct(float q, bool *oor, bool *have) {
 float b = calLookup(q, oor);
 if (b < 0.0f || *oor) {
  *have = false;
  return 0.0f; 
 }
 *have = true;
 return constrain(b * calCorr(), 0.0f, 100.0f);
}

static float mergeTol(float q) { return max(0.5f, 0.005f * q); }
void calNormalize() {
 for (uint8_t i = 1; i < calN; i++) { CalPt t = calPts[i]; int j = i - 1; while (j >= 0 && calPts[j].q > t.q) { calPts[j + 1] = calPts[j]; j--; } calPts[j + 1] = t; }
 uint8_t m = 0;
 for (uint8_t i = 0; i < calN; i++) {
  if (m > 0 && calPts[i].q - calPts[m - 1].q < mergeTol(calPts[m - 1].q)) {
   CalPt &a = calPts[m - 1]; CalPt &b = calPts[i];
   uint16_t wa = a.w ? a.w : 1, wb = b.w ? b.w : 1;
   a.q = (a.q * wa + b.q * wb) / (wa + wb); a.pct = (a.pct * wa + b.pct * wb) / (wa + wb);
   a.w = (uint8_t)min(255, (int)(wa + wb)); a.v10 = b.v10; if (a.n != b.n) a.n = 0; if (b.step < a.step) a.step = b.step;
  } else calPts[m++] = calPts[i];
 }
 calN = m;
}
bool calNearExisting(float q) { for (uint8_t i = 0; i < calN; i++) if (fabsf(calPts[i].q - q) < mergeTol(q)) return true; return false; }
bool calAddPoint(float q, float pct, uint8_t v10, uint8_t step, uint8_t n = 0) {
 if (!(q >= 0.0f && q <= 5000.0f && pct >= 0.0f && pct <= 100.0f)) return false;
 
 if (calN >= CAL_MAXPTS) {
  int8_t found = -1;
  for (uint8_t i = 0; i < calN; i++) if (fabsf(calPts[i].q - q) < mergeTol(q)) { found = (int8_t)i; break; }
  if (found < 0) return false;
  CalPt &a = calPts[(uint8_t)found];
  uint16_t wa = a.w ? a.w : 1, wb = 1;
  a.q = (a.q * wa + q * wb) / (wa + wb);
  a.pct = (a.pct * wa + pct * wb) / (wa + wb);
  a.w = (uint8_t)min(255, (int)(wa + wb)); a.v10 = v10;
  if (a.n != n) a.n = 0;
  if (step < a.step) a.step = step;
  calNormalize();
  return true;
 }
 calPts[calN].q = q; calPts[calN].pct = pct; calPts[calN].v10 = v10; calPts[calN].step = step; calPts[calN].w = 1; calPts[calN].n = n;
 calN++;
 calNormalize();
 return true;
}
void calRemoveStepPoint(uint8_t step) {
 uint8_t m = 0;
 for (uint8_t i = 0; i < calN; i++) if (!(calPts[i].step == step && calPts[i].w <= 1)) calPts[m++] = calPts[i];
 calN = m;
}
void calDelPoint(uint8_t i) { if (i >= calN) return; for (uint8_t j = i; j + 1 < calN; j++) calPts[j] = calPts[j + 1]; calN--; }
void calCommitPoints() { calNormalize(); calRebuildTable(); calSavePts(); }


void calAutoGen(uint16_t pMin, uint16_t pMax, uint16_t rMin, uint16_t rMax, uint8_t n) {
 n = constrain((int)n, 2, (int)CAL_MAXSTEPS - 1);
 const uint8_t mask = CAL_STEP_FULL_MASK;
 calSteps[0].rpm = 0; calSteps[0].pulse = 0; calSteps[0].mask = mask; calSteps[0].pad = 0;
 for (uint8_t k = 0; k < n; k++) {
  float t = (float)k / (float)(n - 1);
  uint32_t rpm = constrain((int)(rMin + (float)((int)rMax - (int)rMin) * t + 0.5f), 300, 6500);
  uint32_t pulse = constrain((int)(pMin + (float)((int)pMax - (int)pMin) * t + 0.5f), 500, 20000);
  uint32_t maxP = (120000000UL / rpm / 10) * 8;
  if (pulse > maxP) pulse = maxP;
  calSteps[1 + k].rpm = (uint16_t)rpm; calSteps[1 + k].pulse = (uint16_t)pulse; calSteps[1 + k].mask = mask; calSteps[1 + k].pad = 0;
 }
 calNSteps = 1 + n; calCur = 0;
 memset(calDone, 0, sizeof(calDone));
}
bool calStepAdd(uint16_t rpm, uint16_t pulse, uint8_t mask) {
 if (calNSteps >= CAL_MAXSTEPS) return false;
 const uint8_t full = CAL_STEP_FULL_MASK;
 calSteps[calNSteps].rpm = constrain((int)rpm, 300, 6500); calSteps[calNSteps].pulse = constrain((int)pulse, 500, 20000);
 calSteps[calNSteps].mask = (mask & full) ? (mask & full) : full; calSteps[calNSteps].pad = 0;
 calSetDone(calNSteps, false); calNSteps++;
 return true;
}
bool calStepSet(uint8_t i, uint16_t rpm, uint16_t pulse, uint8_t mask) {
 if (i == 0 || i >= calNSteps) return false;   
 const uint8_t full = CAL_STEP_FULL_MASK;
 calSteps[i].rpm = constrain((int)rpm, 300, 6500); calSteps[i].pulse = constrain((int)pulse, 500, 20000);
 calSteps[i].mask = (mask & full) ? (mask & full) : full;
 return true;
}
bool calStepDel(uint8_t i) {
 if (i == 0 || i >= calNSteps) return false;
 for (uint8_t j = i; j + 1 < calNSteps; j++) { calSteps[j] = calSteps[j + 1]; calSetDone(j, calIsDone(j + 1)); }
 calSetDone(calNSteps - 1, false); calNSteps--;
 for (uint8_t k = 0; k < calN; k++) { if (calPts[k].step == i) calPts[k].step = 255; else if (calPts[k].step != 255 && calPts[k].step > i) calPts[k].step--; }
 if (calCur >= calNSteps) calCur = calNSteps - 1;
 return true;
}

enum { CM_OFF = 0, CM_MAIN = 1, CM_GRID = 2 };
enum { RC_OK = 0, RC_SETTLE, RC_WINDOW, RC_TUNST, RC_SENSOR, RC_VOLT, RC_HOT, RC_DOWN, RC_DEAD, RC_FULL, RC_PAUSED, RC_ZERO, RC_NOTBL, RC_IDLE };
enum { CW_DOWN = 1, CW_VOLT = 2, CW_WIN = 4, CW_TUNS = 8 };
struct CalSess {
 uint8_t mode; uint8_t idx; float pct; int8_t lastDir; uint32_t stepT0, moveT; float v0; uint8_t src; bool paused;
 bool dirAsk; uint32_t dirAskT; uint8_t gv, gt, gn; float gsum; uint8_t gsteps[3]; uint32_t savedAt;
} cs = {CM_OFF, 0, 0.0f, 0, 0, 0, 12.0f, 0, false, false, 0, 0, 0, 0, 0.0f, {1, 1, 1}, 0};
bool calSessActive() { return cs.mode != CM_OFF; }
static bool calCheckpointPending = false;
static bool calCheckpointPtsQueued = false, calCheckpointCurQueued = false;
static uint8_t calCheckpointNextIndex = 0xFF;
static bool calResPending = false;
static uint8_t calPendingMode = CM_OFF, calPendingIdx = 0, calPendingGv = 0, calPendingGt = 0, calPendingSrc = 0;
static uint8_t calPendingReturnScreen = SCR_MAIN;
bool calSessPending() { return calResPending; }
static uint8_t calMapped() { return (cs.mode == CM_GRID) ? cs.gsteps[cs.idx] : cs.idx; }
static uint8_t calLimit() { return (cs.mode == CM_GRID) ? 3 : calNSteps; }
uint32_t calStabSec() { uint32_t t0 = max(cs.stepT0, cs.moveT); return (millis() - t0) / 1000; }
bool calInWindow() {
#if ENABLE_VOLTAGE_SENSOR && ENABLE_LIQUID_TEMP_SENSOR
 float cv = (cs.mode == CM_GRID) ? grid.vAx[cs.gv] : cset.vref, ct = (cs.mode == CM_GRID) ? grid.tAx[cs.gt] : cset.tref;
 return voltOk && tempOk && fabsf(supplyV - cv) <= CAL_V_WIN && fabsf(tempC - ct) <= CAL_T_WIN;
#elif ENABLE_VOLTAGE_SENSOR
 return voltOk; // Voltage-only mode: the pump duty is voltage compensated, no T window.
#else
 return true; // Fixed nominal reference mode; sensor-based grid calibration is disabled.
#endif
}
uint8_t calWarnMask() {
 if (cs.mode == CM_OFF) return 0;
 uint8_t m = 0;
 if (cs.lastDir < 0) m |= CW_DOWN;
 if (voltOk && fabsf(supplyV - cs.v0) > CAL_V_WARN) m |= CW_VOLT;
 if (!calInWindow()) m |= CW_WIN;
 if (tempOk && !tempStable()) m |= CW_TUNS;
 return m;
}
static bool calApplyStep() {
 const CalStepDef &s = calSteps[calMapped()];
 injOn = false;
 injStop();
 if (injRmtFault) { pumpHardOff(); digitalWrite(PIN_RAIL, RELAY_OFF); return false; }
 g_mask = calEffMask(s); g_rpm = s.rpm; g_pulseUs = s.pulse;
 if (s.rpm > 0 && g_mask) {
  injOn = true; injStart();
  if (injRmtFault || (!g_run && !injStartPending)) {
   injOn = false; injStop(); pumpHardOff(); digitalWrite(PIN_RAIL, RELAY_OFF); return false;
  }
 } else injOn = false;
 return true;
}

static float calInitialPct() {
 uint8_t si = calMapped();
 if (cs.mode == CM_MAIN) for (uint8_t i = 0; i < calN; i++) if (calPts[i].step == si && calPts[i].w <= 1) return max(0.0f, calPts[i].pct - 3.0f);
 bool oor;
 float b = calLookup(calStepQ(calSteps[si], supplyV), &oor);
 if (b >= 0.0f) return max(0.0f, b - 3.0f);
 return cs.pct > 1.0f ? cs.pct : PUMP_DEF_WORK;
}
bool calGoto(uint8_t idx) {
 if (cs.mode == CM_OFF || idx >= calLimit() || startBlocked()) return false;
 cs.idx = idx;
 const CalStepDef &s = calSteps[calMapped()];
 cs.pct = constrain(calInitialPct(), 0.0f, min(100.0f, cset.pctMax));
 if (!calApplyStep()) return false;
 pumpMode = PM_MANUAL; pumpManualPct = cs.pct; pumpOfs = 0; pumpOfsLock = true; pumpPrime();
 calZeroStepDeadhead = (s.rpm == 0 && s.pulse == 0); deadStart = 0;
 cs.stepT0 = cs.moveT = millis(); cs.lastDir = 1; cs.v0 = supplyV; cs.paused = false; cs.dirAsk = false; phoneLostFlag = false;
 if (cs.mode == CM_MAIN) calCur = idx;
 dirty = true; lastSig = 0xFFFFFFFF;
 return true;
}
void calSessStop() {
 calCheckpointPending = false; calCheckpointPtsQueued = false;
 calCheckpointCurQueued = false; calCheckpointNextIndex = 0xFF;
 calCheckpointWindow = false;
 if (calResPending) {
  calResPending = false;
  resCancel(RES_OWNER_CAL);
  screen = calPendingReturnScreen;
  calStage = 0;
 }
 injStop(); injOn = false; pumpHardOff(); pumpOfsLock = false; deadStart = 0;
 calZeroStepDeadhead = false; cs.mode = CM_OFF; cs.paused = false; phoneLostFlag = false; calStage = 0; dirty = true;
 flipDir = -1;
}
static bool calSessActivate(uint8_t mode, uint8_t idx, uint8_t gv, uint8_t gt, uint8_t src) {
 if (mode == CM_MAIN) {
  if (idx >= calNSteps) idx = 0;
 } else if (mode == CM_GRID) {
  int nz = (int)calNSteps - 1;
  if (!tblOk || nz < 3 || gv > 2 || gt > 2) return false;
  cs.gsteps[0] = (uint8_t)(1 + (int)((nz - 1) * 0.20f + 0.5f));
  cs.gsteps[1] = (uint8_t)(1 + (int)((nz - 1) * 0.50f + 0.5f));
  cs.gsteps[2] = (uint8_t)(1 + (int)((nz - 1) * 0.85f + 0.5f));
  cs.gv = gv; cs.gt = gt; cs.gn = 0; cs.gsum = 0.0f; idx = 0;
 } else return false;
 cs.mode = mode; cs.src = src; cs.pct = 0.0f;
 screen = SCR_CAL; calStage = 1; flipDir = 1;
 if (!calGoto(idx)) { cs.mode = CM_OFF; calStage = 0; return false; }
 beep(1800, 40);
 return true;
}
bool calSessBegin(uint8_t mode, uint8_t idx, uint8_t gv, uint8_t gt, uint8_t src) {
 if (startBlocked() || calSessActive() || calResPending ||
     !pumpSensorCalibrationReady()) { beep(600, 300); return false; }
 if (mode == CM_MAIN) { if (idx >= calNSteps) idx = 0; }
 else if (mode == CM_GRID) {
#if !ENABLE_LIQUID_TEMP_SENSOR
  beep(600, 300); return false;   // temperature/voltage grid needs the NTC
#endif
  int nz = (int)calNSteps - 1;
  if (!tblOk || nz < 3 || gv > 2 || gt > 2) return false;
  idx = 0;
 } else return false;

 calPendingMode = mode; calPendingIdx = idx; calPendingGv = gv; calPendingGt = gt; calPendingSrc = src;
 calPendingReturnScreen = screen;
 calResPending = true;
 uint8_t full = (uint8_t)((1U << cfg.cyl) - 1U);
 if (!resStart(full, RES_OWNER_CAL)) {
  calResPending = false;
  screen = calPendingReturnScreen;
  return false;
 }
 return true;
}
bool calSessResistanceComplete(bool ok) {
 if (!calResPending) return false;
 calResPending = false;
 uint8_t full = (uint8_t)((1U << cfg.cyl) - 1U);
 if (!ok || !(injEnMask & full) || startBlocked()) {
  screen = calPendingReturnScreen;
  calStage = 0;
  dirty = true;
  beep(600, 400);
  return false;
 }
 if (!calSessActivate(calPendingMode, calPendingIdx, calPendingGv, calPendingGt, calPendingSrc)) {
  screen = calPendingReturnScreen;
  calStage = 0;
  dirty = true;
  beep(600, 300);
  return false;
 }
 return true;
}
void calPause() {   
 if (cs.mode == CM_OFF || cs.paused) return;
 cs.paused = true; pumpManualPct = 0.0f; injStop(); injOn = false; phoneLostFlag = true; dirty = true;
 beep(700, 150);
}
void calResume() {
 if (cs.mode == CM_OFF || !cs.paused) return;
 if (!calGoto(cs.idx)) calSessStop();
}
void calAdjust(float d, uint8_t src) {
 if (cs.mode == CM_OFF) return;
 if (cs.paused) { beep(700, 60); return; }   
 float mx = min(100.0f, cset.pctMax);
 float np = constrain(cs.pct + d, 0.0f, mx);
 np = roundf(np * 2.0f) / 2.0f;                       
 if (np == cs.pct) { beep(800, 20); return; }
 cs.lastDir = (np > cs.pct) ? 1 : -1; cs.pct = np; pumpManualPct = np;
 cs.moveT = millis(); deadStart = 0; cs.dirAsk = false; cs.src = src;
 if (src == 1) dirty = true;
}
void calSetAbs(float p, uint8_t src) { calAdjust(p - cs.pct, src); }
bool calNext(uint8_t src) { if (cs.mode != CM_MAIN) return false; cs.src = src; return calGoto(cs.idx + 1); }
bool calPrev(uint8_t src) { if (cs.mode != CM_MAIN || cs.idx == 0) return false; cs.src = src; return calGoto(cs.idx - 1); }
bool calRepeat(uint8_t src) { if (cs.mode == CM_OFF) return false; cs.src = src; return calGoto(cs.idx); }
bool calJump(uint8_t i, uint8_t src) { if (cs.mode != CM_MAIN) return false; cs.src = src; return calGoto(i); }
uint32_t calSettleMs() { return (CAL_STRICT || (!ENABLE_VOLTAGE_SENSOR && !ENABLE_LIQUID_TEMP_SENSOR)) ? CAL_SETTLE_MS : 3000UL; }
uint8_t calRecCheck(bool force) {
 if (cs.mode == CM_OFF) return RC_IDLE;
 if (cs.paused) return RC_PAUSED;
 if (alarmOverLatch) return RC_HOT;
 if (deadTripped) return RC_DEAD;
 if (!pumpSensorCalibrationReady()) return RC_SENSOR;
 if (millis() - max(cs.stepT0, cs.moveT) < calSettleMs()) return RC_SETTLE;
 if (!calInWindow()) return RC_WINDOW;
 if (!tempStable()) return RC_TUNST;
 if (cs.pct < 1.0f) return RC_ZERO;
 if (cs.lastDir < 0 && !force) return RC_DOWN;
 return RC_OK;
}
#if CAL_DEBUG
static void calDbgRec(uint8_t rc) {
 static const char *const nm[] = {"OK", "SETTLE: wait 30s since last change", "WINDOW: V/T outside +-0.3V/+-3C of reference", "TEMP_UNSTABLE", "SENSOR: missing or uncalibrated", "VOLT invalid", "HOT: pump cut", "DOWN: last move was down, press again", "DEADHEAD: pump cut", "FULL: 100 points", "PAUSED", "ZERO_PCT", "NO_TABLE", "IDLE"};
 char b[200];
 snprintf(b, sizeof(b), "[CAL] REC rc=%u %s | V=%.2f(ref %.2f) T=%.1f(ref %.1f) stab=%lus tStable=%d dir=%d pct=%.1f step=%u", rc, rc < 14 ? nm[rc] : "?", supplyV, cset.vref, tempC, cset.tref,
  (unsigned long)calStabSec(), tempStable() ? 1 : 0, (int)cs.lastDir, cs.pct, (unsigned)cs.idx);
 calSerialDebug(b);
}
#endif

uint8_t calRecord(bool force) {
 uint8_t rc = calRecCheck(force);
#if CAL_DEBUG
 calDbgRec(rc);
#endif
 if (rc != RC_OK) return rc;
 const CalStepDef &s = calSteps[calMapped()];
 float q = calStepQ(s, supplyV);
 uint8_t v10 = (uint8_t)constrain((int)lroundf(supplyV * 10.0f), 1, 255);
 if (cs.mode == CM_MAIN) {
  uint8_t i = cs.idx;
  // Keep the previous point intact if the replacement cannot be inserted.
  static CalPt calRecordBackup[CAL_MAXPTS];
  uint8_t oldCount = calN;
  memcpy(calRecordBackup, calPts, sizeof(CalPt) * oldCount);
  calRemoveStepPoint(i);
  if (!calAddPoint(q, cs.pct, v10, i, (uint8_t)__builtin_popcount(calEffMask(s)))) {
   memcpy(calPts, calRecordBackup, sizeof(CalPt) * oldCount);
   calN = oldCount;
   calRebuildTable();
   return RC_FULL;
  }
  calSetDone(i, true); calRebuildTable();
#if CAL_DEBUG
  { char b[80]; snprintf(b, sizeof(b), "[CAL] SAVED step %u -> q=%.1f pct=%.1f (points=%u)", (unsigned)i, q, cs.pct, (unsigned)calN); calSerialDebug(b); }
#endif
  pumpLastDuty = cs.pct; pumpSaveLast();
  uint8_t nx = i + 1; calCur = (nx < calNSteps) ? nx : i;
  calCheckpointPtsQueued = calSavePts();
  calCheckpointCurQueued = calSaveCur();
  calCheckpointNextIndex = (nx < calNSteps) ? nx : 0xFF;
  injStop(); injOn = false; pumpHardOff(); digitalWrite(PIN_RAIL, RELAY_OFF);
  // Keep the session paused until both snapshots have actually reached flash.
  calCheckpointPending = true; calCheckpointWindow = true;
  cs.savedAt = 0; beep(2000, 60);
 } else {
  bool oor; float base = calLookup(q, &oor);
  if (base < 0.5f) return RC_NOTBL;
  cs.gsum += cs.pct / base; cs.gn++;
  cs.savedAt = millis(); beep(2000, 60);
  if (cs.gn >= 3) {
   grid.f[cs.gv][cs.gt] = constrain(cs.gsum / 3.0f, 0.5f, 1.5f); grid.filled |= (uint16_t)(1 << (cs.gv * 3 + cs.gt));
   calSaveGrid();
   calSessStop();
  } else calGoto(cs.gn);
 }
 return RC_OK;
}

void calCheckpointTick() {
 if (!calCheckpointPending) return;
 if (!calCheckpointPtsQueued) calCheckpointPtsQueued = calSavePts();
 if (!calCheckpointCurQueued) calCheckpointCurQueued = calSaveCur();
 if (!calCheckpointPtsQueued || !calCheckpointCurQueued) return;
 if (blobHasPendingKey("pts") || blobHasPendingKey("cur")) return;
 uint8_t next = calCheckpointNextIndex;
 calCheckpointPending = false; calCheckpointPtsQueued = false;
 calCheckpointCurQueued = false; calCheckpointNextIndex = 0xFF;
 calCheckpointWindow = false; cs.savedAt = millis();
 if (next != 0xFF) {
  if (!calGoto(next)) calSessStop();
 } else { calDoneAt = millis(); calSessStop(); }
}

void calSafetyTick() {
 if (cs.mode == CM_OFF) return;
 uint32_t now = millis();
#if CAL_DEBUG
 static uint32_t dbgAt = 0;
 if (now - dbgAt > 3000) {
  dbgAt = now; char b[160];
  snprintf(b, sizeof(b), "[CAL] step=%u V=%.2f T=%.1f tempOk=%d stab=%lus win=%d tStable=%d warn=%u pct=%.1f", (unsigned)cs.idx, supplyV, tempC, tempOk ? 1 : 0, (unsigned long)calStabSec(), calInWindow() ? 1 : 0, tempStable() ? 1 : 0, calWarnMask(), cs.pct);
  
 }
#endif
 if (cs.paused) return;
 if (!pumpSensorCalibrationReady()) { beep(600, 300); calSessStop(); return; }
 if (now - max(cs.stepT0, cs.moveT) > CAL_MAX_STEP_MS) { beep(600, 300); calSessStop(); return; }
 
}

enum { LK_OFF = 0, LK_TIMER = 1, LK_P2 = 2, LK_RES = 3 };
struct LeakT { uint8_t st; uint32_t t0; int16_t p1, p2; bool pass; uint8_t lastSec; } lk = {LK_OFF, 0, 300, 300, false, 0};
void lkBegin() {
 injStop(); injOn = false; pumpMode = PM_OFF;
 lk.st = LK_TIMER; lk.t0 = millis(); lk.p1 = LEAK_TARGET_X100; lk.p2 = lk.p1; lk.lastSec = 99;
 screen = SCR_LEAKT; flipDir = 1; dirty = true; beep(1800, 80);
}
void lkEnd() { lk.st = LK_OFF; gotoScreen(SCR_MAIN, -1); }
uint32_t lkRemainSec() { uint32_t el = millis() - lk.t0; return el >= LEAK_HOLD_MS ? 0 : (LEAK_HOLD_MS - el + 999) / 1000; }
void lkTick() {
 if (lk.st != LK_TIMER) return;
 uint32_t el = millis() - lk.t0;
 uint8_t sec = (uint8_t)lkRemainSec();
 if (sec != lk.lastSec) { lk.lastSec = sec; if (sec <= 3 && sec > 0) beep(1500, 40); dirty = true; }
 if (el >= LEAK_HOLD_MS) { beep(2200, 600); lk.st = LK_P2; lk.p2 = lk.p1; dirty = true; }
}
void lkSetP1(int v) { lk.p1 = constrain(v, 0, 1000); dirty = true; }
void lkSetP2(int v) { lk.p2 = constrain(v, 0, 1000); dirty = true; }
void lkOk() {
 if (lk.st == LK_P2) { int drop = lk.p1 - lk.p2; if (drop < 0) drop = 0; lk.pass = (drop <= (int)cset.leakLimit); lk.st = LK_RES; beep(lk.pass ? 2200 : 600, lk.pass ? 120 : 350); dirty = true;
  }
 else if (lk.st == LK_RES) lkEnd();
}

enum { QC_OFF = 0, QC_RUN = 1, QC_ENTER = 2, QC_RES = 3 };
struct QuickC { uint8_t st; int16_t reading; int16_t diff; bool bad; uint8_t step; uint32_t t0; } qc = {QC_OFF, 300, 0, false, 1, 0};
bool qcBegin() {
 if (startBlocked() || !pumpSensorCalibrationReady() || !calibrationValid() || !tblOk || calNSteps < 2) { beep(600, 300); return false; }
 qc.step = constrain((int)cset.qcStep, 1, (int)calNSteps - 1);
 const CalStepDef &s = calSteps[qc.step];
 const uint8_t qcMask = calEffMask(s);
 if (qcMask == 0) { beep(600, 300); return false; }
 injOn = false; injStop();
 g_mask = qcMask;
 if (injRmtFault) { pumpHardOff(); digitalWrite(PIN_RAIL, RELAY_OFF); beep(600, 300); return false; }
 g_rpm = s.rpm; g_pulseUs = s.pulse; injOn = true; injStart();
 if (injRmtFault || (!g_run && !injStartPending)) {
  injOn = false; injStop(); pumpHardOff(); digitalWrite(PIN_RAIL, RELAY_OFF); beep(600, 300); return false;
 }
 pumpMode = PM_WORK; pumpOfs = 0; pumpOfsLock = true; pumpPrime();
 qc.st = QC_RUN; qc.reading = cset.pTarget; qc.diff = 0; qc.bad = false; qc.t0 = millis();
 screen = SCR_QC; flipDir = 1; dirty = true; beep(1800, 60);
 return true;
}
void qcEnd() { stopAll(); injOn = false; pumpOfsLock = false; qc.st = QC_OFF; calStage = 0; gotoScreen(SCR_CAL, -1); }
void qcSetReading(int v) { qc.reading = constrain(v, 0, 1000); dirty = true; }
void qcOk() {
 if (qc.st == QC_RUN) { qc.st = QC_ENTER; beep(2200, 20); dirty = true; }
 else if (qc.st == QC_ENTER) {
  qc.diff = qc.reading - (int)cset.pTarget; qc.bad = abs(qc.diff) > (int)cset.qcTol;
  stopAll(); injOn = false; qc.st = QC_RES; beep(qc.bad ? 600 : 2200, qc.bad ? 350 : 120); dirty = true;
  } else if (qc.st == QC_RES) qcEnd();
}


// ============================== USER INTERFACE ==============================
static bool idleScr() { return screen == SCR_MAIN || screen == SCR_DONE || screen == SCR_CONFIRM; }
static bool calIdle() { return !calSessPending() && (idleScr() || (screen == SCR_CAL && calStage == 0)); }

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

struct BeepItem { uint16_t freq, ms; };
static BeepItem beepQueue[8];
static uint8_t beepHead = 0, beepTail = 0;
static bool beepActive = false;
static uint32_t beepStartedAt = 0;
static uint16_t beepDurationMs = 0;
void beepInit() {
 ledcAttachChannel(PIN_BUZ, 2000, 8, BUZ_CH);
 ledcWriteTone(PIN_BUZ, 0);
}
static void beepTone(uint16_t freq) {
 ledcWriteTone(PIN_BUZ, freq);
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

enum MenuAct : uint8_t { ACT_CLEAN, ACT_MANUAL, ACT_ULTRA, ACT_RES, ACT_LEAK, ACT_FULL, ACT_UMAX, ACT_SINGLE, ACT_COIL, ACT_SETTINGS, ACT_COUNT };
