#pragma once
// INJECTOR PRO V5 modular header: include from INJECTOR_PRO_V5_MODULAR.ino only.
// Keep this file in its current include order. Do not compile headers separately.

// ============================== STORAGE ==============================
#include <mbedtls/md.h>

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




enum { AUTH_NONE = 0, AUTH_OP = 1, AUTH_TECH = 2 };
enum { AUTH_DEV = 0, AUTH_BLE = 1, AUTH_SER = 2 };
struct AuthBlob { uint8_t set; uint8_t version; uint8_t salt[16]; uint8_t hash[32]; };
struct AuthLegacyBlob { uint8_t set; uint8_t salt[8]; uint8_t hash[8]; uint8_t pad[7]; };
// Format 2: PBKDF2-HMAC-SHA256, 20000 iterations (slow, kept so existing PINs still verify
// and are upgraded on the next successful login). Format 3: same, 3000 iterations, so a
// PIN check does not stall the main loop for seconds.
static const uint8_t AUTH_FORMAT_PBKDF2 = 2;
static const uint8_t AUTH_FORMAT_PBKDF2_FAST = 3;
static const uint32_t AUTH_PBKDF2_ITERATIONS = 20000UL;
static const uint32_t AUTH_PBKDF2_ITERATIONS_FAST = 3000UL;
static const uint32_t AUTH_THROTTLE_MAGIC = 0x50494E32UL;
struct AuthThrottleBlob { uint32_t magic; uint8_t fails; uint8_t locked; uint8_t pad[2]; };
AuthBlob authB, authO;
Preferences secPrefs;
uint8_t pinFails = 0;
uint32_t pinLockUntil = 0;
bool pinPersistentLocked = false;
uint32_t authAt[3] = {0, 0, 0};
uint8_t authLvl[3] = {0, 0, 0};
bool authStorageFault = false;

// Keep the loop heartbeat and watchdog alive while a PIN hash is computed.
static inline void authKeepAlive() { feedLoopWDT(); g_loopBeatMs = millis(); }
static bool pinHash(const char *pin, const uint8_t *salt, uint8_t *out, uint32_t iterations) {
 if (!pin || !salt || !out) return false;
 const mbedtls_md_info_t *md = mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);
 if (!md) return false;
 const uint8_t *password = (const uint8_t *)pin;
 const size_t passwordLen = strlen(pin);
 uint8_t block[20] = {};
 memcpy(block, salt, 16); block[19] = 1;
 uint8_t u[32], next[32], accum[32];
 if (mbedtls_md_hmac(md, password, passwordLen, block, sizeof(block), u) != 0) return false;
 memcpy(accum, u, sizeof(accum));
 for (uint32_t i = 1; i < iterations; i++) {
  if ((i & 0x7F) == 0) authKeepAlive();
  if (mbedtls_md_hmac(md, password, passwordLen, u, sizeof(u), next) != 0) {
   memset(u, 0, sizeof(u)); memset(next, 0, sizeof(next)); memset(accum, 0, sizeof(accum)); return false;
  }
  memcpy(u, next, sizeof(u));
  for (size_t j = 0; j < sizeof(accum); j++) accum[j] ^= u[j];
 }
 memcpy(out, accum, sizeof(accum));
 memset(block, 0, sizeof(block)); memset(u, 0, sizeof(u));
 memset(next, 0, sizeof(next)); memset(accum, 0, sizeof(accum));
 return true;
}
static void pinHashLegacy(const char *pin, const uint8_t *salt, uint8_t *out) {
 uint64_t h = 1469598103934665603ULL;
 for (int r = 0; r < 4000; r++) {
  for (int i = 0; i < 8; i++) { h ^= salt[i]; h *= 1099511628211ULL; }
  for (const char *p = pin; *p; p++) { h ^= (uint8_t)*p; h *= 1099511628211ULL; }
  h ^= (h >> 29);
 }
 for (int i = 0; i < 8; i++) out[i] = (uint8_t)(h >> (8 * i));
}
static bool authDigestEqual(const uint8_t *a, const uint8_t *b, size_t n) {
 uint8_t diff = 0;
 for (size_t i = 0; i < n; i++) diff |= (uint8_t)(a[i] ^ b[i]);
 return diff == 0;
}
static bool authSaveThrottle(uint8_t fails, bool locked) {
 AuthThrottleBlob b = {};
 b.magic = AUTH_THROTTLE_MAGIC;
 b.fails = (uint8_t)min(fails, (uint8_t)4);
 b.locked = locked ? 1 : 0;
 if (!secPrefs.begin("injsec", false)) return false;
 size_t wrote = secPrefs.putBytes("throt", &b, sizeof(b));
 secPrefs.end();
 return wrote == sizeof(b);
}
static void authLoadThrottle() {
 pinFails = 0; pinPersistentLocked = false; pinLockUntil = 0;
 if (!secPrefs.begin("injsec", false)) {
  authStorageFault = true; pinPersistentLocked = true; pinLockUntil = millis() + 120000UL; return;
 }
 size_t n = secPrefs.getBytesLength("throt");
 bool valid = (n == 0);
 AuthThrottleBlob b = {};
 if (n != 0) {
  valid = (n == sizeof(b) && secPrefs.getBytes("throt", &b, sizeof(b)) == sizeof(b) &&
           b.magic == AUTH_THROTTLE_MAGIC && b.fails <= 4 && b.locked <= 1);
 }
 secPrefs.end();
 if (!valid) {
  authStorageFault = true; pinPersistentLocked = true; pinLockUntil = millis() + 120000UL; return;
 }
 if (n != 0) {
  pinFails = b.fails; pinPersistentLocked = (b.locked != 0);
  if (pinPersistentLocked) pinLockUntil = millis() + 120000UL;
 }
}

