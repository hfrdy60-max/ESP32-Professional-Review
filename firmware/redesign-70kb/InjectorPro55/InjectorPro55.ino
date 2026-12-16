/*
  INJECTOR PRO 5.5 — Independent firmware redesign
  Build profile: Core 3.0.7, no radio stack, no animation
  Target: ESP32-WROOM-32 / Arduino-ESP32 Core 3.0.7
  Display: SSD1306 128x64 I2C 0x3C
  No BLE, no Wi-Fi, no animation, no serial command interpreter.

  IMPORTANT:
  - Bench-test with injector drivers disconnected first.
  - GPIO outputs must drive proper MOSFET/driver stages, never 12V loads directly.
  - Pressure is open-loop from a mechanical gauge; the firmware cannot verify 5 bar.
  - Resistance divider must match the documented 3.3V--100R--sense-node--injector-to-GND
    topology, with 1k series from sense node to GPIO34.
*/
#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Preferences.h>
#include <math.h>
#include "driver/gpio.h"
#include "menu_fa.h"

// ---------------------------- Hardware ----------------------------
static constexpr uint8_t PIN_INJ[4] = {25, 26, 27, 14};
static constexpr uint8_t PIN_PUMP = 32;
static constexpr uint8_t PIN_RAIL = 23;
static constexpr uint8_t PIN_RES = 34;
static constexpr uint8_t PIN_BUZZER = 13;
static constexpr uint8_t PIN_SDA = 21, PIN_SCL = 22;
static constexpr uint8_t PIN_NEXT = 18, PIN_PREV = 19;
static constexpr uint8_t PIN_BACK = 33, PIN_OK = 4;
static constexpr uint8_t PIN_PUMP_UP = 16, PIN_PUMP_DN = 17;
static constexpr uint8_t RELAY_ON = HIGH, RELAY_OFF = LOW;
static constexpr uint32_t PUMP_PWM_HZ = 20000;
static constexpr uint8_t PUMP_PWM_BITS = 10;
static constexpr uint16_t PUMP_PWM_MAX = (1U << PUMP_PWM_BITS) - 1U;
static constexpr uint32_t RES_SAMPLE_MS = 5;
static constexpr uint32_t RES_CHANNEL_MS = 100;
static constexpr uint32_t LEAK_PUMP_MS = 10000;
static constexpr uint32_t LEAK_HOLD_MS = 60000;
static constexpr uint32_t RAIL_PRIME_MS = 1000;
static constexpr uint32_t RAIL_PURGE_MS = 2000;
static constexpr uint32_t CLEAN_PRELEAK_MS = 10000;
static constexpr uint32_t CLEAN_STEP_MS = 20000;
static constexpr uint8_t CLEAN_STEPS = 12;
static constexpr uint32_t ULTRA_MS = 120000;
static constexpr uint32_t UM_STAGE_MS = 120000;
static constexpr uint32_t COIL_STAGE_MS = 10000;
static constexpr float RES_MIN_OHM = 9.0f, RES_MAX_OHM = 17.0f;
static constexpr float RES_DIVIDER_OHM = 100.0f;
static constexpr float ADC_REFERENCE_MV = 3300.0f;
static constexpr uint32_t LOOP_UI_MIN_MS = 25;
static constexpr uint32_t DISPLAY_MIN_MS = 80;
static constexpr uint32_t MAX_TEST_MS = 30UL * 60UL * 1000UL;

Adafruit_SSD1306 display(128, 64, &Wire, -1);
Preferences nv;
static bool displayOK = false, pumpPWMOK = false, buzzerOK = false;
static uint32_t beepUntil = 0;
static void beep(uint16_t hz, uint16_t durationMs) {
  if(!buzzerOK || !hz || !durationMs) return;
  ledcWriteTone(PIN_BUZZER,hz);
  beepUntil=millis()+durationMs;
}
static void beepTick() {
  if(buzzerOK && beepUntil && (int32_t)(millis()-beepUntil)>=0) {
    ledcWriteTone(PIN_BUZZER,0); beepUntil=0;
  }
}
static bool outputsLocked = true;

// ---------------------------- Configuration ----------------------------
struct Config {
  uint8_t cylinders = 4;
  uint16_t manualRPM = 1500;
  uint16_t manualPulseUs = 3000;
  uint16_t manualSeconds = 60;
  uint8_t singleMask = 1;
  uint16_t singleRPM = 1500;
  uint16_t singlePulseUs = 3000;
  uint16_t singleSeconds = 30;
  uint16_t ultraSeconds = 120;
  uint8_t pumpDuty = 35;
  uint8_t pumpMaxDuty = 80;
  uint8_t leakDuty = 15;
  uint8_t coilDuty = 40;
  uint16_t deadheadSeconds = 30;
  uint8_t brightness = 255;
  bool pumpCalibrationValid = false;
  uint8_t pumpCalibrationDuty = 15;
  uint32_t signature = 0x35550001UL;
} cfg;

struct Step { uint16_t rpm; uint16_t pulse; };
static const Step cleanTable[CLEAN_STEPS] = {
  {800,2500},{1500,3000},{2500,3800},{3500,4600},
  {4500,5400},{3000,4200},{2000,3400},{1200,2800},
  {4000,5000},{2800,4000},{1800,3200},{1000,2600}
};
static const Step flowTable[5] = {
  {2000,3000},{3000,5000},{4000,7000},{5000,9000},{6000,10000}
};

static bool saveConfig() {
  if (!nv.begin("inj55", false)) return false;
  size_t n = nv.putBytes("cfg", &cfg, sizeof(cfg));
  nv.end();
  return n == sizeof(cfg);
}
static void loadConfig() {
  if (!nv.begin("inj55", true)) return;
  if (nv.getBytesLength("cfg") == sizeof(cfg)) {
    Config temp;
    if (nv.getBytes("cfg", &temp, sizeof(temp)) == sizeof(temp) &&
        temp.signature == 0x35550001UL &&
        temp.cylinders >= 1 && temp.cylinders <= 4 &&
        temp.pumpMaxDuty <= 90 && temp.pumpDuty <= temp.pumpMaxDuty &&
        temp.manualRPM >= 100 && temp.manualRPM <= 6000 &&
        temp.manualPulseUs <= 20000) cfg = temp;
  }
  nv.end();
}

// ---------------------------- Output safety ----------------------------
static volatile uint8_t activeInjectorMask = 0;
static volatile bool pulseEngineEnabled = false;
static volatile uint32_t pulsePeriodUs = 150000;
static volatile uint32_t pulseWidthUs = 2000;
static volatile uint32_t nextPulseUs = 0;
static volatile uint32_t pulseOffAt[4] = {0,0,0,0};
static volatile uint8_t pulseHighMask = 0;
static hw_timer_t *pulseTimer = nullptr;
static portMUX_TYPE pulseMux = portMUX_INITIALIZER_UNLOCKED;

