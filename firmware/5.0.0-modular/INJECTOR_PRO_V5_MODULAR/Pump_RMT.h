#pragma once
// INJECTOR PRO V5 modular header: include from INJECTOR_PRO_V5_MODULAR.ino only.
// Keep this file in its current include order. Do not compile headers separately.

// ============================== PUMP / RMT ==============================
#include <driver/rmt_tx.h>


volatile bool     g_run     = false;
volatile uint32_t g_rpm     = 800;
volatile uint32_t g_pulseUs = 2500;
volatile uint8_t  g_mask    = 0x0F;


float tempC = 25.0f;
float tempRawC = 25.0f; // NTC temperature before the stored sensor offset
float supplyV = 12.0f;
bool tempOk = false;
bool voltOk = false;
uint8_t tempBad = 0;
uint32_t tempSampleAt = 0;
uint32_t ntcFaultAt = 0;
bool ntcFaultShutdown = false;
bool voltageLowLatch = false;
bool voltageSensorFault = false;
uint32_t voltageLowAt = 0;
float tHistT[13];
uint32_t tHistMs[13];
uint8_t tHistN = 0;
uint32_t tHistAt = 0;


bool calibrationValid();
float calcQ(uint32_t rpm, uint32_t pulseUs, uint8_t nAct, float v);
float calPumpPct(float q, bool *oor, bool *have);

static rmt_channel_handle_t injRmtChan[4] = {nullptr, nullptr, nullptr, nullptr};
static rmt_encoder_handle_t injRmtEncoder[4] = {nullptr, nullptr, nullptr, nullptr};
static esp_timer_handle_t injPulseTimers[4] = {nullptr, nullptr, nullptr, nullptr};
static bool injRmtEnabled[4] = {false, false, false, false};
static bool injRmtCoreReady = false;
static esp_timer_handle_t actuatorWatchdogTimer = nullptr;
static volatile bool actuatorWatchdogTripped = false;
static volatile bool actuatorWatchdogReady = false;
static volatile bool injRmtReconfiguring = false;
static volatile uint8_t injPulseCallbacksActive = 0;
static portMUX_TYPE injRmtMux = portMUX_INITIALIZER_UNLOCKED;
static const uint32_t INJ_RMT_STOP_TIMEOUT_MS = 100;
static bool injStartPending = false;
static uint32_t injStartAt = 0;
static const uint32_t INJ_RAIL_SETTLE_MS = 40;
volatile bool injRmtFault = false;
static uint64_t injNextAt[4] = {0, 0, 0, 0};
static uint32_t injAppliedPeriodUs = 0, injAppliedPulseUs = 0;
static uint32_t injAppliedRpm = 0, injAppliedPulse = 0;
static uint8_t injAppliedMask = 0;
static rmt_symbol_word_t injPulseSymbol[4];
static uint8_t injRmtTxErrors[4] = {0, 0, 0, 0};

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
   bool cleanupOk = true;
   for (uint8_t j = 0; j < i; j++) {
    if (injPulseTimers[j]) {
     if (esp_timer_delete(injPulseTimers[j]) == ESP_OK) injPulseTimers[j] = nullptr;
     else cleanupOk = false;
    }
   }
   bool channelsReleased = true;
   for (uint8_t j = 0; j < 4; j++) if (injRmtChan[j] || injRmtEnabled[j]) channelsReleased = false;
   if (channelsReleased && !injRmtDeleteEncoders()) cleanupOk = false;
   injRmtFault = true;
   if (!cleanupOk) Serial.println("RMT INIT: cleanup incomplete; reboot required");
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
 if (!pumpPwmReady) { pumpCtl = false; pumpOor = true; pinMode(PIN_PUMP, OUTPUT); digitalWrite(PIN_PUMP, LOW); Serial.println("FATAL: pump LEDC attach failed; pump locked OFF"); }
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
 if (!calSettingsValid) { Serial.println("START BLOCKED: invalid pump safety settings"); beep(600, 300); return true; }
 // Missing sensors/calibration map are handled by the warned 50% manual fallback.
 return false;
}
