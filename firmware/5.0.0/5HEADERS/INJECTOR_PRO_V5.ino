#include "V5_PART_01.h"
#include "V5_PART_02.h"
#include "V5_PART_03.h"

void calLoadAll() {
 calDefaultSet(); calDefaultGrid(); calN = 0; memset(calDone, 0, sizeof(calDone)); calCur = 0; calNSteps = 0;
 blobGet("cset", &cset, sizeof(cset));
 bool badSetBlob = blobLastReadCorrupt;
 // Sensor calibrations live in a separate CRC-protected blob; old CalSet records remain compatible.
 sensorCal = {cset.vk, 0.0f, false, false, {0, 0}};
 SensorCalState savedSensorCal = sensorCal;
 if (blobGet("scal", &savedSensorCal, sizeof(savedSensorCal))) {
  bool sensorCalValid = isfinite(savedSensorCal.voltageScale) &&
                        savedSensorCal.voltageScale >= 0.5f && savedSensorCal.voltageScale <= 2.0f &&
                        isfinite(savedSensorCal.tempOffsetC) &&
                        savedSensorCal.tempOffsetC >= -20.0f && savedSensorCal.tempOffsetC <= 20.0f;
  if (sensorCalValid) sensorCal = savedSensorCal;
  else { sensorCal = {cset.vk, 0.0f, false, false, {0, 0}}; blobSaveFault = true; }
 }
 bool badSensorCalBlob = blobLastReadCorrupt;
 if (badSensorCalBlob) {
  sensorCal = {cset.vk, 0.0f, false, false, {0, 0}};
  blobSaveFault = true;
 }
 if (sensorCal.voltageCalibrated) cset.vk = sensorCal.voltageScale;
 bool validSet = calSanitizeSet();
 if (!validSet || badSetBlob) { calSettingsValid = false; calN = 0; }

 bool haveGrid = blobGet("grid", &grid, sizeof(grid));
 if (haveGrid && !calGridDataValid(grid)) {
  calDefaultGrid(); blobSaveFault = true;
 }

 static PtBlob pb;
 memset(&pb, 0, sizeof(pb));
 bool havePoints = blobGet("pts", &pb, sizeof(PtBlob));
 bool pointsValid = havePoints && pb.n <= CAL_MAXPTS;
 if (pointsValid) {
  for (uint8_t i = 0; i < pb.n; i++) {
   if (!isfinite(pb.p[i].q) || !isfinite(pb.p[i].pct) ||
       pb.p[i].q < 0.0f || pb.p[i].q > 5000.0f ||
       pb.p[i].pct < 0.0f || pb.p[i].pct > 100.0f ||
       (pb.p[i].step != 255 && pb.p[i].step >= CAL_MAXSTEPS) ||
       pb.p[i].n > 4) { pointsValid = false; break; }
  }
 }
 if (pointsValid) { calN = pb.n; memcpy(calPts, pb.p, sizeof(CalPt) * CAL_MAXPTS); }
 else if (blobLastReadCorrupt || havePoints) { calN = 0; blobSaveFault = true; }
 if (!calSettingsValid) calN = 0; // Do not pair old flow points with recovered default settings.

 static StepBlob sb;
 memset(&sb, 0, sizeof(sb));
 bool gotSteps = blobGet("stp", &sb, sizeof(StepBlob));
 bool stepsValid = gotSteps && sb.n >= 1 && sb.n <= CAL_MAXSTEPS;
 const uint8_t fullMask = 0x0F;   // step masks are cylinder independent (see CAL_STEP_FULL_MASK)
 if (stepsValid) {
  for (uint8_t i = 0; i < sb.n; i++) {
   const uint8_t m = sb.s[i].mask;
   if (!m || (m & (uint8_t)~fullMask)) { stepsValid = false; break; }
   if (i == 0) {
    if (sb.s[i].rpm != 0 || sb.s[i].pulse != 0) { stepsValid = false; break; }
   } else if (sb.s[i].rpm < 300 || sb.s[i].rpm > 6500 ||
              sb.s[i].pulse < 500 || sb.s[i].pulse > 20000) {
    stepsValid = false; break;
   }
  }
 }
 if (stepsValid) {
  calNSteps = sb.n; calCur = (sb.cur < sb.n) ? sb.cur : 0;
  memcpy(calSteps, sb.s, sizeof(calSteps)); memcpy(calDone, sb.done, sizeof(calDone));
 } else {
  if (gotSteps || blobLastReadCorrupt) { calN = 0; blobSaveFault = true; }
  calAutoGen(1500, 8000, 1000, 6000, 12);
 }
 CurBlob cb;
 if (blobGet("cur", &cb, sizeof(cb)) && cb.cur < calNSteps) {
  calCur = cb.cur; memcpy(calDone, cb.done, sizeof(calDone));
 } else if (blobLastReadCorrupt) blobSaveFault = true;
 if (calCur >= calNSteps) calCur = 0;
 calSteps[0].rpm = 0; calSteps[0].pulse = 0;      
 calRebuildTable();
}