static uint32_t safePeriod(uint32_t rpm) {
  rpm = constrain(rpm, 100U, 6000U);
  return 120000000UL / rpm;
}
static uint32_t safePulse(uint32_t rpm, uint32_t pulse) {
  uint32_t period = safePeriod(rpm);
  uint32_t cap = (period * 8U) / 10U;
  if (cap > 20000U) cap = 20000U;
  if (pulse > cap) pulse = cap;
  if (pulse < 200U) pulse = 200U;
  return pulse;
}
static void IRAM_ATTR pulseTimerISR() {
  const uint32_t now = micros();
  portENTER_CRITICAL_ISR(&pulseMux);
  uint8_t high = pulseHighMask;
  for (uint8_t i=0; i<4; ++i) {
    uint8_t bit = (uint8_t)(1U<<i);
    if ((high & bit) && (int32_t)(now - pulseOffAt[i]) >= 0) {
      gpio_set_level((gpio_num_t)PIN_INJ[i], 0);
      high &= (uint8_t)~bit;
    }
  }
  if (pulseEngineEnabled && (int32_t)(now - nextPulseUs) >= 0) {
    uint8_t mask = activeInjectorMask;
    for (uint8_t i=0; i<4; ++i) {
      uint8_t bit = (uint8_t)(1U<<i);
      if (mask & bit) {
        gpio_set_level((gpio_num_t)PIN_INJ[i], 1);
        high |= bit;
        pulseOffAt[i] = now + pulseWidthUs;
      }
    }
    nextPulseUs = now + pulsePeriodUs;
  }
  pulseHighMask = high;
  portEXIT_CRITICAL_ISR(&pulseMux);
}
static void allInjectorsOff() {
  portENTER_CRITICAL(&pulseMux);
  pulseEngineEnabled = false;
  activeInjectorMask = 0;
  pulseHighMask = 0;
  for (uint8_t i=0;i<4;i++) {
    gpio_set_level((gpio_num_t)PIN_INJ[i], 0);
    pulseOffAt[i] = 0;
  }
  portEXIT_CRITICAL(&pulseMux);
}
static void pulseStart(uint8_t mask, uint32_t rpm, uint32_t pulse) {
  if (outputsLocked || !displayOK) return;
  uint8_t valid = (uint8_t)((1U << cfg.cylinders) - 1U);
  mask &= valid;
  if (!mask) { allInjectorsOff(); return; }
  uint32_t period = safePeriod(rpm);
  uint32_t width = safePulse(rpm, pulse);
  portENTER_CRITICAL(&pulseMux);
  if(pulseEngineEnabled && activeInjectorMask==mask &&
     pulsePeriodUs==period && pulseWidthUs==width) {
    portEXIT_CRITICAL(&pulseMux);
    return;
  }
  pulsePeriodUs = period;
  pulseWidthUs = width;
  activeInjectorMask = mask;
  pulseHighMask = 0;
  for (uint8_t i=0;i<4;i++) gpio_set_level((gpio_num_t)PIN_INJ[i], 0);
  nextPulseUs = micros() + 1000U;
  pulseEngineEnabled = true;
  portEXIT_CRITICAL(&pulseMux);
}
static void injectorsHoldOpen(uint8_t mask) {
  mask &= (uint8_t)((1U<<cfg.cylinders)-1U);
  portENTER_CRITICAL(&pulseMux);
  pulseEngineEnabled = false;
  activeInjectorMask = 0;
  pulseHighMask = 0;
  for (uint8_t i=0;i<4;i++) {
    bool on = (mask & (1U<<i)) != 0;
    gpio_set_level((gpio_num_t)PIN_INJ[i], on ? 1 : 0);
    pulseOffAt[i] = 0;
  }
  portEXIT_CRITICAL(&pulseMux);
}
static void pumpWrite(uint8_t pct) {
  if (!pumpPWMOK || outputsLocked) pct = 0;
  if (pct != 100) pct = min(pct, cfg.pumpMaxDuty);
  ledcWrite(PIN_PUMP, (uint32_t)pct * PUMP_PWM_MAX / 100U);
}
enum PumpMode : uint8_t { PUMP_OFF, PUMP_WORK, PUMP_LEAK, PUMP_MANUAL };
static PumpMode pumpMode = PUMP_OFF;
static uint8_t pumpCurrentPct = 0;
static uint32_t pumpDeadheadAt = 0;
static bool pumpFault = false;
static int8_t pumpOffset = 0;
static uint8_t effectivePumpDuty() {
  int value=(int)cfg.pumpDuty+(int)pumpOffset;
  return (uint8_t)constrain(value,0,(int)cfg.pumpMaxDuty);
}
static void pumpOff() { pumpWrite(0); digitalWrite(PIN_RAIL, RELAY_OFF); pumpMode=PUMP_OFF; pumpCurrentPct=0; pumpDeadheadAt=0; }
static void hardStop() {
  allInjectorsOff();
  pumpOff();
}
static void emergencyStop() {
  outputsLocked = true;
  hardStop();
}

// ---------------------------- Buttons ----------------------------
struct Button {
  Button(uint8_t p) : pin(p) {}
  uint8_t pin;
  bool stable = true, raw = true, pressed = false;
  uint32_t changedAt = 0;
};
static Button buttons[6] = {
  {PIN_NEXT},{PIN_PREV},{PIN_BACK},{PIN_OK},{PIN_PUMP_UP},{PIN_PUMP_DN}
};
static void buttonsTick() {
  uint32_t now = millis();
  for (auto &b : buttons) {
    bool v = digitalRead(b.pin);
    b.pressed = false;
    if (v != b.raw) { b.raw = v; b.changedAt = now; }
    if ((uint32_t)(now-b.changedAt) >= 22 && b.stable != b.raw) {
      b.stable = b.raw;
      if (!b.stable) b.pressed = true;
    }
  }
}
static bool hit(uint8_t index) { return buttons[index].pressed; }

// ---------------------------- Resistance test ----------------------------
enum ResState : uint8_t { RES_IDLE, RES_SETTLE, RES_SAMPLE, RES_DONE, RES_ERROR };
static ResState resState = RES_IDLE;
static uint8_t resMask = 0, resChannel = 0, resResultMask = 0;
static uint32_t resAt = 0, resSampleAt = 0, resSumMv = 0;
static uint16_t resSamples = 0;
static float resOhms[4] = {0,0,0,0};
static bool resFault[4] = {false,false,false,false};
static bool resistanceKnown = false;

