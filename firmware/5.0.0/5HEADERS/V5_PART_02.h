const uint32_t CAL_SETTLE_MS   = 30000; 
const uint32_t CAL_MAX_STEP_MS = 300000;
const float    CAL_V_WIN = 0.3f, CAL_T_WIN = 3.0f;   
const float    CAL_V_WARN = 0.3f;                    
const float    CAL_TSLOPE_MAX = 0.2f;                
const float    PCT_FINE = 0.5f, PCT_COARSE = 5.0f;   
const uint32_t QC_MAX_MS = 60000;                    
// Leak test: 10 s pump pressurization, then 60 s pump-OFF pressure hold.
const uint32_t LEAK_PUMP_ON_MS = 10000;              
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
const float V_MIN_VALID = 5.0f, V_MAX_VALID = 20.0f;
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
// Persisted layouts: a size change here silently invalidates stored calibration.
static_assert(sizeof(CalPt) == 12, "CalPt layout changed: bump CAL_MAGIC and add a migration");
static_assert(sizeof(CalStepDef) == 6, "CalStepDef layout changed: bump CAL_MAGIC and add a migration");
static_assert(sizeof(GridData) == 64, "GridData layout changed: bump CAL_MAGIC and add a migration");
static_assert(sizeof(CalSet) == 52, "CalSet layout changed: bump CAL_MAGIC and add a migration");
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
// ---- Firmware identity
const char *FW_VER = "5.0-dev";
volatile bool calZeroStepDeadhead = false;
enum { RS_OK = 0, RS_BAD = 1, RS_OPEN = 2, RS_SHORT = 3 };
enum ResOwner : uint8_t {
 RES_OWNER_NONE = 0, RES_OWNER_MENU, RES_OWNER_TEST, RES_OWNER_COIL, RES_OWNER_UMAX, RES_OWNER_CAL
};


// Fixed approved injector resistance window: 9.0 to 17.0 ohm.
// These limits are deliberately not user-adjustable; out-of-range injectors
// must never become pulse-eligible through a remote setting or stale NVS value.
const uint16_t resOkMinT = 90, resOkMaxT = 170;
inline bool resInRange(uint16_t tenths) { return tenths >= resOkMinT && tenths <= resOkMaxT; }
uint8_t classify(uint16_t tenths) {
 if (tenths > 1000) return RS_OPEN;
 if (tenths < 10)   return RS_SHORT;
 if (resInRange(tenths)) return RS_OK;
 return RS_BAD;
}



