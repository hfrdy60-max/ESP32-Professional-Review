#!/usr/bin/env python3
"""Static regression guards for INJECTOR PRO stage 1.

These checks verify source-level invariants only. They are not substitutes for
ESP32 hardware tests, oscilloscope measurements, ADC calibration, or load tests.
"""
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]

def read(name: str) -> str:
    path = ROOT / name
    if not path.is_file():
        raise AssertionError(f"Required source file missing: {path}")
    return path.read_text(encoding="utf-8")

def need(condition: bool, message: str) -> None:
    if not condition:
        raise AssertionError(message)

config = read("config.h")
ui = read("ui.h")
ble = read("ble.h")
pump = read("pump.h")
cal = read("calibration.h")
storage = read("storage.h")
main = read("INJECTOR_PRO_4.0.ino")

# Resistance measurement must be the non-blocking state machine and preserve
# the accepted 100 ms dwell / 9..17 ohm permit window.
need("RES_DWELL_MS = 100" in config, "Resistance dwell must remain 100 ms.")
need("tenths >= 90 && tenths <= 170" in config,
     "Only 9.0..17.0 ohm injectors may be classified healthy.")
need("bool resStart(" in ui and "void resTick()" in ui and "bool resCancel(" in ui,
     "Non-blocking resistance state-machine API is incomplete.")
need("runResistanceMask" not in ui + config + pump + main + ble + cal + storage,
     "Legacy blocking runResistanceMask() is still present in active firmware.")
need("runResistance(" not in ui + config + pump + main + ble + cal + storage,
     "Legacy blocking runResistance() is still present in active firmware.")
res_tick = ui.split("void resTick()", 1)[1].split("void renderCurrent()", 1)[0]
need("delay(" not in res_tick, "resTick() must not contain delay().")
need("RES_SESSION_TIMEOUT_MS" in res_tick and "RES_CHANNEL_TIMEOUT_MS" in res_tick,
     "Resistance engine must retain bounded session and per-channel timeouts.")

# Leak test is deliberately not allowed to run a new resistance measurement.
begin_test = ui.split("bool beginTest(bool remote = false)", 1)[1].split("void pauseRun(", 1)[0]
leak_branch = begin_test.split("if (!resStart(", 1)[0]
need("curTest == TST_LEAK" in leak_branch and "resStart(" not in leak_branch,
     "Leak-test entry must use previous resistance approval, not resStart().")

# BLE command contract: every implemented command has explicit arity metadata.
handlers = set()
for part in ble.split('!strcmp(c, "')[1:]:
    command = part.split('"', 1)[0]
    if command and command.replace("_", "").isalnum():
        handlers.add(command)
arity_start = "static const CmdArity specs[] = {"
need(arity_start in ble, "BLE command arity table is missing.")
arity_block = ble.split(arity_start, 1)[1].split("\n };", 1)[0]
arity = set()
for part in arity_block.split('{"')[1:]:
    command = part.split('"', 1)[0]
    if command:
        arity.add(command)
need(handlers == arity,
     f"BLE arity table mismatch; missing={sorted(handlers-arity)}, "
     f"unused={sorted(arity-handlers)}.")
need("parseLongStrict(" in ble and "errno == ERANGE" in ble,
     "Strict numeric parsing and overflow detection are required.")
need("cmdNumericRangesValid(c, n, numericArgs)" in ble,
     "Per-command numeric range validation must run before handlers.")
need(ble.index("cmdNumericRangesValid(c, n, numericArgs)") < ble.index("auto L ="),
     "Numeric validation must happen before handlers access parsed arguments.")
need("bleDropQueuedSourceExceptStop(AUTH_BLE)" in ble,
     "BLE disconnect must clear stale commands from the disconnected peer.")
need('if (isStop) bleStopPending = true' in ble and "bleQT = bleQH" in ble,
     "STOP must be latched immediately and take queue priority.")
need("txq[8192]" in ble and "ERR,TXDROP" in ble,
     "BLE TX queue/drop reporting contract is missing.")
