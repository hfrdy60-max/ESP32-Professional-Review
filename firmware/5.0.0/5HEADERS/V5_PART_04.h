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
bool beginTest(bool remote = false) {
 bleCycleRemoteOwned = remote;
 
 if (curTest == TST_LEAK) {
  uint8_t expected = (uint8_t)((1U << cfg.cyl) - 1U);
  if ((curTest == TST_LEAK && (!leak5BarCalibrated || leak5BarDuty > cset.pctMax)) ||
       !resMeasured || !(injEnMask & expected)) {
   beep(600, 400); resFromWash = false; bleCycleRemoteOwned = false; gotoScreen(SCR_MAIN, -1); return false;
  }
  resFromWash = false;
  bool accepted = launchTest();
  if (!accepted) bleCycleRemoteOwned = false;
  return accepted;
 }
 
 resFromWash = false;
 if (!resStart((uint8_t)((1U << cfg.cyl) - 1U), RES_OWNER_TEST)) {
  bleCycleRemoteOwned = false; gotoScreen(SCR_MAIN, -1); return false;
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
 bleCycleRemoteOwned = false;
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
    if (r == 0 && lv == AUTH_TECH) { authGrant(AUTH_DEV, AUTH_TECH); beep(2200, 60); runPinAction(pinAction); }   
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
 uint8_t slot = forceCounter ? nw : (uint8_t)((animF / 25) % (nw + 1));
 if (slot < nw) { drawFaCenter(*w[slot], 48); return; }
 uint32_t sec = calStabSec();
 drawFa(NC_STAB, 124, 48);
 drawNum(2, 48, min(sec, (uint32_t)99));
 int bw = (int)min((uint32_t)(sec * 1000UL), (uint32_t)calSettleMs()) * 56 / (int)calSettleMs();
 display.drawRect(16, 52, 58, 8, WHITE);
 display.fillRect(17, 53, bw, 6, WHITE);
 if (sec * 1000UL >= calSettleMs() && nw == 0 && (animF / 6) % 2 == 0) display.fillRect(76, 52, 4, 8, WHITE);
}


static void calTryRecord() {
 uint32_t now = millis();
 if (cs.paused) { calResume(); return; }
 uint8_t rc = calRecord(cs.dirAsk && now - cs.dirAskT < 5000);
 if (rc == RC_DOWN) { cs.dirAsk = true; cs.dirAskT = now; }
 if (rc != RC_OK) { calMsgRc = rc; calMsgAt = now; beep(rc == RC_SETTLE ? 1000 : 600, 120); dirty = true; }
}
void calRunLoop(int d, bool okBtn, bool back) {
 if (calCheckpointPending) { if (back || bleStopPending) calSessStop(); dirty = true; return; }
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
void leakLoop(int d, bool ok, bool back) {
 if (lk.st == LK_TIMER) { lkTick(); if (d) lkSetP1(lk.p1 + d * 5); }
 else if (lk.st == LK_P2 && d) lkSetP2(lk.p2 + d * 5);
 if (ok) lkOk();
 if (back) { beep(1500, 20); lkEnd(); }
 if (lk.st == LK_TIMER) dirty = true;
}
void qcLoop(int d, bool ok, bool back) {
 if (qc.st != QC_RES && millis() - qc.t0 > QC_MAX_MS) { beep(600, 300); qcEnd(); return; }   
 if (qc.st == QC_ENTER && d) qcSetReading(qc.reading + d * 5);
 if (ok) qcOk();
 if (back) { beep(1500, 20); qcEnd(); }
 dirty = true;
}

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
   
// ---- Ultra Max logic
void umPump(bool on, uint8_t mode = PM_WORK) {
 if (on && !umPumpOn) { pumpMode = mode; pumpPrime(); }   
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
 if (ph == UP_NORMAL) {   
  uint32_t k = el / (UM_NORMAL_MS / 6); if (k > 5) k = 5;
  rpm = CLEAN_TABLE[k].rpm; pulse = CLEAN_TABLE[k].pulse;
  if (pulse > CLEAN_MAX_PULSE_US) pulse = CLEAN_MAX_PULSE_US;
  return;
 }
 if (ph == UP_WASH_A || ph == UP_RW_A) {
  uint32_t t = el % 7500;                      
  if (t < 1000)      { rpm = 1000; pulse = 2000; }
  else if (t < 5000) { float q = (t - 1000) / 4000.0f; rpm = 1000 + 4000 * q; pulse = 2000 + 13000 * q; }
  else if (t < 6000) { rpm = 5000; pulse = 500; }
  else               { float q = (t - 6000) / 1500.0f; rpm = 5000 - 4000 * q; pulse = 500; }
  return;
 }
 if (ph == UP_WASH_B || ph == UP_RW_B) {
  uint32_t lvl = UM_WASH_B_MS / 4;       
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
 mask &= (uint8_t)(injEnMask & ((1U << cfg.cyl) - 1U));
 if (!mask) { umaxEnd(false); return; }
 umPhase = ph; umDur = dur; g_mask = mask;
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
 if (!needDrain) { umNeedsDrain = false; bleCycleRemoteOwned = false; }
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
 uint32_t elapsed = drain ? (washDrainTimingStarted ? min((uint32_t)2000U, (uint32_t)(millis() - washDrainAt)) : 0UL) : min((uint32_t)(millis() - testPrepAt), TEST_PREP_PUMP_MS + TEST_PREP_OPEN_MS);
 uint32_t total = drain ? 2000UL : TEST_PREP_PUMP_MS + TEST_PREP_OPEN_MS;
 display.drawRect(4, 56, 120, 6, WHITE);
 display.fillRect(5, 57, (int)(118UL * elapsed / total), 4, WHITE);
 displayFlushMeasured();
}
void drawTestPrep() { drawWashMotion(false); }
bool testPrepTick(bool back) {
 if (!testPrepActive) return false;
 if (back || bleStopPending || !injRmtCoreReady || injRmtFault || !pumpPwmReady ||
     hardFault()) {
  uint8_t owner = testPrepOwner;
  if (owner == PREP_OWNER_UMAX) umaxEnd(false);
  else finishTest(false, 0);
  return true;
 }
 uint32_t elapsed = millis() - testPrepAt;
 if (testPrepStage == 1 && elapsed >= TEST_PREP_PUMP_MS) {
  for (uint8_t i = 0; i < 4; i++) if (testPrepMask & (1U << i)) digitalWrite(INJ_PINS[i], HIGH);
  injOn = true; // Tell the deadhead monitor that the rail is now venting through injectors.
  testPrepStage = 2; testPrepOpenAt = millis();
 }
 if (testPrepStage == 2 && (uint32_t)(millis() - testPrepOpenAt) >= TEST_PREP_OPEN_MS) {
  for (uint8_t i = 0; i < 4; i++) digitalWrite(INJ_PINS[i], LOW);
  injOn = false;
  digitalWrite(PIN_RAIL, RELAY_OFF);
  pumpHardOff(); 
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
   g_mask = (uint8_t)(umMask & injEnMask);
   if (!g_mask || !leak5BarCalibrated || leak5BarDuty > cset.pctMax) { umaxEnd(false); return; }
   if (!testPrepStart(g_mask, PM_LEAK5, PREP_OWNER_UMAX)) { umaxEnd(false); return; }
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
 if (umPhase == UP_FLOW1 || umPhase == UP_FLOW2 || umPhase == UP_FLOW3)   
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
 pumpOfsLock = (umPhase == UP_FLOW1 || umPhase == UP_FLOW2 || umPhase == UP_FLOW3);   
 uint32_t rpm, pulse;
 umProfile(umPhase, el, rpm, pulse);
 g_rpm = rpm; g_pulseUs = pulse;
 if (!injOn) { injOn = true; injStart(); }
}
bool umaxBegin(bool remote = false) {
 bleCycleRemoteOwned = remote;
 if (startBlocked() || resBusy) { bleCycleRemoteOwned = false; return false; }
 washStopBeepActive = false;
 umNeedsDrain = false;
 umResPending = false;
 if (!leak5BarCalibrated || leak5BarDuty > cset.pctMax) { beep(600, 350); bleCycleRemoteOwned = false; return false; }
 if (ENABLE_BLE && !bleConnected) {
  display.clearDisplay();
  drawFaCenter(UM_M_CONN, 24);
  displayFlushMeasured();
  beep(600, 200);
  dirty = true;
  bleCycleRemoteOwned = false;
  return false;
 }
 beep(1800, 80);
 pumpFallbackPct = PUMP_DEF_WORK; 
 injEnMask = 0; resMeasured = false; 
 umMask = (uint8_t)((1 << cfg.cyl) - 1); umDirty = 0; umT0 = millis();
 stopAll(); umPumpOn = false;
 pumpOfs = 0; pumpOfsLock = false;
 curTest = TST_UMAX;
 screen = SCR_UMAX; flipDir = 1; dirty = true;
 bleSendf("UM_START,%u,%u,%lu,%lu", cfg.cyl, UM_FLOW_RPM, (unsigned long)UM_FLOW_PULSE_US, (unsigned long)(UM_FLOW_MS / 1000));
 umGoto(UP_R1);
 return (screen == SCR_UMAX && umPhase == UP_R1);
}
static void umaxResistanceComplete(bool ok) {
 if (!umResPending) return;
 uint8_t ph = umResPhase;
 uint8_t m = umResMask;
 umResPending = false;
 umPumpOn = false;
 if (!ok) { umaxEnd(false); return; }
 sendRes(ph == UP_R1 ? 1 : ph == UP_R2 ? 2 : 3, m);
 bool checkingDirtySubset = (ph == UP_R3 && umDirty != 0);
 umMask &= injEnMask;
 umDirty &= injEnMask;
 if (!umMask || (checkingDirtySubset && !umDirty)) { umaxEnd(false); return; }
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
 { char pb[10]; snprintf(pb, sizeof(pb), "P%d%%", (int)(pumpCur + 0.5f)); drawSmall(runStepTot > 0 ? 46 : 4, 0, pb); }   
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
 if (!pumpPwmReady || !calSettingsValid || hardFault()) { beep(600, 300); return; }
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
 if (hardFault()) { leakCalCancel(); beep(600, 300); return; }
 float next = pumpManualPct + (float)d * PCT_FINE;
 if (heldRepeat(btnPUp, upAt)) next += PCT_COARSE;
 if (heldRepeat(btnPDn, downAt)) next -= PCT_COARSE;
 next = roundf(next * 2.0f) / 2.0f;
 next = constrain(next, 0.0f, min(100.0f, cset.pctMax));
 if (next != pumpManualPct) { pumpManualPct = next; deadStart = 0; dirty = true; }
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
 if (calStage == 0 && calDoneAt && millis() - calDoneAt < 3000) {   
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
     deadTripped || alarmOverLatch || voltageSensorFault || injRmtFault) {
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


// ============================== BLE ==============================
#include <errno.h>
#include <stdlib.h>
#include <ctype.h>
extern bool displayReady;


static volatile bool bleNeedAdv = false;
static volatile uint32_t bleDiscAt = 0;
struct LineQ { char s[96]; uint8_t src; };
static LineQ bleQ[16];
static volatile uint8_t bleQH = 0, bleQT = 0;
static portMUX_TYPE bleMux = portMUX_INITIALIZER_UNLOCKED;
struct LineBuf { char s[96]; uint8_t len; bool over; };
static LineBuf lbuf[3];                      
static volatile uint8_t bleErrLong = 0, bleErrFull = 0;   
static uint8_t cmdSrc = AUTH_SER;            
static volatile bool bleAuthedOnce = false;
static bool bleAuthResetPending = false;   // protected by bleAuthMux; consumed in the main loop
static portMUX_TYPE bleAuthMux = portMUX_INITIALIZER_UNLOCKED;
static bool bleProcessing = false;

static void bleRequestAuthReset() {
 portENTER_CRITICAL(&bleAuthMux);
 bleAuthResetPending = true;
 portEXIT_CRITICAL(&bleAuthMux);
}
static bool bleTakeAuthReset() {
 bool pending;
 portENTER_CRITICAL(&bleAuthMux);
 pending = bleAuthResetPending;
 bleAuthResetPending = false;
 portEXIT_CRITICAL(&bleAuthMux);
 return pending;
}

static uint32_t bleConnAt = 0;

// Remove stale commands from a disconnected BLE client. Keep STOP so a stop
// received immediately before link loss is never discarded.
static void bleDropQueuedSourceExceptStop(uint8_t source) {
 portENTER_CRITICAL(&bleMux);
 uint8_t readAt = bleQT, writeAt = bleQT;
 while (readAt != bleQH) {
  LineQ &entry = bleQ[readAt];
  uint8_t nextAt = (uint8_t)((readAt + 1U) % 16U);
  if (entry.src != source || !strcmp(entry.s, "STOP")) {
   if (writeAt != readAt) {
    strcpy(bleQ[writeAt].s, entry.s);
    bleQ[writeAt].src = entry.src;
   }
   writeAt = (uint8_t)((writeAt + 1U) % 16U);
  }
  readAt = nextAt;
 }
 bleQH = writeAt;
 portEXIT_CRITICAL(&bleMux);
}
static void bleFeedSrc(uint8_t src, char c) {
 LineBuf &b = lbuf[src];
 if (c == '\n' || c == '\r') {
  if (b.over) { b.over = false; b.len = 0; if (bleErrLong < 255) bleErrLong = (uint8_t)(bleErrLong + 1U); return; }   
  if (!b.len) return;
  b.s[b.len] = 0;
  bool isStop = !strcmp(b.s, "STOP");
  if (isStop) bleStopPending = true; 
  portENTER_CRITICAL(&bleMux);
  if (isStop) {
   
   bleQT = bleQH;
   strcpy(bleQ[bleQH].s, b.s);
   bleQ[bleQH].src = src;
   bleQH = (uint8_t)((bleQH + 1U) % 16U);
  } else {
   uint8_t nx = (uint8_t)((bleQH + 1U) % 16U);
   if (nx != bleQT) { strcpy(bleQ[bleQH].s, b.s); bleQ[bleQH].src = src; bleQH = nx; }
   else if (bleErrFull < 255) bleErrFull = (uint8_t)(bleErrFull + 1U);
  }
  portEXIT_CRITICAL(&bleMux);
  b.len = 0;
 } else if (b.len < sizeof(b.s) - 1) b.s[b.len++] = c;
 else b.over = true;
}
#if ENABLE_BLE
#define BLE_SECURE 1   
#define NUS_SVC "6E400001-B5A3-F393-E0A9-E50E24DCCA9E"
#define NUS_RX  "6E400002-B5A3-F393-E0A9-E50E24DCCA9E"
#define NUS_TX  "6E400003-B5A3-F393-E0A9-E50E24DCCA9E"
static BLECharacteristic *bleTx = nullptr;
static BLEServer *bleServer = nullptr;
static char txq[8192];
// Must be declared before BleSrvCb: the callbacks below use it (declaration order).
static std::atomic_bool txConnectionResetPending{false};
static volatile uint16_t txDropped = 0;
static volatile uint16_t txH = 0, txT = 0;
class BleSrvCb : public BLEServerCallbacks {
 void onConnect(BLEServer *) override {
  bleConnected = true; bleConnAt = millis(); bleAuthedOnce = false;
  txConnectionResetPending.store(true, std::memory_order_release);
  bleDisconnectGraceActive = false; bleDisconnectAt = 0; bleLostEvent = false;
  phoneLostFlag = false; bleRequestAuthReset(); stOn = false;
 }
 void onDisconnect(BLEServer *) override {
  bleConnected = false; bleNeedAdv = true; bleDiscAt = millis();
  txConnectionResetPending.store(true, std::memory_order_release);
  bleDisconnectAt = millis(); bleDisconnectGraceActive = true; bleLostEvent = true;
  bleRequestAuthReset(); bleAuthedOnce = false; stOn = false;
  // Do not let buffered AUTH/START/configuration commands from the old peer
  // execute after a new phone connects. An already-received STOP is retained.
  bleDropQueuedSourceExceptStop(AUTH_BLE);
  lbuf[AUTH_BLE].len = 0; lbuf[AUTH_BLE].over = false; blePassKey = 0;
  blePressOK = false; blePressBack = false;
 }
};
class BleRxCb : public BLECharacteristicCallbacks {
 void onWrite(BLECharacteristic *c) override {
  
  uint8_t *data = c->getData();
  size_t len = c->getLength();
  if (!data || !len) return;
  for (size_t i = 0; i < len; i++) bleFeedSrc(AUTH_BLE, (char)data[i]);
 }
};
#if BLE_SECURE
class BleSecCb : public BLESecurityCallbacks {
 uint32_t onPassKeyRequest() override { return 0; }
 void onPassKeyNotify(uint32_t pk) override { blePassKey = pk; blePassAt = millis(); dirty = true; }
 bool onConfirmPIN(uint32_t) override { return true; }
 bool onSecurityRequest() override { return true; }
 void onAuthenticationComplete(esp_ble_auth_cmpl_t) override { blePassKey = 0; dirty = true; }
};
static BleSecCb bleSecCallbacks;
static BLESecurity bleSecurity;
#endif
static BleSrvCb bleServerCallbacks;
static BleRxCb bleRxCallbacks;

static std::atomic_bool txStatusSeen{false};
static std::atomic<uint8_t> txStatusCode{0xFF};
static uint8_t txRetryCount = 0;
static std::atomic_bool txPending{false};
// A notification timeout makes callback-to-chunk correlation ambiguous. Stop
// transmitting on this connection until it is reset by a disconnect/reconnect.
static volatile bool txFaulted = false;
static uint16_t txPendingNext = 0;
static uint32_t txPendingAt = 0;
static const uint32_t TX_NOTIFY_TIMEOUT_MS = 500UL;
class BleTxStatusCb : public BLECharacteristicCallbacks {
 void onStatus(BLECharacteristic *, Status status, uint32_t) override {
  if (!txPending.load(std::memory_order_acquire)) return; // discard late callback from a previous/disconnected transfer
  txStatusCode.store((uint8_t)status, std::memory_order_relaxed);
  txStatusSeen.store(true, std::memory_order_release);
 }
};
static BleTxStatusCb bleTxStatusCallbacks;
static BLE2902 bleCccdDescriptor;
void bleInit() {
 BLEDevice::init("INJ-WASH");
 BLEDevice::setMTU(185); // Request a larger MTU; TX remains compatible with the BLE minimum MTU.
#if BLE_SECURE
 BLEDevice::setEncryptionLevel(ESP_BLE_SEC_ENCRYPT_MITM);
 BLEDevice::setSecurityCallbacks(&bleSecCallbacks);
#endif
 bleServer = BLEDevice::createServer();
 bleServer->setCallbacks(&bleServerCallbacks);
 BLEService *svc = bleServer->createService(NUS_SVC);
 bleTx = svc->createCharacteristic(NUS_TX, BLECharacteristic::PROPERTY_NOTIFY);
 bleTx->setCallbacks(&bleTxStatusCallbacks);
 bleTx->addDescriptor(&bleCccdDescriptor);
 BLECharacteristic *rx = svc->createCharacteristic(NUS_RX, BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_WRITE_NR);
 rx->setCallbacks(&bleRxCallbacks);
#if BLE_SECURE
 rx->setAccessPermissions(ESP_GATT_PERM_WRITE_ENCRYPTED);
 BLESecurity *sec = &bleSecurity;
 sec->setAuthenticationMode(ESP_LE_AUTH_REQ_SC_MITM_BOND);
 sec->setCapability(ESP_IO_CAP_OUT);              
 sec->setInitEncryptionKey(ESP_BLE_ENC_KEY_MASK | ESP_BLE_ID_KEY_MASK);
  sec->setRespEncryptionKey(ESP_BLE_ENC_KEY_MASK | ESP_BLE_ID_KEY_MASK);
#endif
 svc->start();
 BLEAdvertising *adv = BLEDevice::getAdvertising();
 adv->addServiceUUID(NUS_SVC);
 adv->setScanResponse(true);
 BLEDevice::startAdvertising();
}
static uint16_t txFree() { return (uint16_t)((txT - txH - 1 + sizeof(txq)) % sizeof(txq)); }

static void bleTxService() {
 static uint32_t last = 0;
 // Process connection changes in the main loop; do not mutate the TX ring from
 // the BLE callback task while it may be copying a notification payload.
 if (txConnectionResetPending.exchange(false, std::memory_order_acq_rel)) {
  txT = txH; txRetryCount = 0; txStatusSeen.store(false, std::memory_order_relaxed); txPending.store(false, std::memory_order_release);
  txFaulted = false;
 }
 if (!bleConnected || !bleTx) {
  txT = txH; txRetryCount = 0; txStatusSeen.store(false, std::memory_order_relaxed); txPending.store(false, std::memory_order_release);
  txFaulted = false;
  return;
 }
 // Once a notification times out, a late status callback has no sequence ID
 // and cannot safely be matched to a later chunk. Wait for a fresh BLE session.
 if (txFaulted) return;

 const uint32_t now = millis();
 if (txPending.load(std::memory_order_acquire)) {
  bool completed = txStatusSeen.load(std::memory_order_acquire);
  bool timedOut = !completed && (uint32_t)(now - txPendingAt) >= TX_NOTIFY_TIMEOUT_MS;
  if (!completed && !timedOut) return;

  bool success = completed &&
    txStatusCode.load(std::memory_order_relaxed) == (uint8_t)BLECharacteristicCallbacks::SUCCESS_NOTIFY;
  txPending.store(false, std::memory_order_release);
  txStatusSeen.store(false, std::memory_order_relaxed);

  if (timedOut) {
   // Do not retry: the old callback may arrive after the next notify() and be
   // mistaken for its completion. Discard queued TX data and fail closed until
   // the BLE connection is re-established.
   txFaulted = true;
   txT = txH;
   txRetryCount = 0;
   if (txDropped < 65535U) txDropped = (uint16_t)(txDropped + 1U);
   return;
  }
  if (success) {
   txT = txPendingNext;
   txRetryCount = 0;
  } else if (txRetryCount < 2) {
   txRetryCount++;
   last = now;
   return;
  } else {
   txT = txPendingNext;
   txRetryCount = 0;
   if (txDropped < 65535U) txDropped = (uint16_t)(txDropped + 1U);
  }
 }

 if (txT == txH) return;
 uint32_t interval = txRetryCount ? 100UL : 3UL;
 if ((uint32_t)(now - last) < interval) return;
 last = now;

 // ATT MTU 23 is the mandatory BLE minimum, leaving 20 bytes for a notification.
 // Use this conservative size unless peer MTU negotiation is explicitly tracked.
 uint8_t buf[20];
 size_t m = 0;
 uint16_t next = txT;
 while (m < sizeof(buf) && next != txH) {
  buf[m++] = (uint8_t)txq[next];
  next = (uint16_t)((next + 1U) % sizeof(txq));
 }
 if (!m) return;

 // Mark the in-flight chunk before notify(): onStatus may run asynchronously.
 txPendingNext = next;
 txPendingAt = now;
 txStatusCode.store(0xFF, std::memory_order_relaxed);
 txStatusSeen.store(false, std::memory_order_relaxed);
 txPending.store(true, std::memory_order_release);
 bleTx->setValue(buf, m);
 bleTx->notify();
}
void bleSend(const char *s) {
 if (!bleConnected || !bleTx || !s || !*s || txFaulted) return;
 size_t n = strlen(s);
 bool telemetry = (s[0] == 'T' && s[1] == ',') || !strncmp(s, "ST,", 3) || !strncmp(s, "CS,", 3) || !strncmp(s, "LK,", 3) || !strncmp(s, "QC,", 3);
 
 size_t reserve = telemetry ? 512U : 0U;
 
 if (n >= sizeof(txq) || txFree() < n + reserve) {
  if (txDropped < 65535U) txDropped = (uint16_t)(txDropped + 1U);
  return;
 }
 for (size_t i = 0; i < n; i++) { txq[txH] = s[i]; txH = (uint16_t)((txH + 1U) % sizeof(txq)); }
}
#else
void bleInit() {}
static void bleTxService() {}
void bleSend(const char *s) { Serial.print(s); }   
#endif
bool linkUp() { return bleConnected || serialLink; }
void bleSendf(const char *fmt, ...) {
 if (!linkUp()) return;
 char b[160];
 va_list ap; va_start(ap, fmt);
 vsnprintf(b, sizeof(b) - 2, fmt, ap);
 va_end(ap);
 strcat(b, "\n");
 bleSend(b);
 if (ENABLE_BLE && serialLink) Serial.print(b);
}
void sendRes(uint8_t phase, uint8_t mask) {
 bleSendf("RES,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u", phase, mask,
  resTenths[0], resTenths[1], resTenths[2], resTenths[3],
  resStatus[0], resStatus[1], resStatus[2], resStatus[3]);
}

