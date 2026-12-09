#pragma once
// ============================================================================


// ============================================================================
#include <Arduino.h>
#include <atomic>
#include <driver/gpio.h>
#include "soc/gpio_struct.h"
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Preferences.h>
#include "esp_timer.h"
#include "esp_system.h"
#include "esp_heap_caps.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
// Loop heartbeat: shared with the RMT timer task for stale-loop fail-safe.
volatile uint32_t g_loopBeatMs = 0;
volatile bool g_loopWatchdogTrip = false;
#define ENABLE_BLE 1
// Rev4: voltage divider at GPIO36 is fitted; NTC is not fitted.
// No pressure transducer is used; leak calibration remains gauge-based.
#ifndef ENABLE_VOLTAGE_SENSOR
#define ENABLE_VOLTAGE_SENSOR 1
#endif
#ifndef ENABLE_LIQUID_TEMP_SENSOR
#define ENABLE_LIQUID_TEMP_SENSOR 0
#endif
#ifndef CAL_DEBUG
#define CAL_DEBUG 0
#endif
#define CAL_STRICT 1
#ifndef INJ_MEM_DEBUG
#define INJ_MEM_DEBUG 0
#endif
#define SIM_ANALOG 0   
#if ENABLE_BLE
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>
#endif
#include "fa_bitmaps.h"
#include "fa_extra.h"
#include "fa_umax.h"
struct Btn   { uint8_t pin; bool state; uint32_t t; };
struct Step  { uint16_t rpm; uint16_t pulse; };

const uint8_t PIN_NTC = 35;

const uint8_t  CAL_MAXPTS   = 100;      
const uint8_t  CAL_MAXSTEPS = 100;      
const uint8_t  CAL_PAGE     = 8;        
const uint16_t TBL_N        = 512;      
const uint32_t CAL_SETTLE_MS   = 30000; 
const uint32_t CAL_MAX_STEP_MS = 300000;
const float    CAL_V_WIN = 0.3f, CAL_T_WIN = 3.0f;   
const float    CAL_V_WARN = 0.3f;                    
const float    CAL_TSLOPE_MAX = 0.2f;                
const float    PCT_FINE = 0.5f, PCT_COARSE = 5.0f;   
const uint32_t PHONE_HB_TIMEOUT_MS = 6000;           
const uint32_t BLE_LOSS_GRACE_MS = 10000;             
const uint32_t AUTH_IDLE_MS = 300000;                
const uint32_t AUTH_IDLE_OP_MS = 900000;             
const uint32_t UNAUTH_CONN_MS = 30000;               
const uint32_t QC_MAX_MS = 60000;                    
const uint8_t  PIN_MIN_TECH = 6, PIN_MIN_OP = 4;     
const uint8_t  PROTO_VER = 2;                        
const uint32_t LEAK_PUMP_ON_MS = 30000;              
const uint32_t LEAK_PUMP_OFF_MS = 60000;             
const uint32_t LEAK_TOTAL_MS = LEAK_PUMP_ON_MS + LEAK_PUMP_OFF_MS;
const uint32_t LEAK_HOLD_MS = LEAK_PUMP_OFF_MS;       
const uint16_t LEAK_TARGET_X100 = 500;               
const uint32_t TEST_PREP_PUMP_MS = 1000;             
const uint32_t TEST_PREP_OPEN_MS = 2000;             

const uint32_t PUMP_PWM_HZ   = 20000;
const uint8_t  PUMP_PWM_BITS = 10;
const uint8_t  PUMP_CH       = 0;
const uint8_t  BUZ_CH        = 8; // Separate LEDC speed group from pump channel 0.
const float    PUMP_RAMP_UP  = 100.0f;    
const float    PUMP_RAMP_DN  = 300.0f;
const uint32_t PUMP_PRIME_MS = 800;
const float    PUMP_DEF_WORK = 50.0f;     
const float    PUMP_DEF_LEAK = 85.0f;
const int8_t   PUMP_OFS_MAX  = 30;
const int8_t   PUMP_OFS_STEP = 3;         
const uint32_t PUMP_FALLBACK_WARN_MS = 3000; 
const float PUMP_FALLBACK_STEP = 3.0f;       
const float VSENS_K = (100.0f + 10.0f) / 10.0f; // 100k/10k divider
const float V_ASSUMED = 12.0f, V_MIN_VALID = 5.0f, V_MAX_VALID = 20.0f;
enum PumpMode : uint8_t { PM_OFF = 0, PM_WORK = 1, PM_LEAK = 2, PM_MANUAL = 3, PM_LEAK5 = 4, PM_LEAKCAL = 5 };
enum AlarmBit : uint8_t { AL_OVER = 1, AL_SENSOR = 2, AL_DEAD = 4, AL_OOR = 8, AL_NOCAL = 16, AL_PHONE = 32, AL_LOWV = 64 };