bool calFactoryReset() {
 // Never allow deferred pre-reset data to be written back after NVS clear.
 memset(blobPending, 0, sizeof(blobPending));
 blobRetryAt = 0;
 blobSaveFault = false;
 cfgSaveFault = false;

 bool calClearOk = false;
 if (calPrefs.begin("injcal3", false)) {
  calClearOk = calPrefs.clear();
  calPrefs.end();
 } else blobSaveFault = true;

 bool leakFlagOk = false;
 if (prefs.begin("inj", false)) {
  leakFlagOk = (prefs.putBool("l5ok", false) == sizeof(bool));
  prefs.end();
 } else cfgSaveFault = true;

 // Runtime returns to an empty calibration after an explicit Factory Reset or fault-reset cleanup.
 leak5BarDuty = 15.0f;
 leak5BarCalibrated = false;
 calDefaultSet(); calDefaultGrid(); calN = 0;
 sensorCal = {cset.vk, 0.0f, false, false, {0, 0}}; // Factory Reset also invalidates both sensor calibrations in RAM.
 memset(calDone, 0, sizeof(calDone)); calCur = 0; calNSteps = 0;
 calAutoGen(1500, 8000, 1000, 6000, 12);
 calRebuildTable();

 if (!calClearOk) blobSaveFault = true;
 if (!leakFlagOk) cfgSaveFault = true;
 return calClearOk && leakFlagOk;
}

