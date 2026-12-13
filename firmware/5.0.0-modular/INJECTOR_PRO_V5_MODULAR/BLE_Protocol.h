#pragma once
// INJECTOR PRO V5 modular header: include from INJECTOR_PRO_V5_MODULAR.ino only.
// Keep this file in its current include order. Do not compile headers separately.

// ============================== BLE ==============================
#include <errno.h>
#include <stdlib.h>
#include <ctype.h>
extern bool displayReady;


static volatile bool bleNeedAdv = false;
static volatile uint32_t bleDiscAt = 0;
struct LineQ { char s[96]; uint8_t src; };
static LineQ bleQ[16];
static volatile uint8_t bleQH = 0, bleQT = 0;
static portMUX_TYPE bleMux = portMUX_INITIALIZER_UNLOCKED;
struct LineBuf { char s[96]; uint8_t len; bool over; };
static LineBuf lbuf[3];                      
static volatile uint8_t bleErrLong = 0, bleErrFull = 0;   
static uint8_t cmdSrc = AUTH_SER;            
static volatile bool bleAuthedOnce = false;
static bool bleAuthResetPending = false;   // protected by bleAuthMux; consumed in the main loop
static portMUX_TYPE bleAuthMux = portMUX_INITIALIZER_UNLOCKED;
static bool bleProcessing = false;

static void bleRequestAuthReset() {
 portENTER_CRITICAL(&bleAuthMux);
 bleAuthResetPending = true;
 portEXIT_CRITICAL(&bleAuthMux);
}
static bool bleTakeAuthReset() {
 bool pending;
 portENTER_CRITICAL(&bleAuthMux);
 pending = bleAuthResetPending;
 bleAuthResetPending = false;
 portEXIT_CRITICAL(&bleAuthMux);
 return pending;
}

static uint32_t bleConnAt = 0;

// Remove stale commands from a disconnected BLE client. Keep STOP so a stop
// received immediately before link loss is never discarded.
static void bleDropQueuedSourceExceptStop(uint8_t source) {
 portENTER_CRITICAL(&bleMux);
 uint8_t readAt = bleQT, writeAt = bleQT;
 while (readAt != bleQH) {
  LineQ &entry = bleQ[readAt];
  uint8_t nextAt = (uint8_t)((readAt + 1U) % 16U);
  if (entry.src != source || !strcmp(entry.s, "STOP")) {
   if (writeAt != readAt) {
    strcpy(bleQ[writeAt].s, entry.s);
    bleQ[writeAt].src = entry.src;
   }
   writeAt = (uint8_t)((writeAt + 1U) % 16U);
  }
  readAt = nextAt;
 }
 bleQH = writeAt;
 portEXIT_CRITICAL(&bleMux);
}
static void bleFeedSrc(uint8_t src, char c) {
 LineBuf &b = lbuf[src];
 if (c == '\n' || c == '\r') {
  if (b.over) { b.over = false; b.len = 0; if (bleErrLong < 255) bleErrLong = (uint8_t)(bleErrLong + 1U); return; }   
  if (!b.len) return;
  b.s[b.len] = 0;
  bool isStop = !strcmp(b.s, "STOP");
  if (isStop) bleStopPending = true; 
  portENTER_CRITICAL(&bleMux);
  if (isStop) {
   
   bleQT = bleQH;
   strcpy(bleQ[bleQH].s, b.s);
   bleQ[bleQH].src = src;
   bleQH = (uint8_t)((bleQH + 1U) % 16U);
  } else {
   uint8_t nx = (uint8_t)((bleQH + 1U) % 16U);
   if (nx != bleQT) { strcpy(bleQ[bleQH].s, b.s); bleQ[bleQH].src = src; bleQH = nx; }
   else if (bleErrFull < 255) bleErrFull = (uint8_t)(bleErrFull + 1U);
  }
  portEXIT_CRITICAL(&bleMux);
  b.len = 0;
 } else if (b.len < sizeof(b.s) - 1) b.s[b.len++] = c;
 else b.over = true;
}
#if ENABLE_BLE
#define BLE_SECURE 1   
#define NUS_SVC "6E400001-B5A3-F393-E0A9-E50E24DCCA9E"
#define NUS_RX  "6E400002-B5A3-F393-E0A9-E50E24DCCA9E"
#define NUS_TX  "6E400003-B5A3-F393-E0A9-E50E24DCCA9E"
static BLECharacteristic *bleTx = nullptr;
static BLEServer *bleServer = nullptr;
static char txq[8192];
// Must be declared before BleSrvCb: the callbacks below use it (declaration order).
static std::atomic_bool txConnectionResetPending{false};
static volatile uint16_t txDropped = 0;
static volatile uint16_t txH = 0, txT = 0;
class BleSrvCb : public BLEServerCallbacks {
 void onConnect(BLEServer *) override {
  bleConnected = true; bleConnAt = millis(); bleAuthedOnce = false;
  txConnectionResetPending.store(true, std::memory_order_release);
  bleDisconnectGraceActive = false; bleDisconnectAt = 0; bleLostEvent = false;
  phoneLostFlag = false; bleRequestAuthReset(); stOn = false;
 }
 void onDisconnect(BLEServer *) override {
  bleConnected = false; bleNeedAdv = true; bleDiscAt = millis();
  txConnectionResetPending.store(true, std::memory_order_release);
  bleDisconnectAt = millis(); bleDisconnectGraceActive = true; bleLostEvent = true;
  bleRequestAuthReset(); bleAuthedOnce = false; stOn = false;
  // Do not let buffered AUTH/START/configuration commands from the old peer
  // execute after a new phone connects. An already-received STOP is retained.
  bleDropQueuedSourceExceptStop(AUTH_BLE);
  lbuf[AUTH_BLE].len = 0; lbuf[AUTH_BLE].over = false; blePassKey = 0;
  blePressOK = false; blePressBack = false;
 }
};
class BleRxCb : public BLECharacteristicCallbacks {
 void onWrite(BLECharacteristic *c) override {
  
  uint8_t *data = c->getData();
  size_t len = c->getLength();
  if (!data || !len) return;
  for (size_t i = 0; i < len; i++) bleFeedSrc(AUTH_BLE, (char)data[i]);
 }
};
#if BLE_SECURE
class BleSecCb : public BLESecurityCallbacks {
 uint32_t onPassKeyRequest() override { return 0; }
 void onPassKeyNotify(uint32_t pk) override { blePassKey = pk; blePassAt = millis(); dirty = true; }
 bool onConfirmPIN(uint32_t) override { return true; }
 bool onSecurityRequest() override { return true; }
 void onAuthenticationComplete(esp_ble_auth_cmpl_t) override { blePassKey = 0; dirty = true; }
};
static BleSecCb bleSecCallbacks;
static BLESecurity bleSecurity;
#endif
static BleSrvCb bleServerCallbacks;
static BleRxCb bleRxCallbacks;

