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
uint32_t phoneHbAt = 0;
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
 calZeroStepDeadhead = false; bleCycleRemoteOwned = false;
 cs.mode = CM_OFF; cs.paused = false; phoneLostFlag = false; calStage = 0; dirty = true;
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
 phoneHbAt = millis(); beep(1800, 40);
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
 if (src == 1) phoneHbAt = millis();
 dirty = true;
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
  bleSendf("CALSAVED,%u,%u,%u,%u", (unsigned)i, (unsigned)(q * 10.0f + 0.5f), (unsigned)(cs.pct * 10.0f + 0.5f), (unsigned)v10);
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
   bleSendf("GRIDSAVED,%u,%u,%u", (unsigned)cs.gv, (unsigned)cs.gt, (unsigned)(grid.f[cs.gv][cs.gt] * 1000.0f + 0.5f));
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

void calSafetyTick(bool linkBle) {
 if (cs.mode == CM_OFF) return;
 uint32_t now = millis();
#if CAL_DEBUG
 static uint32_t dbgAt = 0;
 if (now - dbgAt > 3000) {
  dbgAt = now; char b[160];
  snprintf(b, sizeof(b), "[CAL] step=%u V=%.2f T=%.1f tempOk=%d stab=%lus win=%d tStable=%d warn=%u pct=%.1f", (unsigned)cs.idx, supplyV, tempC, tempOk ? 1 : 0, (unsigned long)calStabSec(), calInWindow() ? 1 : 0, tempStable() ? 1 : 0, calWarnMask(), cs.pct);
  Serial.println(b);
 }
#endif
 if (cs.paused) return;
 if (!pumpSensorCalibrationReady()) { beep(600, 300); calSessStop(); return; }
 if (now - max(cs.stepT0, cs.moveT) > CAL_MAX_STEP_MS) { beep(600, 300); calSessStop(); return; }
 if (cs.src == 1 && linkBle && now - phoneHbAt > PHONE_HB_TIMEOUT_MS) calPause();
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
  bleSendf("LKRES,%d,%d,%d,%d", (int)lk.p1, (int)lk.p2, drop, lk.pass ? 1 : 0); }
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
  bleSendf("QCRES,%d,%d,%d,%d", (int)qc.reading, (int)cset.pTarget, (int)qc.diff, qc.bad ? 1 : 0);
 } else if (qc.st == QC_RES) qcEnd();
}