static void injPulseTimerCb(void *arg) {
 uint8_t i = (uint8_t)(uintptr_t)arg;
 if (i >= 4) return;
 // If the main loop stops refreshing its heartbeat, fail closed from the timer task.
 if ((uint32_t)(millis() - g_loopBeatMs) > 500UL) {
  g_run = false;
  injRmtFault = true;
  g_loopWatchdogTrip = true;
  digitalWrite(PIN_RAIL, RELAY_OFF);
  ledcWrite(PIN_PUMP, 0);
  return;
 }
 portENTER_CRITICAL(&injRmtMux);
 if (!g_run || injRmtReconfiguring || !injRmtEnabled[i] || !injRmtChan[i] || !injRmtEncoder[i] || !(injAppliedMask & (1U << i))) {
  portEXIT_CRITICAL(&injRmtMux); return;
 }
 injPulseCallbacksActive = (uint8_t)(injPulseCallbacksActive + 1U);
 rmt_channel_handle_t channel = injRmtChan[i];
 uint32_t pulse = injAppliedPulseUs, period = injAppliedPeriodUs;
 portEXIT_CRITICAL(&injRmtMux);


 if (pulse < 1) pulse = 1;
 if (pulse > 32767) pulse = 32767;

 rmt_transmit_config_t txCfg = {};
 txCfg.loop_count = 0;          
 
 // Queue depth is one. Never wait for a previous RMT transaction from this timer task.
 esp_err_t ready = rmt_tx_wait_all_done(channel, 0);
 if (ready != ESP_OK) {
  if (injRmtTxErrors[i] < 255) injRmtTxErrors[i]++;
  if (injRmtTxErrors[i] >= 3) injRmtFault = true;
  uint64_t retryUs = period > 1000U ? period : 1000U;
  // A failed retry-arm would silently end this injector's pulse train. Latch
  // the RMT fault immediately so the main loop performs the global safe stop.
  if (!injPulseTimers[i] || esp_timer_start_once(injPulseTimers[i], retryUs) != ESP_OK)
   injRmtFault = true;
  portENTER_CRITICAL(&injRmtMux); if (injPulseCallbacksActive) injPulseCallbacksActive = (uint8_t)(injPulseCallbacksActive - 1U); portEXIT_CRITICAL(&injRmtMux);
  return;
 }
 // Channel is idle here: only now is it safe to rewrite the payload symbol.
 injPulseSymbol[i].duration0 = pulse;
 injPulseSymbol[i].level0 = 1;
 injPulseSymbol[i].duration1 = 1;
 injPulseSymbol[i].level1 = 0;
 esp_err_t err = rmt_transmit(channel, injRmtEncoder[i], &injPulseSymbol[i], sizeof(rmt_symbol_word_t), &txCfg);
 if (err != ESP_OK) {
  if (injRmtTxErrors[i] < 255) injRmtTxErrors[i]++;
  if (injRmtTxErrors[i] >= 3) injRmtFault = true;
  uint64_t retryUs = period > 1000U ? period : 1000U;
  // A failed retry-arm would silently end this injector's pulse train. Latch
  // the RMT fault immediately so the main loop performs the global safe stop.
  if (!injPulseTimers[i] || esp_timer_start_once(injPulseTimers[i], retryUs) != ESP_OK)
   injRmtFault = true;
  portENTER_CRITICAL(&injRmtMux); if (injPulseCallbacksActive) injPulseCallbacksActive = (uint8_t)(injPulseCallbacksActive - 1U); portEXIT_CRITICAL(&injRmtMux);
  return;
 }
 injRmtTxErrors[i] = 0;

 uint64_t now = (uint64_t)esp_timer_get_time();
 injNextAt[i] += period;
 if (injNextAt[i] <= now) injNextAt[i] = now + period;
 uint64_t waitUs = injNextAt[i] - now;
 if (waitUs < 1) waitUs = 1;
 if (esp_timer_start_once(injPulseTimers[i], waitUs) != ESP_OK) injRmtFault = true;
 portENTER_CRITICAL(&injRmtMux); if (injPulseCallbacksActive) injPulseCallbacksActive = (uint8_t)(injPulseCallbacksActive - 1U); portEXIT_CRITICAL(&injRmtMux);
}

// RMT channels are created on every start and deleted on every stop.
// Deleting a channel hands its pin back to plain GPIO control, so pinMode()/digitalWrite()
// (resistance test, purge phase, fail-safe LOW) are safe; creating a channel again routes
// the RMT signal to the pin. Keeping a channel allocated while calling pinMode() on its pin
// would detach the RMT output from the pad.
static bool injRmtCreate(uint8_t i) {
 rmt_tx_channel_config_t chCfg = {};
 chCfg.clk_src = RMT_CLK_SRC_DEFAULT;
 chCfg.gpio_num = (gpio_num_t)INJ_PINS[i];
 chCfg.mem_block_symbols = 64;
 chCfg.resolution_hz = 1000000;
 chCfg.trans_queue_depth = 1;
 chCfg.flags.with_dma = false;
 chCfg.flags.invert_out = false;
 injRmtChan[i] = nullptr;
 if (rmt_new_tx_channel(&chCfg, &injRmtChan[i]) != ESP_OK) { injRmtChan[i] = nullptr; return false; }
 return true;
}
static void injPinsForceLow() {
 // Never remux a GPIO while an RMT channel still owns the pad.
 for (uint8_t k = 0; k < 4; k++) {
  if (!injRmtChan[k] && !injRmtEnabled[k]) {
   pinMode(INJ_PINS[k], OUTPUT);
   digitalWrite(INJ_PINS[k], LOW);
  }
 }
}

static bool injRmtDeleteEncoders() {
 bool ok = true;
 for (uint8_t i = 0; i < 4; i++) {
  if (injRmtEncoder[i]) {
   if (rmt_del_encoder(injRmtEncoder[i]) == ESP_OK) injRmtEncoder[i] = nullptr;
   else ok = false;
  }
 }
 return ok;
}