static float resistanceFromMv(uint32_t mv) {
  if (mv < 5) return 0.0f;
  if (mv >= 3290) return 999.0f;
  float v = (float)mv / 1000.0f;
  float r = RES_DIVIDER_OHM * v / (3.3f - v);
  if (!isfinite(r) || r > 999.0f) r = 999.0f;
  return r;
}
static void resistanceBegin(uint8_t mask) {
  hardStop();
  resMask = mask & (uint8_t)((1U<<cfg.cylinders)-1U);
  resChannel = 0; resResultMask = 0; resState = RES_SETTLE;
  resAt = millis(); resSampleAt = 0; resSumMv = 0; resSamples = 0;
  resistanceKnown = false;
  for (uint8_t i=0;i<4;i++) { resOhms[i]=0; resFault[i]=false; }
}
static void resistanceTick() {
  if (resState == RES_IDLE || resState == RES_DONE || resState == RES_ERROR) return;
  if (outputsLocked) { resState = RES_ERROR; return; }
  uint32_t now = millis();
  while (resChannel < cfg.cylinders && !(resMask & (1U<<resChannel))) resChannel++;
  if (resChannel >= cfg.cylinders) {
    resState = RES_DONE; resistanceKnown = true; return;
  }
  if (resState == RES_SETTLE) {
    if (now - resAt >= 10) {
      resState = RES_SAMPLE; resAt = now; resSampleAt = 0; resSumMv = 0; resSamples = 0;
    }
    return;
  }
  if (resState == RES_SAMPLE) {
    if (!resSampleAt || now-resSampleAt >= RES_SAMPLE_MS) {
      resSampleAt = now;
      resSumMv += analogReadMilliVolts(PIN_RES);
      resSamples++;
    }
    if (now-resAt >= RES_CHANNEL_MS) {
      uint32_t avg = resSamples ? resSumMv/resSamples : 0;
      float ohms = resistanceFromMv(avg);
      resOhms[resChannel] = ohms;
      resFault[resChannel] = !(ohms >= RES_MIN_OHM && ohms <= RES_MAX_OHM);
      if (!resFault[resChannel]) resResultMask |= (1U<<resChannel);
      resChannel++;
      resAt = now; resState = RES_SETTLE;
    }
  }
}

// ---------------------------- Pump operating modes ----------------------------
static void pumpSet(uint8_t mode, uint8_t pct) {
  if (outputsLocked || pumpFault) return;
  pumpMode = (PumpMode)mode;
  pumpCurrentPct = (pct == 100) ? 100 : min(pct, cfg.pumpMaxDuty);
  if (mode == PUMP_OFF) { pumpCurrentPct=0; pumpDeadheadAt=0; pumpOff(); }
  else {
    digitalWrite(PIN_RAIL, RELAY_ON);
    pumpWrite(pumpCurrentPct);
    if (!pumpDeadheadAt) pumpDeadheadAt = millis();
  }
}
static void pumpTick() {
  if (pumpMode == PUMP_OFF) return;
  if (!displayOK || outputsLocked || !pumpPWMOK) { hardStop(); pumpFault=true; return; }
  if (pumpMode!=PUMP_LEAK && pumpDeadheadAt && millis()-pumpDeadheadAt > (uint32_t)cfg.deadheadSeconds*1000UL &&
      activeInjectorMask == 0) {
    hardStop(); pumpMode=PUMP_OFF; pumpFault=true;
  }
}

// ---------------------------- UI / operation state ----------------------------
enum Screen : uint8_t { SCR_MENU, SCR_PARAMS, SCR_RUN, SCR_PAUSE, SCR_RES, SCR_SETTINGS, SCR_DONE, SCR_UMAX, SCR_COIL, SCR_PUMPCAL, SCR_LEAK_RESULT, SCR_RESET_CONFIRM };
enum MenuItem : uint8_t { MENU_AUTO, MENU_MANUAL, MENU_ULTRA, MENU_RES, MENU_LEAK, MENU_FLOW, MENU_UMAX, MENU_SINGLE, MENU_COIL, MENU_SETTINGS, MENU_COUNT };
static const char *menuLabels[MENU_COUNT] = {
  "شستشوی خودکار","شستشوی دستی","شستشوی Ultra","تست مقاومت","تست نشتی",
  "تست دبی","شستشوی حرفه‌ای","تک انژکتور","تست کویل","تنظیمات"
};
enum Operation : uint8_t { OP_NONE, OP_AUTO, OP_MANUAL, OP_ULTRA, OP_LEAK, OP_FLOW, OP_SINGLE, OP_UMAX, OP_COIL };
static Screen screen = SCR_MENU;
static uint8_t menuIndex = 0, settingIndex = 0;
static Operation operation = OP_NONE;
static Operation pendingOperation = OP_NONE;
static uint32_t operationAt = 0, operationDuration = 0, lastDisplayAt = 0;
static uint32_t stageAt = 0, operationElapsed = 0;
static uint8_t stage = 0, operationMask = 0, eligibleMask = 0;
static uint8_t selectedInjector = 0;
static uint16_t activeRPM = 1500, activePulse = 3000;
static bool operationFailed = false, needsDrain = false;
static uint8_t umPhase = 0, umMask = 0, umDirty = 0, umSelected = 0;
static uint32_t umPhaseAt = 0;
static bool umWaitingResistance = false;
static uint8_t coilPhase = 0, coilMask = 0;
static uint32_t coilPhaseAt = 0;
static bool coilWaitingResistance = false, coilSettling = false;
static uint32_t pauseAt = 0;
static bool pumpCalMode = false;
static bool uiDirty = true;
static int8_t paramIndex = 0;
static bool parameterEditing = false;

