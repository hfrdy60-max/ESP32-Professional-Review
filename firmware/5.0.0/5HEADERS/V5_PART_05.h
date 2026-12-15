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
 const FaImg *w[6]; uint8_t n = 0;
 if (alarmFlags & AL_OVER) w[n++] = &NC_ALM_HOT;
 if (alarmFlags & AL_SENSOR) w[n++] = &NC_ALM_SENS;
 if (alarmFlags & AL_DEAD) w[n++] = &NC_ALM_DEAD;
 if (alarmFlags & AL_LOWV) w[n++] = &NC_ALM_SENS;
 if (screen == SCR_RUN || screen == SCR_UMAX) { if (alarmFlags & AL_OOR) w[n++] = &NC_W_RANGE; if (alarmFlags & AL_NOCAL) w[n++] = &NC_W_NOCAL; }
 if (!n) return;
 display.fillRect(0, 47, 128, 17, BLACK);
 display.drawFastHLine(0, 47, 128, WHITE);
 drawFaCenter(*w[0], 48);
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


// ===================== Ultra Max =====================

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
 if (!needDrain) { umNeedsDrain = false; }
 umPhase = UP_OFF;
 if (needDrain && washDrainStart(PREP_OWNER_UMAX, ok)) {
  screen = SCR_UMAX; flipDir = 0; dirty = true; return;
 }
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
 if (back || !injRmtCoreReady || injRmtFault || !pumpPwmReady ||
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
 }