need("static volatile bool txPending = false" in ble and
     "txPendingNext" in ble and "TX_NOTIFY_TIMEOUT_MS" in ble,
     "BLE notifications must use an asynchronous in-flight state with a bounded timeout.")
need("bleTx->notify();" in ble and "if (txStatusSeen && txStatusCode" not in ble,
     "BLE TX must not assume the notify callback completes synchronously.")
tx_service = ble.split("static void bleTxService()", 1)[1].split("void bleSend(const char *s)", 1)[0]
need("txPendingAt" in tx_service and "TX_NOTIFY_TIMEOUT_MS" in tx_service and
     "txPending = true" in tx_service,
     "BLE TX pending notifications must be retried/dropped only after callback or timeout.")
need("while (true)" not in tx_service,
     "BLE TX service must not contain an unbounded wait loop.")
need("resBusy" in ble and '"ERR,BUSY"' in ble,
     "Commands outside the safe allowlist must be rejected during resistance dwell.")
set_handler = ble.split('else if (!strcmp(c, "SET")', 1)[1].split("else if", 1)[0]
need("storageMutationAllowed()" in set_handler,
     "BLE configuration updates must use the full device-idle gate.")
for command in ('PINCHG', 'OPPIN', 'OPPINCLR'):
    section = ble.split('else if (!strcmp(c, "' + command + '")', 1)[1].split("else if", 1)[0]
    need("storageMutationAllowed()" in section,
         f"{command} NVS writes must use the full device-idle gate.")

# RMT must have a bounded stop path and fail-closed handling.
need("if (!injRmtCoreReady || injRmtFault)" in pump and
     "pumpHardOff();" in pump.split("void injStart()", 1)[1].split("void injStop()", 1)[0],
     "Injector start must fail closed if the RMT engine is unavailable or faulted.")
start_block = pump.split("bool startBlocked()", 1)[1]
need("!injRmtCoreReady || injRmtFault" in start_block,
     "Fuel-rail operations must be blocked when RMT is unavailable.")
need("INJ_RMT_STOP_TIMEOUT_MS = 100" in pump,
     "RMT stop timeout must remain bounded at 100 ms.")
need("remainingMs = elapsed >= INJ_RMT_STOP_TIMEOUT_MS" in pump,
     "All RMT channels must share one global stop deadline.")
need("rmt_tx_wait_all_done(channel, 0)" in pump,
     "RMT timer callback must not block waiting for a previous transaction.")
need("injRmtReconfiguring" in pump and "injRmtFault" in pump,
     "RMT reconfiguration/fault guards are missing.")
need("injPulseCallbacksActive" in pump and "injPulseCallbackBusy" not in pump and
     "bool busy = (injPulseCallbacksActive != 0)" in pump,
     "RMT shutdown must wait for all concurrent channel callbacks, not a shared boolean.")
need("while (true)" in pump and "INJ_RMT_STOP_TIMEOUT_MS" in pump,
     "RMT wait loop must retain its explicit timeout.")
need("digitalWrite(INJ_PINS[k], LOW)" in pump,
     "RMT failure path must drive injector outputs LOW.")

# Board-specific pin and leak-test contract.
need("#define ENABLE_VOLTAGE_SENSOR 1" in config and
     "#define ENABLE_LIQUID_TEMP_SENSOR 0" in config and "#define CAL_STRICT 1" in config,
     "Rev4 must enable the fitted voltage divider, keep the unfitted NTC disabled, and retain the 30-second settle requirement.")
need("!ENABLE_VOLTAGE_SENSOR && !ENABLE_LIQUID_TEMP_SENSOR" in cal and
     "return (CAL_STRICT ||" in cal and "CAL_SETTLE_MS" in cal,
     "Calibration must retain the required 30-second settling period when optional sensors are disabled.")
need("No temperature protection is available" in pump and "V_MAX_VALID" in pump + config,
     "Firmware must disclose the missing thermal cutoff and enforce a bounded voltage-sensor range.")