static void startRailPreparation(uint8_t mask, uint8_t mode) {
  mask &= (uint8_t)((1U<<cfg.cylinders)-1U);
  eligibleMask = mask;
  operationMask = mask;
  stage = 1;
  stageAt = millis();
  pumpSet(PUMP_WORK, 100);
  allInjectorsOff();
  needsDrain = true;
  (void)mode;
}
static void beginOperation(uint8_t opValue) {
  Operation op=(Operation)opValue;
  if (outputsLocked || !displayOK || pumpFault) return;
  hardStop();
  operation = op;
  pumpOffset=0;
  operationFailed = false;
  operationAt = millis();
  operationElapsed = 0;
  needsDrain = false;
  stage = 0;
  operationDuration = 0;
  eligibleMask = resistanceKnown ? (uint8_t)(resResultMask & ((1U<<cfg.cylinders)-1U)) : 0;
  if (op == OP_LEAK) {
    if (!cfg.pumpCalibrationValid || cfg.pumpCalibrationDuty > cfg.pumpMaxDuty) { operationFailed=true; screen=SCR_DONE; uiDirty=true; return; }
    if(!resistanceKnown || !eligibleMask){
      pendingOperation = op;
      operation = OP_NONE;
      screen=SCR_RES;
      resistanceBegin((1U<<cfg.cylinders)-1U);
      uiDirty=true;
      return;
    }
    operationMask=eligibleMask;
    operationDuration=LEAK_PUMP_MS+LEAK_HOLD_MS;
    startRailPreparation(operationMask,PUMP_LEAK);
  } else if (op == OP_COIL) {
    coilPhase=0; coilMask=(uint8_t)((1U<<cfg.cylinders)-1U);
    coilWaitingResistance=true; coilSettling=false; resistanceBegin(coilMask);
    operationDuration=3UL*COIL_STAGE_MS+1000UL;
    screen=SCR_COIL; uiDirty=true; return;
  } else if (op == OP_UMAX) {
    if (!cfg.pumpCalibrationValid || cfg.pumpCalibrationDuty > cfg.pumpMaxDuty) { operationFailed=true; screen=SCR_DONE; uiDirty=true; return; }
    umMask=(uint8_t)((1U<<cfg.cylinders)-1U); umDirty=0; umPhase=0;
    umWaitingResistance=true; resistanceBegin(umMask);
    operationDuration=8UL*UM_STAGE_MS+3UL*15000UL+10000UL+1000UL;
    screen=SCR_UMAX; uiDirty=true; return;
  } else {
    if (!resistanceKnown || !eligibleMask) {
      pendingOperation = op;
      operation = OP_NONE;
      screen=SCR_RES;
      resistanceBegin((1U<<cfg.cylinders)-1U);
      uiDirty=true;
      return;
    }
    operationMask = (op==OP_SINGLE) ? ((uint8_t)(1U<<selectedInjector) & eligibleMask) : eligibleMask;
    if(!operationMask){operationFailed=true;screen=SCR_DONE;uiDirty=true;return;}
    startRailPreparation(operationMask,PUMP_WORK);
    if (op == OP_MANUAL) operationDuration=(uint32_t)cfg.manualSeconds*1000UL;
    else if (op == OP_SINGLE) operationDuration=(uint32_t)cfg.singleSeconds*1000UL;
    else if (op == OP_ULTRA) operationDuration=(uint32_t)cfg.ultraSeconds*1000UL;
    else if (op == OP_AUTO) operationDuration=CLEAN_PRELEAK_MS+(uint32_t)CLEAN_STEPS*CLEAN_STEP_MS;
    else if (op == OP_FLOW) operationDuration=5UL*15000UL;
    else if (op == OP_UMAX) operationDuration=6UL*UM_STAGE_MS;
    else if (op == OP_COIL) operationDuration=2UL*COIL_STAGE_MS;
  }
  screen = (op==OP_UMAX)?SCR_UMAX:((op==OP_COIL)?SCR_COIL:SCR_RUN);
  uiDirty=true;
}
static void stopOperation(bool success) {
  operationFailed=!success;
  pumpOffset=0;
  allInjectorsOff();
  pumpOff(); pumpMode=PUMP_OFF;
  beep(success?1900:650,success?180:250);
  if (needsDrain && !outputsLocked) {
    stage=90; stageAt=millis(); screen=SCR_RUN; uiDirty=true; return;
  }
  operation=OP_NONE;
  needsDrain=false;
  screen=SCR_DONE;
  uiDirty=true;
}
static void umaxTick() {
  uint32_t now=millis();
  if(stage==90){pumpOff();injectorsHoldOpen(umMask);stage=91;stageAt=now;uiDirty=true;return;}
  if(stage==91){if(now-stageAt>=RAIL_PURGE_MS){allInjectorsOff();operation=OP_NONE;needsDrain=false;screen=SCR_DONE;uiDirty=true;}return;}
  if(outputsLocked || pumpFault){stopOperation(false);return;}
  if (umPhase==0) {
    if (resState==RES_ERROR) { stopOperation(false); return; }
    if (resState!=RES_DONE) return;
    umMask &= resResultMask;
    if (!umMask) { stopOperation(false); return; }
    umPhase=1; umPhaseAt=now; pumpOff(); return;
  }
  if (umWaitingResistance) {
    if (resState==RES_ERROR) { stopOperation(false); return; }
    if (resState!=RES_DONE) return;
    if (umPhase==6) { umMask &= resResultMask; if(!umMask){stopOperation(false);return;} umPhase=7; }
    else if (umPhase==13) { bool dirtyCheck=(umDirty!=0); if(dirtyCheck){umDirty &= resResultMask; if(!umDirty){stopOperation(false);return;}} else {umMask &= resResultMask; if(!umMask){stopOperation(false);return;}} umPhase=14; }
    umWaitingResistance=false; umPhaseAt=now; pumpOff(); return;
  }
  uint32_t el=now-umPhaseAt;
  if (umPhase==1) { if(el>=1000){umPhase=2;umPhaseAt=now;stage=1;stageAt=now;pumpSet(PUMP_WORK,100);needsDrain=true;} return; }
  if (umPhase==2 && (stage==1 || stage==2)) {
    if(stage==1 && now-stageAt>=RAIL_PRIME_MS){injectorsHoldOpen(umMask);stage=2;stageAt=now;return;}
    if(stage==2 && now-stageAt>=RAIL_PURGE_MS){allInjectorsOff();pumpSet(PUMP_LEAK,cfg.pumpCalibrationDuty);stage=0;umPhaseAt=now;return;}
    return;
  }
  uint32_t duration=0,rpm=0,pulse=0; bool inject=true; uint8_t mask=umMask;
  switch(umPhase) {
    case 2: duration=10000; inject=false; if(el<duration)pumpSet(PUMP_LEAK,cfg.pumpCalibrationDuty); else pumpOff(); break;
    case 3: duration=15000; {uint8_t k=min((uint32_t)4,(uint32_t)(el/3000UL));rpm=flowTable[k].rpm;pulse=flowTable[k].pulse;} break;
    case 4: duration=UM_STAGE_MS; {uint8_t k=min((uint32_t)5,(uint32_t)(el/(UM_STAGE_MS/6)));rpm=cleanTable[k*2].rpm;pulse=cleanTable[k*2].pulse;} break;
    case 5: duration=UM_STAGE_MS; {uint32_t t=el%7500UL;if(t<1000){rpm=1000;pulse=2000;}else if(t<5000){uint32_t q=t-1000;rpm=1000+4000UL*q/4000UL;pulse=2000+13000UL*q/4000UL;}else if(t<6000){rpm=5000;pulse=500;}else{uint32_t q=t-6000;rpm=5000-4000UL*q/1500UL;pulse=500;}} break;
    case 6:
      pumpOff(); resistanceBegin(umMask); umWaitingResistance=true; return;
    case 7: duration=UM_STAGE_MS; {uint32_t quarter=UM_STAGE_MS/4;uint8_t k=min((uint32_t)3,(uint32_t)(el/quarter));uint32_t t=el-k*quarter;rpm=1000U*(k+1);pulse=1000U+14000UL*t/quarter;} break;
    case 8: pumpOff(); inject=false; if(hit(3)){umPhase=9;umPhaseAt=now;} return;
    case 9: duration=15000; {uint8_t k=min((uint32_t)4,el/3000UL);rpm=flowTable[k].rpm;pulse=flowTable[k].pulse;} break;
    case 10:
      pumpOff(); inject=false;
      if(hit(0)) umSelected=(umSelected+1)%cfg.cylinders;
      if(hit(1)) umSelected=(umSelected+cfg.cylinders-1)%cfg.cylinders;
      if(hit(3)){if(umMask&(1U<<umSelected)) umDirty ^= (1U<<umSelected); if(umDirty) {umPhase=11;} else {umPhase=13;} umPhaseAt=now;}
      return;
    case 11: duration=UM_STAGE_MS; mask=umDirty; {uint32_t t=el%7500UL;if(t<1000){rpm=1000;pulse=2000;}else if(t<5000){uint32_t q=t-1000;rpm=1000+4000UL*q/4000UL;pulse=2000+13000UL*q/4000UL;}else if(t<6000){rpm=5000;pulse=500;}else{uint32_t q=t-6000;rpm=5000-4000UL*q/1500UL;pulse=500;}} break;
    case 12: duration=UM_STAGE_MS; mask=umDirty; {uint32_t quarter=UM_STAGE_MS/4;uint8_t k=min((uint32_t)3,el/quarter);uint32_t t=el-k*quarter;rpm=1000U*(k+1);pulse=1000U+14000UL*t/quarter;} break;
    case 13:
      pumpOff(); resistanceBegin(umDirty?umDirty:umMask); umWaitingResistance=true; return;
    case 14: pumpOff(); inject=false; if(hit(3)){umPhase=15;umPhaseAt=now;} return;
    case 15: duration=15000; mask=umDirty?umDirty:umMask; {uint8_t k=min((uint32_t)4,el/3000UL);rpm=flowTable[k].rpm;pulse=flowTable[k].pulse;} break;
    default: stopOperation(true); return;
  }
  if(duration && el>=duration) {
    allInjectorsOff(); pumpOff(); umPhase++; umPhaseAt=now;
    if(umPhase==6 || umPhase==13){resistanceBegin(umPhase==6?umMask:(umDirty?umDirty:umMask));umWaitingResistance=true;}
    return;
  }
  if(inject && mask){activeRPM=rpm;activePulse=pulse;pulseStart(mask,rpm,pulse);pumpSet(PUMP_WORK,effectivePumpDuty());}
  else allInjectorsOff();
}
static void coilTick() {
  if(outputsLocked || pumpFault){stopOperation(false);return;}
  uint32_t now=millis();
  if(coilPhase==0 && coilWaitingResistance){
    if(resState==RES_ERROR){stopOperation(false);return;}
    if(resState!=RES_DONE)return;
    coilMask &= resResultMask;
    if(!coilMask){stopOperation(false);return;}
    coilWaitingResistance=false;coilPhase=1;coilPhaseAt=now;
    activeRPM=3000;activePulse=16000;pulseStart(coilMask,3000,16000);return;
  }
  if(coilWaitingResistance){
    if(resState==RES_ERROR){stopOperation(false);return;}
    if(resState!=RES_DONE)return;
    coilMask &= resResultMask;
    if(!coilMask){stopOperation(false);return;}
    coilWaitingResistance=false;coilSettling=false;
    if(coilPhase>=4){operation=OP_NONE;screen=SCR_RES;operationFailed=false;resistanceKnown=true;resState=RES_DONE;uiDirty=true;return;}
    coilPhaseAt=now;
    if(coilPhase==2){activeRPM=4000;activePulse=18000;pulseStart(coilMask,4000,18000);}
    else if(coilPhase==3){activeRPM=5000;activePulse=19200;pulseStart(coilMask,5000,19200);}
    return;
  }
  if(coilSettling){
    if(now-coilPhaseAt<250)return;
    resistanceBegin(coilMask);coilWaitingResistance=true;return;
  }
  operationElapsed=(uint32_t)(coilPhase?((coilPhase-1U)*COIL_STAGE_MS):0U)+min((uint32_t)COIL_STAGE_MS,(uint32_t)(now-coilPhaseAt));
  if(coilPhase==1 || coilPhase==2 || coilPhase==3){
    if(now-coilPhaseAt>=COIL_STAGE_MS){allInjectorsOff();coilPhase++;coilPhaseAt=now;coilSettling=true;}
  }
}
static void operationTick() {
  if(screen==SCR_LEAK_RESULT)return;
  if(operation==OP_COIL){coilTick();return;}
  if(operation==OP_UMAX){umaxTick();return;}
  if (operation==OP_NONE || screen!=SCR_RUN) return;
  if (outputsLocked || pumpFault) { stopOperation(false); return; }
  uint32_t now=millis();
  if (stage==1) {
    if (now-stageAt < RAIL_PRIME_MS) { pumpSet(PUMP_WORK,100); return; }
    stage=2; stageAt=now;
    injectorsHoldOpen(operationMask);
    return;
  }
  if (stage==2) {
    if (now-stageAt < RAIL_PURGE_MS) return;
    allInjectorsOff();
    stage=3; stageAt=now; operationAt=now;
    if(operation==OP_ULTRA) pumpSet(PUMP_OFF,0);
    else if(operation==OP_LEAK) pumpSet(PUMP_LEAK,cfg.pumpCalibrationDuty);
    else pumpSet(PUMP_WORK,effectivePumpDuty());
    return;
  }
  if (stage==90) {
    pumpOff(); pumpMode=PUMP_OFF;
    injectorsHoldOpen(operationMask);
    stage=91; stageAt=now; return;
  }
  if (stage==91) {
    if (now-stageAt>=RAIL_PURGE_MS) { allInjectorsOff(); operation=OP_NONE; needsDrain=false; screen=SCR_DONE; uiDirty=true; }
    return;
  }
  operationElapsed=now-operationAt;
  if (operationElapsed>=operationDuration || operationElapsed>=MAX_TEST_MS) { stopOperation(true); return; }

  uint32_t rpm=cfg.manualRPM, pulse=cfg.manualPulseUs;
  bool inject=true;
  switch(operation) {
    case OP_AUTO:
      if (operationElapsed<CLEAN_PRELEAK_MS) { inject=false; }
      else { uint8_t k=min((uint32_t)(CLEAN_STEPS-1),(operationElapsed-CLEAN_PRELEAK_MS)/CLEAN_STEP_MS); rpm=cleanTable[k].rpm; pulse=cleanTable[k].pulse; }
      break;
    case OP_MANUAL: rpm=cfg.manualRPM; pulse=cfg.manualPulseUs; break;
    case OP_SINGLE: rpm=cfg.singleRPM; pulse=cfg.singlePulseUs; operationMask=(1U<<selectedInjector)&eligibleMask; break;
    case OP_ULTRA: rpm=200; pulse=20000; break;
    case OP_FLOW: {
      uint8_t k=min((uint32_t)4,(uint32_t)(operationElapsed/15000UL));
      rpm=flowTable[k].rpm; pulse=flowTable[k].pulse;
    } break;
    case OP_LEAK:
      inject=false;
      if (operationElapsed<LEAK_PUMP_MS) pumpSet(PUMP_LEAK,cfg.pumpCalibrationDuty);
      else pumpOff();
      break;
    case OP_UMAX: {
      uint8_t phase=min((uint32_t)5,operationElapsed/UM_STAGE_MS);
      if (phase==0) {rpm=2000;pulse=3000;}
      else if (phase==1) {rpm=3000;pulse=5000;}
      else if (phase==2) {rpm=4000;pulse=7000;}
      else if (phase==3) {rpm=1000;pulse=2000;}
      else if (phase==4) {rpm=3000;pulse=8000;}
      else {rpm=1500;pulse=3000;}
    } break;
    case OP_COIL: {
      uint8_t phase=(operationElapsed<COIL_STAGE_MS)?0:1;
      rpm=1000; pulse=phase?8000:5000;
    } break;
    default: inject=false; break;
  }
  if (operation==OP_LEAK && operationElapsed>=LEAK_PUMP_MS) pumpOff();
  if (inject && operationMask) {
    activeRPM=(uint16_t)rpm; activePulse=(uint16_t)pulse;
    pulseStart(operationMask,rpm,pulse);
    if (operation!=OP_LEAK) pumpSet(PUMP_WORK,effectivePumpDuty());
  } else allInjectorsOff();
}