static void authLoadOne(const char *key, AuthBlob &b) {
 memset(&b, 0, sizeof(b));
 if (!secPrefs.begin("injsec", false)) { b.set = 1; authStorageFault = true; return; }
 size_t storedLen = secPrefs.getBytesLength(key);
 bool valid = (storedLen == 0);
 if (storedLen == sizeof(AuthBlob)) {
  valid = (secPrefs.getBytes(key, &b, sizeof(b)) == sizeof(b) && b.set <= 1 &&
           (!b.set || b.version == AUTH_FORMAT_PBKDF2 || b.version == AUTH_FORMAT_PBKDF2_FAST));
 } else if (storedLen == sizeof(AuthLegacyBlob)) {
  AuthLegacyBlob legacy = {};
  valid = (secPrefs.getBytes(key, &legacy, sizeof(legacy)) == sizeof(legacy) && legacy.set <= 1);
  if (valid && legacy.set) {
   b.set = 1; b.version = 1;
   memcpy(b.salt, legacy.salt, sizeof(legacy.salt));
   memcpy(b.hash, legacy.hash, sizeof(legacy.hash));
  }
 }
 secPrefs.end();
 if (!valid) { memset(&b, 0, sizeof(b)); b.set = 1; authStorageFault = true; }
}
void authLoad() {
 authStorageFault = false;
 authLoadOne("auth", authB);
 authLoadOne("oper", authO);
 authLoadThrottle();
}
bool authFactoryClear() {
 if (!secPrefs.begin("injsec", false)) return false;
 bool ok = secPrefs.clear();
 secPrefs.end();
 if (!ok) return false;
 memset(&authB, 0, sizeof(authB)); memset(&authO, 0, sizeof(authO));
 memset(authAt, 0, sizeof(authAt)); memset(authLvl, 0, sizeof(authLvl));
 pinFails = 0; pinLockUntil = 0; pinPersistentLocked = false; authStorageFault = false;
 return true;
}
bool pinIsSet(uint8_t lvl = AUTH_TECH) { return (lvl == AUTH_TECH ? authB : authO).set == 1; }
bool pinValidFormat(const char *p, uint8_t minLen = 4) {
 if (!p) return false;
 size_t n = strlen(p);
 if (n < minLen || n > 6) return false;
 for (size_t i = 0; i < n; i++) if (p[i] < '0' || p[i] > '9') return false;
 return true;
}
bool pinStore(const char *pin, uint8_t lvl = AUTH_TECH) {
 if (!pinValidFormat(pin, lvl == AUTH_TECH ? PIN_MIN_TECH : PIN_MIN_OP)) return false;
 AuthBlob candidate = {};
 candidate.set = 1; candidate.version = AUTH_FORMAT_PBKDF2_FAST;
 for (uint8_t i = 0; i < sizeof(candidate.salt); i++) candidate.salt[i] = (uint8_t)(esp_random() & 0xFF);
 if (!pinHash(pin, candidate.salt, candidate.hash, AUTH_PBKDF2_ITERATIONS_FAST)) return false;
 if (!secPrefs.begin("injsec", false)) return false;
 size_t wrote = secPrefs.putBytes(lvl == AUTH_TECH ? "auth" : "oper", &candidate, sizeof(candidate));
 secPrefs.end();
 if (wrote != sizeof(candidate)) return false;
 (lvl == AUTH_TECH ? authB : authO) = candidate;
 return true;
}
bool pinClearOp() {
 AuthBlob cleared = {};
 if (!secPrefs.begin("injsec", false)) return false;
 size_t wrote = secPrefs.putBytes("oper", &cleared, sizeof(cleared));
 secPrefs.end();
 if (wrote != sizeof(cleared)) return false;
 authO = cleared;
 return true;
}
uint32_t pinLockLeftSec() {
 if (!pinPersistentLocked) return 0;
 uint32_t now = millis();
 if (pinLockUntil && (int32_t)(pinLockUntil - now) > 0) return (pinLockUntil - now + 999) / 1000;
 pinPersistentLocked = false; pinLockUntil = 0; pinFails = 0;
 if (!authSaveThrottle(0, false)) { authStorageFault = true; pinPersistentLocked = true; pinLockUntil = now + 120000UL; return 120; }
 return 0;
}
uint8_t pinTry(const char *pin, uint8_t *lvlOut = nullptr) {
 if (authStorageFault || pinLockLeftSec()) return 2;
 auto checkOne = [&](AuthBlob &record, uint8_t level) -> bool {
  if (!record.set) return false;
  uint8_t digest[32] = {}; bool matched = false;
  if (record.version == 1) {
   uint8_t legacy[8] = {};
   pinHashLegacy(pin, record.salt, legacy);
   matched = authDigestEqual(legacy, record.hash, sizeof(legacy));
   memset(legacy, 0, sizeof(legacy));
   if (matched) (void)pinStore(pin, level);
  } else if (record.version == AUTH_FORMAT_PBKDF2 || record.version == AUTH_FORMAT_PBKDF2_FAST) {
   const bool slow = (record.version == AUTH_FORMAT_PBKDF2);
   if (pinHash(pin, record.salt, digest, slow ? AUTH_PBKDF2_ITERATIONS : AUTH_PBKDF2_ITERATIONS_FAST)) {
    matched = authDigestEqual(digest, record.hash, sizeof(digest));
    if (matched && slow) (void)pinStore(pin, level);   // upgrade to the fast format
   }
  }
  memset(digest, 0, sizeof(digest));
  return matched;
 };
 uint8_t matchedLevel = 0;
 if (checkOne(authB, AUTH_TECH)) matchedLevel = AUTH_TECH;
 else if (checkOne(authO, AUTH_OP)) matchedLevel = AUTH_OP;
 if (matchedLevel) {
  pinFails = 0; pinPersistentLocked = false; pinLockUntil = 0;
  if (!authSaveThrottle(0, false)) authStorageFault = true;
  if (lvlOut) *lvlOut = matchedLevel;
  return 0;
 }
 if (pinFails < 5) pinFails++;
 bool lock = pinFails >= 5;
 if (lock) pinFails = 0;
 pinPersistentLocked = lock;
 pinLockUntil = lock ? millis() + 120000UL : 0;
 if (!authSaveThrottle(pinFails, lock)) {
  authStorageFault = true; pinPersistentLocked = true; pinLockUntil = millis() + 120000UL; return 2;
 }
 return lock ? 2 : 1;
}
uint8_t authLevel(uint8_t who) {
 if (!authAt[who]) return 0;
 uint32_t idle = (authLvl[who] == AUTH_TECH) ? AUTH_IDLE_MS : AUTH_IDLE_OP_MS;
 if (millis() - authAt[who] > idle) { authAt[who] = 0; authLvl[who] = 0; return 0; }
 return authLvl[who];
}
bool authOk(uint8_t who, uint8_t need = 1) { return authLevel(who) >= need; }
void authTouch(uint8_t who) { if (authAt[who]) authAt[who] = millis() ? millis() : 1; }
void authGrant(uint8_t who, uint8_t lvl = AUTH_TECH) { authAt[who] = millis() ? millis() : 1; authLvl[who] = lvl; }
void authClear(uint8_t who) { authAt[who] = 0; authLvl[who] = 0; }