need("LEAK_PUMP_ON_MS = 30000" in config and "LEAK_PUMP_OFF_MS = 60000" in config and
     "LEAK_TOTAL_MS = LEAK_PUMP_ON_MS + LEAK_PUMP_OFF_MS" in config,
     "Standalone leak test must run 30 seconds pump-on, then 60 seconds pump-off.")
need("PIN_BACK = 33, PIN_OK = 4" in config and
     "PIN_RAIL = 23" in config,
     "Boot-sensitive GPIO5/GPIO15 must not drive BACK or the rail relay.")
need("PIN_BACK = 5" not in config and "PIN_RAIL = 15" not in config,
     "A strap pin is still assigned to a safety-critical output or button.")

# Safety sequence / state machines.
need("TEST_PREP_PUMP_MS = 1000" in config and
     "TEST_PREP_OPEN_MS = 2000" in config,
     "Fuel-rail pre-sequence must remain 1 s pump + 2 s injector opening.")
need("pumpPrepFullDuty" in pump and
     "else if (pumpPrepFullDuty) { target = 100.0f; pumpCur = 100.0f; }" in pump and
     "pumpPrepFullDuty = true" in ui,
     "Fuel-rail prime must reach full commanded pump duty immediately without bypassing shutdown interlocks.")
need("washDrainTick" in ui and ">= 2000U" in ui,
     "Final rail-pressure drain phase must remain time-bounded at 2 s.")
drain_start = ui.split("bool washDrainStart(", 1)[1].split("void washDrainFinish(", 1)[0]
need("((1U << cfg.cyl) - 1U) & injEnMask" in drain_start,
     "Final rail bleed must open every resistance-approved injector, not only the last test mask.")
need("void emergencyStop()" in ble and
     ble.index("pumpHardOff();", ble.index("void emergencyStop()")) <
     ble.index("injStop();", ble.index("void emergencyStop()")),
     "Emergency stop must turn off pump/rail before injector cleanup.")

# NVS blobs must validate exact size, signature and CRC before copying payload.
need("h->magic == CAL_MAGIC" in storage and
     "h->len == len" in storage and
     "h->crc == crc16" in storage,
     "NVS blob signature/length/CRC validation is incomplete.")
need("len > BLOB_PENDING_BYTES" in storage and
     "BLOB_PENDING_SLOTS = 4" in storage,
     "NVS pending-blob queue bounds are missing.")
need("blobRetryAt" in storage and "now + 2000UL" in storage,
     "Failed NVS blob writes must use delayed retry, not retry every loop.")
need('if (!calPrefs.begin("injcal3", false)) {' in storage and
     "blobLastReadCorrupt = true; blobSaveFault = true; return false;" in storage,
     "NVS read path must reject namespace-open failure and latch the storage fault.")
need("bool saveCfg()" in storage and "cfgSaveFault = !ok" in storage,
     "Operating settings must report NVS write failures.")
need("pumpLastRetryAt" in storage and "now + 2000UL" in storage,
     "Failed last-pump-setting writes must use delayed retry.")
need("size_t wrote = secPrefs.putBytes" in storage and
     "if (wrote != sizeof(candidate)) return false;" in storage,
     "PIN changes must be committed to NVS before RAM state is updated.")
need("bool pinClearOp()" in storage and
     "if (wrote != sizeof(cleared)) return false;" in storage,
     "PIN clearing must verify the NVS write.")
need("bool saveLeak5BarCalibration(float requestedDuty)" in storage and
     'prefs.putBool("l5ok", false)' in storage and
     'prefs.putBool("l5ok", true)' in storage,
     "Leak calibration must invalidate the old record before committing a new value.")
need("if (!saveLeak5BarCalibration(pumpManualPct))" in ui,
     "UI must stay in calibration when leak-calibration storage fails.")
need("cfgSaveFault=%u blobSaveFault=%u" in main,
     "Periodic diagnostics must expose NVS persistence faults.")
