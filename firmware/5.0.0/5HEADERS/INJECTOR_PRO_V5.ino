#include "V5_PART_01.h"
#include "V5_PART_02.h"
#include "V5_PART_03.h"
#include "V5_PART_04.h"
#include "V5_PART_05.h"

// Main Arduino entry points moved here; all library includes remain in project headers.

void setup() {
 // Drive every actuator pin to its safe level before anything else runs.
 for (int i = 0; i < 4; i++) { pinMode(INJ_PINS[i], OUTPUT); digitalWrite(INJ_PINS[i], LOW); }
 pinMode(PIN_PUMP, OUTPUT); digitalWrite(PIN_PUMP, RELAY_OFF);
 pinMode(PIN_RAIL, OUTPUT); digitalWrite(PIN_RAIL, RELAY_OFF);
 enableLoopWDT();
 g_loopBeatMs = millis();
 analogSetPinAttenuation(PIN_RES, ADC_6db);   // see RES_ADC_SAT_MV in config.h
#if ENABLE_VOLTAGE_SENSOR
 analogSetPinAttenuation(PIN_VSENS, ADC_11db);
#endif
#if ENABLE_LIQUID_TEMP_SENSOR
 analogSetPinAttenuation(PIN_NTC, ADC_11db);
#endif
 // Actuator outputs were already forced safe at the very start of setup().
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

 if (displayReady) display.cp437(true);
 
 loadCfg();      feedLoopWDT();
 calLoadAll();   feedLoopWDT();

 pumpInit();     feedLoopWDT();
 if (!injRmtInit()) { injRmtFault = true; }
 feedLoopWDT();
 feedLoopWDT();
 if (displayReady) {
  for (uint8_t f = 0; f < 16; f++) {
   display.clearDisplay(); drawInjV(34, f); drawInjV(94, f + 3); display.display();
   if (f == 0) beep(2000, 60);
   beepTick(); feedLoopWDT();
   delay(20);
  }
 }
 screen = SCR_MAIN;
 flipDir = 1;
 if (!actuatorWatchdogStart()) {

  injRmtFault = true;
  pumpHardOff();
  digitalWrite(PIN_RAIL, RELAY_OFF);
  injStop();
  injOn = false;
 }
}
void loop() {
 const uint32_t loopStartUs = micros();
 g_loopBeatMs = millis();
 feedLoopWDT();
 static bool voltageStopHandled = false, voltageSensorStopHandled = false;
 static bool ntcStopHandled = false, deadStopHandled = false, injFaultHandled = false;
 pumpTick();
 beepTick();
 injRmtUpdate();
 if (injRmtFault && !injFaultHandled) { injFaultHandled = true; emergencyStop(); }
 if (!injRmtFault) injFaultHandled = false;
 if (voltageLowLatch && !voltageStopHandled) { voltageStopHandled = true; emergencyStop(); }
 if (!voltageLowLatch) voltageStopHandled = false;
 if (voltageSensorFault && !voltageSensorStopHandled) { voltageSensorStopHandled = true; emergencyStop(); }
 if (!voltageSensorFault) voltageSensorStopHandled = false;
 if (ntcFaultShutdown && !ntcStopHandled) { ntcStopHandled = true; emergencyStop(); }
 if (!ntcFaultShutdown) ntcStopHandled = false;
 if (deadTripped && !deadStopHandled) { deadStopHandled = true; emergencyStop(); }
 if (!deadTripped) deadStopHandled = false;
 if (pumpOor && (screen == SCR_RUN || screen == SCR_UMAX)) emergencyStop();  
 if (alarmOverLatch) { if (!overHandled) { overHandled = true; emergencyStop(); } } else overHandled = false;   
 oledHealthProbeTick();
 if (!displayReady) {
  pumpHardOff(); digitalWrite(PIN_RAIL, RELAY_OFF); injStop(); injOn = false;
  if (resBusy) { resAbort = true; resTick(); }
  feedLoopWDT(); delay(10); return;
 }

 calSafetyTick();
 lkTick();
 alarmBeepTick();
 static uint32_t washStopBeepAt = 0;
 if ((washStopBeepActive || screen == SCR_PAUSE) && curTest != TST_ULTRA &&
     (uint32_t)(millis() - washStopBeepAt) >= 2000U) { washStopBeepAt = millis(); beep(1000, 80); }
 bool nextStep = btnPressed(btnNext);
 bool prevStep = btnPressed(btnPrev);
 int d = (nextStep ? 1 : 0) - (prevStep ? 1 : 0);
 bool okBtn = btnPressed(btnOk);
 bool ok = okBtn;
 bool back = btnPressed(btnBack);
 static uint32_t lastDraw = 0, lastAnim = 0;
 switch (screen) {
  case SCR_MAIN: {
   static uint32_t rmtFaultHoldAt = 0;
  static bool rmtFaultRecoveryDone = false;
  if (injRmtFault && btnBack.state && !rmtFaultRecoveryDone) {
   if (!rmtFaultHoldAt) rmtFaultHoldAt = millis();
   else if ((uint32_t)(millis() - rmtFaultHoldAt) >= 2000U) {
    bool safeIdle = !g_run && !injStartPending && !injOn && !resBusy && !washDrainActive && !testPrepActive && pumpMode == PM_OFF;
    bool recovered = safeIdle && injRmtRecover();
    rmtFaultRecoveryDone = true; rmtFaultHoldAt = 0;
    beep(recovered ? 2200 : 600, recovered ? 100 : 350); dirty = true;
   }
  } else if (!btnBack.state) { rmtFaultHoldAt = 0; rmtFaultRecoveryDone = false; }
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
  }
 case SCR_PARAM: {
   uint8_t id = wizSeq[wizIdx];
   static uint32_t sgHoldAt = 0, manualRepeatAt = 0;
   static bool sgHoldAdvanced = false;
   uint32_t now = millis();
   if (id == P_SG_INJ) {
    if (d) { sgSelectIdx = (uint8_t)((sgSelectIdx + cfg.cyl + d) % cfg.cyl); dirty = true; }
    auto toggleSelectedInjector = [&]() {
     uint8_t bit = (uint8_t)(1U << sgSelectIdx);
     if (sg.mask & bit) {
      if ((sg.mask & (uint8_t)~bit) != 0) sg.mask &= (uint8_t)~bit;
      else beep(700, 80);
     } else sg.mask |= bit;
     for (uint8_t i = 0; i < cfg.cyl; i++) if (sg.mask & (1U << i)) { sg.inj = i + 1; break; }
     dirty = true;
    };
    // Serial OK is a discrete tap. A physical press toggles on release;
    // holding OK for 800 ms advances without also toggling the selection.
    if (btnOk.state) {
     if (!sgHoldAt) sgHoldAt = now;
     else if (!sgHoldAdvanced && now - sgHoldAt >= 800U) {
      sgHoldAdvanced = true;
      if (wizIdx + 1 < wizLen) { wizIdx++; flipDir = 1; dirty = true; }
     }
    } else {
     if (sgHoldAt && !sgHoldAdvanced && (uint32_t)(now - sgHoldAt) < 800U) toggleSelectedInjector();
     sgHoldAt = 0; sgHoldAdvanced = false;
    }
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
    else if (setIdx == 2) runPinAction(PA_PUMPCTL);   
    else if (setIdx == 3) runPinAction(PA_CAL);       
    else if (setIdx == 4) runPinAction(PA_FAC);       
    else { saveAll(); gotoScreen(SCR_MAIN, -1); }
   }
   if (back) { beep(1500, 20); saveAll(); gotoScreen(SCR_MAIN, -1); }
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
   if (resBusy) {
    if (back) resAbort = true;
    break;
   }
   const uint8_t fullMask = (uint8_t)((1U << cfg.cyl) - 1U);
   const bool allHealthy = (injEnMask & fullMask) == fullMask;
   const bool autoAllowed = WASH_AUTOSTART_IF_OK && allHealthy;
   const bool resultDelayDone = (uint32_t)(millis() - resShownAt) >= 1000U;
   if (back) {
    resFromWash = false; beep(1500, 20); gotoScreen(SCR_MAIN, -1);
   } else if (resFromWash && resultDelayDone && (autoAllowed || ok)) {
    resFromWash = false;
    if (injEnMask) { (void)launchTest(); }
    else { beep(600, 350); gotoScreen(SCR_MAIN, -1); }
   } else if (resFromWash && resultDelayDone && (uint32_t)(millis() - lastDraw) >= 100U) {
    dirty = true; lastDraw = millis();
   }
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
      uint32_t jump = min((uint32_t)10000U, (uint32_t)(LEAK_TOTAL_MS - el));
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
     if (!calOk) calSettingsValid = false;
     facMessageOk = calOk;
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
 if (screen != SCR_RUN && screen != SCR_PAUSE && screen != SCR_UMAX && screen != SCR_CAL && screen != SCR_QC && screen != SCR_COIL) {
  pumpMode = PM_OFF;
  digitalWrite(PIN_RAIL, RELAY_OFF);
 }
 // Only the air-purge / pressure-drain motion uses the animation counter.
 if ((testPrepActive || washDrainActive) && (uint32_t)(millis() - lastAnim) >= 60U) {
  lastAnim = millis();
  animF++;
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
 if (cfgPending && storageCanWriteNow() && millis() - cfgPendingAt > 2000 && screen != SCR_RUN && screen != SCR_UMAX && screen != SCR_CAL && screen != SCR_QC) { cfgPending = false; saveCfg(); }
 blobFlushTick();
 pumpSaveLastTick();
 calCheckpointTick();
 feedLoopWDT();
 delay(1);
 const uint32_t loopElapsedUs = micros() - loopStartUs;
 if (loopElapsedUs > g_loopMaxUs) g_loopMaxUs = loopElapsedUs;
}