static std::atomic_bool txStatusSeen{false};
static std::atomic<uint8_t> txStatusCode{0xFF};
static uint8_t txRetryCount = 0;
static std::atomic_bool txPending{false};
// A notification timeout makes callback-to-chunk correlation ambiguous. Stop
// transmitting on this connection until it is reset by a disconnect/reconnect.
static volatile bool txFaulted = false;
static uint16_t txPendingNext = 0;
static uint32_t txPendingAt = 0;
static const uint32_t TX_NOTIFY_TIMEOUT_MS = 500UL;
class BleTxStatusCb : public BLECharacteristicCallbacks {
 void onStatus(BLECharacteristic *, Status status, uint32_t) override {
  if (!txPending.load(std::memory_order_acquire)) return; // discard late callback from a previous/disconnected transfer
  txStatusCode.store((uint8_t)status, std::memory_order_relaxed);
  txStatusSeen.store(true, std::memory_order_release);
 }
};
static BleTxStatusCb bleTxStatusCallbacks;
static BLE2902 bleCccdDescriptor;
void bleInit() {
 BLEDevice::init("INJ-WASH");
 BLEDevice::setMTU(185); // Request a larger MTU; TX remains compatible with the BLE minimum MTU.
#if BLE_SECURE
 BLEDevice::setEncryptionLevel(ESP_BLE_SEC_ENCRYPT_MITM);
 BLEDevice::setSecurityCallbacks(&bleSecCallbacks);
#endif
 bleServer = BLEDevice::createServer();
 bleServer->setCallbacks(&bleServerCallbacks);
 BLEService *svc = bleServer->createService(NUS_SVC);
 bleTx = svc->createCharacteristic(NUS_TX, BLECharacteristic::PROPERTY_NOTIFY);
 bleTx->setCallbacks(&bleTxStatusCallbacks);
 bleTx->addDescriptor(&bleCccdDescriptor);
 BLECharacteristic *rx = svc->createCharacteristic(NUS_RX, BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_WRITE_NR);
 rx->setCallbacks(&bleRxCallbacks);
#if BLE_SECURE
 rx->setAccessPermissions(ESP_GATT_PERM_WRITE_ENCRYPTED);
 BLESecurity *sec = &bleSecurity;
 sec->setAuthenticationMode(ESP_LE_AUTH_REQ_SC_MITM_BOND);
 sec->setCapability(ESP_IO_CAP_OUT);              
 sec->setInitEncryptionKey(ESP_BLE_ENC_KEY_MASK | ESP_BLE_ID_KEY_MASK);
  sec->setRespEncryptionKey(ESP_BLE_ENC_KEY_MASK | ESP_BLE_ID_KEY_MASK);
#endif
 svc->start();
 BLEAdvertising *adv = BLEDevice::getAdvertising();
 adv->addServiceUUID(NUS_SVC);
 adv->setScanResponse(true);
 BLEDevice::startAdvertising();
}
static uint16_t txFree() { return (uint16_t)((txT - txH - 1 + sizeof(txq)) % sizeof(txq)); }

static void bleTxService() {
 static uint32_t last = 0;
 // Process connection changes in the main loop; do not mutate the TX ring from
 // the BLE callback task while it may be copying a notification payload.
 if (txConnectionResetPending.exchange(false, std::memory_order_acq_rel)) {
  txT = txH; txRetryCount = 0; txStatusSeen.store(false, std::memory_order_relaxed); txPending.store(false, std::memory_order_release);
  txFaulted = false;
 }
 if (!bleConnected || !bleTx) {
  txT = txH; txRetryCount = 0; txStatusSeen.store(false, std::memory_order_relaxed); txPending.store(false, std::memory_order_release);
  txFaulted = false;
  return;
 }
 // Once a notification times out, a late status callback has no sequence ID
 // and cannot safely be matched to a later chunk. Wait for a fresh BLE session.
 if (txFaulted) return;

 const uint32_t now = millis();
 if (txPending.load(std::memory_order_acquire)) {
  bool completed = txStatusSeen.load(std::memory_order_acquire);
  bool timedOut = !completed && (uint32_t)(now - txPendingAt) >= TX_NOTIFY_TIMEOUT_MS;
  if (!completed && !timedOut) return;

  bool success = completed &&
    txStatusCode.load(std::memory_order_relaxed) == (uint8_t)BLECharacteristicCallbacks::SUCCESS_NOTIFY;
  txPending.store(false, std::memory_order_release);
  txStatusSeen.store(false, std::memory_order_relaxed);

  if (timedOut) {
   // Do not retry: the old callback may arrive after the next notify() and be
   // mistaken for its completion. Discard queued TX data and fail closed until
   // the BLE connection is re-established.
   txFaulted = true;
   txT = txH;
   txRetryCount = 0;
   if (txDropped < 65535U) txDropped = (uint16_t)(txDropped + 1U);
   return;
  }
  if (success) {
   txT = txPendingNext;
   txRetryCount = 0;
  } else if (txRetryCount < 2) {
   txRetryCount++;
   last = now;
   return;
  } else {
   txT = txPendingNext;
   txRetryCount = 0;
   if (txDropped < 65535U) txDropped = (uint16_t)(txDropped + 1U);
  }
 }

 if (txT == txH) return;
 uint32_t interval = txRetryCount ? 100UL : 3UL;
 if ((uint32_t)(now - last) < interval) return;
 last = now;

 // ATT MTU 23 is the mandatory BLE minimum, leaving 20 bytes for a notification.
 // Use this conservative size unless peer MTU negotiation is explicitly tracked.
 uint8_t buf[20];
 size_t m = 0;
 uint16_t next = txT;
 while (m < sizeof(buf) && next != txH) {
  buf[m++] = (uint8_t)txq[next];
  next = (uint16_t)((next + 1U) % sizeof(txq));
 }
 if (!m) return;

 // Mark the in-flight chunk before notify(): onStatus may run asynchronously.
 txPendingNext = next;
 txPendingAt = now;
 txStatusCode.store(0xFF, std::memory_order_relaxed);
 txStatusSeen.store(false, std::memory_order_relaxed);
 txPending.store(true, std::memory_order_release);
 bleTx->setValue(buf, m);
 bleTx->notify();
}
void bleSend(const char *s) {
 if (!bleConnected || !bleTx || !s || !*s || txFaulted) return;
 size_t n = strlen(s);
 bool telemetry = (s[0] == 'T' && s[1] == ',') || !strncmp(s, "ST,", 3) || !strncmp(s, "CS,", 3) || !strncmp(s, "LK,", 3) || !strncmp(s, "QC,", 3);
 
 size_t reserve = telemetry ? 512U : 0U;
 
 if (n >= sizeof(txq) || txFree() < n + reserve) {
  if (txDropped < 65535U) txDropped = (uint16_t)(txDropped + 1U);
  return;
 }
 for (size_t i = 0; i < n; i++) { txq[txH] = s[i]; txH = (uint16_t)((txH + 1U) % sizeof(txq)); }
}
#else
void bleInit() {}
static void bleTxService() {}
void bleSend(const char *s) { Serial.print(s); }   
#endif
bool linkUp() { return bleConnected || serialLink; }
void bleSendf(const char *fmt, ...) {
 if (!linkUp()) return;
 char b[160];
 va_list ap; va_start(ap, fmt);
 vsnprintf(b, sizeof(b) - 2, fmt, ap);
 va_end(ap);
 strcat(b, "\n");
 bleSend(b);
 if (ENABLE_BLE && serialLink) Serial.print(b);
}
void sendRes(uint8_t phase, uint8_t mask) {
 bleSendf("RES,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u", phase, mask,
  resTenths[0], resTenths[1], resTenths[2], resTenths[3],
  resStatus[0], resStatus[1], resStatus[2], resStatus[3]);
}

#if ENABLE_BLE
// Remove every stored BLE bond (used by Factory Reset so old phones must pair again).
static bool bleClearBonds() {
 int n = esp_ble_get_bond_device_num();
 if (n < 0) return false;
 if (n == 0) return true;
 if ((size_t)n > (((size_t)-1) / sizeof(esp_ble_bond_dev_t))) return false;
 esp_ble_bond_dev_t *list = (esp_ble_bond_dev_t *)malloc(sizeof(esp_ble_bond_dev_t) * (size_t)n);
 if (!list) return false;
 int cnt = n;
 bool ok = (esp_ble_get_bond_device_list(&cnt, list) == ESP_OK);
 if (ok && (cnt < 0 || cnt > n)) ok = false;
 if (ok) {
  for (int i = 0; i < cnt; i++) {
   if (esp_ble_remove_bond_device(list[i].bd_addr) != ESP_OK) ok = false;
  }
 }
 free(list);
 return ok;
}
#else
static bool bleClearBonds() { return true; }
#endif