const float RES_PULLUP_OHMS = 100.0f;
// Nominal 3V3 rail used as the divider reference. If the real rail differs, adjust here.
const float RES_SUPPLY_MV = 3300.0f;
// The resistance channel uses ADC_6db (about 0 - 1.75 V) for better accuracy around the
// ~350 mV that a 12 ohm coil produces. Readings at or above this level are an open circuit.
const uint32_t RES_ADC_SAT_MV = 1500;
uint16_t adcToTenths(uint32_t mv) {
 if (mv >= RES_ADC_SAT_MV) return 65535;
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

enum Screen : uint8_t { SCR_MAIN, SCR_SETTINGS, SCR_PARAM, SCR_CONFIRM, SCR_RES, SCR_RUN, SCR_PAUSE, SCR_DONE, SCR_UMAX, SCR_CAL, SCR_FACTORY, SCR_QC, SCR_LEAKT, SCR_COIL };
uint8_t  screen = SCR_MAIN;
uint8_t  mainIdx = 0, setIdx = 0;
uint8_t  curTest = 0;
uint32_t testStart = 0, testTotal = 0, pausedAt = 0, lastEl = 0;
bool testNeedsDrain = false;
uint32_t pauseBeepAt = 0;
uint8_t sgSelectIdx = 0;
uint8_t  runStepNo = 0, runStepTot = 0;
bool     doneOk = true;
volatile bool dirty = true;
volatile bool injOn = false;
int8_t   flipDir = 0;
uint32_t lastSig = 0xFFFFFFFF;
uint8_t  calStage = 0, calMenu = 0;            
bool     umPumpOn = false;
bool umNeedsDrain = false;
bool washStopBeepActive = false;
uint32_t facHold = 0;                          
bool     facArmed = false;
uint32_t telRemain = 0;
uint32_t calDoneAt = 0;
uint8_t  injEnMask = 0x00;                     
bool     resMeasured = false;                  
bool     resBusy = false;                      
volatile bool resAbort = false;
bool     overHandled = false;
uint32_t cfgPendingAt = 0;                        
bool cfgPending = false;

// Call after cfg.cyl changes: previous resistance results and the single-injector
// selection no longer match the new cylinder count.
void cylChanged() {
 injEnMask = 0; resMeasured = false;
 const uint8_t full = (uint8_t)((1U << cfg.cyl) - 1U);
 if (sg.inj > cfg.cyl) sg.inj = cfg.cyl;
 if (sg.inj < 1) sg.inj = 1;
 sg.mask &= full;
 if (!sg.mask) sg.mask = (uint8_t)(1U << (sg.inj - 1));
 if (sgSelectIdx >= cfg.cyl) sgSelectIdx = 0;
}
void beep(uint16_t freq, uint16_t ms);
void gotoScreen(uint8_t s, int8_t dir);
void stopAll();
void injStart();
void injStop();
void pumpHardOff();
void pumpPrime();
bool saveCfg();
void pumpSaveLast();
bool storageCanWriteNow();
void emergencyStop();
bool resStart(uint8_t mask, uint8_t owner);
void resTick();
bool resCancel(uint8_t owner);
bool calSessPending();
bool calSessResistanceComplete(bool ok);
// ============================== STORAGE ==============================

Preferences prefs;
bool  pumpCtl = true;                          
float pumpLastDuty = 70.0f, pumpLastSaved = 70.0f;   
float leak5BarDuty = 15.0f;                          
bool leak5BarCalibrated = false;                     
bool cfgSaveFault = false;                       
bool saveLeak5BarCalibration(float requestedDuty) {
 if (!isfinite(requestedDuty)) return false;
 const float value = constrain(requestedDuty, 0.0f, 100.0f); // UI has already applied the configured pump ceiling.
 if (!prefs.begin("inj", false)) return false;
 // Invalidate first. If a later write fails, a partial calibration is not accepted.
 bool invalidated = (prefs.putBool("l5ok", false) == 1U);
 size_t pctWritten = invalidated ? prefs.putFloat("l5pct", value) : 0U;
 bool validated = (pctWritten == sizeof(float)) && (prefs.putBool("l5ok", true) == 1U);
 prefs.end();
 if (!validated) return false;
 leak5BarDuty = value;
 leak5BarCalibrated = true;
 return true;
}
static bool pumpLastSavePending = false;
static uint32_t pumpLastRetryAt = 0;
void pumpSaveLast() {
 if (fabsf(pumpLastDuty - pumpLastSaved) < 0.5f) return;
 pumpLastSavePending = true;
}
static void pumpSaveLastTick() {
 uint32_t now = millis();
 if (!pumpLastSavePending || !storageCanWriteNow()) return;
 if (pumpLastRetryAt && (int32_t)(now - pumpLastRetryAt) < 0) return;
 if (!prefs.begin("inj", false)) {
  cfgSaveFault = true; pumpLastRetryAt = now + 2000UL; return;
 }
 size_t wrote = prefs.putFloat("plast", pumpLastDuty);
 prefs.end();
 if (wrote != sizeof(float)) {
  cfgSaveFault = true; pumpLastRetryAt = now + 2000UL; return;
 }
 pumpLastSaved = pumpLastDuty;
 pumpLastSavePending = false;
 pumpLastRetryAt = 0;
}
void loadCfg() {
 if (!prefs.begin("inj", false)) {
  cfgSaveFault = true; // Keep the compile-time safe defaults; do not read through an unopened NVS handle.
  pumpLastDuty = pumpLastSaved = 70.0f;
  leak5BarDuty = 15.0f; leak5BarCalibrated = false;
  return;
 }
 cfg.cyl       = constrain(prefs.getUChar("cyl", 4), 1, 4);
 cfg.timeSec   = constrain(prefs.getUShort("time", 60), 10, 600);
 man.rpm       = constrain(prefs.getUShort("mrpm", 1500), 300, 6500);
 man.pulse     = constrain(prefs.getUShort("mpulse", 3000), 500, 20000);
 man.timeSec   = constrain(prefs.getUShort("mtime", 60), 10, 900);
 ultraSec      = constrain(prefs.getUShort("utime", 120), 10, 1800);
 sg.inj        = constrain(prefs.getUChar("sinj", 1), 1, cfg.cyl);
 sg.mask       = prefs.getUChar("smask", (uint8_t)(1U << (sg.inj - 1)));
 sg.mask       &= (uint8_t)((1U << cfg.cyl) - 1U);
 if (!sg.mask) sg.mask = (uint8_t)(1U << (sg.inj - 1));
 for (uint8_t i = 0; i < cfg.cyl; i++) if (sg.mask & (1U << i)) { sg.inj = i + 1; break; }
 sg.rpm        = constrain(prefs.getUShort("srpm", 1500), 300, 6500);
 sg.pulse      = constrain(prefs.getUShort("spulse", 3000), 500, 20000);
 sg.sec        = constrain(prefs.getUShort("stime", 60), 10, 900);
 pumpCtl       = prefs.getBool("pctl", true);
 // Ignore legacy rmin/rmax NVS keys. Resistance acceptance is fixed in config.h.

 float storedPumpDuty = prefs.getFloat("plast", 70.0f);
 if (!isfinite(storedPumpDuty) || storedPumpDuty < 0.0f || storedPumpDuty > 100.0f) {
  pumpLastDuty = pumpLastSaved = 70.0f;
  cfgSaveFault = true;
 } else pumpLastDuty = pumpLastSaved = storedPumpDuty;

 float storedLeakDuty = prefs.getFloat("l5pct", 15.0f);
 bool storedLeakValid = prefs.getBool("l5ok", false);
 if (!isfinite(storedLeakDuty) || storedLeakDuty < 0.0f || storedLeakDuty > 100.0f) {
  leak5BarDuty = 15.0f;
  leak5BarCalibrated = false;
  cfgSaveFault = true;
 } else {
  leak5BarDuty = storedLeakDuty;
  leak5BarCalibrated = storedLeakValid;
 }
 prefs.remove("stats");   
 prefs.end();
}
bool saveCfg() {
 if (!prefs.begin("inj", false)) { cfgSaveFault = true; return false; }
 bool ok = true;
 ok = (prefs.putUChar("cyl", cfg.cyl) == sizeof(uint8_t)) && ok;
 ok = (prefs.putUShort("time", cfg.timeSec) == sizeof(uint16_t)) && ok;
 ok = (prefs.putUShort("mrpm", man.rpm) == sizeof(uint16_t)) && ok;
 ok = (prefs.putUShort("mpulse", man.pulse) == sizeof(uint16_t)) && ok;
 ok = (prefs.putUShort("mtime", man.timeSec) == sizeof(uint16_t)) && ok;
 ok = (prefs.putUShort("utime", ultraSec) == sizeof(uint16_t)) && ok;
 ok = (prefs.putUChar("sinj", sg.inj) == sizeof(uint8_t)) && ok;
 ok = (prefs.putUChar("smask", sg.mask) == sizeof(uint8_t)) && ok;
 ok = (prefs.putUShort("srpm", sg.rpm) == sizeof(uint16_t)) && ok;
 ok = (prefs.putUShort("spulse", sg.pulse) == sizeof(uint16_t)) && ok;
 ok = (prefs.putUShort("stime", sg.sec) == sizeof(uint16_t)) && ok;
 ok = (prefs.putBool("pctl", pumpCtl) == sizeof(bool)) && ok;
 prefs.end();
 cfgSaveFault = !ok;
 return ok;
}
bool saveAll() { return saveCfg(); }

// Calibration and PINs survive normal power cycles and intentional software restarts.
// Fault-driven resets are handled at boot by clearing these NVS namespaces.
const uint32_t CAL_MAGIC = 0x494E4A33UL;
CalSet     cset;
CalPt      calPts[CAL_MAXPTS + 1];   uint8_t calN = 0;
CalStepDef calSteps[CAL_MAXSTEPS]; uint8_t calNSteps = 0, calCur = 0;
uint8_t    calDone[(CAL_MAXSTEPS + 7) / 8];
GridData   grid;
bool calSettingsValid = true;
struct SensorCalState {
 float voltageScale;
 float tempOffsetC;
 bool voltageCalibrated;
 bool tempCalibrated;
 uint8_t pad[2];
};
static_assert(sizeof(SensorCalState) == 12, "SensorCalState layout changed: stored blob would be rejected");
SensorCalState sensorCal = {1.0f, 0.0f, false, false, {0, 0}};
Preferences calPrefs;
uint16_t crc16(const uint8_t *p, size_t n) {
 uint16_t c = 0xFFFF;
 while (n--) { c ^= (uint16_t)(*p++) << 8; for (int i = 0; i < 8; i++) c = (c & 0x8000) ? (uint16_t)((c << 1) ^ 0x1021) : (uint16_t)(c << 1); }
 return c;
}
struct BlobHdr { uint32_t magic; uint16_t len; uint16_t crc; };
static_assert(sizeof(BlobHdr) == 8, "BlobHdr layout changed: stored blobs would be rejected");
// NVS writes are coalesced and deferred until the pump, injectors and calibration session are idle.
static uint8_t blobScratch[2048];
static const uint8_t BLOB_PENDING_SLOTS = 6; // one slot per distinct key: cset,pts,stp,cur,grid,scal
static const uint16_t BLOB_PENDING_BYTES = 1536;
struct PendingBlob { bool used; char key[16]; uint16_t len; uint8_t data[BLOB_PENDING_BYTES]; };
static PendingBlob blobPending[BLOB_PENDING_SLOTS] = {};
static bool blobSaveFault = false;
static bool blobLastReadCorrupt = false;
static uint32_t blobRetryAt = 0;
static bool blobPut(const char *key, const void *data, uint16_t len) {
 if (!key || !data || strlen(key) >= sizeof(blobPending[0].key) || len > BLOB_PENDING_BYTES) {
  blobSaveFault = true; return false;
 }
 int8_t slot = -1;
 for (uint8_t i = 0; i < BLOB_PENDING_SLOTS; i++) {
  if (blobPending[i].used && !strcmp(blobPending[i].key, key)) { slot = (int8_t)i; break; }
  if (!blobPending[i].used && slot < 0) slot = (int8_t)i;
 }
 if (slot < 0) { blobSaveFault = true; return false; }
 PendingBlob &p = blobPending[(uint8_t)slot];
 strncpy(p.key, key, sizeof(p.key) - 1); p.key[sizeof(p.key) - 1] = 0;
 p.len = len; memcpy(p.data, data, len); p.used = true;
 return true;
}
static bool blobHasPendingKey(const char *key) {
 if (!key) return false;
 for (uint8_t i = 0; i < BLOB_PENDING_SLOTS; i++)
  if (blobPending[i].used && !strcmp(blobPending[i].key, key)) return true;
 return false;
}
static void blobFlushTick() {
 uint32_t now = millis();
 if (!storageCanWriteNow()) return;
 if (blobRetryAt && (int32_t)(now - blobRetryAt) < 0) return;
 for (uint8_t i = 0; i < BLOB_PENDING_SLOTS; i++) {
  PendingBlob &p = blobPending[i];
  if (!p.used) continue;
  size_t total = sizeof(BlobHdr) + (size_t)p.len;
  BlobHdr *h = (BlobHdr *)blobScratch;
  h->magic = CAL_MAGIC; h->len = p.len; h->crc = crc16(p.data, p.len);
  memcpy(blobScratch + sizeof(BlobHdr), p.data, p.len);
  if (!calPrefs.begin("injcal3", false)) {
   blobSaveFault = true;
   blobRetryAt = now + 2000UL;
   return;
  }
  size_t wrote = calPrefs.putBytes(p.key, blobScratch, total);
  calPrefs.end();
  if (wrote == total) {
   p.used = false;
   blobRetryAt = now + 50UL; // spread flash writes instead of running them back-to-back
  } else {
   blobSaveFault = true;
   blobRetryAt = now + 2000UL; // avoid retrying a failed NVS write on every loop pass
  }
  return; // at most one flash write per idle loop pass
 }
}
static bool blobGet(const char *key, void *data, uint16_t len) {
 blobLastReadCorrupt = false;
 if (!calPrefs.begin("injcal3", false)) {
  blobLastReadCorrupt = true; blobSaveFault = true; return false;
 }
 size_t n = calPrefs.getBytesLength(key);
 bool ok = false;
 if (n == 0) {
  calPrefs.end();
  return false; // A missing key is normal on first boot.
 }
 if (data && n == sizeof(BlobHdr) + (size_t)len && n <= sizeof(blobScratch)) {
  size_t got = calPrefs.getBytes(key, blobScratch, n);
  if (got == n) {
   BlobHdr *h = (BlobHdr *)blobScratch;
   if (h->magic == CAL_MAGIC && h->len == len && h->crc == crc16(blobScratch + sizeof(BlobHdr), len)) {
    memcpy(data, blobScratch + sizeof(BlobHdr), len); ok = true;
   }
  }
 }
 calPrefs.end();
 if (!ok) { blobLastReadCorrupt = true; blobSaveFault = true; }
 return ok;
}
void calDefaultSet() {
 calSettingsValid = true;
 memset(&cset, 0, sizeof(cset));
 cset.qs = 200.0f;
 const uint16_t d[5] = {1900, 1400, 1000, 750, 600};
 for (int i = 0; i < 5; i++) cset.dead[i] = d[i];
 cset.vref = 12.5f; cset.tref = 35.0f; cset.vk = 1.0f; cset.tmax = 60.0f;
 cset.pctMax = 100.0f; cset.pctMinStart = 15.0f; cset.deadheadSec = 180;
 cset.pTarget = 300; cset.qcTol = 20; cset.leakLimit = 30; cset.smooth = 0; cset.qcStep = 6;
}
void calDefaultGrid() {
 memset(&grid, 0, sizeof(grid));
 const float v[3] = {11.0f, 12.5f, 14.0f}, t[3] = {20.0f, 35.0f, 50.0f};
 for (int i = 0; i < 3; i++) { grid.vAx[i] = v[i]; grid.tAx[i] = t[i]; for (int j = 0; j < 3; j++) grid.f[i][j] = 1.0f; }
}
static bool calGridDataValid(const GridData &g) {
 for (int i = 0; i < 3; i++) {
  if (!isfinite(g.vAx[i]) || !isfinite(g.tAx[i])) return false;
  if (i > 0 && (!(g.vAx[i] > g.vAx[i - 1]) || !(g.tAx[i] > g.tAx[i - 1]))) return false;
 }
 if (g.vAx[0] < 5.0f || g.vAx[2] > 20.0f || g.tAx[0] < -20.0f || g.tAx[2] > 100.0f) return false;
 for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++)
  if (!isfinite(g.f[i][j]) || g.f[i][j] < 0.5f || g.f[i][j] > 1.5f) return false;
 return true;
}
bool calSanitizeSet() {
 bool valid = true;
 if (!isfinite(cset.qs)) { cset.qs = 200.0f; valid = false; }
 if (!isfinite(cset.vref)) { cset.vref = 12.5f; valid = false; }
 if (!isfinite(cset.tref)) { cset.tref = 35.0f; valid = false; }
 if (!isfinite(cset.vk)) { cset.vk = 1.0f; valid = false; }
 if (!isfinite(cset.tmax)) { cset.tmax = 60.0f; valid = false; }
 if (!isfinite(cset.pctMax)) { cset.pctMax = 100.0f; valid = false; }
 if (!isfinite(cset.pctMinStart)) { cset.pctMinStart = 15.0f; valid = false; }
 if (cset.qs < 10.0f || cset.qs > 2000.0f ||
     cset.vref < 6.0f || cset.vref > 18.0f ||
     cset.tref < -10.0f || cset.tref > 80.0f ||
     cset.vk < 0.5f || cset.vk > 2.0f ||
     cset.tmax < 30.0f || cset.tmax > 90.0f ||
     cset.pctMax < 20.0f || cset.pctMax > 100.0f ||
     cset.pctMinStart < 0.0f || cset.pctMinStart > 50.0f) valid = false;
 for (int i = 0; i < 5; i++) if (cset.dead[i] < 100 || cset.dead[i] > 5000) valid = false;
 if (cset.deadheadSec < 10 || cset.deadheadSec > 600 ||
     cset.pTarget < 10 || cset.pTarget > 1000 ||
     cset.qcTol < 1 || cset.qcTol > 500 ||
     cset.leakLimit < 1 || cset.leakLimit > 500 ||
     cset.smooth > 1 || cset.qcStep >= CAL_MAXSTEPS) valid = false;
 cset.qs = constrain(cset.qs, 10.0f, 2000.0f);
 for (int i = 0; i < 5; i++) cset.dead[i] = constrain((int)cset.dead[i], 100, 5000);
 cset.vref = constrain(cset.vref, 6.0f, 18.0f);
 cset.tref = constrain(cset.tref, -10.0f, 80.0f);
 cset.vk   = constrain(cset.vk, 0.5f, 2.0f);
 cset.tmax = constrain(cset.tmax, 30.0f, 90.0f);
 cset.pctMax = constrain(cset.pctMax, 20.0f, 100.0f);          
 cset.pctMinStart = constrain(cset.pctMinStart, 0.0f, 50.0f);
 cset.deadheadSec = constrain((int)cset.deadheadSec, 10, 600);
 cset.pTarget = constrain((int)cset.pTarget, 10, 1000);
 cset.qcTol = constrain((int)cset.qcTol, 1, 500);
 cset.leakLimit = constrain((int)cset.leakLimit, 1, 500);
 cset.smooth = cset.smooth ? 1 : 0;
 cset.qcStep = constrain((int)cset.qcStep, 0, CAL_MAXSTEPS - 1);
 if (!valid) blobSaveFault = true;
 return valid;
}
void calSaveSet()  {
 calSanitizeSet();
 blobPut("cset", &cset, sizeof(cset));
 calSettingsValid = true; // Explicitly saved, range-checked values are valid in RAM; write failure remains logged.
}
struct PtBlob   { uint8_t n; uint8_t pad[3]; CalPt p[CAL_MAXPTS]; };
struct StepBlob { uint8_t n; uint8_t cur; uint8_t pad[2]; CalStepDef s[CAL_MAXSTEPS]; uint8_t done[(CAL_MAXSTEPS + 7) / 8]; };
struct CurBlob  { uint8_t cur; uint8_t pad[3]; uint8_t done[(CAL_MAXSTEPS + 7) / 8]; };
bool calSavePts() {
 static PtBlob b;
 memset(&b, 0, sizeof(b));
 b.n = calN; memcpy(b.p, calPts, sizeof(CalPt) * CAL_MAXPTS);
 return blobPut("pts", &b, sizeof(PtBlob));
}
void calSaveSteps() {
 static StepBlob b;
 memset(&b, 0, sizeof(b));
 b.n = calNSteps; b.cur = calCur; memcpy(b.s, calSteps, sizeof(calSteps)); memcpy(b.done, calDone, sizeof(calDone));
 blobPut("stp", &b, sizeof(StepBlob));
}
bool calSaveCur() {
 CurBlob b; memset(&b, 0, sizeof(b)); b.cur = calCur; memcpy(b.done, calDone, sizeof(calDone));
 return blobPut("cur", &b, sizeof(b));
}
void calSaveGrid() { blobPut("grid", &grid, sizeof(grid)); }
void calSaveSensorCal() {
 if (!isfinite(sensorCal.voltageScale) || sensorCal.voltageScale < 0.5f || sensorCal.voltageScale > 2.0f ||
     !isfinite(sensorCal.tempOffsetC) || sensorCal.tempOffsetC < -20.0f || sensorCal.tempOffsetC > 20.0f) {
  sensorCal.voltageCalibrated = false;
  sensorCal.tempCalibrated = false;
  blobSaveFault = true;
  return;
 }
 blobPut("scal", &sensorCal, sizeof(sensorCal));
}
bool calIsDone(uint8_t i) { return i < CAL_MAXSTEPS && (calDone[i >> 3] >> (i & 7)) & 1; }
void calSetDone(uint8_t i, bool v) { if (i >= CAL_MAXSTEPS) return; if (v) calDone[i >> 3] |= (1 << (i & 7)); else calDone[i >> 3] &= ~(1 << (i & 7)); }
void calRebuildTable();
void calAutoGen(uint16_t pMin, uint16_t pMax, uint16_t rMin, uint16_t rMax, uint8_t n);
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