struct CalPt      { float q; float pct; uint8_t v10; uint8_t step; uint8_t w; uint8_t n; };   
struct CalStepDef { uint16_t rpm; uint16_t pulse; uint8_t mask; uint8_t pad; };
struct GridData   { float vAx[3]; float tAx[3]; float f[3][3]; uint16_t filled; uint16_t pad; };
struct CalSet {
  float    qs;          
  uint16_t dead[5];     
  float    vref;        
  float    tref;        
  float    vk;          
  float    tmax;        
  float    pctMax;      
  float    pctMinStart; 
  uint16_t deadheadSec; 
  uint16_t pTarget;     
  uint16_t qcTol;       
  uint16_t leakLimit;   
  uint8_t  smooth;      
  uint8_t  qcStep;      
  uint8_t  pad[2];
};
const uint8_t PIN_SDA = 21, PIN_SCL = 22;
const uint8_t PIN_NEXT = 18, PIN_PREV = 19; 
const uint8_t PIN_BACK = 33, PIN_OK = 4; 
const uint8_t INJ_PINS[4] = {25, 26, 27, 14};
const uint8_t PIN_PUMP = 32, PIN_BUZ = 13, PIN_RAIL = 23, PIN_RES = 34;

const uint8_t PIN_P_UP = 16, PIN_P_DN = 17;   
const uint8_t PIN_VSENS = 36;   
const uint8_t RELAY_ON = HIGH, RELAY_OFF = LOW;
const uint32_t RES_DWELL_MS = 100; 
const uint32_t RES_SAMPLE_INTERVAL_MS = 5;
const uint32_t RES_CHANNEL_TIMEOUT_MS = 1000;
const uint32_t RES_SESSION_TIMEOUT_MS = 1000;
const uint32_t LEAK_PHASE_MS   = 10000;
const uint32_t CLEAN_STEP_MS   = 20000;
const uint8_t  CLEAN_STEPS     = 12;
const uint32_t CLEAN_TOTAL_MS  = LEAK_PHASE_MS + CLEAN_STEP_MS * CLEAN_STEPS;
const uint32_t CLEAN_MAX_PULSE_US = 6000;
const Step CLEAN_TABLE[CLEAN_STEPS] = {
 {800, 2500}, {1500, 3000}, {2500, 3800}, {3500, 4600},
 {4500, 5400}, {3000, 4200}, {2000, 3400}, {1200, 2800},
 {4000, 5000}, {2800, 4000}, {1800, 3200}, {1000, 2600}
};
const uint16_t ULTRA_RPM      = 200;
const uint32_t ULTRA_PULSE_US = 20000;


// NVS calibration checkpoint window; enabled only with all actuator outputs OFF.
bool calCheckpointWindow = false;
const bool WASH_AUTOSTART_IF_OK = true;
// ---- Ultra Max
const uint16_t UM_FLOW_RPM       = 4000;
const uint32_t UM_FLOW_PULSE_US  = 5000;
const uint32_t UM_FLOW_MS        = 15000;
const uint32_t UM_LEAK_MS        = 10000;
const Step UM_FLOW_PROFILE[5] = {{2000, 3000}, {3000, 5000}, {4000, 7000}, {5000, 9000}, {6000, 10000}};
const uint32_t UM_NORMAL_MS      = 120000;   
const uint32_t UM_WASH_A_MS      = 120000;   
const uint32_t UM_WASH_B_MS      = 120000;   
const uint32_t UM_LEAK_PUMP_MAX_MS = 180000;
// ---- Bluetooth
const char *FW_VER = "4.1.1-dev";
volatile bool bleConnected = false;
volatile bool bleStopPending = false; 
std::atomic_bool blePressOK{false};
std::atomic_bool blePressBack{false};
volatile bool calZeroStepDeadhead = false;
volatile bool bleCycleRemoteOwned = false;
enum { RS_OK = 0, RS_BAD = 1, RS_OPEN = 2, RS_SHORT = 3 };
enum ResOwner : uint8_t {
 RES_OWNER_NONE = 0, RES_OWNER_MENU, RES_OWNER_TEST, RES_OWNER_COIL, RES_OWNER_UMAX, RES_OWNER_CAL
};