// ---------------------------- Display ----------------------------
static void drawTextCentered(const char *s, int16_t y, uint8_t size=1) {
  display.setTextSize(size); display.setTextColor(SSD1306_WHITE);
  int16_t x1,y1; uint16_t w,h; display.getTextBounds(s,0,y,&x1,&y1,&w,&h);
  display.setCursor((128-(int)w)/2,y); display.print(s);
}
static void drawHeader(const char *title) {
  display.clearDisplay();
  display.setTextSize(1); display.setTextColor(SSD1306_WHITE);
  display.setCursor(0,0); display.print(title);
  display.drawFastHLine(0,10,128,SSD1306_WHITE);
}
static void drawMenu() {
  drawHeader("INJECTOR PRO 5.5");
  for (uint8_t row=0;row<4;row++) {
    uint8_t idx=(menuIndex/4)*4+row;
    if (idx>=MENU_COUNT) break;
    int y=14+row*12;
    if (idx==menuIndex) display.fillRect(0,y-1,128,11,SSD1306_WHITE);
    display.setTextColor(idx==menuIndex?SSD1306_BLACK:SSD1306_WHITE);
    display.setCursor(3,y+1); display.print(idx+1); display.print(".");
    display.drawBitmap(30,y, MENU_FA_BITMAPS[idx], 88, 10, idx==menuIndex?SSD1306_BLACK:SSD1306_WHITE);
  }
  display.setTextColor(SSD1306_WHITE);
  display.display();
}
static void drawResistance() {
  drawHeader("TEST RESISTANCE");
  for(uint8_t i=0;i<cfg.cylinders;i++){
    display.setCursor(0,14+i*11); display.print("INJ "); display.print(i+1); display.print(": ");
    if(resState==RES_DONE || resistanceKnown) {
      if(resFault[i]) display.print("FAULT");
      else { display.print(resOhms[i],1); display.print(" ohm"); }
    } else if(i<resChannel) display.print("DONE");
    else if(i==resChannel) display.print("MEASURING");
    else display.print("WAIT");
  }
  display.display();
}
static void drawRun() {
  if(screen==SCR_UMAX && umPhase==10){
    drawHeader("SELECT DIRTY INJ");
    display.setCursor(0,20);display.print("INJECTOR ");display.print(umSelected+1);
    display.setCursor(0,34);display.print("DIRTY MASK ");
    for(uint8_t i=0;i<cfg.cylinders;i++){display.print((umDirty&(1U<<i))?"X":"-");}
    display.setCursor(0,50);display.print("NEXT/PREV  OK=TOGGLE");
    display.display();return;
  }
  if(screen==SCR_UMAX && (umPhase==8 || umPhase==14)){
    drawHeader("VALVE CHANGE");
    drawTextCentered(umPhase==8?"CHANGE VALVE":"FINAL VALVE",23,2);
    drawTextCentered("PRESS OK TO CONTINUE",51,1);
    display.display();return;
  }
  drawHeader(operation==OP_LEAK?"LEAK TEST":operation==OP_AUTO?"AUTO WASH":
    operation==OP_FLOW?"FLOW TEST":operation==OP_UMAX?"PRO WASH":
    operation==OP_ULTRA?"ULTRA WASH":operation==OP_MANUAL?"MANUAL WASH":
    operation==OP_SINGLE?"SINGLE INJECTOR":"COIL TEST");
  uint32_t rem=(operationDuration>operationElapsed)?(operationDuration-operationElapsed)/1000:0;
  display.setCursor(0,15); display.print(screen==SCR_UMAX?"PHASE ":"TIME "); if(screen==SCR_UMAX) display.print(umPhase); else {display.print(rem);display.print(" s");}
  display.setCursor(0,28); display.print("RPM "); display.print(activeRPM);
  display.setCursor(0,40); display.print("PULSE "); display.print(activePulse); display.print(" us");
  display.setCursor(0,50); display.print("PUMP "); display.print(pumpCurrentPct); display.print("%");
  display.drawRect(0,56,128,7,SSD1306_WHITE);
  if(operationDuration) display.fillRect(1,57,(uint8_t)(126UL*min(operationElapsed,operationDuration)/operationDuration),5,SSD1306_WHITE);
  display.display();
}
static void drawSettings() {
  uint8_t page=(settingIndex/4);
  drawHeader("SETTINGS");
  display.setCursor(112,1);display.print(page+1);
  const char *labels[]={"CYLINDERS","PUMP DUTY","PUMP LIMIT","LEAK DUTY","DEADHEAD SEC","5 BAR CAL","SAVE","FACTORY RESET"};
  int vals[]={cfg.cylinders,cfg.pumpDuty,cfg.pumpMaxDuty,cfg.leakDuty,cfg.deadheadSeconds,0,0,0};
  for(uint8_t row=0;row<4;row++){
    uint8_t i=page*4+row; int y=14+row*12;
    if(i>=8)break;
    if(i==settingIndex) display.fillRect(0,y-1,128,11,SSD1306_WHITE);
    display.setTextColor(i==settingIndex?SSD1306_BLACK:SSD1306_WHITE);
    display.setCursor(2,y); display.print(labels[i]);
    if(i<5){display.setCursor(100,y);display.print(vals[i]);}
  }
  display.setTextColor(SSD1306_WHITE);
  display.display();
}
static void drawLeakResult() {
  drawHeader("LEAK TEST RESULT");
  drawTextCentered("CHECK PRESSURE GAUGE",20,1);
  drawTextCentered("OK = PASS",36,1);
  drawTextCentered("BACK = FAIL",49,1);
  display.display();
}
static void drawDone() {
  drawHeader("OPERATION FINISHED");
  drawTextCentered(operationFailed?"FAILED":"COMPLETED",24,2);
  drawTextCentered("OK = MENU",50,1);
  display.display();
}
static void displayTick() {
  uint32_t now=millis();
  if(!uiDirty && now-lastDisplayAt<DISPLAY_MIN_MS) return;
  if(!uiDirty && screen!=SCR_RUN && screen!=SCR_RES && screen!=SCR_UMAX) return;
  lastDisplayAt=now; uiDirty=false;
  if(!displayOK) return;
  switch(screen){
    case SCR_MENU: drawMenu(); break;
    case SCR_RES: drawResistance(); break;
    case SCR_SETTINGS: drawSettings(); break;
    case SCR_RESET_CONFIRM:
      drawHeader("FACTORY RESET");
      drawTextCentered("RESET SETTINGS?",22,2);
      drawTextCentered("OK = CONFIRM",42,1);
      drawTextCentered("BACK = CANCEL",54,1);
      display.display(); break;
    case SCR_PUMPCAL:
      drawHeader("5 BAR PUMP CAL");
      display.setCursor(0,18); display.print("DUTY "); display.print(cfg.leakDuty); display.print("%");
      display.setCursor(0,32); display.print("ADJUST TO 5 BAR");
      display.setCursor(0,49); display.print("OK SAVE / BACK");
      display.display(); break;
    case SCR_DONE: drawDone(); break;
    case SCR_LEAK_RESULT: drawLeakResult(); break;
    case SCR_RUN: case SCR_PAUSE: case SCR_UMAX: case SCR_COIL: drawRun(); break;
    case SCR_PARAMS:
      drawHeader("PARAMETERS");
      if(operation==OP_SINGLE){
        display.setCursor(0,15);display.print("INJECTOR: ");display.print(selectedInjector+1);
        display.setCursor(0,27);display.print("RPM: ");display.print(cfg.singleRPM);
        display.setCursor(0,39);display.print("PULSE: ");display.print(cfg.singlePulseUs);
        display.setCursor(0,51);display.print("TIME: ");display.print(cfg.singleSeconds);display.print("s");
      }else if(operation==OP_ULTRA){
        display.setCursor(0,22);display.print("ULTRA TIME: ");display.print(cfg.ultraSeconds);display.print("s");
        display.setCursor(0,50);display.print("OK START / +/- EDIT");
      }else{
        display.setCursor(0,15);display.print("RPM: ");display.print(cfg.manualRPM);
        display.setCursor(0,27);display.print("PULSE: ");display.print(cfg.manualPulseUs);
        display.setCursor(0,39);display.print("TIME: ");display.print(cfg.manualSeconds);display.print("s");
        display.setCursor(0,52);display.print("OK START / +/- EDIT");
      }
      display.display(); break;
  }
}