void emergencyStop() {
  bool prepWasActive = testPrepActive;
  bool drainWasActive = washDrainActive;
 
 pumpHardOff();
 digitalWrite(PIN_RAIL, RELAY_OFF);
 resAbort = true;
 injStop();
 injOn = false;
 pumpOfsLock = false;
 testPrepActive = false; testPrepStage = 0; testPrepOwner = PREP_OWNER_NONE;
 // Emergency stop is not a normal stop: never run the 2 s injector-open drain from here.
 testNeedsDrain = false; umNeedsDrain = false; umPumpOn = false;

  // A hard fault during the normal pressure bleed must end it immediately.
  if (drainWasActive) { washDrainFinish(false); return; }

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

static bool bleCycleActive() {
 return injOn || pumpMode != PM_OFF || resBusy || calSessActive() ||
        screen == SCR_RUN || screen == SCR_PAUSE || screen == SCR_UMAX ||
        screen == SCR_QC || screen == SCR_LEAKT || screen == SCR_COIL;
}
static void linkLossTick() {
 if (bleLostEvent) bleLostEvent = false;  
 if (!bleDisconnectGraceActive) return;
 if (bleConnected) { bleDisconnectGraceActive = false; bleDisconnectAt = 0; phoneLostFlag = false; return; }
 if ((uint32_t)(millis() - bleDisconnectAt) < BLE_LOSS_GRACE_MS) return;
 bleDisconnectGraceActive = false;
 bleDisconnectAt = 0;
 if (bleCycleRemoteOwned && bleCycleActive()) {
  phoneLostFlag = true;
  emergencyStop();
 }
 bleCycleRemoteOwned = false;
}
void bleProcess() {
 if (bleProcessing) return; 
 bleProcessing = true;
 if (bleTakeAuthReset()) authClear(AUTH_BLE);
 
 if (bleErrLong) { bleErrLong = (uint8_t)(bleErrLong - 1U); bleSendf("ERR,LONG"); }
 else if (bleErrFull) { bleErrFull = (uint8_t)(bleErrFull - 1U); bleSendf("ERR,QFULL"); }
 #if ENABLE_BLE
 if (txDropped && txFree() > 32) { uint16_t d = txDropped; txDropped = 0; bleSendf("ERR,TXDROP,%u", d); }
 #endif
 for (uint8_t k = 0; k < 2; k++) {
  char tmp[96]; uint8_t src = AUTH_SER; bool haveCommand = false;
  portENTER_CRITICAL(&bleMux);
  if (bleQT != bleQH) {
   strcpy(tmp, bleQ[bleQT].s); src = bleQ[bleQT].src;
   bleQT = (uint8_t)((bleQT + 1U) % 16U);
   haveCommand = true;
  }
  portEXIT_CRITICAL(&bleMux);
  if (!haveCommand) break;
  // A command already popped just before disconnect must not outlive its BLE peer.
  // STOP is always honored, even if the link vanished immediately after it arrived.
  if (src == AUTH_BLE && !bleConnected && strcmp(tmp, "STOP") != 0) continue;
  cmdSrc = src;
  if (src == AUTH_SER && !serialLink) { serialLink = true; if (!bleConnected) telOn = false; }   // only a complete line marks a serial host
  bleCmd(tmp);
 }
 linkLossTick();
 bleProcessing = false;
}
void serialPoll() {
 for (uint8_t budget = 0; budget < 64 && Serial.available(); budget++) {
  char c = (char)Serial.read();
  bleFeedSrc(AUTH_SER, c);
 }
}
static bool calIdle();
static bool idleScr() { return screen == SCR_MAIN || screen == SCR_DONE || screen == SCR_CONFIRM; }
static int8_t testByName(const char *s) {
 if (!strcmp(s, "FULL"))    return TST_FULL;
 if (!strcmp(s, "LEAK"))    return TST_LEAK;
 if (!strcmp(s, "CLEAN"))   return TST_CLEAN;
 if (!strcmp(s, "MANUAL"))  return TST_MANUAL;
 if (!strcmp(s, "ULTRA"))   return TST_ULTRA;
 if (!strcmp(s, "SINGLE"))  return TST_SINGLE;
 return -1;
}
static bool bleSetKey(const char *k, long v) {
 if      (!strcmp(k, "cyl"))    { uint8_t oldCyl = cfg.cyl; cfg.cyl = constrain(v, 1, 4); if (cfg.cyl != oldCyl) cylChanged(); }
 else if (!strcmp(k, "time"))   cfg.timeSec = constrain(v, 10, 600);
 else if (!strcmp(k, "mrpm"))   man.rpm = constrain(v, 300, 6500);
 else if (!strcmp(k, "mpulse")) man.pulse = constrain(v, 500, 20000);
 else if (!strcmp(k, "mtime"))  man.timeSec = constrain(v, 10, 900);
 else if (!strcmp(k, "sinj"))   { sg.inj = constrain(v, 1, cfg.cyl); sg.mask = (uint8_t)(1U << (sg.inj - 1)); }
  else if (!strcmp(k, "smask"))  { sg.mask = (uint8_t)v & (uint8_t)((1U << cfg.cyl) - 1U); if (!sg.mask) return false; for (uint8_t i = 0; i < cfg.cyl; i++) if (sg.mask & (1U << i)) { sg.inj = i + 1; break; } }
 else if (!strcmp(k, "srpm"))   sg.rpm = constrain(v, 300, 6500);
 else if (!strcmp(k, "spulse")) sg.pulse = constrain(v, 500, 20000);
 else if (!strcmp(k, "stime"))  sg.sec = constrain(v, 10, 900);
 else if (!strcmp(k, "utime"))  ultraSec = constrain(v, 10, 1800);
 else if (!strcmp(k, "rmin") || !strcmp(k, "rmax")) return false; // Safety window is fixed at 9.0-17.0 ohm.
 else return false;
 cfgPending = true; cfgPendingAt = millis();   
 dirty = true;
 return true;
}
static bool calIdle() { return !calSessPending() && (idleScr() || (screen == SCR_CAL && calStage == 0)); }

static void sendStatus() {
 uint8_t lvlNow = authLevel(AUTH_BLE); if (!lvlNow) lvlNow = authLevel(AUTH_SER);
 uint16_t fl = (tempOk ? 1U : 0U) | (voltOk ? 2U : 0U) | (pumpCtl ? 4U : 0U) | (tblOk ? 8U : 0U) |
                (lvlNow >= 1 ? 16U : 0U) | (lvlNow >= 2 ? 128U : 0U) | (cs.paused ? 32U : 0U) |
                (pinIsSet() ? 64U : 0U) | (sensorCal.voltageCalibrated ? 256U : 0U) |
                (sensorCal.tempCalibrated ? 512U : 0U) | (pumpManualFallbackActive() ? 1024U : 0U);
 bleSendf("ST,%d,%d,%u,%u,%u,%u,%u", (int)(supplyV * 10.0f + 0.5f), (int)(tempC * 10.0f), (unsigned)(pumpCur * 10.0f + 0.5f), (unsigned)(pumpQ * 10.0f + 0.5f), (unsigned)alarmFlags, (unsigned)fl, (unsigned)screen);
 if (calSessActive()) {
  const CalStepDef &s = calSteps[calMapped()];
  float q = calStepQ(s, supplyV);
  bleSendf("CS,%u,%u,%u,%u,%u,%u,%u,%u,%u,%d,%u,%u,%u", cs.mode, cs.idx, calLimit(), s.rpm, s.pulse, (unsigned)(q * 10.0f + 0.5f), (unsigned)(cs.pct * 10.0f + 0.5f),
   (unsigned)calStabSec(), calWarnMask(), (int)cs.lastDir, cs.paused ? 1 : 0, cs.gn, (calIsDone(calMapped()) ? 1 : 0));
 }
 if (lk.st) bleSendf("LK,%u,%u,%d,%d,%d", lk.st, (unsigned)lkRemainSec(), (int)lk.p1, (int)lk.p2, lk.pass ? 1 : 0);
 if (qc.st) bleSendf("QC,%u,%d,%u,%d,%d", qc.st, (int)qc.reading, (unsigned)cset.pTarget, (int)qc.diff, qc.bad ? 1 : 0);
}
static void sendCset() {
 bleSendf("CSET,%d,%u,%u,%u,%u,%u,%d,%d,%d,%d,%d,%d,%u,%u,%u,%u,%u,%u", (int)(cset.qs * 10.0f + 0.5f), cset.dead[0], cset.dead[1], cset.dead[2], cset.dead[3], cset.dead[4],
  (int)(cset.vref * 10.0f + 0.5f), (int)(cset.tref * 10.0f + 0.5f), (int)(cset.vk * 1000.0f + 0.5f), (int)(cset.tmax * 10.0f + 0.5f),
  (int)(cset.pctMax * 10.0f + 0.5f), (int)(cset.pctMinStart * 10.0f + 0.5f), cset.deadheadSec, cset.pTarget, cset.qcTol, cset.leakLimit, cset.smooth, cset.qcStep);
}

static uint8_t cmdLevel(const char *c) {
 static const char *const l0[] = {"PING", "HELLO", "AUTH", "LOGOUT", "STOP", "LEAKX", "PINSET"};
 static const char *const l1[] = {"STATUS", "TEL", "WATCH", "GETCFG", "SENS", "START", "LIVE", "NEXT", "DIRTY", "PUMPOFS", "SET", "OK", "BACK", "HB", "ACK", "LEAKGO", "LEAKP1", "LEAKP2", "LEAKOK"};
 for (size_t i = 0; i < sizeof(l0) / sizeof(l0[0]); i++) if (!strcmp(c, l0[i])) return 0;
 for (size_t i = 0; i < sizeof(l1) / sizeof(l1[0]); i++) if (!strcmp(c, l1[i])) return 1;
 return 2;
}

static bool cmdArgCountValid(const char *c, int n) {
 struct CmdArity { const char *name; uint8_t minCount, maxCount; };
 static const CmdArity specs[] = {
  {"PING",1,1},{"HELLO",1,1},{"AUTH",2,2},{"PINSET",1,1},{"PINCHG",3,3},
  {"OPPIN",2,2},{"OPPINCLR",1,1},{"LOGOUT",1,1},{"WATCH",2,2},{"STATUS",1,1},
  {"HB",1,1},{"ACK",1,1},{"GETCFG",1,1},{"SET",3,3},{"START",2,2},{"STOP",1,1},
  {"LIVE",3,3},{"NEXT",1,1},{"DIRTY",2,2},{"PUMPOFS",2,2},{"SENS",1,1},
  {"TEL",2,2},{"PUMPCTL",2,2},{"GETCS",1,1},{"SETCS",19,19},{"VCAL",2,2},{"TCAL",2,2},
  {"CALSTART",1,2},{"CALGRID",3,3},{"CALSTOP",1,1},{"CALNEXT",1,1},{"CALPREV",1,1},
  {"CALREPEAT",1,1},{"CALGOTO",2,2},{"CALPCT",2,2},{"CALADJ",2,2},{"CALREC",1,2},
  {"PTS",1,1},{"TBLGET",1,1},{"PTADD",3,5},{"PTSET",4,4},{"PTDEL",2,2},
  {"PTCLR",1,1},{"CALFIN",1,1},{"STP",1,1},{"STPSET",5,5},{"STPADD",4,5},
  {"STPDEL",2,2},{"STPGEN",6,6},{"GRID",1,1},{"GRIDSET",4,4},{"GRIDAX",7,7},
  {"CALFAC",1,1},{"LEAKGO",1,1},{"LEAKP1",2,2},{"LEAKP2",2,2},{"LEAKOK",1,1},
  {"LEAKX",1,1},{"QCSTART",1,1},{"QCP",2,2},{"QCOK",1,1},{"OK",1,1},{"BACK",1,1}
 };
 for (size_t i = 0; i < sizeof(specs) / sizeof(specs[0]); i++) {
  if (!strcmp(c, specs[i].name))
   return n >= specs[i].minCount && n <= specs[i].maxCount;
 }
 return true; 
}
static bool isNum(const char *s) {
 if (*s == '-' || *s == '+') s++;
 if (!*s) return false;
 for (; *s; s++) if (*s < '0' || *s > '9') return false;
 return true;
}
static bool parseLongStrict(const char *s, long &value) {
 if (!isNum(s)) return false;
 errno = 0;
 char *end = nullptr;
 long parsed = strtol(s, &end, 10);
 if (errno == ERANGE || end == s || !end || *end != '\0') return false;
 value = parsed;
 return true;
}
static bool cmdNumericRangesValid(const char *c, int n, const long a[24]) {
#define ARG_IN(i, lo, hi) (a[(i)] >= (long)(lo) && a[(i)] <= (long)(hi))
 if (!strcmp(c, "WATCH") || !strcmp(c, "TEL") || !strcmp(c, "PUMPCTL"))
  return ARG_IN(1, 0, 1);
 if (!strcmp(c, "DIRTY")) return ARG_IN(1, 0, 15);
 if (!strcmp(c, "PUMPOFS")) return ARG_IN(1, -(int)PUMP_OFS_MAX, (int)PUMP_OFS_MAX);
 if (!strcmp(c, "LIVE")) return ARG_IN(1, 300, 6500) && ARG_IN(2, 500, 20000);
 if (!strcmp(c, "VCAL")) return ARG_IN(1, 500, 2000);
  if (!strcmp(c, "TCAL")) return ARG_IN(1, -200, 1000);
 if (!strcmp(c, "CALSTART"))
  return n < 2 || (a[1] >= 0 && a[1] < (long)calNSteps);
 if (!strcmp(c, "CALGRID")) return ARG_IN(1, 0, 2) && ARG_IN(2, 0, 2);
 if (!strcmp(c, "CALGOTO")) return a[1] >= 0 && a[1] < (long)calNSteps;
 if (!strcmp(c, "CALPCT")) return ARG_IN(1, 0, 1000);
 if (!strcmp(c, "CALADJ")) return ARG_IN(1, -1000, 1000);
 if (!strcmp(c, "CALREC")) return n < 2 || ARG_IN(1, 0, 1);
 if (!strcmp(c, "SETCS")) {
  if (!ARG_IN(1, 100, 20000)) return false; // Qstatic ×10: 10..2000 cc/min
  for (int i = 2; i <= 6; i++) if (!ARG_IN(i, 100, 5000)) return false;
  return ARG_IN(7, 60, 180) && ARG_IN(8, -100, 800) &&
         ARG_IN(9, 500, 2000) && ARG_IN(10, 300, 900) &&
         ARG_IN(11, 200, 1000) && ARG_IN(12, 0, 500) &&
         ARG_IN(13, 10, 600) && ARG_IN(14, 10, 1000) &&
         ARG_IN(15, 1, 500) && ARG_IN(16, 1, 500) &&
         ARG_IN(17, 0, 1) && ARG_IN(18, 0, CAL_MAXSTEPS - 1);
 }
 if (!strcmp(c, "PTADD")) {
  if (!ARG_IN(1, 0, 500000) || !ARG_IN(2, 0, 10000)) return false;
  if (n >= 4 && !ARG_IN(3, 0, 255)) return false;
  return n < 5 || ARG_IN(4, 0, 1);
 }
 if (!strcmp(c, "PTSET"))
  return ARG_IN(1, 0, CAL_MAXPTS - 1) && a[1] < (long)calN &&
         ARG_IN(2, 0, 500000) && ARG_IN(3, 0, 10000);
 if (!strcmp(c, "PTDEL"))
  return ARG_IN(1, 0, CAL_MAXPTS - 1) && a[1] < (long)calN;
 if (!strcmp(c, "STPSET"))
  return ARG_IN(1, 1, CAL_MAXSTEPS - 1) && a[1] < (long)calNSteps &&
         ARG_IN(2, 300, 6500) && ARG_IN(3, 500, 20000) && ARG_IN(4, 0, 15);
 if (!strcmp(c, "STPADD"))
  return ARG_IN(1, 300, 6500) && ARG_IN(2, 500, 20000) &&
         ARG_IN(3, 0, 15) && (n < 5 || ARG_IN(4, 0, 1));
 if (!strcmp(c, "STPDEL"))
  return ARG_IN(1, 1, CAL_MAXSTEPS - 1) && a[1] < (long)calNSteps;
 if (!strcmp(c, "STPGEN"))
  return ARG_IN(1, 500, 20000) && ARG_IN(2, 501, 20000) && a[1] < a[2] &&
         ARG_IN(3, 300, 6500) && ARG_IN(4, 300, 6500) && a[3] <= a[4] &&
         ARG_IN(5, 2, CAL_MAXSTEPS - 1);
 if (!strcmp(c, "GRIDSET"))
  return ARG_IN(1, 0, 2) && ARG_IN(2, 0, 2) && ARG_IN(3, 500, 1500);
 if (!strcmp(c, "GRIDAX"))
  return ARG_IN(1, 50, 200) && ARG_IN(2, 50, 200) && ARG_IN(3, 50, 200) &&
         a[1] < a[2] && a[2] < a[3] &&
         ARG_IN(4, -200, 1000) && ARG_IN(5, -200, 1000) && ARG_IN(6, -200, 1000) &&
         a[4] < a[5] && a[5] < a[6];
 if (!strcmp(c, "LEAKP1") || !strcmp(c, "LEAKP2") || !strcmp(c, "QCP"))
  return ARG_IN(1, 0, 1000);
#undef ARG_IN
 return true;
}
void bleCmd(char *line) {
 char *t[24];
 long numericArgs[24] = {0};
 int n = 0; bool tooManyArgs = false;
 for (char *s = strtok(line, ","); s; s = strtok(NULL, ",")) {
  if (n < (int)(sizeof(t) / sizeof(t[0]))) t[n++] = s;
  else { tooManyArgs = true; break; }
 }
 if (tooManyArgs) { bleSendf("ERR,ARG"); return; }
 if (!n) return;
 for (char *p = t[0]; *p; p++) *p = (char)toupper((unsigned char)*p);
 const char *c = t[0];
 if (!cmdArgCountValid(c, n)) { bleSendf("ERR,ARG"); return; }
 uint8_t who = cmdSrc;
 uint8_t need = cmdLevel(c);
 if (resBusy) {   
  static const char *const okBusy[] = {"PING", "HELLO", "AUTH", "LOGOUT", "STOP", "STATUS", "TEL", "WATCH", "HB"};
  bool allowed = false;
  for (size_t i = 0; i < sizeof(okBusy) / sizeof(okBusy[0]); i++) if (!strcmp(c, okBusy[i])) allowed = true;
  if (!allowed) { bleSendf("ERR,BUSY"); return; }
 }
 if (need > 0) {
  if (!authOk(who, need)) { bleSendf(authLevel(who) ? "ERR,PERM" : "ERR,AUTH"); return; }
  authTouch(who);
 }
 {  
  static const char *const textOnly[] = {"AUTH", "PINSET", "PINCHG", "OPPIN", "START"};
  bool textCommand = false;
  for (size_t i = 0; i < sizeof(textOnly) / sizeof(textOnly[0]); i++)
   if (!strcmp(c, textOnly[i])) { textCommand = true; break; }

  for (int i = 1; i < n; i++) {
   if (!strcmp(c, "SET") && i == 1) continue; 
   if (textCommand) continue;
   if (!parseLongStrict(t[i], numericArgs[i])) { bleSendf("ERR,ARG"); return; }
  }
  if (!strcmp(c, "SET") && n >= 3 && !parseLongStrict(t[2], numericArgs[2])) {
   bleSendf("ERR,ARG"); return;
  }
 }
 if (!cmdNumericRangesValid(c, n, numericArgs)) { bleSendf("ERR,RANGE"); return; }
 auto L = [&](int i) -> long { return (i >= 0 && i < n) ? numericArgs[i] : 0L; };
 if (!displayReady) {
  if (!strcmp(c, "STOP")) {
   bleStopPending = false; pumpHardOff(); digitalWrite(PIN_RAIL, RELAY_OFF);
   resAbort = true; injStop(); injOn = false; bleCycleRemoteOwned = false;
   bleSendf("OK"); return;
  }
  static const char *const noDisplayAllowed[] = {"PING", "HELLO", "AUTH", "LOGOUT", "STATUS", "TEL", "WATCH", "HB", "GETCFG", "SENS", "ACK"};
  bool allowed = false;
  for (size_t i = 0; i < sizeof(noDisplayAllowed) / sizeof(noDisplayAllowed[0]); i++) if (!strcmp(c, noDisplayAllowed[i])) { allowed = true; break; }
  if (!allowed) { bleSendf("ERR,DISPLAY"); return; }
 }
 if (!strcmp(c, "PING")) bleSendf("PONG");
 else if (!strcmp(c, "HELLO")) bleSendf("HI,%s,%u,%u,%u,%u,%u", FW_VER, cfg.cyl, pinIsSet(AUTH_TECH) ? 1 : 0, authLevel(who), pinIsSet(AUTH_OP) ? 1 : 0, PROTO_VER);
 else if (!strcmp(c, "AUTH") && n >= 2) {
  if (!pinIsSet(AUTH_TECH)) { bleSendf("ERR,NOPIN"); return; }
  if (bleCycleActive()) { bleSendf("ERR,BUSY"); return; }   // PIN hashing must never run while actuators are active
  uint8_t lv = 0, r = pinTry(t[1], &lv);
  if (r == 0) { authGrant(who, lv); if (who == AUTH_BLE) bleAuthedOnce = true; bleSendf("OK,AUTH,%u", lv); }
  else if (r == 2) bleSendf("ERR,LOCK,%lu", (unsigned long)pinLockLeftSec());
  else bleSendf("ERR,PIN");
 }
 else if (!strcmp(c, "PINSET")) { bleSendf("ERR,LOCAL"); }   
 else if (!strcmp(c, "PINCHG") && n >= 3) {   
  if (!storageMutationAllowed()) { bleSendf("ERR,BUSY"); return; }
  uint8_t lv = 0, r = pinTry(t[1], &lv);
  if (r == 2) bleSendf("ERR,LOCK,%lu", (unsigned long)pinLockLeftSec());
  else if (r != 0 || lv != AUTH_TECH) bleSendf("ERR,PIN");
  else if (!pinValidFormat(t[2], PIN_MIN_TECH)) bleSendf("ERR,FMT");
  else bleSendf(pinStore(t[2], AUTH_TECH) ? "OK" : "ERR,NVS");
 }
 else if (!strcmp(c, "OPPIN") && n >= 2) {
  if (!storageMutationAllowed()) { bleSendf("ERR,BUSY"); return; }
  if (!pinValidFormat(t[1], PIN_MIN_OP)) bleSendf("ERR,FMT");
  else bleSendf(pinStore(t[1], AUTH_OP) ? "OK" : "ERR,NVS");
 }   
 else if (!strcmp(c, "OPPINCLR")) {
  if (!storageMutationAllowed()) { bleSendf("ERR,BUSY"); return; }
  bleSendf(pinClearOp() ? "OK" : "ERR,NVS");
 }
 else if (!strcmp(c, "LOGOUT")) { authClear(who); bleSendf("OK"); }
 else if (!strcmp(c, "WATCH") && n >= 2) { stOn = atoi(t[1]) != 0; bleSendf("OK"); }
 else if (!strcmp(c, "STATUS")) sendStatus();
 else if (!strcmp(c, "HB")) { phoneHbAt = millis(); }
 else if (!strcmp(c, "ACK")) { bleSendf(alarmAckOver() ? "OK" : "ERR,HOT"); }
 else if (!strcmp(c, "GETCFG")) {
  bleSendf("CFG,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u", cfg.cyl, cfg.timeSec, man.rpm, man.pulse, man.timeSec,
   sg.inj, sg.rpm, sg.pulse, sg.sec, ultraSec, pumpCtl ? 1 : 0);
  bleSendf("SGMASK,%u", sg.mask);
  bleSendf("RESRNG,%u,%u", (unsigned)resOkMinT, (unsigned)resOkMaxT);
 }
 else if (!strcmp(c, "SET") && n >= 3) {
  if (!storageMutationAllowed()) { bleSendf("ERR,BUSY"); return; }
  bleSendf(bleSetKey(t[1], L(2)) ? "OK" : "ERR,KEY");
 }
 else if (!strcmp(c, "START") && n >= 2) {
  if (alarmOverLatch) { bleSendf("ERR,HOT"); return; }
  for (char *p = t[1]; *p; p++) *p = (char)toupper((unsigned char)*p);
  if (!storageMutationAllowed()) { bleSendf("ERR,BUSY"); return; }
  if (!strcmp(t[1], "UMAX")) { bool accepted = umaxBegin(who == AUTH_BLE); bleSendf(accepted ? "OK" : "ERR,NOTRUN"); }
  else if (!strcmp(t[1], "RES")) {
   resFromWash = false; bleCycleRemoteOwned = (who == AUTH_BLE);
   if (resStart(0x0F, RES_OWNER_MENU)) bleSendf("OK");
   else { bleCycleRemoteOwned = false; bleSendf("ERR,BUSY"); }
  } else {
   int8_t tt = testByName(t[1]);
   if (tt < 0) { bleSendf("ERR,TEST"); return; }
   curTest = tt;
   if (sg.inj > cfg.cyl) sg.inj = cfg.cyl;
    sg.mask &= (uint8_t)((1U << cfg.cyl) - 1U); if (!sg.mask) sg.mask = (uint8_t)(1U << (sg.inj - 1));
   bool accepted = beginTest(who == AUTH_BLE);
   if (accepted) bleSendf("OK"); else { bleCycleRemoteOwned = false; bleSendf("ERR,NOTRUN"); }
  }
 }
 else if (!strcmp(c, "STOP")) {   
  bleStopPending = false;
  if (washDrainActive) { bleSendf("OK"); return; }
  pumpHardOff();
  digitalWrite(PIN_RAIL, RELAY_OFF);
  if (screen == SCR_COIL) coilCancelRequested = true;
  resAbort = true;
  if (screen == SCR_CAL && calStage == 2) leakCalCancel();
  else if (calSessPending() || (screen == SCR_CAL && calSessActive())) calSessStop();
  else if (screen == SCR_RES) {
   resFromWash = false;
   if (!resBusy) gotoScreen(SCR_MAIN, -1);
  }
  else if (screen == SCR_UMAX) umaxEnd(false);
  else if (screen == SCR_QC) qcEnd();
  else if (screen == SCR_LEAKT) lkEnd();
  else if (screen == SCR_RUN) finishTest(false, testPrepActive ? 0 : millis() - testStart);
  else if (screen == SCR_PAUSE) finishTest(false, lastEl);
  if (!washDrainActive) { injStop(); injOn = false; }
  pumpOfsLock = false;
  bleSendf("OK");
 }
 else if (!strcmp(c, "LIVE") && n >= 3) {
  long r = L(1), p = L(2);
  if (screen == SCR_RUN && curTest == TST_MANUAL) { man.rpm = constrain(r, 300, 6500); man.pulse = constrain(p, 500, 20000); lastSig = 0xFFFFFFFF; }
  else { bleSendf("ERR,NOTRUN"); return; }
  bleSendf("OK");
 }
 else if (!strcmp(c, "NEXT")) { if (screen == SCR_UMAX) { umNext = true; bleSendf("OK"); } else bleSendf("ERR,NOTRUN"); }
 else if (!strcmp(c, "DIRTY") && n >= 2) {
  if (screen == SCR_UMAX && umPhase == UP_ASK) { umDirty = (uint8_t)atoi(t[1]) & 0x0F; umGotDirty = true; bleSendf("OK"); }
  else bleSendf("ERR,NOTRUN");
 }
 else if (!strcmp(c, "PUMPOFS") && n >= 2) {
  if ((screen == SCR_RUN || screen == SCR_UMAX) && !pumpOfsLock) { pumpOfs = (int8_t)constrain(atoi(t[1]), -(int)PUMP_OFS_MAX, (int)PUMP_OFS_MAX); lastSig = 0xFFFFFFFF; bleSendf("OK"); }
  else bleSendf("ERR,NOTRUN");
 }
 else if (!strcmp(c, "SENS")) {
  bleSendf("SENS,%d,%u,%u,%d,%u", (int)(tempC * 10.0f), (unsigned)(supplyV * 10.0f + 0.5f), (unsigned)(pumpCur * 10.0f + 0.5f), (int)pumpOfs, (tblOk ? 3 : 0) | (pumpCtl ? 4 : 0) | (!ENABLE_VOLTAGE_SENSOR ? 8 : 0) | (!ENABLE_LIQUID_TEMP_SENSOR ? 16 : 0));
 }
 else if (!strcmp(c, "TEL") && n >= 2) { telOn = atoi(t[1]) != 0; bleSendf("OK"); }
 else if (!strcmp(c, "PUMPCTL") && n >= 2) {
  if (!storageMutationAllowed()) bleSendf("ERR,BUSY");
  else {
   pumpCtl = L(1) != 0;
   pumpFallbackPct = PUMP_DEF_WORK; pumpOfs = 0;
   if (saveCfg()) bleSendf("OK"); else bleSendf("ERR,NVS");
   dirty = true;
  }
 }
 
 else if (!strcmp(c, "GETCS")) sendCset();
 else if (!strcmp(c, "SETCS") && n >= 19) {
  if (!storageMutationAllowed()) { bleSendf("ERR,BUSY"); return; }
  cset.qs = L(1) / 10.0f;
  for (int i = 0; i < 5; i++) cset.dead[i] = (uint16_t)constrain(L(2 + i), 0, 60000);
  cset.vref = L(7) / 10.0f; cset.tref = L(8) / 10.0f;
  float requestedVk = L(9) / 1000.0f;
  if (fabsf(requestedVk - cset.vk) > 0.0005f) {
   cset.vk = requestedVk;
   sensorCal.voltageScale = requestedVk;
   sensorCal.voltageCalibrated = false; // A technician edit is not a verified meter calibration.
   calSaveSensorCal();
  }
  cset.tmax = L(10) / 10.0f;
  cset.pctMax = L(11) / 10.0f; cset.pctMinStart = L(12) / 10.0f; cset.deadheadSec = (uint16_t)constrain(L(13), 0, 60000);
  cset.pTarget = (uint16_t)constrain(L(14), 0, 60000); cset.qcTol = (uint16_t)constrain(L(15), 0, 60000); cset.leakLimit = (uint16_t)constrain(L(16), 0, 60000);
  cset.smooth = L(17) ? 1 : 0; cset.qcStep = (uint8_t)constrain(L(18), 0, 255);
  calSaveSet(); calRebuildTable(); blobFlushTick(); bleSendf("OK"); sendCset();
 }
 else if (!strcmp(c, "VCAL") && n >= 2) {   
  if (!storageMutationAllowed()) { bleSendf("ERR,BUSY"); return; }
#if ENABLE_VOLTAGE_SENSOR
  float meas = L(1) / 100.0f;
  float oldScale = sensorCal.voltageCalibrated ? sensorCal.voltageScale : cset.vk;
  float raw = supplyV / oldScale;
  if (!voltOk || meas < 5.0f || meas > 20.0f || raw < 1.0f) bleSendf("ERR,SENSOR");
  else {
   sensorCal.voltageScale = constrain(meas / raw, 0.5f, 2.0f);
   sensorCal.voltageCalibrated = true;
   cset.vk = sensorCal.voltageScale;
   calSaveSet(); calSaveSensorCal(); blobFlushTick();
   bleSendf("OK,%d", (int)(cset.vk * 1000.0f + 0.5f));
  }
#else
  bleSendf("ERR,SENSOR");
#endif
 }
 else if (!strcmp(c, "TCAL") && n >= 2) {   
  if (!storageMutationAllowed()) { bleSendf("ERR,BUSY"); return; }
#if ENABLE_LIQUID_TEMP_SENSOR
  float referenceC = L(1) / 10.0f;
  float offset = referenceC - tempRawC;
  if (!tempOk) bleSendf("ERR,SENSOR");
  else if (!tempStable()) bleSendf("ERR,UNSTABLE");
  else if (!isfinite(offset) || offset < -20.0f || offset > 20.0f) bleSendf("ERR,RANGE");
  else {
   sensorCal.tempOffsetC = offset;
   sensorCal.tempCalibrated = true;
   calSaveSensorCal(); blobFlushTick();
   tempC = tempRawC + sensorCal.tempOffsetC;
   bleSendf("OK,%d", (int)lroundf(sensorCal.tempOffsetC * 10.0f));
  }
#else
  bleSendf("ERR,SENSOR");
#endif
 }
 
 else if (!strcmp(c, "CALSTART")) {
  if (!(calIdle() || calSessActive())) { bleSendf("ERR,BUSY"); return; }
  if (calSessActive()) calSessStop();
  bool started = calSessBegin(CM_MAIN, n >= 2 ? (uint8_t)L(1) : calCur, 0, 0, 1); bleCycleRemoteOwned = started && (who == AUTH_BLE); bleSendf(started ? "OK" : "ERR,NA");
 }
 else if (!strcmp(c, "CALGRID") && n >= 3) {
  if (!(calIdle() || calSessActive())) { bleSendf("ERR,BUSY"); return; }
  if (calSessActive()) calSessStop();
  bool started = calSessBegin(CM_GRID, 0, (uint8_t)L(1), (uint8_t)L(2), 1); bleCycleRemoteOwned = started && (who == AUTH_BLE); bleSendf(started ? "OK" : "ERR,NA");
 }
 else if (!strcmp(c, "CALSTOP")) { if (calSessActive() || calSessPending()) calSessStop(); bleSendf("OK"); }
 else if (!strcmp(c, "CALNEXT"))   bleSendf(calNext(1) ? "OK" : "ERR,NA");
 else if (!strcmp(c, "CALPREV"))   bleSendf(calPrev(1) ? "OK" : "ERR,NA");
 else if (!strcmp(c, "CALREPEAT")) bleSendf(calRepeat(1) ? "OK" : "ERR,NA");
 else if (!strcmp(c, "CALGOTO") && n >= 2) bleSendf(calJump((uint8_t)L(1), 1) ? "OK" : "ERR,NA");
 else if ((!strcmp(c, "CALPCT") || !strcmp(c, "CALADJ")) && n >= 2) {
  if (!calSessActive()) { bleSendf("ERR,NOTRUN"); return; }
  if (cs.paused) { bleSendf("ERR,PAUSED"); return; }   
  if (!strcmp(c, "CALPCT")) calSetAbs(L(1) / 10.0f, 1); else calAdjust(L(1) / 10.0f, 1);   
  phoneHbAt = millis(); bleSendf("OK");
 }
 else if (!strcmp(c, "CALREC")) {
  uint8_t rc = calRecord(n >= 2 && L(1) != 0);
  if (rc == RC_OK) bleSendf("OK"); else bleSendf("ERR,REC,%u", rc);
 }
 
 else if (!strcmp(c, "PTS")) {
  for (uint8_t i = 0; i < calN; i++) bleSendf("PT,%u,%ld,%ld,%u,%u,%u,%u", i, lroundf(calPts[i].q * 100.0f), lroundf(calPts[i].pct * 100.0f), calPts[i].v10, calPts[i].step, calPts[i].w, calPts[i].n);
  bleSendf("PTS_END,%u", calN);
 }
 else if (!strcmp(c, "TBLGET")) {
  if (!tblOk) { bleSendf("TBL_END,0,0"); return; }
  for (int i = 0; i < 64; i++) { int k = i * (TBL_N - 1) / 63; float q = tblQ0 + (tblQ1 - tblQ0) * k / (float)(TBL_N - 1); bleSendf("TB,%d,%ld,%ld", i, lroundf(q * 100.0f), lroundf(tblPct[k] * 100.0f)); }
  bleSendf("TBL_END,64,1");
 }
 else if (!strcmp(c, "PTADD") && n >= 3) {   // PTADD,q×100,pct×100[,v10[,bulk]]
  if (!storageMutationAllowed()) { bleSendf("ERR,BUSY"); return; }
  float q = L(1) / 100.0f, p = L(2) / 100.0f;
  if (q < 0 || q > 5000 || p < 0 || p > 100) { bleSendf("ERR,RANGE"); return; }
  if (!calAddPoint(q, p, (uint8_t)(n >= 4 ? L(3) : 0), 255)) { bleSendf("ERR,FULL"); return; }
  if (!(n >= 5 && L(4))) { calRebuildTable(); calSavePts(); }
  bleSendf("OK");
 }
 else if (!strcmp(c, "PTSET") && n >= 4) {
  int i = (int)L(1);
  if (!storageMutationAllowed()) { bleSendf("ERR,BUSY"); return; }
  if (i < 0 || i >= calN) { bleSendf("ERR,RANGE"); return; }
  calPts[i].q = L(2) / 100.0f; calPts[i].pct = constrain(L(3) / 100.0f, 0.0f, 100.0f); calPts[i].w = 1; calPts[i].step = 255;
  calCommitPoints(); bleSendf("OK");
 }
 else if (!strcmp(c, "PTDEL") && n >= 2) {
  int i = (int)L(1);
  if (!storageMutationAllowed()) { bleSendf("ERR,BUSY"); return; }
  if (i < 0 || i >= calN) { bleSendf("ERR,RANGE"); return; }
  calDelPoint((uint8_t)i); calCommitPoints(); bleSendf("OK");
 }
 else if (!strcmp(c, "PTCLR")) {
  if (!storageMutationAllowed()) { bleSendf("ERR,BUSY"); return; }
  calN = 0; memset(calDone, 0, sizeof(calDone)); calCommitPoints(); calSaveSteps(); bleSendf("OK");
 }
 else if (!strcmp(c, "CALFIN")) {
  if (!storageMutationAllowed()) { bleSendf("ERR,BUSY"); return; }
  calNormalize(); calRebuildTable(); calSavePts(); calSaveSteps(); calSaveGrid(); bleSendf("OK");
 }
 
 else if (!strcmp(c, "STP")) {
  for (uint8_t i = 0; i < calNSteps; i++) bleSendf("SP,%u,%u,%u,%u,%u", i, calSteps[i].rpm, calSteps[i].pulse, calSteps[i].mask, calIsDone(i) ? 1 : 0);
  bleSendf("STP_END,%u,%u", calNSteps, calCur);
 }
 else if (!strcmp(c, "STPSET") && n >= 5) {
  if (!storageMutationAllowed()) { bleSendf("ERR,BUSY"); return; }
  if (calStepSet((uint8_t)L(1), (uint16_t)L(2), (uint16_t)L(3), (uint8_t)L(4))) { calSaveSteps(); bleSendf("OK"); } else bleSendf("ERR,RANGE");
 }
 else if (!strcmp(c, "STPADD") && n >= 4) {
  if (!storageMutationAllowed()) { bleSendf("ERR,BUSY"); return; }
  if (calStepAdd((uint16_t)L(1), (uint16_t)L(2), (uint8_t)L(3))) { if (!(n >= 5 && L(4))) calSaveSteps(); bleSendf("OK"); } else bleSendf("ERR,FULL");
 }
 else if (!strcmp(c, "STPDEL") && n >= 2) {
  if (!storageMutationAllowed()) { bleSendf("ERR,BUSY"); return; }
  if (calStepDel((uint8_t)L(1))) { calSaveSteps(); calSavePts(); calRebuildTable(); bleSendf("OK"); } else bleSendf("ERR,RANGE");
 }
 else if (!strcmp(c, "STPGEN") && n >= 6) {   
  if (!storageMutationAllowed()) { bleSendf("ERR,BUSY"); return; }
  if (L(1) < 500 || L(2) > 20000 || L(1) >= L(2) || L(3) < 300 || L(4) > 6500 || L(3) > L(4) || L(5) < 2 || L(5) > CAL_MAXSTEPS - 1) { bleSendf("ERR,RANGE"); return; }
  calAutoGen((uint16_t)L(1), (uint16_t)L(2), (uint16_t)L(3), (uint16_t)L(4), (uint8_t)L(5));
  for (uint8_t i = 0; i < calN; i++) calPts[i].step = 255;
  calSaveSteps(); calSavePts(); bleSendf("OK,%u", calNSteps);
 }
 
 else if (!strcmp(c, "GRID")) {
  bleSendf("GA,%d,%d,%d,%d,%d,%d", (int)lroundf(grid.vAx[0] * 10), (int)lroundf(grid.vAx[1] * 10), (int)lroundf(grid.vAx[2] * 10), (int)lroundf(grid.tAx[0] * 10), (int)lroundf(grid.tAx[1] * 10), (int)lroundf(grid.tAx[2] * 10));
  for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) bleSendf("GF,%d,%d,%ld,%d", i, j, lroundf(grid.f[i][j] * 1000.0f), (grid.filled >> (i * 3 + j)) & 1);
  bleSendf("GRID_END");
 }
 else if (!strcmp(c, "GRIDSET") && n >= 4) {
  int i = (int)L(1), j = (int)L(2);
  if (!storageMutationAllowed()) { bleSendf("ERR,BUSY"); return; }
  if (i < 0 || i > 2 || j < 0 || j > 2 || L(3) < 500 || L(3) > 1500) { bleSendf("ERR,RANGE"); return; }
  grid.f[i][j] = L(3) / 1000.0f; grid.filled |= (uint16_t)(1 << (i * 3 + j)); calSaveGrid(); bleSendf("OK");
 }
 else if (!strcmp(c, "GRIDAX") && n >= 7) {
  if (!storageMutationAllowed()) { bleSendf("ERR,BUSY"); return; }
  float v[3] = {L(1) / 10.0f, L(2) / 10.0f, L(3) / 10.0f}, tt[3] = {L(4) / 10.0f, L(5) / 10.0f, L(6) / 10.0f};
  if (!(v[0] < v[1] && v[1] < v[2] && tt[0] < tt[1] && tt[1] < tt[2]) || v[0] < 5 || v[2] > 20 || tt[0] < -20 || tt[2] > 100) { bleSendf("ERR,RANGE"); return; }
  for (int i = 0; i < 3; i++) { grid.vAx[i] = v[i]; grid.tAx[i] = tt[i]; }
  calSaveGrid(); bleSendf("OK");
 }
 else if (!strcmp(c, "CALFAC")) {   
  if (!factoryResetAllowed()) bleSendf("ERR,BUSY");
  else {
   bool cOk = calFactoryReset(); bool pOk = authFactoryClear(); bool bOk = bleClearBonds();
   if (!cOk) calSettingsValid = false;
   if (!pOk) authStorageFault = true;
   bleSendf((cOk && pOk && bOk) ? "OK" : "ERR,NVS");
  }
 }
 
 else if (!strcmp(c, "LEAKGO") || !strcmp(c, "LEAKP1") || !strcmp(c, "LEAKP2")) bleSendf("ERR,DISABLED");
 else if (!strcmp(c, "LEAKOK")) { if (screen == SCR_RUN && curTest == TST_LEAK) { blePressOK = true; bleSendf("OK"); } else bleSendf("ERR,NOTRUN"); }
 else if (!strcmp(c, "LEAKX")) { if (screen == SCR_RUN && curTest == TST_LEAK) { finishTest(false, millis() - testStart); bleSendf("OK"); } else bleSendf("ERR,NOTRUN"); }
 else if (!strcmp(c, "QCSTART")) { if (!calIdle()) bleSendf("ERR,BUSY"); else { bool started = qcBegin(); bleCycleRemoteOwned = started && (who == AUTH_BLE); bleSendf(started ? "OK" : "ERR,NOCAL"); } }
 else if (!strcmp(c, "QCP") && n >= 2) { if (screen == SCR_QC) { qcSetReading((int)L(1)); bleSendf("OK"); } else bleSendf("ERR,NOTRUN"); }
 else if (!strcmp(c, "QCOK")) { if (screen == SCR_QC) { qcOk(); bleSendf("OK"); } else bleSendf("ERR,NOTRUN"); }
 else if (!strcmp(c, "OK") || !strcmp(c, "BACK")) {   
  const uint16_t okScreens = (uint16_t)((1u << SCR_CONFIRM) | (1u << SCR_RES) | (1u << SCR_RUN) | (1u << SCR_PAUSE) | (1u << SCR_DONE) | (1u << SCR_UMAX) | (1u << SCR_QC) | (1u << SCR_LEAKT));
  if (!((okScreens >> screen) & 1)) { bleSendf("ERR,SCREEN"); return; }
  if (c[0] == 'O') blePressOK = true; else blePressBack = true;
  bleSendf("OK");
 }

 else bleSendf("ERR,CMD");
}
void bleTick() {
 bleTxService();
#if ENABLE_BLE
 if (bleNeedAdv && millis() - bleDiscAt > 500) { bleNeedAdv = false; BLEDevice::startAdvertising(); }
 
 if (bleConnected && !bleAuthedOnce && bleServer && millis() - bleConnAt > UNAUTH_CONN_MS) { bleServer->disconnect(bleServer->getConnId()); bleConnAt = millis(); }
#endif
 if (!linkUp()) return;
 if (!authOk(AUTH_BLE, 1) && !authOk(AUTH_SER, 1)) return;   
 uint32_t now = millis();
 static uint32_t stLast = 0;
 if (stOn && now - stLast >= 500) { stLast = now; sendStatus(); }
 if (!telOn || now - telLastSend < 300) return;
 telLastSend = now;
 bool inj = (screen == SCR_RUN || screen == SCR_UMAX) && injOn;
 bleSendf("T,%u,%u,%u,%lu,%lu,%lu,%u,%u,%d,%d,%u", screen, curTest, umPhase,
  (unsigned long)(inj ? g_rpm : 0), (unsigned long)(inj ? g_pulseUs : 0), (unsigned long)telRemain, g_mask,
  (unsigned)(pumpCur * 10.0f + 0.5f), (int)pumpOfs, (int)(tempC * 10.0f), (unsigned)(supplyV * 10.0f + 0.5f));
}