uint8_t classify(uint16_t tenths) {
 if (tenths > 1000) return RS_OPEN;
 if (tenths < 10)   return RS_SHORT;
 if (tenths >= 90 && tenths <= 170) return RS_OK;
 return RS_BAD;
}



const float RES_PULLUP_OHMS = 100.0f;
const float RES_SUPPLY_MV = 3300.0f;
uint16_t adcToTenths(uint32_t mv) {
 if (mv >= (uint32_t)RES_SUPPLY_MV) return 65535; 
 float denominator = RES_SUPPLY_MV - (float)mv;
 if (denominator <= 0.0f) return 65535;
 float resistance = RES_PULLUP_OHMS * (float)mv / denominator;
 if (resistance >= 6553.5f) return 65535; 
 return (uint16_t)(resistance * 10.0f + 0.5f);
}

uint32_t readResMv() {
 uint32_t s[9];
 for (int i = 0; i < 9; i++) s[i] = analogReadMilliVolts(PIN_RES);
 for (int i = 1; i < 9; i++) { uint32_t v = s[i]; int j = i - 1; while (j >= 0 && s[j] > v) { s[j + 1] = s[j]; j--; } s[j + 1] = v; }
 return (s[2] + s[3] + s[4] + s[5] + s[6]) / 5;
}
uint16_t usToTenthsMs(uint32_t us) { return (us + 50) / 100; }
Adafruit_SSD1306 display(128, 64, &Wire, -1, 400000UL, 400000UL);
void displayFlushMeasured();
struct Cfg {
 uint8_t  cyl     = 4;
 uint16_t timeSec = 60;
} cfg;
struct Man {
 uint16_t rpm     = 1500;
 uint16_t pulse   = 3000;
 uint16_t timeSec = 60;
} man;
struct Single {
 uint8_t  inj   = 1;                  
 uint8_t  mask  = 1;                  
 uint16_t rpm   = 1500;
 uint16_t pulse = 3000;
 uint16_t sec   = 60;
} sg;
uint16_t ultraSec = 120;

enum Screen : uint8_t { SCR_MAIN, SCR_SETTINGS, SCR_PARAM, SCR_CONFIRM, SCR_RES, SCR_RUN, SCR_PAUSE, SCR_DONE, SCR_UMAX, SCR_CAL, SCR_FACTORY, SCR_PIN, SCR_QC, SCR_LEAKT, SCR_COIL };
uint8_t  screen = SCR_MAIN;
uint8_t  mainIdx = 0, setIdx = 0;
uint8_t  curTest = 0;
uint32_t testStart = 0, testTotal = 0, pausedAt = 0, lastEl = 0;
bool testNeedsDrain = false;
uint32_t pauseBeepAt = 0;
uint8_t sgSelectIdx = 0;
uint8_t  runStepNo = 0, runStepTot = 0;
bool     doneOk = true;
bool     dirty = true;
bool     injOn = false;
int8_t   flipDir = 0;
uint32_t lastSig = 0xFFFFFFFF;
uint8_t  calStage = 0, calMenu = 0;            
bool     umPumpOn = false;
bool umNeedsDrain = false;
bool washStopBeepActive = false;
uint32_t facHold = 0;                          
bool     facArmed = false;
bool     stOn = false;                         
uint32_t telRemain = 0, telLastSend = 0;
uint32_t calDoneAt = 0;
uint8_t  injEnMask = 0x00;                     
bool     resMeasured = false;                  
bool     resBusy = false;                      
volatile bool resAbort = false;
volatile bool bleLostEvent = false;            
volatile bool bleDisconnectGraceActive = false; 
volatile uint32_t bleDisconnectAt = 0;           
volatile uint32_t blePassKey = 0;              
uint32_t blePassAt = 0;
bool     overHandled = false;
uint32_t cfgPendingAt = 0;                        
bool     serialLink = false, telOn = true, cfgPending = false;

void beep(uint16_t freq, uint16_t ms);
void bleSendf(const char *fmt, ...);
void gotoScreen(uint8_t s, int8_t dir);
void stopAll();
void injStart();
void injStop();
void pumpHardOff();
void pumpPrime();
bool saveCfg();
bool linkUp();
void bleCmd(char *line);
void pumpSaveLast();
bool storageCanWriteNow();
void emergencyStop();
bool resStart(uint8_t mask, uint8_t owner);
void resTick();
bool resCancel(uint8_t owner);
bool calSessPending();
bool calSessResistanceComplete(bool ok);
void bleTick();
void bleProcess();
void serialPoll();
