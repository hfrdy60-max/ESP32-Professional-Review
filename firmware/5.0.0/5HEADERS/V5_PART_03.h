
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