factory = storage.split("bool calFactoryReset()", 1)[1].split("// ===================== رمز", 1)[0]
need("memset(blobPending, 0, sizeof(blobPending))" in factory and
     factory.index("memset(blobPending, 0, sizeof(blobPending))") < factory.index('calPrefs.begin("injcal3", false)'),
     "Factory reset must discard deferred calibration writes before clearing NVS.")
need("bool calFactoryReset()" in storage and "return calClearOk && leakFlagOk;" in factory,
     "Factory reset must verify both NVS namespaces and return its result.")
need("bool calOk = calFactoryReset()" in main and "bool pinOk = authFactoryClear()" in main and
     "facMessageOk = calOk && pinOk" in main and "facMessageOk ? NB_CLRD : NB_CLRQ" in ui,
     "Local factory reset must clear both calibration and PINs and report NVS failures.")
need("authFactoryClear()" in ble and "calFactoryReset()" in ble and "ERR,NVS" in ble,
     "BLE factory reset must clear PINs as well as calibration and report NVS failures.")
need("bool storageMutationAllowed()" in ui and
     "!testPrepActive && !washDrainActive && !umPumpOn" in ui and
     "pumpMode == PM_OFF" in ui,
     "NVS mutations must be blocked while any pump/injector operation is active.")
for command in ("PINCHG", "OPPIN", "OPPINCLR", "SET", "PUMPCTL"):
    segment = ble.split('else if (!strcmp(c, "' + command + '")', 1)[1].split("else if", 1)[0]
    need("storageMutationAllowed()" in segment,
         f"BLE {command} must use the full device-idle gate.")
need("factoryResetAllowed()" in ble and "bool factoryResetAllowed()" in ui,
     "BLE factory reset must require a safe screen and fully idle device.")
need("bool calSettingsValid = true" in storage and
     "if (!calSettingsValid) return false;" in cal,
     "Invalid persisted calibration settings must block main operation.")
need("char ts[8], vs[16], sb[32];" in ui,
     "Voltage display buffer must be large enough for the formatted value.")
need("calGridDataValid" in storage and "pointsValid" in storage and
     "stepsValid" in storage and "blobLastReadCorrupt" in storage,
     "Calibration blob recovery must validate semantic data, not only CRC.")
need("bool saveCfg()" in storage and "cfgSaveFault = !ok" in storage,
     "Configuration writes must check and expose NVS write results.")
load_cfg = storage.split("void loadCfg()", 1)[1].split("bool saveCfg()", 1)[0]
need('if (!prefs.begin("inj", false))' in load_cfg and
     "isfinite(storedPumpDuty)" in load_cfg and
     "isfinite(storedLeakDuty)" in load_cfg,
     "Boot must reject unavailable NVS and invalid persisted pump/leak duties.")
auth_load = storage.split("static void authLoadOne", 1)[1].split("void authLoad()", 1)[0]
need('if (!secPrefs.begin("injsec", false))' in auth_load and
     "b.set = 1" in auth_load and "storedLen == sizeof(AuthLegacyBlob)" in auth_load and
     "storedLen == sizeof(AuthBlob)" in auth_load,
     "Corrupt PIN records must fail closed while allowing legacy PIN migration.")
need("bool authStorageFault = false" in storage and
     "authStorageFault=%u" in main,
     "PIN storage faults must be visible in device diagnostics.")


# Finalized behavior guards (stages 2-5).
launch_test = ui.split("bool launchTest()", 1)[1].split("bool beginTest(bool remote = false)", 1)[0]
need("curTest == TST_LEAK" in launch_test and "testTotal = LEAK_TOTAL_MS" in launch_test and
     "curTest == TST_CLEAN || curTest == TST_LEAK" in launch_test,
     "Leak test must use its dedicated 90-second cycle and only the specified wash modes may purge.")

res_tick = ui.split("void resTick()", 1)[1].split("void renderCurrent()", 1)[0]
need("resSampleSumMv += sampleMv" in res_tick and "resSampleCount" in res_tick,
     "Resistance readings must be averaged from samples taken within the dwell window.")
need("RES_PHASE_FINAL" not in ui and "RES_FINAL_SAMPLE_INTERVAL_MS" not in config + ui,
     "Legacy post-dwell sampling must not extend injector activation beyond 100 ms.")