// ---------------------------- User interaction ----------------------------
static void menuSelect() {
  switch(menuIndex){
    case MENU_AUTO: beginOperation(OP_AUTO); break;
    case MENU_MANUAL: screen=SCR_PARAMS; operation=OP_MANUAL; paramIndex=0; uiDirty=true; break;
    case MENU_ULTRA: screen=SCR_PARAMS; operation=OP_ULTRA; paramIndex=0; uiDirty=true; break;
    case MENU_RES: screen=SCR_RES; resistanceBegin((1U<<cfg.cylinders)-1U); uiDirty=true; break;
    case MENU_LEAK: beginOperation(OP_LEAK); break;
    case MENU_FLOW: beginOperation(OP_FLOW); break;
    case MENU_UMAX: beginOperation(OP_UMAX); break;
    case MENU_SINGLE:
      selectedInjector=0; paramIndex=0; screen=SCR_PARAMS; operation=OP_SINGLE; uiDirty=true; break;
    case MENU_COIL: beginOperation(OP_COIL); break;
    case MENU_SETTINGS: screen=SCR_SETTINGS; settingIndex=0; uiDirty=true; break;
  }
}
static void settingsAdjust(int d) {
  switch(settingIndex){
    case 0: cfg.cylinders=constrain((int)cfg.cylinders+d,1,4); cfg.singleMask=(1U<<cfg.cylinders)-1U; resistanceKnown=false;resState=RES_IDLE;resResultMask=0;break;
    case 1: cfg.pumpDuty=constrain((int)cfg.pumpDuty+d,0,(int)cfg.pumpMaxDuty); break;
    case 2: cfg.pumpMaxDuty=constrain((int)cfg.pumpMaxDuty+d,10,90); cfg.pumpDuty=min(cfg.pumpDuty,cfg.pumpMaxDuty); break;
    case 3: cfg.leakDuty=constrain((int)cfg.leakDuty+d,0,(int)cfg.pumpMaxDuty); break;
    case 4: cfg.deadheadSeconds=constrain((int)cfg.deadheadSeconds+d,5,60); break;
    default: break;
  }
}
static void inputTick() {
  if(screen==SCR_LEAK_RESULT){
    if(hit(3)){stopOperation(true);return;}
    if(hit(1)||hit(2)){stopOperation(false);return;}
  }
  if(hit(2)) {
    if(screen==SCR_RUN || screen==SCR_PAUSE || screen==SCR_UMAX || screen==SCR_COIL) {
      stopOperation(false);
    } else if(screen==SCR_RES) {pendingOperation=OP_NONE;operation=OP_NONE;resState=RES_IDLE;screen=SCR_MENU;}
    else if(screen==SCR_PUMPCAL){pumpOff();pumpMode=PUMP_OFF;pumpCalMode=false;screen=SCR_SETTINGS;}
    else if(screen==SCR_RESET_CONFIRM){screen=SCR_SETTINGS;}
    else if(screen==SCR_SETTINGS){saveConfig();screen=SCR_MENU;}
    else if(screen==SCR_PARAMS || screen==SCR_DONE) screen=SCR_MENU;
    uiDirty=true; return;
  }
  if(screen==SCR_MENU){
    if(hit(0)){menuIndex=(menuIndex+1)%MENU_COUNT;beep(1100,18);uiDirty=true;}
    if(hit(1)){menuIndex=(menuIndex+MENU_COUNT-1)%MENU_COUNT;beep(1100,18);uiDirty=true;}
    if(hit(3)){beep(1700,35);menuSelect();}
  } else if(screen==SCR_SETTINGS){
    if(hit(0)){settingIndex=(settingIndex+1)%8;uiDirty=true;}
    if(hit(1)){settingIndex=(settingIndex+7)%8;uiDirty=true;}
    if((hit(4)||hit(5)) && settingIndex<5){settingsAdjust(hit(4)?1:-1);uiDirty=true;}
    if(hit(3)){
      if(settingIndex==5){pumpCalMode=true;pumpSet(PUMP_MANUAL,cfg.leakDuty);screen=SCR_PUMPCAL;}
      else if(settingIndex==6){saveConfig();screen=SCR_MENU;}
      else if(settingIndex==7){screen=SCR_RESET_CONFIRM;}
      else settingsAdjust(1);
      uiDirty=true;
    }
  } else if(screen==SCR_RESET_CONFIRM){
    if(hit(3)){cfg=Config();pumpOffset=0;resistanceKnown=false;resState=RES_IDLE;resResultMask=0;saveConfig();screen=SCR_SETTINGS;beep(800,180);uiDirty=true;}
  } else if(screen==SCR_PUMPCAL){
    if(hit(4)||hit(5)){int d=hit(4)?1:-1;cfg.leakDuty=constrain((int)cfg.leakDuty+d,0,(int)cfg.pumpMaxDuty);pumpSet(PUMP_MANUAL,cfg.leakDuty);uiDirty=true;}
    if(hit(3)){cfg.pumpCalibrationDuty=cfg.leakDuty;cfg.pumpCalibrationValid=true;pumpOff();pumpMode=PUMP_OFF;pumpCalMode=false;saveConfig();screen=SCR_SETTINGS;uiDirty=true;}
  } else if(screen==SCR_PARAMS){
    if(hit(4)||hit(5)){
      int d=hit(4)?1:-1;
      if(operation==OP_ULTRA){cfg.ultraSeconds=constrain((int)cfg.ultraSeconds+d,1,600);}
      else if(operation==OP_SINGLE){
        if(paramIndex==0) selectedInjector=constrain((int)selectedInjector+d,0,(int)cfg.cylinders-1);
        else if(paramIndex==1) cfg.singleRPM=constrain((int)cfg.singleRPM+d*100,100,6000);
        else if(paramIndex==2) cfg.singlePulseUs=constrain((int)cfg.singlePulseUs+d*100,200,20000);
        else cfg.singleSeconds=constrain((int)cfg.singleSeconds+d,1,600);
      }else{
        if(paramIndex==0) cfg.manualRPM=constrain((int)cfg.manualRPM+d*100,100,6000);
        else if(paramIndex==1) cfg.manualPulseUs=constrain((int)cfg.manualPulseUs+d*100,200,20000);
        else cfg.manualSeconds=constrain((int)cfg.manualSeconds+d,1,600);
      }
      uiDirty=true;
    }
    if(operation!=OP_ULTRA && (hit(0)||hit(1))){
      uint8_t count=(operation==OP_SINGLE)?4:3;
      paramIndex=(paramIndex+(hit(0)?1:count-1))%count;uiDirty=true;
    }
    if(hit(3)){
      if(operation==OP_MANUAL) beginOperation(OP_MANUAL);
      else if(operation==OP_ULTRA) beginOperation(OP_ULTRA);
      else if(operation==OP_SINGLE) {
        if(!resistanceKnown){screen=SCR_RES;resistanceBegin((1U<<cfg.cylinders)-1U);}
        else {operationMask=(1U<<selectedInjector);beginOperation(OP_SINGLE);}
      }
      uiDirty=true;
    }
  } else if(screen==SCR_DONE && hit(3)){screen=SCR_MENU;uiDirty=true;}
  if(screen==SCR_RUN && hit(3)){screen=SCR_PAUSE;pauseAt=millis();allInjectorsOff();pumpOff();pumpMode=PUMP_OFF;pumpDeadheadAt=0;uiDirty=true;}
  else if(screen==SCR_PAUSE && hit(3)){screen=SCR_RUN;operationAt+=millis()-pauseAt;stageAt+=millis()-pauseAt;uiDirty=true;}
}