bool injRmtInit() {
 if (injRmtCoreReady) return true;

 // Give each TX channel its own encoder. This removes any dependency on
 // encoder re-entrancy when several timer callbacks enqueue pulses close together.
 rmt_copy_encoder_config_t encCfg = {};
 for (uint8_t i = 0; i < 4; i++) {
  if (injRmtEncoder[i]) { injRmtFault = true; return false; }
  if (rmt_new_copy_encoder(&encCfg, &injRmtEncoder[i]) != ESP_OK) {
   (void)injRmtDeleteEncoders();
   injRmtFault = true;
   return false;
  }
 }

 // Probe that all four TX channels can be allocated. Never discard a handle
 // unless the driver confirms deletion; otherwise the peripheral may still own
 // the GPIO and a later GPIO mode change would be unsafe.
 bool probeOk = true;
 for (uint8_t i = 0; i < 4; i++) {
  if (!injRmtCreate(i)) { probeOk = false; break; }
 }
 for (uint8_t i = 0; i < 4; i++) {
  if (injRmtChan[i] && !injRmtEnabled[i]) {
   if (rmt_del_channel(injRmtChan[i]) == ESP_OK) injRmtChan[i] = nullptr;
   else probeOk = false;
  }
 }
 if (!probeOk) {
  bool channelsReleased = true;
  for (uint8_t i = 0; i < 4; i++) if (injRmtChan[i] || injRmtEnabled[i]) channelsReleased = false;
  if (channelsReleased) { if (!injRmtDeleteEncoders()) injRmtFault = true; }
  else injRmtFault = true;
  injPinsForceLow();
  return false;
 }

 // rmt_del_channel() may leave the pad unmuxed/pulled; drive every injector pad LOW explicitly.
 injPinsForceLow();

 static const char *timerNames[4] = {"inj1_rmt", "inj2_rmt", "inj3_rmt", "inj4_rmt"};
 for (uint8_t i = 0; i < 4; i++) {
  esp_timer_create_args_t ta = {};
  ta.callback = &injPulseTimerCb; ta.arg = (void *)(uintptr_t)i;
  ta.dispatch_method = ESP_TIMER_TASK; ta.name = timerNames[i];
  injPulseTimers[i] = nullptr;
  if (esp_timer_create(&ta, &injPulseTimers[i]) != ESP_OK) {
   injPulseTimers[i] = nullptr;
   for (uint8_t j = 0; j < i; j++) {
    if (injPulseTimers[j]) {
     if (esp_timer_delete(injPulseTimers[j]) == ESP_OK) injPulseTimers[j] = nullptr;
     }
   }
   bool channelsReleased = true;
   for (uint8_t j = 0; j < 4; j++) if (injRmtChan[j] || injRmtEnabled[j]) channelsReleased = false;
   if (channelsReleased) (void)injRmtDeleteEncoders();
   injRmtFault = true;

   injPinsForceLow();
   return false;
  }
 }
 injRmtCoreReady = true;
 injRmtFault = false; // Initialisation is an explicit recovery boundary.
 return true;
}