need(res_tick.index("digitalWrite(INJ_PINS[resChannel], LOW)") <
     res_tick.index("resStatus[resChannel] = classify"),
     "Resistance output must be switched off before final classification.")
need("RES_DWELL_MS = 100" in config and "tenths >= 90 && tenths <= 170" in config,
     "The 100 ms / 9..17 ohm injector permit policy must remain unchanged.")

prep_start = ui.split("bool testPrepStart(", 1)[1].split("// تکرار خودکار دکمه", 1)[0]
need("owner != PREP_OWNER_TEST" in prep_start and "!injRmtCoreReady" in prep_start and
     "!pumpPwmReady" in prep_start and "testPrepActive || washDrainActive || resBusy" in prep_start,
     "Rail preparation must reject invalid owners, active phases, and failed drivers.")
prep_tick = ui.split("bool testPrepTick(bool back)", 1)[1].split("void umGoto(", 1)[0]
need("bleStopPending" in prep_tick and "!injRmtCoreReady" in prep_tick and
     "pumpHardOff()" in prep_tick,
     "Rail preparation must abort on STOP, RMT, or pump-driver faults.")
drain_start = ui.split("bool washDrainStart(", 1)[1].split("void washDrainFinish(", 1)[0]
need("!injRmtCoreReady" in drain_start and "washDrainActive || testPrepActive || resBusy" in drain_start and
     "resStatus[i] == RS_OK" in drain_start and "resTenths[i] >= 90 && resTenths[i] <= 170" in drain_start,
     "Final rail bleed must require every selected injector to have a current healthy resistance approval.")
drain_tick = ui.split("void washDrainTick(", 1)[1].split("bool testPrepStart(", 1)[0]
need("bleStopPending" in drain_tick and "!injRmtCoreReady" in drain_tick and ">= 2000U" in drain_tick,
     "Final rail bleed must be time-bounded and abort on STOP/RMT faults.")
need("TEST_PREP_PUMP_MS = 1000" in config and "TEST_PREP_OPEN_MS = 2000" in config,
     "The shared fuel-rail preparation must remain 1 second pump + 2 seconds injector opening.")
need("pumpPrepFullDuty" in pump and "float cap = cset.pctMax / 100.0f" in pump and
     "if (duty > cap) duty = cap" in pump,
     "Prime command must retain the configured hardware PWM ceiling.")

coil = ui.split("static const uint32_t COIL_TEST_STAGE_MS", 1)[1].split("void launchTest()", 1)[0]
need("resStatus[i] == RS_OK" in coil and "resTenths[i] >= 90 && resTenths[i] <= 170" in coil,
     "Coil test must pulse only injectors with an approved resistance.")
need("coilPulseStart(coilTaskMask, 16000, 40, 3000)" in coil and
     "coilPulseStart(coilTaskMask, 18000, 60, 4000)" in coil and
     "coilPulseStart(coilTaskMask, 19200, 80, 5000)" in coil and
     "= 10000" in coil and "COIL_SETTLE_MS = 250" in coil,
     "Coil test must run the 10-second 40/60/80% stages at the approved RPM/pulse pairs.")
need("coilTaskStage == 0" in coil and "coilTaskStage == 1" in coil and
     "coilTaskStage == 3 || coilTaskStage == 4" in coil and
     "resStart(coilTaskMask, RES_OWNER_COIL)" in coil,
     "Coil test must measure resistance before, between, and after pulse stages.")
need("pumpHardOff()" in coil and "injRmtFault" in coil and "bleStopPending" in coil,
     "Coil test must keep pump off and abort on RMT/STOP faults.")

need("if (!txPending) return" in ble and "static volatile bool txPending" in ble,
     "BLE must ignore late notification callbacks when no TX is in flight.")
need("TX_NOTIFY_TIMEOUT_MS" in ble and "txRetryCount < 2" in ble and
     "txPendingAt" in ble and "txDropped" in ble,
     "BLE TX queue must retain bounded timeout, retry, and drop accounting.")