// ---------------------------- Setup and main loop ----------------------------
void setup() {
  // All actuator pins are forced low before peripheral initialization.
  for(uint8_t i=0;i<4;i++){pinMode(PIN_INJ[i],OUTPUT);digitalWrite(PIN_INJ[i],LOW);}
  pinMode(PIN_PUMP,OUTPUT);digitalWrite(PIN_PUMP,LOW);
  pinMode(PIN_RAIL,OUTPUT);digitalWrite(PIN_RAIL,RELAY_OFF);
  pinMode(PIN_BUZZER,OUTPUT);digitalWrite(PIN_BUZZER,LOW);
  for(auto &b:buttons) pinMode(b.pin,INPUT_PULLUP);
  pinMode(PIN_RES,INPUT);
  analogReadResolution(12);
  analogSetPinAttenuation(PIN_RES,ADC_11db);

  Wire.begin(PIN_SDA,PIN_SCL);
  Wire.setClock(400000);
  Wire.setTimeOut(20);
  displayOK=display.begin(SSD1306_SWITCHCAPVCC,0x3C);
  if(displayOK){display.clearDisplay();display.display();}

  loadConfig();
  pumpPWMOK=ledcAttach(PIN_PUMP,PUMP_PWM_HZ,PUMP_PWM_BITS);
  if(pumpPWMOK) ledcWrite(PIN_PUMP,0);
  buzzerOK=ledcAttach(PIN_BUZZER,2000,8);
  if(buzzerOK) ledcWriteTone(PIN_BUZZER,0);
  pulseTimer=timerBegin(1000000);
  if(pulseTimer){
    timerAttachInterrupt(pulseTimer,&pulseTimerISR);
    timerAlarm(pulseTimer,50,true,0);
  }
  outputsLocked=!(displayOK && pumpPWMOK && pulseTimer);
  if(!displayOK || !pumpPWMOK || !pulseTimer) hardStop();
  screen=SCR_MENU; uiDirty=true;
}