static bool injRmtStopChannels() {
 portENTER_CRITICAL(&injRmtMux); injRmtReconfiguring = true; portEXIT_CRITICAL(&injRmtMux);
 for (uint8_t i = 0; i < 4; i++) if (injPulseTimers[i]) (void)esp_timer_stop(injPulseTimers[i]);

 uint32_t stopStart = millis();
 while (true) {
  portENTER_CRITICAL(&injRmtMux); bool busy = (injPulseCallbacksActive != 0); portEXIT_CRITICAL(&injRmtMux);
  if (!busy) break;
  if ((uint32_t)(millis() - stopStart) >= INJ_RMT_STOP_TIMEOUT_MS) {
   g_run = false; injRmtFault = true;
   injPinsForceLow(); // Only channels already detached from RMT are touched.
   return false; // Keep allocated channel handles valid if a callback did not exit.
  }
  feedLoopWDT();
  delay(1);
 }
 // A callback may have re-armed its one-shot timer just before clearing the busy flag.
 for (uint8_t i = 0; i < 4; i++) if (injPulseTimers[i]) (void)esp_timer_stop(injPulseTimers[i]);

 bool disableOk = true;
 for (uint8_t i = 0; i < 4; i++) {
  if (injRmtChan[i]) {
   if (injRmtEnabled[i]) {
    // All channels share one stop deadline; do not spend 100 ms on each channel.
    uint32_t elapsed = (uint32_t)(millis() - stopStart);
    uint32_t remainingMs = elapsed >= INJ_RMT_STOP_TIMEOUT_MS ? 0U : INJ_RMT_STOP_TIMEOUT_MS - elapsed;
    if (rmt_tx_wait_all_done(injRmtChan[i], remainingMs) != ESP_OK) {
     injRmtFault = true; disableOk = false;
    } else if (rmt_disable(injRmtChan[i]) == ESP_OK) {
     injRmtEnabled[i] = false;
    } else {
     injRmtFault = true; disableOk = false;
    }
   }
   if (!injRmtEnabled[i]) {
    if (rmt_del_channel(injRmtChan[i]) == ESP_OK) injRmtChan[i] = nullptr;
    else { injRmtFault = true; disableOk = false; }
   }
  }
  if (!injRmtChan[i] && !injRmtEnabled[i]) {
   pinMode(INJ_PINS[i], OUTPUT);
   digitalWrite(INJ_PINS[i], LOW);
  } else {
   // The peripheral still owns this pad. Keep the global fault latched and
   // leave GPIO muxing untouched; callers must not start another operation.
   injRmtFault = true;
   disableOk = false;
  }
 }
 portENTER_CRITICAL(&injRmtMux);
 injAppliedMask = 0; injAppliedPeriodUs = 0; injAppliedPulseUs = 0;
 injAppliedRpm = 0; injAppliedPulse = 0;
 portEXIT_CRITICAL(&injRmtMux);
 return disableOk;
}

static bool injRmtStartChannels() {
 // A latched runtime fault may only be cleared by injRmtRecover(). In
 // particular, a channel-mask update must never erase a callback-side fault.
 if (!injRmtCoreReady || injRmtFault) return false;
 for (uint8_t i = 0; i < 4; i++) if (!injRmtEncoder[i]) return false;
 for (uint8_t i = 0; i < 4; i++) if (injRmtChan[i] || injRmtEnabled[i]) return false;

 uint8_t mask = g_mask & 0x0F;
 uint8_t n = (uint8_t)__builtin_popcount(mask);
 if (!n) return false;

 uint32_t rpm = g_rpm;
 if (rpm < 100) rpm = 100;
 uint32_t period = 120000000UL / rpm;
 uint32_t pulse = g_pulseUs;
 uint32_t maxPulse = (period / 10U) * 8U;
 if (maxPulse > 32767U) maxPulse = 32767U;
 if (pulse > maxPulse) pulse = maxPulse;
 if (pulse < 1) pulse = 1;

 // Create and enable only the channels selected by the validated injector mask.
 for (uint8_t i = 0; i < 4; i++) {
  if (!(mask & (1U << i))) {
   pinMode(INJ_PINS[i], OUTPUT); digitalWrite(INJ_PINS[i], LOW);
   continue;
  }
  if (!injRmtCreate(i) || rmt_enable(injRmtChan[i]) != ESP_OK) {
   injRmtFault = true;
   (void)injRmtStopChannels();
   return false;
  }
  injRmtEnabled[i] = true;
 }

 uint64_t base = (uint64_t)esp_timer_get_time();
 portENTER_CRITICAL(&injRmtMux);
 injAppliedMask = mask; injAppliedPeriodUs = period; injAppliedPulseUs = pulse;
 injAppliedRpm = rpm; injAppliedPulse = g_pulseUs;
 injRmtReconfiguring = false;
 portEXIT_CRITICAL(&injRmtMux);

 uint8_t order = 0;
 for (uint8_t i = 0; i < 4; i++) {
  if (!(mask & (1U << i))) continue;
  injNextAt[i] = base + 2000ULL + ((uint64_t)period * order / n);
  uint64_t firstDelay = injNextAt[i] - base;
  if (esp_timer_start_once(injPulseTimers[i], firstDelay) != ESP_OK) {
   portENTER_CRITICAL(&injRmtMux); injRmtReconfiguring = true; portEXIT_CRITICAL(&injRmtMux);
   (void)injRmtStopChannels();
   return false;
  }
  order++;
 }
 return true;
}