// ============================== USER INTERFACE ==============================
// calIdle() is implemented in ble.h, which is included after this UI header.
static bool calIdle();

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
static uint8_t bufOld[1024], bufNew[1024];
static bool flipAnimActive = false;
static int8_t flipAnimDir = 1;
static uint8_t flipAnimFrame = 0;
static uint32_t flipAnimLastAt = 0;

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
// The pulse engine limits the pulse width to 80 % of the injection period; clamp here so the
// value shown on screen is the value actually used.
static uint32_t clampPulseUs(uint32_t rpm, uint32_t pulse) {
 if (rpm < 100) rpm = 100;
 uint32_t maxP = (120000000UL / rpm / 10U) * 8U;
 if (maxP > 32767U) maxP = 32767U;
 return pulse > maxP ? maxP : pulse;
}
void profile(uint8_t t, uint32_t el, uint32_t tot, uint32_t &rpm, uint32_t &pulse, bool &inject) {
 inject = true;
 switch (t) {
  case TST_FULL: {
   uint32_t slot = UM_FLOW_MS / 5U;
   uint8_t k = (uint8_t)min((uint32_t)4, (el % UM_FLOW_MS) / slot);
   rpm = UM_FLOW_PROFILE[k].rpm; pulse = UM_FLOW_PROFILE[k].pulse;
  } break;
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
  case TST_MANUAL: rpm = man.rpm; pulse = clampPulseUs(rpm, man.pulse); break;
  case TST_ULTRA:  rpm = ULTRA_RPM; pulse = ULTRA_PULSE_US; break;
  case TST_SINGLE: rpm = sg.rpm; pulse = clampPulseUs(rpm, sg.pulse); break;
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
  case P_UL_SEC: ultraSec = v; break;     case P_CFG_CYL: { uint8_t oldCyl = cfg.cyl; cfg.cyl = (uint8_t)v; if (cfg.cyl != oldCyl) cylChanged(); } break;       case P_CFG_TIME: cfg.timeSec = v; break;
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
const int8_t actTest[ACT_COUNT] = { TST_CLEAN, -1, -1, -1, TST_LEAK, TST_FULL, -1, -1, -1, -1 };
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
 
 pumpHardOff();
 digitalWrite(PIN_RAIL, RELAY_OFF);
 injStop();
 injOn = false;
 pumpSaveLast();   
}

bool washDrainStart(uint8_t owner, bool result) {
 if ((owner != PREP_OWNER_TEST && owner != PREP_OWNER_UMAX) ||
     washDrainActive || testPrepActive || resBusy ||
     !injRmtCoreReady || injRmtFault || hardFault()) return false;
 uint8_t safeMask = 0;
 const uint8_t configuredMask = (uint8_t)((1U << cfg.cyl) - 1U);
 uint8_t requested = (uint8_t)(configuredMask & injEnMask & 0x0F); // Use only injectors that passed the resistance check.
 for (uint8_t i = 0; i < cfg.cyl && i < 4; i++) {
  uint8_t bit = (uint8_t)(1U << i);
  if ((requested & bit) && resStatus[i] == RS_OK && resInRange(resTenths[i])) safeMask |= bit;
 }
 if (!safeMask) return false;

 // Stop and delete every RMT channel before switching the injector pins to
 // steady GPIO HIGH. RMT pulse mode cannot provide a continuous 2-second bleed.
 pumpHardOff(); pumpMode = PM_OFF; pumpOfsLock = false;
 injOn = false;
 injStop();
 if (injRmtFault || g_run || injStartPending) {
  pumpHardOff(); digitalWrite(PIN_RAIL, RELAY_OFF); injOn = false;
  return false;
 }
 for (uint8_t i = 0; i < 4; i++) {
  if (injRmtChan[i] || injRmtEnabled[i]) {
   injRmtFault = true;
   digitalWrite(PIN_RAIL, RELAY_OFF);
   return false;
  }
  pinMode(INJ_PINS[i], OUTPUT);
  digitalWrite(INJ_PINS[i], LOW);
 }
 g_mask = safeMask;
 digitalWrite(PIN_RAIL, RELAY_ON);
 for (uint8_t i = 0; i < 4; i++) if (safeMask & (1U << i)) digitalWrite(INJ_PINS[i], HIGH);
 injOn = true;
 washDrainOwner = owner; washDrainResult = result;
 washDrainAt = millis(); washDrainDrawAt = 0; washDrainTimingStarted = true; washDrainActive = true;
 deadStart = 0;
 return true;
}
void washDrainFinish(bool ok) {
 washDrainActive = false; washDrainTimingStarted = false; washDrainDrawAt = 0;
 bleCycleRemoteOwned = false;
 pumpHardOff(); injOn = false; injStop(); injPinsForceLow(); digitalWrite(PIN_RAIL, RELAY_OFF);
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
 // Drain completion is safety-critical: ignore navigation/STOP while the
 // fixed 2-second release window is running; a hard fault still aborts it.
 (void)back;
 if (!washDrainTimingStarted || !injOn || !injRmtCoreReady || injRmtFault || hardFault()) {
  washDrainFinish(false); return;
 }
 if (!washDrainDrawAt || (uint32_t)(millis() - washDrainDrawAt) >= 120U) {
  washDrainDrawAt = millis(); drawWashMotion(true);
 }
 if ((uint32_t)(millis() - washDrainAt) >= 2000U) washDrainFinish(washDrainResult);
}
bool testPrepStart(uint8_t mask, uint8_t returnMode, uint8_t owner) {
 if ((owner != PREP_OWNER_TEST && owner != PREP_OWNER_UMAX) ||
     testPrepActive || washDrainActive || resBusy ||
     !injRmtCoreReady || injRmtFault || !pumpPwmReady ||
     hardFault()) return false;
 uint8_t runMask = (uint8_t)(g_mask & injEnMask & 0x0F);
 mask &= (uint8_t)(injEnMask & 0x0F);
 if (!mask || !runMask) return false;
 stopAll();
 testPrepMask = mask; testPrepRunMask = runMask; g_mask = mask;
 for (uint8_t i = 0; i < 4; i++) { pinMode(INJ_PINS[i], OUTPUT); digitalWrite(INJ_PINS[i], LOW); }
 
 digitalWrite(PIN_RAIL, RELAY_ON);
 pumpMode = PM_MANUAL; pumpManualPct = 100.0f; pumpPrepFullDuty = true; pumpOfs = 0; pumpOfsLock = true;
 testPrepReturnMode = returnMode; testPrepOwner = owner;
 testPrepAt = millis();
 // The initial one-second pump-only prime is intentional and must not be
 // mistaken for a dry-run/deadhead condition.
 pumpPrimeUntil = testPrepAt + TEST_PREP_PUMP_MS + 200U;
 deadStart = 0;
 testPrepDrawAt = 0; testPrepStage = 1; testPrepActive = true;
 injOn = false;
 if (owner == PREP_OWNER_UMAX) umNeedsDrain = true;
 return true;
}

static bool heldRepeat(Btn &b, uint32_t &tNext) {
 if (btnPressed(b)) { tNext = millis() + 450; return true; }
 if (b.state && (int32_t)(millis() - tNext) > 0) { tNext = millis() + 120; return true; }
 return false;
}


void pumpButtons() {
 bool up = btnPressed(btnPUp), dn = btnPressed(btnPDn);
 if (!up && !dn) return;
 if (!pumpCtl) { beep(800, 20); return; } 
 if (pumpManualFallbackActive() && pumpMode != PM_OFF &&
     pumpMode != PM_MANUAL && pumpMode != PM_LEAKCAL) {
  float next = pumpFallbackPct + (up ? PUMP_FALLBACK_STEP : 0.0f) -
               (dn ? PUMP_FALLBACK_STEP : 0.0f);
  next = constrain(next, 0.0f, 100.0f);
  if (fabsf(next - pumpFallbackPct) > 0.01f) {
   pumpFallbackPct = next; pumpOfs = 0; beep(2400, 8);
  } else beep(800, 20);
  lastSig = 0xFFFFFFFF; dirty = true;
  return; 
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

bool resStart(uint8_t mask, uint8_t owner) {
 const uint8_t full = (uint8_t)((1U << cfg.cyl) - 1U);
 mask &= (uint8_t)(full & 0x0F);
 if (!mask || resBusy || owner == RES_OWNER_NONE || owner > RES_OWNER_CAL) return false;
 if (alarmOverLatch || voltageLowLatch || ntcFaultShutdown || deadTripped || voltageSensorFault || injRmtFault) return false;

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

 injEnMask &= (uint8_t)~mask; 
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

static const uint32_t COIL_TEST_STAGE_MS = 10000; 
static bool coilTaskActive = false, coilPulseActive = false, coilPulseAborted = false;
static volatile bool coilCancelRequested = false;
static uint8_t coilTaskStage = 0, coilTaskMask = 0, coilTaskPct = 0;
static uint32_t coilPulseAt = 0, coilPulseDrawAt = 0, coilStageOffAt = 0;
static bool coilStageSettling = false;
static const uint32_t COIL_SETTLE_MS = 250;
static bool coilPulseStart(uint8_t mask, uint32_t pulseUs, uint8_t pct, uint32_t rpm) {
 
 uint8_t safeMask = 0;
 for (uint8_t i = 0; i < cfg.cyl && i < 4; i++) {
  uint8_t bit = (uint8_t)(1U << i);
  if ((mask & injEnMask & bit) && resStatus[i] == RS_OK && resInRange(resTenths[i])) safeMask |= bit;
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
 bool back = btnPressed(btnBack) || blePressBack.exchange(false, std::memory_order_acq_rel);
 if (coilCancelRequested || bleStopPending || back || injRmtFault || (!g_run && !injStartPending) || !injOn ||
     hardFault()) {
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
 if (hardFault() || !injRmtCoreReady || injRmtFault || coilTaskActive || resBusy) { beep(600, 300); return; }
 resFromWash = false; coilCancelRequested = false;
 coilTaskStage = 0; coilTaskActive = true; coilTaskMask = configuredMask;
 screen = SCR_COIL; flipDir = 0; dirty = true;
 if (!resStart(configuredMask, RES_OWNER_COIL)) { coilTaskFail(); return; }
}
void coilHealthTick() {
 if (!coilTaskActive) return;
 if (coilCancelRequested || bleStopPending || injRmtFault || alarmOverLatch ||
     voltageLowLatch || ntcFaultShutdown || deadTripped || voltageSensorFault) {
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