need("void bleDropQueuedSourceExceptStop(AUTH_BLE)" in ble or
     "bleDropQueuedSourceExceptStop(AUTH_BLE)" in ble,
     "Disconnect must clear stale BLE commands while preserving STOP.")
need("heap_caps_get_free_size" in main and "heap_caps_get_minimum_free_size" in main and
     "heap_caps_get_largest_free_block" in main and "uxTaskGetStackHighWaterMark" in main,
     "Heap fragmentation and task stack diagnostics must remain enabled.")
need("g_loopMaxUs" in main and "g_displayMaxUs" in main and "txDropped" in main,
     "Loop, display, and BLE queue diagnostics must remain available.")


# Revised menu/test requirements approved by the operator.
need("drawWashMotion(false)" in ui and "drawWashMotion(true)" in ui and
     "PRESSURE DRAIN" in ui and "AIR PURGE" in ui,
     "Air-purge and pressure-drain animations must be rendered.")
need("millis() - resShownAt) >= 1000U" in main,
     "Resistance result must advance automatically after one second.")
need("bool needsPurge = (curTest == TST_CLEAN || curTest == TST_LEAK)" in launch_test,
     "Only wash/leak modes should run the shared air-purge sequence.")
need("LEAK_PUMP_ON_MS" in main and "testStart -= jump" in main and
     "digitalWrite(PIN_RAIL, RELAY_ON)" in main and "digitalWrite(PIN_RAIL, RELAY_ON)" in ui,
     "Leak-test OK must advance only ten seconds during pump-off.")
need("washDrainStart(PREP_OWNER_TEST, ok)" in ui and "testNeedsDrain" in ui and
     "umNeedsDrain" in ui,
     "Cancel/STOP must drain trapped rail pressure.")
need("sg.mask" in ui and "SELECT CYLINDERS" in ui and 'putUChar("smask", sg.mask)' in storage,
     "Single-injector mode must support and persist multiple selected cylinders.")
need("st = 100" in ui and "st = 500" in ui and ">= 2000U" in main and "manualRepeatAt" in main,
     "Manual RPM/pulse increments and two-second hold-repeat are required.")
need("UM_FLOW_PROFILE[5]" in config and "UM_FLOW_PROFILE[k]" in ui and
     "el % UM_FLOW_MS" in ui and "case TST_FULL" in ui and
     "UP_COOL" not in ui and "UM_COOL_MS" not in config,
     "UMAX must use a shared dynamic flow profile and omit COOL.")
need("umGoto(UP_NORMAL)" in ui and "umGoto(UP_ASK)" in ui and
     "umGoto(UP_RW_B)" in ui and "umGoto(UP_END)" in ui,
     "UMAX mandatory timed stages must advance automatically.")
need("CLOSE DRAIN VALVE" in ui and "beep(1200, 180)" in ui,
     "UMAX must warn the operator to close the drain valve before flow tests.")
need("washStopBeepActive" in main and "washStopBeepActive = true" in ui and
     "washStopBeepActive = false" in main,
     "Canceled wash must beep every two seconds until operator acknowledgement.")
need("authFactoryClear()" in storage and "secPrefs.clear()" in storage,
     "Factory reset must remove stored PIN records.")
need("faultReset" not in main and "calFactoryReset()" in main and
     "authFactoryClear()" in main,
     "Boot/reset handling must preserve calibration and PINs; explicit factory-reset handler must retain the clear operations.")


# Pump automatic-calibration prerequisites and warned manual PWM fallback.
need("PUMP_DEF_WORK = 50.0f" in config and
     "PUMP_FALLBACK_WARN_MS = 3000" in config and
     "PUMP_FALLBACK_STEP = 3.0f" in config,
     "Manual fallback must start at 50%, adjust in 3-point steps, and warn every 3 seconds.")