void injRmtUpdate() {
 // Do not reconfigure/restart any RMT channel after a fault has been latched.
 // The main loop handles the global emergency stop immediately afterwards.
 if (injRmtFault) { g_run = false; injStartPending = false; return; }
 if (injStartPending) {
  if ((uint32_t)(millis() - injStartAt) < INJ_RAIL_SETTLE_MS) return;
  injStartPending = false; g_run = true;
  if (!injRmtStartChannels()) { injRmtFault = true; g_run = false; digitalWrite(PIN_RAIL, RELAY_OFF); }
  return;
 }
 if (!g_run) return;
 uint32_t rpm = g_rpm, pulse = g_pulseUs;
 uint8_t mask = g_mask & 0x0F;
 
 if (mask == injAppliedMask) {
  uint32_t safeRpm = rpm < 100 ? 100 : rpm;
  uint32_t period = 120000000UL / safeRpm;
  uint32_t maxPulse = (period / 10U) * 8U;
  if (maxPulse > 32767U) maxPulse = 32767U;
  if (pulse > maxPulse) pulse = maxPulse;
  if (pulse < 1) pulse = 1;
  portENTER_CRITICAL(&injRmtMux);
  injAppliedRpm = rpm; injAppliedPulse = g_pulseUs;
  injAppliedPeriodUs = period; injAppliedPulseUs = pulse;
  portEXIT_CRITICAL(&injRmtMux);
  return;
 }
 if (!injRmtStopChannels()) { injRmtFault = true; g_run = false; return; }
 if (!injRmtStartChannels()) { injRmtFault = true; g_run = false; }

}

void injStart() {
 // Fail closed: never energize the rail or pump when the RMT engine is unavailable/faulted.
 if (!injRmtCoreReady || injRmtFault) {
  g_run = false; injStartPending = false;
  injRmtFault = true;
  pumpHardOff();
  digitalWrite(PIN_RAIL, RELAY_OFF);
  return;
 }
 digitalWrite(PIN_RAIL, RELAY_ON);
 g_run = false; injRmtReconfiguring = true;
 injStartAt = millis(); injStartPending = true; 
}

void injStop() {
 g_run = false; injStartPending = false;
 bool stopped = injRmtStopChannels();
 
 if (stopped) { portENTER_CRITICAL(&injRmtMux); injRmtReconfiguring = false; portEXIT_CRITICAL(&injRmtMux); }
}

#if ENABLE_LIQUID_TEMP_SENSOR


void tempInit() {
 pinMode(PIN_NTC, INPUT);
 tempOk = false; tempBad = 0; tempSampleAt = 0;
 tempRawC = 25.0f; tempC = tempRawC + sensorCal.tempOffsetC;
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
   else { tempRawC = t; tempC = tempRawC + sensorCal.tempOffsetC; tempOk = true; tempBad = 0; }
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

#else
// No temperature protection is available without the fitted NTC sensor.
// Nominal temperature is display-only; it must never be reported as a valid sensor reading.
void tempInit() {
 tempRawC = cset.tref; tempC = tempRawC + sensorCal.tempOffsetC;
 tempOk = false; tempBad = 0; tempSampleAt = 0;
 ntcFaultAt = 0; ntcFaultShutdown = false; tHistN = 0; tHistAt = 0;
}
void tempTick() { tempRawC = cset.tref; tempC = tempRawC + sensorCal.tempOffsetC; tempOk = false; ntcFaultShutdown = false; }
bool tempStable() { return true; }   // no temperature sensor: nothing to wait for
#endif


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


// UI, test flows, and setup/loop moved here from the no-serial branch headers 4 and 5.
// Library includes remain in headers 1-3.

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

