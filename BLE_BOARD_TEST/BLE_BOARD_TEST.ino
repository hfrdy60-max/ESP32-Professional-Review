#include <Arduino.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>

// تست مستقل BLE برای ESP32 DevKit V1
// هیچ نمایشگر، رله، پمپ یا انژکتوری لازم نیست.
static const char *DEVICE_NAME = "INJ-WASH-TEST";
static const char *SERVICE_UUID = "6E400001-B5A3-F393-E0A9-E50E24DCCA9E";
static const char *RX_UUID      = "6E400002-B5A3-F393-E0A9-E50E24DCCA9E";
static const char *TX_UUID      = "6E400003-B5A3-F393-E0A9-E50E24DCCA9E";

BLECharacteristic *txCharacteristic = nullptr;
bool deviceConnected = false;
bool oldDeviceConnected = false;
uint32_t lastNotify = 0;

class ServerCallbacks : public BLEServerCallbacks {
  void onConnect(BLEServer *server) override {
    deviceConnected = true;
    Serial.println("BLE_CONNECTED");
  }
  void onDisconnect(BLEServer *server) override {
    deviceConnected = false;
    Serial.println("BLE_DISCONNECTED");
  }
};

class RxCallbacks : public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic *characteristic) override {
    String value = characteristic->getValue();  // ESP32 Arduino Core 3.x returns Arduino String
    Serial.print("RX: ");
    for (size_t i = 0; i < value.length(); i++) Serial.write((uint8_t)value[i]);
    Serial.println();
    if (txCharacteristic && value.length()) {
      txCharacteristic->setValue(value);
      txCharacteristic->notify();
    }
  }
};

void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println();
  Serial.println("INJECTOR PRO - BLE BOARD TEST");
  Serial.println("Outputs are not used. BLE advertising starts now.");

  BLEDevice::init(DEVICE_NAME);
  BLEServer *server = BLEDevice::createServer();
  server->setCallbacks(new ServerCallbacks());

  BLEService *service = server->createService(SERVICE_UUID);

  txCharacteristic = service->createCharacteristic(
    TX_UUID,
    BLECharacteristic::PROPERTY_NOTIFY
  );
  txCharacteristic->addDescriptor(new BLE2902());

  BLECharacteristic *rxCharacteristic = service->createCharacteristic(
    RX_UUID,
    BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_WRITE_NR
  );
  rxCharacteristic->setCallbacks(new RxCallbacks());

  service->start();

  BLEAdvertising *advertising = BLEDevice::getAdvertising();
  advertising->addServiceUUID(SERVICE_UUID);
  advertising->setScanResponse(true);
  BLEDevice::startAdvertising();

  Serial.println("BLE_READY: INJ-WASH-TEST");
}

void loop() {
  // پس از قطع اتصال، تبلیغ BLE دوباره فعال شود.
  if (!deviceConnected && oldDeviceConnected) {
    delay(200);
    BLEDevice::startAdvertising();
    Serial.println("BLE_ADVERTISING_AGAIN");
    oldDeviceConnected = deviceConnected;
  }
  if (deviceConnected && !oldDeviceConnected) {
    oldDeviceConnected = deviceConnected;
  }

  // پیام دوره‌ای برای تست Notify در برنامه اسکنر
  if (deviceConnected && millis() - lastNotify >= 2000) {
    lastNotify = millis();
    txCharacteristic->setValue("INJ-WASH-TEST:OK");
    txCharacteristic->notify();
  }
  delay(10);
}