need("bool pumpSensorCalibrationReady()" in pump and
     "sensorCal.voltageCalibrated && sensorCal.tempCalibrated" in pump and
     "bool pumpAutoCalibrationReady()" in pump and
     "bool pumpManualFallbackActive()" in pump,
     "Automatic pump-map control must require both live, calibrated sensors and a valid table.")
need("if (pumpManualFallbackActive())" in pump and
     "return constrain(pumpFallbackPct, 0.0f, 100.0f);" in pump,
     "Missing sensor calibration or flow map must use the manual PWM fallback.")
need("if (!pumpCtl) { pumpBase = 100.0f; pumpHaveTbl = true; return 100.0f; }" in pump,
     "Disabling pump control must command 100% PWM.")
need("pumpFallbackWarningTick(now)" in pump and
     "now - pumpFallbackBeepAt) >= PUMP_FALLBACK_WARN_MS" in pump,
     "Manual fallback warning must be periodic and non-blocking.")
need("pumpFallbackPct = PUMP_DEF_WORK" in ui and
     "constrain(next, 0.0f, 100.0f)" in ui and
     "PUMP_FALLBACK_STEP" in ui and "pumpManualFallbackActive()" in ui,
     "Pump buttons must adjust fallback duty from 0 to 100 without changing saved calibration.")
need("pumpSensorCalibrationReady()" in cal and
     "!pumpSensorCalibrationReady()" in cal,
     "Main calibration and Quick Check must be disabled until both sensors are calibrated.")

need("if (pumpAutoCalibrationReady() && pumpMode == PM_WORK && pumpCur > 0.0f) pumpLastDuty" in pump,
     "The temporary 0..100% manual fallback must not overwrite persistent automatic pump duty.")
boot = main.split("void setup()", 1)[1].split("void loop()", 1)[0]
need("digitalWrite(INJ_PINS[i], LOW)" in boot and
     "digitalWrite(PIN_PUMP, RELAY_OFF)" in boot and
     "digitalWrite(PIN_RAIL, RELAY_OFF)" in boot,
     "Boot must hold injectors, pump, and rail relay in their OFF state before subsystem initialization.")
need("tempRawC" in pump and "tempC = tempRawC + sensorCal.tempOffsetC" in pump and
     "sensorCal.tempCalibrated = true" in ble,
     "Temperature calibration offset must be applied to live readings and only marked valid after explicit calibration.")

need("struct SensorCalState" in storage and
     "void calSaveSensorCal()" in storage and 'blobPut("scal", &sensorCal' in storage and
     'blobGet("scal", &savedSensorCal' in storage,
     "Sensor calibration flags and correction values must persist in a CRC-protected NVS blob.")
need('{"TCAL",2,2}' in ble and 'if (!strcmp(c, "TCAL"))' in ble and
     'else if (!strcmp(c, "TCAL")' in ble and '"VCAL"' in ble and
     "storageMutationAllowed()" in ble.split('else if (!strcmp(c, "TCAL")', 1)[1].split("// ---------- جلسه", 1)[0],
     "Voltage and temperature sensor calibration commands must be validated and idle-gated.")
need("if (!calSettingsValid)" in pump and "if (!calibrationValid())" not in pump.split("bool startBlocked()", 1)[1],
     "Missing pump calibration must not block operation when manual fallback is available.")
need("float vs = (pumpCtl && !pumpManualFallbackActive() && pumpSensorCalibrationReady()) ? supplyV : cset.vref;" in pump,
     "Manual fallback and pump-control-off must drive literal PWM without voltage compensation.")


need("CAL_SETTLE_MS" in config and
     "(CAL_STRICT || (!ENABLE_VOLTAGE_SENSOR && !ENABLE_LIQUID_TEMP_SENSOR)) ? CAL_SETTLE_MS : 3000UL" in cal,
     "Strict pump calibration must preserve the 30-second settling window.")
need("pumpMode = (curTest == TST_ULTRA) ? (uint8_t)PM_OFF : returnMode;" in ui,
     "Pump mode selection must compile without enum/non-enum conditional warnings.")
need("(unsigned)alarmFlags, (unsigned)fl, (unsigned)screen" in ble,
     "BLE status bitfields must be passed with unsigned types matching the wire format.")
