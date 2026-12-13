#pragma once
// INJECTOR PRO V5 modular header: include from INJECTOR_PRO_V5_MODULAR.ino only.
// Keep this file in its current include order. Do not compile headers separately.

// ============================== MAIN / SETUP / LOOP =========================
// ============================================================================
//  INJECTOR_PRO_V5.ino : Firmware 5.0-dev

// ============================================================================
// A reset reason is not evidence that NVS contents are corrupt. Clearing PINs
// and calibration automatically after a watchdog/panic causes avoidable data
// loss and flash writes. Persistent records are validated by their own format,
// length, magic and CRC checks during load; reset cause alone never wipes them.
static bool resetRequiresCredentialAndCalibrationClear(esp_reset_reason_t reason) {
 (void)reason;
 return false;
}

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
static void memoryDiagTick() {
#if INJ_MEM_DEBUG
 static uint32_t lastAt = 0;
 uint32_t now = millis();
 if (!serialLink && (uint32_t)(now - lastAt) >= 10000U) {
  lastAt = now;
  if (Serial.availableForWrite() < 160) return; 
  UBaseType_t stackWords = uxTaskGetStackHighWaterMark(NULL);
  Serial.printf("[MEM] free=%u min=%u largest=%u stack_hw=%u loop_max_us=%lu oled_last_us=%lu oled_max_us=%lu txDropped=%u reset=%d cfgSaveFault=%u blobSaveFault=%u authStorageFault=%u\n",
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

void setup() {
 // Drive every actuator pin to its safe level before anything else runs.
 for (int i = 0; i < 4; i++) { pinMode(INJ_PINS[i], OUTPUT); digitalWrite(INJ_PINS[i], LOW); }
 pinMode(PIN_PUMP, OUTPUT); digitalWrite(PIN_PUMP, RELAY_OFF);
 pinMode(PIN_RAIL, OUTPUT); digitalWrite(PIN_RAIL, RELAY_OFF);
 Serial.setTxBufferSize(1024);
 Serial.begin(115200);
 enableLoopWDT();
 g_loopBeatMs = millis();
 const esp_reset_reason_t bootResetReason = esp_reset_reason();
 const bool clearPersistentDataAfterFaultReset =
     resetRequiresCredentialAndCalibrationClear(bootResetReason);
 bool resetCalibrationClearOk = true;
 bool resetPasswordsClearOk = true;
 Serial.printf("[BOOT] reset_reason=%d\n", (int)bootResetReason);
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
 if (!displayReady) Serial.println("OLED not found; outputs locked OFF. BLE diagnostics and STOP remain available; actuator commands are rejected.");
 if (displayReady) display.cp437(true);
 
 loadCfg();      feedLoopWDT();
 if (clearPersistentDataAfterFaultReset) {
  resetCalibrationClearOk = calFactoryReset();
  resetPasswordsClearOk = authFactoryClear();
  Serial.printf("[BOOT] fault-reset cleanup: calibration=%s passwords=%s\n",
                resetCalibrationClearOk ? "OK" : "FAILED",
                resetPasswordsClearOk ? "OK" : "FAILED");
 }
 authLoad();     feedLoopWDT();
 calLoadAll();   feedLoopWDT();
 // Fail closed if NVS cleanup failed: old calibration or PINs cannot be reused.
 if (clearPersistentDataAfterFaultReset && !resetCalibrationClearOk)
  calSettingsValid = false;
 if (clearPersistentDataAfterFaultReset && !resetPasswordsClearOk)
  authStorageFault = true;
 pumpInit();     feedLoopWDT();
 if (!injRmtInit()) Serial.println("RMT INIT FAILED: injector outputs will remain disabled");
 feedLoopWDT();
 bleInit();      feedLoopWDT();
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
  Serial.println("FATAL: actuator watchdog unavailable; all actuators locked OFF");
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
 memoryDiagTick();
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
 serialPoll();
 bleProcess();
 if (!displayReady) {
  pumpHardOff(); digitalWrite(PIN_RAIL, RELAY_OFF); injStop(); injOn = false;
  if (resBusy) { resAbort = true; resTick(); }
  bleTick(); feedLoopWDT(); delay(10); return;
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
 bool bleOkPress = blePressOK.exchange(false, std::memory_order_acq_rel);
 bool bleBackPress = blePressBack.exchange(false, std::memory_order_acq_rel);
 bool okBtn = btnPressed(btnOk) || bleOkPress;
 bool ok = okBtn;
 bool back = btnPressed(btnBack) || bleBackPress;
 if (ok || back || d) authTouch(0);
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
    // BLE OK is a discrete tap. A physical press toggles on release;
    // holding OK for 800 ms advances without also toggling the selection.
    if (bleOkPress) toggleSelectedInjector();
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
    else if (setIdx == 2) startPinFlow(PA_PUMPCTL);   
    else if (setIdx == 3) startPinFlow(PA_CAL);       
    else if (setIdx == 4) startPinFlow(PA_FAC);       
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
   if (resBusy) {
    if (back) resAbort = true;
    break;
   }
   const uint8_t fullMask = (uint8_t)((1U << cfg.cyl) - 1U);
   const bool allHealthy = (injEnMask & fullMask) == fullMask;
   const bool autoAllowed = WASH_AUTOSTART_IF_OK && allHealthy;
   const bool resultDelayDone = (uint32_t)(millis() - resShownAt) >= 1000U;
   if (back) {
    resFromWash = false; bleCycleRemoteOwned = false;
    beep(1500, 20); gotoScreen(SCR_MAIN, -1);
   } else if (resFromWash && resultDelayDone && (autoAllowed || ok)) {
    resFromWash = false;
    if (injEnMask) { if (!launchTest()) bleCycleRemoteOwned = false; }
    else { bleCycleRemoteOwned = false; beep(600, 350); gotoScreen(SCR_MAIN, -1); }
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
     bool pinOk = authFactoryClear();
     bool bondsOk = bleClearBonds();
     if (!calOk) calSettingsValid = false;
     if (!pinOk) authStorageFault = true;
     facMessageOk = calOk && pinOk && bondsOk;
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
 uint32_t animIntervalMs = 60U;
 if (screen == SCR_UMAX || screen == SCR_CAL || screen == SCR_QC || screen == SCR_LEAKT) animIntervalMs = 100U;
 if (millis() - lastAnim >= animIntervalMs) {
  lastAnim = millis();
  animF++;
  if (screen == SCR_MAIN || screen == SCR_SETTINGS || screen == SCR_PARAM || screen == SCR_PIN ||
    screen == SCR_PAUSE || screen == SCR_UMAX || screen == SCR_CAL || screen == SCR_FACTORY || screen == SCR_QC || screen == SCR_LEAKT) dirty = true;
  else if ((alarmFlags && screen != SCR_RUN) || blePassKey) dirty = true;   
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
 bleTick();
 feedLoopWDT();
 delay(1);
 const uint32_t loopElapsedUs = micros() - loopStartUs;
 if (loopElapsedUs > g_loopMaxUs) g_loopMaxUs = loopElapsedUs;
}
