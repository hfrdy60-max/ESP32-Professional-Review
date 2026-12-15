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
 pumpHardOff(); injOn = false; injStop(); injPinsForceLow(); digitalWrite(PIN_RAIL, RELAY_OFF);
 doneOk = ok;
 if (washDrainOwner == PREP_OWNER_UMAX) { umNeedsDrain = false; }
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
 bool back = btnPressed(btnBack) || false;
 if (coilCancelRequested || back || injRmtFault || (!g_run && !injStartPending) || !injOn ||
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
 coilPulseActive = false; coilTaskActive = false; coilCancelRequested = false; injStop(); injOn = false; pumpHardOff(); digitalWrite(PIN_RAIL, RELAY_OFF);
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
 if (coilCancelRequested || injRmtFault || alarmOverLatch ||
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


bool launchTest() {
 washStopBeepActive = false;
 pumpFallbackPct = PUMP_DEF_WORK; 
 if (startBlocked()) { gotoScreen(SCR_MAIN, -1); return false; }
 if (!resMeasured) { beep(600, 300); gotoScreen(SCR_MAIN, -1); return false; }
 if (curTest == TST_LEAK && (!leak5BarCalibrated || leak5BarDuty > cset.pctMax)) { beep(600, 350); gotoScreen(SCR_MAIN, -1); return false; }
 if (curTest == TST_CLEAN)       testTotal = CLEAN_TOTAL_MS;
 else if (curTest == TST_LEAK)   testTotal = LEAK_TOTAL_MS;
 else if (curTest == TST_MANUAL) testTotal = (uint32_t)man.timeSec * 1000UL;
 else if (curTest == TST_ULTRA)  testTotal = (uint32_t)ultraSec * 1000UL;
 else if (curTest == TST_SINGLE) testTotal = (uint32_t)sg.sec * 1000UL;
 else                            testTotal = (uint32_t)cfg.timeSec * 1000UL;
 g_mask = (curTest == TST_SINGLE) ? sg.mask : (uint8_t)((1 << cfg.cyl) - 1);
 g_mask = (uint8_t)(g_mask & injEnMask);   
 if (g_mask == 0) { beep(600, 400); gotoScreen(SCR_MAIN, -1); return false; }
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
  if (!testPrepStart(purgeMask, returnMode, PREP_OWNER_TEST)) { beep(600, 400); gotoScreen(SCR_MAIN, -1); return false; }
  testStart = 0;
 } else {
  pumpMode = (curTest == TST_ULTRA) ? (uint8_t)PM_OFF : returnMode;
  if (curTest != TST_ULTRA) pumpPrime();
  testStart = millis();
 }
 lastSig = 0xFFFFFFFF;
 screen = SCR_RUN; flipDir = 0; dirty = true;
 return true;
}
bool beginTest() {
 if (curTest == TST_LEAK) {
  uint8_t expected = (uint8_t)((1U << cfg.cyl) - 1U);
  if ((curTest == TST_LEAK && (!leak5BarCalibrated || leak5BarDuty > cset.pctMax)) ||
       !resMeasured || !(injEnMask & expected)) {
   beep(600, 400); resFromWash = false; gotoScreen(SCR_MAIN, -1); return false;
  }
  resFromWash = false;
  bool accepted = launchTest();
  if (!accepted) return accepted;
 }
 
 resFromWash = false;
 if (!resStart((uint8_t)((1U << cfg.cyl) - 1U), RES_OWNER_TEST)) {
  gotoScreen(SCR_MAIN, -1); return false;
 }
 return true;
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
 drawCardIcon(mainIdx, 0);
 display.fillRect(0, 47, 128, 17, BLACK);
 display.drawFastHLine(20, 47, 88, WHITE);
 const FaImg &t = *mainItems[mainIdx];
 if (mainIdx == ACT_UMAX) {
  drawFaCenter(UM_TITLE, 48);
 } else if (mainIdx == ACT_ULTRA) {
  drawSmall(28, 53, "ULTRASONIC");
 } else drawFaCenter(t, 48);
 int x0 = 64 - (ACT_COUNT - 1) * 4;
 for (uint8_t i = 0; i < ACT_COUNT; i++) {
  int x = x0 + i * 8;
  if (i == mainIdx) display.fillRect(x - 2, 1, 5, 3, WHITE); else display.drawPixel(x, 2, WHITE);
 }
 int nudge = 0;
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
 int nudge = 0;
 display.fillTriangle(3 + nudge, 23, 8 + nudge, 19, 8 + nudge, 27, WHITE);
 display.fillTriangle(124 - nudge, 23, 119 - nudge, 19, 119 - nudge, 27, WHITE);
 display.drawFastHLine(14, 42, 100, WHITE);
 int kx = 14 + (int)((v - mn) * 100 / ((mx > mn) ? (mx - mn) : 1));
 display.fillRect(kx - 2, 39, 5, 7, WHITE);
 display.drawFastHLine(20, 47, 88, WHITE);
 drawFaCenter(*pLabel(id), 48);
}

void drawCardChrome(uint8_t idx, uint8_t n) {
 display.fillRect(0, 47, 128, 17, BLACK);
 display.drawFastHLine(20, 47, 88, WHITE);
 int x0 = 64 - (n - 1) * 4;
 for (uint8_t i = 0; i < n; i++) {
  int x = x0 + i * 8;
  if (i == idx) display.fillRect(x - 2, 1, 5, 3, WHITE); else display.drawPixel(x, 2, WHITE);
 }
 int nudge = 0;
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
  case 0: {   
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
  case 1: {   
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
  case 4: {   
   for (int d = 180; d >= 0; d -= 3) display.drawPixel(64 + (int)(22 * cosf(d * DEG)), 40 - (int)(22 * sinf(d * DEG)), WHITE);
   for (int d = 180; d >= 0; d -= 30) {
    display.drawLine(64 + (int)(17 * cosf(d * DEG)), 40 - (int)(17 * sinf(d * DEG)), 64 + (int)(22 * cosf(d * DEG)), 40 - (int)(22 * sinf(d * DEG)), WHITE);
   }
   int ang = 90 + (int)(65 * sinf(f * 0.25f));
   display.drawLine(64, 40, 64 + (int)(18 * cosf(ang * DEG)), 40 - (int)(18 * sinf(ang * DEG)), WHITE);
   display.fillCircle(64, 40, 3, WHITE);
  } break;
  case 6: {   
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
  case 7: {   
   int o = (f % 10 < 5) ? 0 : 3;
   display.drawRect(50, 18, 28, 26, WHITE);
   for (int x = 57; x <= 71; x += 7) display.drawFastVLine(x, 22, 18, WHITE);
   display.drawFastHLine(46, 14 - o, 36, WHITE);
   display.drawFastHLine(58, 11 - o, 12, WHITE);
   display.drawFastVLine(58, 11 - o, 3, WHITE); display.drawFastVLine(69, 11 - o, 3, WHITE);
  } break;
  default: {   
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
const uint8_t SET_N = 6;   
void drawSettings() {
 display.clearDisplay();
 static const uint8_t icn[SET_N] = {0, 1, 6, 4, 7, 5};
 drawSetIcon(icn[setIdx], 0);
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

int num2Width(int v100) { if (v100 < 0) v100 = -v100; return numWidth(v100 / 100) + 3 + 2 * FA_DIGIT_W; }
void drawNum2(int16_t x, int16_t y, int v100, uint16_t col = WHITE) {   
 if (v100 < 0) { display.fillRect(x, y + 8, 4, 2, col); x += 6; v100 = -v100; }
 drawNum(x, y, v100 / 100, col); x += numWidth(v100 / 100);
 display.fillRect(x + 1, y + 9, 2, 2, col); x += 3;
 drawNum(x, y, (v100 % 100) / 10, col); drawNum(x + FA_DIGIT_W, y, v100 % 10, col);
}

enum { PA_NONE = 0, PA_CAL, PA_FAC, PA_PUMPCTL };
void runPinAction(uint8_t a) {
 if (a == PA_CAL) { calStage = 0; calMenu = 0; gotoScreen(SCR_CAL, 1); }
 else if (a == PA_FAC) { facHold = 0; facArmed = false; gotoScreen(SCR_FACTORY, 1); }
 else if (a == PA_PUMPCTL) {
  pumpCtl = !pumpCtl; pumpFallbackPct = PUMP_DEF_WORK; pumpOfs = 0;
  saveCfg(); beep(pumpCtl ? 2600 : 1100, 40); gotoScreen(SCR_SETTINGS, 0);
 }
 else gotoScreen(SCR_SETTINGS, -1);
}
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
#if ENABLE_LIQUID_TEMP_SENSOR
  drawSmall(2, 52, "NEED V+T CALIBRATION");
#else
  drawSmall(2, 52, "NEED V CALIBRATION");
#endif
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
 
 uint16_t d10 = (uint16_t)(cs.pct * 10.0f + 0.5f);
 drawFa(UM_C_DUTY, 124, 16); drawNum1(4, 16, d10); drawSmall(4 + num1Width(d10) + 3, 16, "%");
 int ax = 4 + num1Width(d10) + 14;
 if (cs.lastDir > 0) display.fillTriangle(ax, 27, ax + 8, 27, ax + 4, 19, WHITE);
 else if (cs.lastDir < 0) display.fillTriangle(ax, 19, ax + 8, 19, ax + 4, 27, WHITE);
 float q = calStepQ(st, supplyV);
 uint8_t nAct = (uint8_t)__builtin_popcount(calEffMask(st));   
 if (q < 100) snprintf(sb, sizeof(sb), "Q%d.%d n%u", (int)q, (int)(q * 10.0f) % 10, nAct); else snprintf(sb, sizeof(sb), "Q%d n%u", (int)q, nAct);
 drawSmall(ax + 12, 16, sb);
 
 if (st.rpm == 0) drawFa(FA_L_CLOSED, 124, 32);
 else {
  uint32_t rpm = st.rpm; uint16_t pt = usToTenthsMs(st.pulse);
  drawFa(FA_L_RPM, 124, 32); drawNum(73 - numWidth(rpm), 32, rpm);
  drawNum1(2, 32, pt); drawSmall(2 + num1Width(pt) + 3, 32, "ms");
 }
 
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
 if (cs.savedAt && millis() - cs.savedAt < 1200) { drawFaCenter(UM_C_SAVED, 48); return; }   
 bool forceCounter = false;
 if (calMsgRc && millis() - calMsgAt < 1500) { const FaImg *m = rcImg(calMsgRc); if (m) { drawFaCenter(*m, 48); return; } forceCounter = true; }
 uint8_t slot = (forceCounter || nw == 0) ? nw : 0;
 if (slot < nw) { drawFaCenter(*w[slot], 48); return; }
 uint32_t sec = calStabSec();
 drawFa(NC_STAB, 124, 48);
 drawNum(2, 48, min(sec, (uint32_t)99));
 int bw = (int)min((uint32_t)(sec * 1000UL), (uint32_t)calSettleMs()) * 56 / (int)calSettleMs();
 display.drawRect(16, 52, 58, 8, WHITE);
 display.fillRect(17, 53, bw, 6, WHITE);
 if (sec * 1000UL >= calSettleMs() && nw == 0) display.fillRect(76, 52, 4, 8, WHITE);
}


static void calTryRecord() {
 uint32_t now = millis();
 if (cs.paused) { calResume(); return; }
 uint8_t rc = calRecord(cs.dirAsk && now - cs.dirAskT < 5000);
 if (rc == RC_DOWN) { cs.dirAsk = true; cs.dirAskT = now; }
 if (rc != RC_OK) { calMsgRc = rc; calMsgAt = now; beep(rc == RC_SETTLE ? 1000 : 600, 120); dirty = true; }
}
void calRunLoop(int d, bool okBtn, bool back) {
 if (calCheckpointPending) { if (back) calSessStop(); dirty = true; return; }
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