need("if (pumpCtl && pumpMode != PM_OFF && (!tempOk || !voltOk || !pumpSensorCalibrationReady())) a |= AL_SENSOR;" in pump and
     "if (voltageSensorFault) a |= AL_SENSOR;" in pump,
     "Missing sensor alarm and invalid-voltage ADC fault must be reported.")
alarm_beep = ui.split("void alarmBeepTick()", 1)[1].split("// ---- رمز جفت‌سازی", 1)[0]
need("soundFlags = alarmFlags & (AL_OVER | AL_DEAD | AL_LOWV)" in alarm_beep and
     "!(pumpCtl && pumpMode != PM_OFF)" in alarm_beep,
     "Fallback 3-second warning must not compete with the generic 4-second alarm beep.")


factory_sensor_reset = storage.split("bool calFactoryReset()", 1)[1].split("// ===================== رمز", 1)[0]
need("sensorCal = {cset.vk, 0.0f, false, false, {0, 0}}" in factory_sensor_reset,
     "Explicit factory reset must clear both runtime sensor-calibration flags.")

print("STAGE1_STATIC_CHECKS: PASS")
print("Scope: source invariants only; hardware validation remains separate.")

# Rev4.1 reliability hardening: persistent PIN security, atomic BLE inputs,
# durable calibration checkpoints, and fail-closed voltage sensing.
need("#include <mbedtls/md.h>" in storage and "AUTH_PBKDF2_ITERATIONS = 20000UL" in storage and
     "mbedtls_md_hmac(md" in storage and "pinHashLegacy" in storage,
     "PIN storage must use PBKDF2-HMAC-SHA256 and migrate valid legacy credentials.")
need("AUTH_THROTTLE_MAGIC" in storage and "authSaveThrottle(pinFails, lock)" in storage and
     "authLoadThrottle();" in storage and "pinPersistentLocked" in storage,
     "Failed PIN attempts and the lockout state must survive a reboot.")
need("std::atomic_bool blePressOK" in config and "std::atomic_bool blePressBack" in config and
     "blePressOK.exchange(false" in main and "blePressBack.exchange(false" in ui,
     "BLE UI key edges must be consumed atomically.")
need("calCheckpointWindow" in config and "blobHasPendingKey(\"pts\")" in cal and
     "blobHasPendingKey(\"cur\")" in cal and "calCheckpointTick();" in main and
     "calSavePts()" in cal and "calSaveCur()" in cal,
     "Each calibration point must be checkpointed before the next calibration step.")
need("voltageSensorFault" in pump and "supplyV <= V_MAX_VALID" in pump and
     "voltageSensorFault" in main and "voltageSensorFault" in ui,
     "An invalid fitted voltage sensor must trip a fail-closed pump stop.")
need("PIN_VSENS = 36" in config and "VSENS_K" in config and "100.0f + 10.0f" in config,
     "Voltage divider pin and scale must match the Rev4 100k/10k ADC network.")
need("Adafruit_SSD1306 display(128, 64, &Wire, -1, 400000UL, 400000UL)" in config,
     "SSD1306 I2C must use a supported 400 kHz clock.")
need("#define CAL_DEBUG 0" in config and "#define INJ_MEM_DEBUG 0" in config,
     "Release defaults must disable serial diagnostic flood.")
need("ENABLE_PRESSURE_SENSOR" not in config + pump + cal + storage + main + ui + ble and
     "PIN_PRESSURE" not in config + pump + cal + storage + main + ui + ble,
     "No pressure transducer or pressure ADC pin may be introduced in this revision.")

# Dead-code cleanup: these helpers/constants were proven to have no call sites
# or represented an always-zero UI branch in the audited source.
need("drawListFrame" not in ui and "rowBg(" not in ui and "setItems[" not in ui and
     "drawMiniIcon" not in ui and "cardNum[" not in ui and "V_ASSUMED" not in config,
     "Verified unused UI helpers, always-zero card-number path and assumed-voltage constant must stay removed.")
