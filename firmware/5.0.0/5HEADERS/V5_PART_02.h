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


// ============================== CALIBRATION ==============================
static void calSerialDebug(const char *s) {
 if (!s) return;
 size_t need = strlen(s) + 2U;
 if (Serial.availableForWrite() >= (int)need) Serial.println(s);
}



float calDeadUs(float v) {
 static const float ax[5] = {8.0f, 10.0f, 12.0f, 14.0f, 16.0f};
 if (v <= ax[0]) return cset.dead[0];
 if (v >= ax[4]) return cset.dead[4];
 for (int i = 0; i < 4; i++) if (v < ax[i + 1]) return cset.dead[i] + (float)((int)cset.dead[i + 1] - (int)cset.dead[i]) * (v - ax[i]) / (ax[i + 1] - ax[i]);
 return cset.dead[4];
}
float calcQ(uint32_t rpm, uint32_t pulseUs, uint8_t nAct, float v) {
 if (rpm < 100 || pulseUs == 0 || nAct == 0) return 0.0f;
 float period = 120000000.0f / (float)rpm, p = (float)pulseUs;
 if (p > period * 0.8f) p = period * 0.8f;            
 float eff = p - calDeadUs(v);
 if (eff < 0.0f) eff = 0.0f;
 return (float)nAct * cset.qs * eff / period;
}

// Calibration steps store the full 4-injector mask; the effective mask follows the
// configured cylinder count and the resistance-approved injectors.
const uint8_t CAL_STEP_FULL_MASK = 0x0F;
uint8_t calEffMask(const CalStepDef &s) { return (uint8_t)(s.mask & ((1U << cfg.cyl) - 1U) & injEnMask & 0x0F); }
float calStepQ(const CalStepDef &s, float v) { return calcQ(s.rpm, s.pulse, (uint8_t)__builtin_popcount(calEffMask(s)), v); }

float tblPct[TBL_N];
float tblQ0 = 0.0f, tblQ1 = 0.0f;
bool  tblOk = false;
static int sgnf(float x) { return (x > 0) - (x < 0); }
static float pchipEnd(float h0, float h1, float m0, float m1) {
 float d = ((2.0f * h0 + h1) * m0 - h0 * m1) / (h0 + h1);
 if (sgnf(d) != sgnf(m0)) return 0.0f;
 if (sgnf(m0) != sgnf(m1) && fabsf(d) > 3.0f * fabsf(m0)) return 3.0f * m0;
 return d;
}
static void pchipSlopes(const float *x, const float *y, uint8_t n, float *d) {
 if (n < 2) { d[0] = 0.0f; return; }
 float h[CAL_MAXPTS], m[CAL_MAXPTS];
 for (uint8_t k = 0; k + 1 < n; k++) { h[k] = x[k + 1] - x[k]; m[k] = (y[k + 1] - y[k]) / h[k]; }
 if (n == 2) { d[0] = d[1] = m[0]; return; }
 for (uint8_t k = 1; k + 1 < n; k++) {
  if (m[k - 1] * m[k] <= 0.0f) d[k] = 0.0f;
  else { float w1 = 2.0f * h[k] + h[k - 1], w2 = h[k] + 2.0f * h[k - 1]; d[k] = (w1 + w2) / (w1 / m[k - 1] + w2 / m[k]); }
 }
 d[0] = pchipEnd(h[0], h[1], m[0], m[1]);
 d[n - 1] = pchipEnd(h[n - 2], h[n - 3], m[n - 2], m[n - 3]);
}

