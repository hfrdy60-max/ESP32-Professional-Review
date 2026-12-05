#pragma once
// inj_store.h : تنظیمات دستگاه، کالیبراسیون و رمز در NVS
Preferences prefs;
bool  pumpCtl = true;                          // کنترل پمپ: true = بر اساس کالیبراسیون | false = توان ثابت (آخرین توان)
float pumpLastDuty = 70.0f, pumpLastSaved = 70.0f;   // آخرین درصد کار پمپ (ثابت‌شده در حافظه)
float leak5BarDuty = 15.0f;                          // duty مستقل برای رسیدن دستی به 5.00 bar
bool leak5BarCalibrated = false;                     // تا تأیید اپراتور با گیج، تست نشتی 5bar مجاز نیست
void saveLeak5BarCalibration() {
 prefs.begin("inj", false);
 prefs.putFloat("l5pct", constrain(leak5BarDuty, 0.0f, 100.0f));
 prefs.putBool("l5ok", true);
 prefs.end();
 leak5BarCalibrated = true;
}
void pumpSaveLast() {
 if (fabsf(pumpLastDuty - pumpLastSaved) < 0.5f) return;
 prefs.begin("inj", false); prefs.putFloat("plast", pumpLastDuty); prefs.end();
 pumpLastSaved = pumpLastDuty;
}
void defaultCustom(uint8_t k) {
 Custom &c = customs[k];
 c.leakSec = k ? 0 : 10; c.nSteps = k ? 3 : 4;
 for (int i = 0; i < CUST_MAX_STEPS; i++) c.st[i] = {1500, 3000, 30};
 if (k == 0) { c.st[0] = {1000, 2500, 30}; c.st[1] = {2500, 3500, 30}; c.st[2] = {4000, 4500, 30}; c.st[3] = {1500, 3000, 30}; }
 else        { c.st[0] = {800, 2500, 20};  c.st[1] = {2000, 3200, 20}; c.st[2] = {3500, 4200, 20}; }
}
void sanitizeCustom(uint8_t k) {
 Custom &c = customs[k];
 if (c.leakSec > 60) c.leakSec = 60;
 c.nSteps = constrain((int)c.nSteps, 1, (int)CUST_MAX_STEPS);
 for (int i = 0; i < CUST_MAX_STEPS; i++) {
  c.st[i].rpm   = constrain((int)c.st[i].rpm, 300, 6500);
  c.st[i].pulse = constrain((int)c.st[i].pulse, 500, 20000);
  c.st[i].sec   = constrain((int)c.st[i].sec, 5, 600);
 }
}
void loadCustoms() {
 prefs.begin("inj", false);
 for (uint8_t k = 0; k < 2; k++) {
  defaultCustom(k);
  const char *key = k ? "cust2" : "cust";
  if (prefs.getBytesLength(key) == sizeof(Custom)) prefs.getBytes(key, &customs[k], sizeof(Custom));
  sanitizeCustom(k);
 }
 prefs.end();
}
void saveCustoms() {
 prefs.begin("inj", false);
 for (uint8_t k = 0; k < 2; k++) {
  sanitizeCustom(k);
  prefs.putBytes(k ? "cust2" : "cust", &customs[k], sizeof(Custom));
 }
 prefs.end();
}
uint32_t customTotalMs() {
 uint32_t t = (uint32_t)custom.leakSec * 1000UL;
 for (int i = 0; i < custom.nSteps; i++) t += (uint32_t)custom.st[i].sec * 1000UL;
 return t;
}
void loadCfg() {
 prefs.begin("inj", false);
 cfg.cyl       = constrain(prefs.getUChar("cyl", 4), 1, 4);
 cfg.timeSec   = constrain(prefs.getUShort("time", 60), 10, 600);
 man.rpm       = constrain(prefs.getUShort("mrpm", 1500), 300, 6500);
 man.pulse     = constrain(prefs.getUShort("mpulse", 3000), 500, 20000);
 man.timeSec   = constrain(prefs.getUShort("mtime", 60), 10, 900);
 ultraSec      = constrain(prefs.getUShort("utime", 120), 10, 1800);
 sg.inj        = constrain(prefs.getUChar("sinj", 1), 1, 4);
 sg.rpm        = constrain(prefs.getUShort("srpm", 1500), 300, 6500);
 sg.pulse      = constrain(prefs.getUShort("spulse", 3000), 500, 20000);
 sg.sec        = constrain(prefs.getUShort("stime", 60), 10, 900);
 live.rpm      = constrain(prefs.getUShort("lrpm", 1500), 300, 6500);
 live.pulse    = constrain(prefs.getUShort("lpulse", 3000), 500, 20000);
 live.sec      = constrain(prefs.getUShort("lsec", 120), 10, 3600);
 pumpCtl       = prefs.getBool("pctl", true);
 pumpLastDuty  = constrain(prefs.getFloat("plast", 70.0f), 0.0f, 100.0f);
 pumpLastSaved = pumpLastDuty;
 leak5BarDuty = constrain(prefs.getFloat("l5pct", 15.0f), 0.0f, 100.0f);
 leak5BarCalibrated = prefs.getBool("l5ok", false);
 prefs.remove("stats");   // پاک کردن آمار/تاریخچه قدیمی از حافظه
 prefs.end();
}
void saveCfg() {
 prefs.begin("inj", false);
 prefs.putUChar("cyl", cfg.cyl);
 prefs.putUShort("time", cfg.timeSec);
 prefs.putUShort("mrpm", man.rpm);
 prefs.putUShort("mpulse", man.pulse);
 prefs.putUShort("mtime", man.timeSec);
 prefs.putUShort("utime", ultraSec);
 prefs.putUChar("sinj", sg.inj);
 prefs.putUShort("srpm", sg.rpm);
 prefs.putUShort("spulse", sg.pulse);
 prefs.putUShort("stime", sg.sec);
 prefs.putUShort("lrpm", live.rpm);
 prefs.putUShort("lpulse", live.pulse);
 prefs.putUShort("lsec", live.sec);
 prefs.putBool("pctl", pumpCtl);
 prefs.end();
}
void saveAll() { saveCfg(); saveCustoms(); }
// ===================== ذخیره‌سازی کالیبراسیون (NVS) =====================
// namespace جدا: فقط «تنظیمات کارخانه» آن را پاک می‌کند. رمز و حالت «کنترل پمپ» در namespace دیگر می‌مانند.
const uint32_t CAL_MAGIC = 0x494E4A33UL;
CalSet     cset;
CalPt      calPts[CAL_MAXPTS + 1];   uint8_t calN = 0;
CalStepDef calSteps[CAL_MAXSTEPS]; uint8_t calNSteps = 0, calCur = 0;
uint8_t    calDone[(CAL_MAXSTEPS + 7) / 8];
GridData   grid;
Preferences calPrefs;
uint16_t crc16(const uint8_t *p, size_t n) {
 uint16_t c = 0xFFFF;
 while (n--) { c ^= (uint16_t)(*p++) << 8; for (int i = 0; i < 8; i++) c = (c & 0x8000) ? (uint16_t)((c << 1) ^ 0x1021) : (uint16_t)(c << 1); }
 return c;
}
struct BlobHdr { uint32_t magic; uint16_t len; uint16_t crc; };
// عملیات Preferences در یک task انجام می‌شود؛ بافر ثابت، fragmentation و شکست malloc را حذف می‌کند.
static uint8_t blobScratch[2048];
static void blobPut(const char *key, const void *data, uint16_t len) {
 size_t total = sizeof(BlobHdr) + (size_t)len;
 if (!data || total > sizeof(blobScratch)) return;
 BlobHdr *h = (BlobHdr *)blobScratch;
 h->magic = CAL_MAGIC; h->len = len; h->crc = crc16((const uint8_t *)data, len);
 memcpy(blobScratch + sizeof(BlobHdr), data, len);
 calPrefs.begin("injcal3", false);
 calPrefs.putBytes(key, blobScratch, total);
 calPrefs.end();
}
static bool blobGet(const char *key, void *data, uint16_t len) {
 calPrefs.begin("injcal3", true);
 size_t n = calPrefs.getBytesLength(key);
 bool ok = false;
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
 return ok;
}
void calDefaultSet() {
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
void calSanitizeSet() {
 cset.qs = constrain(cset.qs, 10.0f, 2000.0f);
 for (int i = 0; i < 5; i++) cset.dead[i] = constrain((int)cset.dead[i], 100, 5000);
 cset.vref = constrain(cset.vref, 6.0f, 18.0f);
 cset.tref = constrain(cset.tref, -10.0f, 80.0f);
 cset.vk   = constrain(cset.vk, 0.5f, 2.0f);
 cset.tmax = constrain(cset.tmax, 30.0f, 90.0f);
 cset.pctMax = constrain(cset.pctMax, 20.0f, 100.0f);          // سقف توان در سمت دستگاه؛ صفحه وب نمی‌تواند از آن عبور کند
 cset.pctMinStart = constrain(cset.pctMinStart, 0.0f, 50.0f);
 cset.deadheadSec = constrain((int)cset.deadheadSec, 10, 600);
 cset.pTarget = constrain((int)cset.pTarget, 10, 1000);
 cset.qcTol = constrain((int)cset.qcTol, 1, 500);
 cset.leakLimit = constrain((int)cset.leakLimit, 1, 500);
 cset.smooth = cset.smooth ? 1 : 0;
}
void calSaveSet()  { calSanitizeSet(); blobPut("cset", &cset, sizeof(cset)); }
struct PtBlob   { uint8_t n; uint8_t pad[3]; CalPt p[CAL_MAXPTS]; };
struct StepBlob { uint8_t n; uint8_t cur; uint8_t pad[2]; CalStepDef s[CAL_MAXSTEPS]; uint8_t done[(CAL_MAXSTEPS + 7) / 8]; };
struct CurBlob  { uint8_t cur; uint8_t pad[3]; uint8_t done[(CAL_MAXSTEPS + 7) / 8]; };
void calSavePts() {
 static PtBlob b;
 memset(&b, 0, sizeof(b));
 b.n = calN; memcpy(b.p, calPts, sizeof(CalPt) * CAL_MAXPTS);
 blobPut("pts", &b, sizeof(PtBlob));
}
void calSaveSteps() {
 static StepBlob b;
 memset(&b, 0, sizeof(b));
 b.n = calNSteps; b.cur = calCur; memcpy(b.s, calSteps, sizeof(calSteps)); memcpy(b.done, calDone, sizeof(calDone));
 blobPut("stp", &b, sizeof(StepBlob));
}
void calSaveCur() {   // بعد از هر ثبت نقطه: فقط مرحله‌ی جاری و وضعیت انجام‌شده (برای ادامه بعد از خاموشی)
 CurBlob b; memset(&b, 0, sizeof(b)); b.cur = calCur; memcpy(b.done, calDone, sizeof(calDone));
 blobPut("cur", &b, sizeof(b));
}
void calSaveGrid() { blobPut("grid", &grid, sizeof(grid)); }
bool calIsDone(uint8_t i) { return i < CAL_MAXSTEPS && (calDone[i >> 3] >> (i & 7)) & 1; }
void calSetDone(uint8_t i, bool v) { if (i >= CAL_MAXSTEPS) return; if (v) calDone[i >> 3] |= (1 << (i & 7)); else calDone[i >> 3] &= ~(1 << (i & 7)); }
void calRebuildTable();
void calAutoGen(uint16_t pMin, uint16_t pMax, uint16_t rMin, uint16_t rMax, uint8_t n);
void calLoadAll() {
 calDefaultSet(); calDefaultGrid(); calN = 0; memset(calDone, 0, sizeof(calDone)); calCur = 0; calNSteps = 0;
 blobGet("cset", &cset, sizeof(cset));
 calSanitizeSet();
 blobGet("grid", &grid, sizeof(grid));
 static PtBlob pb;
 memset(&pb, 0, sizeof(pb));
 if (blobGet("pts", &pb, sizeof(PtBlob)) && pb.n <= CAL_MAXPTS) { calN = pb.n; memcpy(calPts, pb.p, sizeof(CalPt) * CAL_MAXPTS); }
 static StepBlob sb;
 memset(&sb, 0, sizeof(sb));
 bool haveSteps = false;
 if (blobGet("stp", &sb, sizeof(StepBlob)) && sb.n >= 1 && sb.n <= CAL_MAXSTEPS) {
  calNSteps = sb.n; calCur = sb.cur; memcpy(calSteps, sb.s, sizeof(calSteps)); memcpy(calDone, sb.done, sizeof(calDone)); haveSteps = true;
 }
 if (!haveSteps) { calAutoGen(1500, 8000, 1000, 6000, 12); }
 CurBlob cb;
 if (blobGet("cur", &cb, sizeof(cb))) { calCur = cb.cur; memcpy(calDone, cb.done, sizeof(calDone)); }
 if (calCur >= calNSteps) calCur = 0;
 calSteps[0].rpm = 0; calSteps[0].pulse = 0;      // مرحله‌ی «مصرف صفر» همیشه اول است
 calRebuildTable();
}
// تنظیمات کارخانه: کالیبراسیون پاک می‌شود؛ رمز و «کنترل پمپ» دست نمی‌خورد
void calFactoryReset() {
 calPrefs.begin("injcal3", false); calPrefs.clear(); calPrefs.end();
 prefs.begin("inj", false); prefs.remove("l5pct"); prefs.remove("l5ok"); prefs.end();
 leak5BarDuty = 15.0f; leak5BarCalibrated = false;
 calDefaultSet(); calDefaultGrid(); calN = 0; memset(calDone, 0, sizeof(calDone)); calCur = 0; calNSteps = 0;
 calAutoGen(1500, 8000, 1000, 6000, 12);
 calRebuildTable();
}
// ===================== رمز (PIN) با دو سطح دسترسی =====================
// تکنسین: کالیبراسیون، تنظیمات، کارخانه، «کنترل پمپ» و تعیین رمز اپراتور (حداقل 6 رقم، فقط روی خود دستگاه تعیین می‌شود)
// اپراتور: شستشو و تست‌ها (4 تا 6 رقم). نشست‌ها: 0 = دستگاه، 1 = بلوتوث، 2 = سریال (جدا از هم)
// فقط هش با نمک تصادفی ذخیره می‌شود. بعد از 5 تلاش اشتباه، 2 دقیقه قفل.
enum { AUTH_NONE = 0, AUTH_OP = 1, AUTH_TECH = 2 };
enum { AUTH_DEV = 0, AUTH_BLE = 1, AUTH_SER = 2 };
struct AuthBlob { uint8_t set; uint8_t salt[8]; uint8_t hash[8]; uint8_t pad[7]; };
AuthBlob authB, authO;            // تکنسین / اپراتور
Preferences secPrefs;
uint8_t  pinFails = 0;
uint32_t pinLockUntil = 0;
uint32_t authAt[3] = {0, 0, 0};   // زمان آخرین فعالیت (0 = خارج شده)
uint8_t  authLvl[3] = {0, 0, 0};
static void pinHash(const char *pin, const uint8_t *salt, uint8_t *out) {
 uint64_t h = 1469598103934665603ULL;
 for (int r = 0; r < 4000; r++) {
  for (int i = 0; i < 8; i++) { h ^= salt[i]; h *= 1099511628211ULL; }
  for (const char *p = pin; *p; p++) { h ^= (uint8_t)*p; h *= 1099511628211ULL; }
  h ^= (h >> 29);
 }
 for (int i = 0; i < 8; i++) out[i] = (uint8_t)(h >> (8 * i));
}
static void authLoadOne(const char *key, AuthBlob &b) {
 memset(&b, 0, sizeof(b));
 secPrefs.begin("injsec", true);
 if (secPrefs.getBytesLength(key) == sizeof(b)) secPrefs.getBytes(key, &b, sizeof(b));
 secPrefs.end();
}
void authLoad() { authLoadOne("auth", authB); authLoadOne("oper", authO); }
bool pinIsSet(uint8_t lvl = AUTH_TECH) { return (lvl == AUTH_TECH ? authB : authO).set == 1; }
bool pinValidFormat(const char *p, uint8_t minLen = 4) {
 size_t n = strlen(p);
 if (n < minLen || n > 6) return false;
 for (size_t i = 0; i < n; i++) if (p[i] < '0' || p[i] > '9') return false;
 return true;
}
bool pinStore(const char *pin, uint8_t lvl = AUTH_TECH) {
 if (!pinValidFormat(pin, lvl == AUTH_TECH ? PIN_MIN_TECH : PIN_MIN_OP)) return false;
 AuthBlob &b = (lvl == AUTH_TECH) ? authB : authO;
 b.set = 1;
 for (int i = 0; i < 8; i++) b.salt[i] = (uint8_t)(esp_random() & 0xFF);
 pinHash(pin, b.salt, b.hash);
 secPrefs.begin("injsec", false); secPrefs.putBytes(lvl == AUTH_TECH ? "auth" : "oper", &b, sizeof(b)); secPrefs.end();
 return true;
}
void pinClearOp() {
 memset(&authO, 0, sizeof(authO));
 secPrefs.begin("injsec", false); secPrefs.putBytes("oper", &authO, sizeof(authO)); secPrefs.end();
}
uint32_t pinLockLeftSec() { return (pinLockUntil && (int32_t)(pinLockUntil - millis()) > 0) ? (pinLockUntil - millis() + 999) / 1000 : 0; }
// 0 = درست، 1 = اشتباه، 2 = قفل. lvlOut = سطح رمز مطابق (تکنسین اول بررسی می‌شود)
uint8_t pinTry(const char *pin, uint8_t *lvlOut = nullptr) {
 if (pinLockLeftSec()) return 2;
 uint8_t h[8];
 if (authB.set) { pinHash(pin, authB.salt, h); if (memcmp(h, authB.hash, 8) == 0) { pinFails = 0; if (lvlOut) *lvlOut = AUTH_TECH; return 0; } }
 if (authO.set) { pinHash(pin, authO.salt, h); if (memcmp(h, authO.hash, 8) == 0) { pinFails = 0; if (lvlOut) *lvlOut = AUTH_OP; return 0; } }
 if (++pinFails >= 5) { pinFails = 0; pinLockUntil = millis() + 120000UL; return 2; }
 return 1;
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