void loop() {
  buttonsTick();
  beepTick();
  if(!displayOK || !pumpPWMOK || !pulseTimer) {
    hardStop();
    if(displayOK){drawHeader("HARDWARE FAULT");drawTextCentered("OUTPUTS LOCKED",28,1);display.display();}
    delay(10);
    return;
  }
  resistanceTick();
  if (pendingOperation != OP_NONE && resState == RES_DONE) {
    Operation resume = pendingOperation;
    pendingOperation = OP_NONE;
    if (resistanceKnown && resResultMask != 0) {
      beginOperation((uint8_t)resume);
    } else {
      operation = OP_NONE;
      operationFailed = true;
      screen = SCR_DONE;
      uiDirty = true;
    }
  }
  pumpTick();
  operationTick();
  inputTick();
  displayTick();
  bool pumpAdjustAllowed=(screen==SCR_RUN && (operation==OP_AUTO || operation==OP_MANUAL || operation==OP_FLOW || operation==OP_SINGLE)) ||
      (screen==SCR_UMAX && operation==OP_UMAX && umPhase>=3 && umPhase<=15 && umPhase!=8 && umPhase!=10 && umPhase!=14);
  if(hit(4) && pumpAdjustAllowed){pumpOffset=constrain((int)pumpOffset+3,-30,30);pumpSet(PUMP_MANUAL,effectivePumpDuty());}
  if(hit(5) && pumpAdjustAllowed){pumpOffset=constrain((int)pumpOffset-3,-30,30);pumpSet(PUMP_MANUAL,effectivePumpDuty());}
  if(resState==RES_DONE && screen==SCR_RES) {uiDirty=true;}
  delay(1);
}