void umEndTimed() {
 if (umPhase == UP_FLOW1 || umPhase == UP_FLOW2 || umPhase == UP_FLOW3)   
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
bool umaxBegin() {
 if (startBlocked() || resBusy) { return false; }
 washStopBeepActive = false;
 umNeedsDrain = false;
 umResPending = false;
 if (!leak5BarCalibrated || leak5BarDuty > cset.pctMax) { beep(600, 350); return false; }
 beep(1800, 80);
 pumpFallbackPct = PUMP_DEF_WORK; 
 injEnMask = 0; resMeasured = false; 
 umMask = (uint8_t)((1 << cfg.cyl) - 1); umDirty = 0; umT0 = millis();
 stopAll(); umPumpOn = false;
 pumpOfs = 0; pumpOfsLock = false;
 curTest = TST_UMAX;
 screen = SCR_UMAX; flipDir = 1; dirty = true;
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
 drawFaCenter(FA_M_PAUSE, 17);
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
 if (calStage == 0) { drawCalMenu(0); return; }
 drawCalRun();
}
void resTick() {
 if (!resBusy) return;
 const uint32_t now = millis();
 if (resAbort || voltageLowLatch || ntcFaultShutdown ||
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


// Resistance telemetry transport was removed; keep this internal call target inert.
void sendRes(uint8_t phase, uint8_t mask) { (void)phase; (void)mask; }

 // Storage-changing commands are only safe when every actuator/state-machine is idle.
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



void emergencyStop() {
 
 bool prepWasActive = testPrepActive;
 
 pumpHardOff();
 digitalWrite(PIN_RAIL, RELAY_OFF);
 resAbort = true;
 injStop();
 injOn = false;
 pumpOfsLock = false;
 testPrepActive = false; testPrepStage = 0; testPrepOwner = PREP_OWNER_NONE;
 // Emergency stop is not a normal stop: never run the 2 s injector-open drain from here.
 testNeedsDrain = false; umNeedsDrain = false; umPumpOn = false;

 beep(900, 200);
 if (calSessActive() || calSessPending()) calSessStop();
 if (screen == SCR_CAL && calStage == 2) leakCalCancel();
 else if (screen == SCR_UMAX) umaxEnd(false);
 else if (screen == SCR_QC) qcEnd();
 else if (screen == SCR_LEAKT) lkEnd();
 else if (screen == SCR_COIL) coilCancelRequested = true;
 else if (screen == SCR_RUN) finishTest(false, prepWasActive ? 0 : millis() - testStart);
 else if (screen == SCR_PAUSE) finishTest(false, lastEl);
}

// ============================== MAIN / SETUP / LOOP =========================
// ============================================================================
//  INJECTOR_PRO_V5.ino : Firmware 5.0-dev

// ============================================================================
// A reset reason is not evidence that NVS contents are corrupt. Clearing PINs
// and calibration automatically after a watchdog/panic causes avoidable data
// loss and flash writes. Persistent records are validated by their own format,
// length, magic and CRC checks during load; reset cause alone never wipes them.
// Larger stack for the PCHIP calibration rebuild path on ESP32-WROOM.
SET_LOOP_TASK_STACK_SIZE(12 * 1024);

// Diagnostic counters: max loop time and OLED transfer time are reported periodically.
[[maybe_unused]] static uint32_t g_loopMaxUs = 0;
static uint32_t g_displayLastUs = 0;
[[maybe_unused]] static uint32_t g_displayMaxUs = 0;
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
static void oledHealthProbeTick() {
 static uint32_t lastProbeAt = 0, lostSince = 0;
 static uint8_t nackStreak = 0, ackStreak = 0;
 uint32_t now = millis();
 if ((uint32_t)(now - lastProbeAt) < 2000U) return;
 lastProbeAt = now;
 if (!displayReady) {
  // The display is gone (or was never found). Outputs are already forced OFF. When it answers
  // again on three consecutive probes (>= 10 s after the loss), restart cleanly: every state
  // machine comes back from a known state and the OLED is re-initialised in setup().
  if (!lostSince) lostSince = now;
  Wire.beginTransmission(0x3C);
  if (Wire.endTransmission() == 0) ackStreak++; else ackStreak = 0;
  if (ackStreak >= 3 && (uint32_t)(now - lostSince) >= 10000U) {
   pumpHardOff(); digitalWrite(PIN_RAIL, RELAY_OFF); injStop();
   delay(50);
   ESP.restart();
  }
  return;
 }
 lostSince = 0; ackStreak = 0;
 Wire.beginTransmission(0x3C);
 uint8_t err = Wire.endTransmission();
 if (err == 0) { nackStreak = 0; return; }
 if (nackStreak < 255) nackStreak++;
 if (nackStreak >= 2) {
  displayReady = false;
  pumpHardOff(); digitalWrite(PIN_RAIL, RELAY_OFF); injStop(); injOn = false;
  resAbort = true;
 }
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
 return pumpMode == PM_OFF && !injOn && !g_run && !resBusy &&
        (!calSessActive() || calCheckpointWindow);
}
// Independent actuator watchdog: unlike the loop/task watchdog, this timer
// still runs when loop() is blocked in a pump-only, rail-prime or resistance state.
static void actuatorWatchdogCb(void *) {
 if ((uint32_t)(millis() - g_loopBeatMs) <= 500UL || actuatorWatchdogTripped) return;
 bool active = (pumpMode != PM_OFF) || g_run || (digitalRead(PIN_RAIL) == RELAY_ON);
 for (uint8_t i = 0; i < 4 && !active; i++) active = (digitalRead(INJ_PINS[i]) == HIGH);
 if (!active) return;
 actuatorWatchdogTripped = true;
 g_loopWatchdogTrip = true;
 g_run = false;
 injStartPending = false;
 injRmtFault = true;
 // Keep the peripheral mux intact: stop PWM and relay, and force GPIO output
 // latches low without remuxing pins that may currently belong to RMT.
 if (pumpPwmReady) ledcWrite(PIN_PUMP, 0);
 else gpio_set_level((gpio_num_t)PIN_PUMP, 0);
 gpio_set_level((gpio_num_t)PIN_RAIL, RELAY_OFF);
 for (uint8_t i = 0; i < 4; i++) gpio_set_level((gpio_num_t)INJ_PINS[i], 0);
}
static bool actuatorWatchdogStart() {
 esp_timer_create_args_t args = {};
 args.callback = &actuatorWatchdogCb;
 args.dispatch_method = ESP_TIMER_TASK;
 args.name = "actuator_wdt";
 if (esp_timer_create(&args, &actuatorWatchdogTimer) != ESP_OK) return false;
 if (esp_timer_start_periodic(actuatorWatchdogTimer, 100000ULL) != ESP_OK) {
  (void)esp_timer_delete(actuatorWatchdogTimer);
  actuatorWatchdogTimer = nullptr;
  actuatorWatchdogReady = false;
  return false;
 }
 actuatorWatchdogReady = true;
 return true;
}
