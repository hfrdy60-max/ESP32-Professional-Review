#include <Arduino.h>
#include <Wire.h>
#include <driver/rmt_tx.h>
#include <driver/rmt_encoder.h>
#include <driver/gpio.h>
#include <esp_err.h>

// INJECTOR CLEANER V1.0 - experimental bench firmware.
// Target: ESP32 DevKit V1 / ESP32-WROOM.
// Outputs are ACTIVE-HIGH logic signals. Verify external driver compatibility.
// Never connect injector coils directly to ESP32 GPIO pins.

namespace Pins {
constexpr gpio_num_t INJ[4] = {GPIO_NUM_25, GPIO_NUM_26, GPIO_NUM_27, GPIO_NUM_14};
constexpr int BUTTON = 23;      // momentary button to GND
constexpr int BUZZER = 13;      // active buzzer driver input
constexpr int OLED_SDA = 21;
constexpr int OLED_SCL = 22;
constexpr uint8_t OLED_ADDR = 0x3C;
}

namespace Config {
constexpr uint32_t WASH_TIME_MS = 240000UL;
constexpr uint32_t DEBOUNCE_MS = 35;
constexpr uint32_t DISPLAY_PERIOD_MS = 120;
constexpr uint32_t RMT_RESOLUTION_HZ = 100000; // 10 us per tick
constexpr uint32_t MAX_PULSE_US = 19900;
constexpr uint32_t MIN_PERIOD_US = 10000;
constexpr uint32_t MAX_RMT_PHASE_TICKS = 32767;
constexpr bool BUZZER_ACTIVE_HIGH = true;
}

enum class Pattern : uint8_t { IDLE, LOW_SPEED, ACCEL, HIGH_SPEED };
struct PatternData {
  Pattern mode;
  uint16_t rpm;
  uint16_t pulseUs;
};

static const PatternData PATTERN_IDLE  = {Pattern::IDLE,  900, 3000};
static const PatternData PATTERN_LOW   = {Pattern::LOW_SPEED,  1500, 4000};
static const PatternData PATTERN_ACCEL = {Pattern::ACCEL,3000, 6000};
static const PatternData PATTERN_HIGH  = {Pattern::HIGH_SPEED, 4500, 2500};

static rmt_channel_handle_t txChannels[4] = {nullptr, nullptr, nullptr, nullptr};
static rmt_encoder_handle_t copyEncoder = nullptr;
static rmt_sync_manager_handle_t syncManager = nullptr;
static rmt_symbol_word_t txSymbols[4] = {};
static bool rmtReady = false;
static bool rmtRunning = false;
static bool rmtEnabled = false;
static bool fatalError = false;

static uint8_t frameBuffer[1024] = {};
static bool washRunning = false;
static uint32_t washStartedAt = 0;
static uint32_t lastDisplayAt = 0;
static uint32_t buzzerOffAt = 0;
static bool buzzerOn = false;
static bool lastButtonReading = HIGH;
static bool stableButtonState = HIGH;
static uint32_t lastDebounceAt = 0;
static PatternData activePattern = PATTERN_IDLE;
static uint8_t animationFrame = 0;
static bool finishedScreen = false;

static void buzzerSet(bool on) {
  buzzerOn = on;
  digitalWrite(Pins::BUZZER, (on == Config::BUZZER_ACTIVE_HIGH) ? HIGH : LOW);
}
static void beep(uint16_t durationMs = 75) {
  buzzerSet(true);
  buzzerOffAt = millis() + durationMs;
}
static void serviceBuzzer() {
  if (buzzerOn && static_cast<int32_t>(millis() - buzzerOffAt) >= 0) buzzerSet(false);
}

static void displayCommand(uint8_t command) {
  Wire.beginTransmission(Pins::OLED_ADDR);
  Wire.write(0x00);
  Wire.write(command);
  Wire.endTransmission();
}
static void oledInit() {
  Wire.begin(Pins::OLED_SDA, Pins::OLED_SCL);
  Wire.setClock(400000);
  delay(20);
  const uint8_t initSequence[] = {
    0xAE,0xD5,0x80,0xA8,0x3F,0xD3,0x00,0x40,0x8D,0x14,
    0x20,0x00,0xA1,0xC8,0xDA,0x12,0x81,0x7F,0xD9,0xF1,
    0xDB,0x40,0xA4,0xA6,0xAF
  };
  for (uint8_t command : initSequence) displayCommand(command);
  memset(frameBuffer, 0, sizeof(frameBuffer));
}
static void pixel(int16_t x, int16_t y, bool on = true) {
  if (x < 0 || x >= 128 || y < 0 || y >= 64) return;
  const uint16_t index = static_cast<uint16_t>(x) + (static_cast<uint16_t>(y) / 8U) * 128U;
  const uint8_t mask = static_cast<uint8_t>(1U << (y & 7));
  if (on) frameBuffer[index] |= mask;
  else frameBuffer[index] &= static_cast<uint8_t>(~mask);
}
static void rect(int16_t x, int16_t y, int16_t w, int16_t h, bool on = true) {
  for (int16_t yy = y; yy < y + h; ++yy)
    for (int16_t xx = x; xx < x + w; ++xx) pixel(xx, yy, on);
}
static const uint8_t* glyph(char c) {
  static const uint8_t blank[3]={0,0,0};
  static const uint8_t A[3]={0x1F,0x05,0x1F},B[3]={0x1F,0x15,0x0A},C[3]={0x0E,0x11,0x11};
  static const uint8_t D[3]={0x1F,0x11,0x0E},E[3]={0x1F,0x15,0x11},F[3]={0x1F,0x05,0x01};
  static const uint8_t G[3]={0x0E,0x11,0x1D},H[3]={0x1F,0x04,0x1F},I[3]={0x11,0x1F,0x11};
  static const uint8_t J[3]={0x08,0x10,0x0F},K[3]={0x1F,0x04,0x1B},L[3]={0x1F,0x10,0x10};
  static const uint8_t M[3]={0x1F,0x02,0x1F},N[3]={0x1F,0x02,0x1C},O[3]={0x0E,0x11,0x0E};
  static const uint8_t P[3]={0x1F,0x05,0x02},Q[3]={0x0E,0x19,0x1E},R[3]={0x1F,0x05,0x1A};
  static const uint8_t S[3]={0x12,0x15,0x09},T[3]={0x01,0x1F,0x01},U[3]={0x0F,0x10,0x0F};
  static const uint8_t V[3]={0x07,0x18,0x07},W[3]={0x1F,0x08,0x1F},X[3]={0x1B,0x04,0x1B};
  static const uint8_t Y[3]={0x03,0x1C,0x03},Z[3]={0x19,0x15,0x13};
  static const uint8_t n0[3]={0x0E,0x11,0x0E},n1[3]={0x00,0x1F,0x10},n2[3]={0x19,0x15,0x12};
  static const uint8_t n3[3]={0x11,0x15,0x0A},n4[3]={0x07,0x04,0x1F},n5[3]={0x17,0x15,0x09};
  static const uint8_t n6[3]={0x0E,0x15,0x08},n7[3]={0x01,0x1D,0x03},n8[3]={0x0A,0x15,0x0A};
  static const uint8_t n9[3]={0x02,0x15,0x0E},dash[3]={0x04,0x04,0x04},colon[3]={0x00,0x0A,0x00};
  static const uint8_t dot[3]={0x00,0x10,0x00},slash[3]={0x18,0x04,0x03};
  switch(c) {
    case 'A':return A;case 'B':return B;case 'C':return C;case 'D':return D;case 'E':return E;case 'F':return F;
    case 'G':return G;case 'H':return H;case 'I':return I;case 'J':return J;case 'K':return K;case 'L':return L;
    case 'M':return M;case 'N':return N;case 'O':return O;case 'P':return P;case 'Q':return Q;case 'R':return R;
    case 'S':return S;case 'T':return T;case 'U':return U;case 'V':return V;case 'W':return W;case 'X':return X;
    case 'Y':return Y;case 'Z':return Z;case '0':return n0;case '1':return n1;case '2':return n2;case '3':return n3;
    case '4':return n4;case '5':return n5;case '6':return n6;case '7':return n7;case '8':return n8;case '9':return n9;
    case '-':return dash;case ':':return colon;case '.':return dot;case '/':return slash;default:return blank;
  }
}
static void drawText(int16_t x,int16_t y,const char* text,uint8_t scale=1) {
  if (!text) return;
  while (*text) {
    const uint8_t* columns=glyph(*text++);
    for(uint8_t col=0;col<3;++col)
      for(uint8_t row=0;row<5;++row)
        if(columns[col]&(1U<<row)) rect(x+col*scale,y+row*scale,scale,scale);
    x+=4*scale;
  }
}
static void oledFlush() {
  displayCommand(0x21);displayCommand(0);displayCommand(127);
  displayCommand(0x22);displayCommand(0);displayCommand(7);
  for(uint8_t page=0;page<8;++page) {
    for(uint8_t offset=0;offset<128;offset+=16) {
      Wire.beginTransmission(Pins::OLED_ADDR);
      Wire.write(0x40);
      for(uint8_t i=0;i<16;++i) Wire.write(frameBuffer[page*128U+offset+i]);
      Wire.endTransmission();
    }
  }
}
static void drawProgress(uint32_t elapsedMs) {
  const uint32_t clamped=(elapsedMs>Config::WASH_TIME_MS)?Config::WASH_TIME_MS:elapsedMs;
  const uint8_t width=static_cast<uint8_t>((clamped*120ULL)/Config::WASH_TIME_MS);
  rect(4,54,120,6,false);rect(4,54,width,6,true);
  rect(3,53,122,1,true);rect(3,60,122,1,true);
}
static void renderDisplay(uint32_t now) {
  memset(frameBuffer,0,sizeof(frameBuffer));
  drawText(2,2,"INJECTOR V1.0",1);
  rect(0,10,128,1);
  if(fatalError) {
    drawText(4,25,"RMT ERROR",2);
    drawText(4,45,"OUTPUTS OFF",1);
  } else if(!washRunning) {
    drawText(8,20,finishedScreen?"WASH DONE":"READY",2);
    drawText(8,40,"PRESS TO START",1);
    drawText(8,54,"4 CH RMT SYNC",1);
  } else {
    const uint32_t elapsed=now-washStartedAt;
    const uint32_t remaining=(elapsed>=Config::WASH_TIME_MS)?0:(Config::WASH_TIME_MS-elapsed);
    const uint32_t seconds=remaining/1000UL;
    char timer[8];
    snprintf(timer,sizeof(timer),"%02lu:%02lu",static_cast<unsigned long>(seconds/60UL),
             static_cast<unsigned long>(seconds%60UL));
    drawText(23,14,timer,3);
    char line[24];
    snprintf(line,sizeof(line),"SIM RPM %u",activePattern.rpm);drawText(4,39,line,1);
    snprintf(line,sizeof(line),"PULSE %u US",activePattern.pulseUs);drawText(4,47,line,1);
    const uint8_t x=static_cast<uint8_t>(4+(animationFrame%120));
    rect(x,12,2,2,true);
    drawProgress(elapsed);
  }
  oledFlush();
  ++animationFrame;
}

static bool initRmt() {
  for(uint8_t i=0;i<4;++i) {
    rmt_tx_channel_config_t cfg={};
    cfg.clk_src=RMT_CLK_SRC_DEFAULT;
    cfg.gpio_num=Pins::INJ[i];
    cfg.mem_block_symbols=64;
    cfg.resolution_hz=Config::RMT_RESOLUTION_HZ;
    cfg.trans_queue_depth=1;
    cfg.flags.invert_out=false;
    if(rmt_new_tx_channel(&cfg,&txChannels[i])!=ESP_OK) return false;
  }
  rmt_copy_encoder_config_t encoderCfg={};
  if(rmt_new_copy_encoder(&encoderCfg,&copyEncoder)!=ESP_OK) return false;
  for(uint8_t i=0;i<4;++i)
    if(rmt_enable(txChannels[i])!=ESP_OK) return false;
  rmtEnabled=true;

  rmt_sync_manager_config_t syncCfg={};
  syncCfg.tx_channel_array=txChannels;
  syncCfg.array_size=4;
  if(rmt_new_sync_manager(&syncCfg,&syncManager)!=ESP_OK) return false;
  rmtReady=true;
  return true;
}
static void stopRmt() {
  if(!rmtReady) return;
  if(rmtEnabled) {
    for(uint8_t i=0;i<4;++i) if(txChannels[i]) rmt_disable(txChannels[i]);
    rmtEnabled=false;
  }
  rmtRunning=false;
}
static bool startRmt(uint16_t pulseUs,uint32_t periodUs) {
  if(!rmtReady||pulseUs==0||pulseUs>Config::MAX_PULSE_US||
     periodUs<=pulseUs||periodUs<Config::MIN_PERIOD_US) return false;
  const uint32_t tickUs=1000000UL/Config::RMT_RESOLUTION_HZ;
  const uint32_t highTicks=(pulseUs+tickUs/2U)/tickUs;
  const uint32_t periodTicks=(periodUs+tickUs/2U)/tickUs;
  if(highTicks==0||periodTicks<=highTicks||highTicks>Config::MAX_RMT_PHASE_TICKS||
     (periodTicks-highTicks)>Config::MAX_RMT_PHASE_TICKS) return false;

  if(rmtRunning) stopRmt();
  if(!rmtEnabled) {
    for(uint8_t i=0;i<4;++i) if(rmt_enable(txChannels[i])!=ESP_OK) return false;
    rmtEnabled=true;
  }
  for(uint8_t i=0;i<4;++i) {
    txSymbols[i].level0=1;
    txSymbols[i].duration0=highTicks;
    txSymbols[i].level1=0;
    txSymbols[i].duration1=periodTicks-highTicks;
  }
  if(rmt_sync_reset(syncManager)!=ESP_OK) return false;

  rmt_transmit_config_t txCfg={};
  txCfg.loop_count=-1;
    for(uint8_t i=0;i<4;++i) {
    if(rmt_transmit(txChannels[i],copyEncoder,&txSymbols[i],sizeof(txSymbols[i]),&txCfg)!=ESP_OK) {
      stopRmt();
      return false;
    }
  }
  rmtRunning=true;
  return true;
}

static PatternData patternForElapsed(uint32_t elapsedMs) {
  if(elapsedMs<30000UL) return PATTERN_IDLE;
  if(elapsedMs<75000UL) return PATTERN_LOW;
  if(elapsedMs<105000UL) return PATTERN_ACCEL;
  if(elapsedMs<150000UL) return PATTERN_HIGH;
  switch(((elapsedMs-150000UL)/15000UL)%3UL) {
    case 0:return PATTERN_LOW;
    case 1:return PATTERN_ACCEL;
    default:return PATTERN_HIGH;
  }
}
static uint32_t periodFromRpm(uint16_t rpm) {
  if(rpm==0) return 0;
  // Display-only estimate: one simultaneous pulse every two simulated crank revolutions.
  return 120000000UL/rpm;
}
static void stopWash(bool completed) {
  stopRmt();
  washRunning=false;
  finishedScreen=completed;
  activePattern=PATTERN_IDLE;
  beep(completed?250:120);
}
static void startWash() {
  finishedScreen=false;
  washStartedAt=millis();
  activePattern=PATTERN_IDLE;
  if(!startRmt(activePattern.pulseUs,periodFromRpm(activePattern.rpm))) {
    stopRmt();beep(400);return;
  }
  washRunning=true;
  beep(100);
}
static void serviceButton(uint32_t now) {
  const bool reading=digitalRead(Pins::BUTTON);
  if(reading!=lastButtonReading) {lastDebounceAt=now;lastButtonReading=reading;}
  if((now-lastDebounceAt)>=Config::DEBOUNCE_MS&&reading!=stableButtonState) {
    stableButtonState=reading;
    if(stableButtonState==LOW) {
      if(washRunning) stopWash(false);
      else if(!fatalError) startWash();
    }
  }
}
static void serviceWash(uint32_t now) {
  if(!washRunning) return;
  const uint32_t elapsed=now-washStartedAt;
  if(elapsed>=Config::WASH_TIME_MS) {stopWash(true);return;}
  const PatternData next=patternForElapsed(elapsed);
  if(next.mode!=activePattern.mode) {
    if(!startRmt(next.pulseUs,periodFromRpm(next.rpm))) {
      stopWash(false);fatalError=true;return;
    }
    activePattern=next;
    beep(45);
  }
}

void setup() {
  pinMode(Pins::BUTTON,INPUT_PULLUP);
  pinMode(Pins::BUZZER,OUTPUT);
  buzzerSet(false);
  for(uint8_t i=0;i<4;++i) {
    pinMode(static_cast<uint8_t>(Pins::INJ[i]),OUTPUT);
    digitalWrite(static_cast<uint8_t>(Pins::INJ[i]),LOW);
  }
  oledInit();

  if(!initRmt()) {
    fatalError=true;
    stopRmt();
    renderDisplay(millis());
    beep(500);
    return;
  }
  renderDisplay(millis());
}
void loop() {
  const uint32_t now=millis();
  serviceButton(now);
  serviceWash(now);
  serviceBuzzer();
  if(now-lastDisplayAt>=Config::DISPLAY_PERIOD_MS) {
    lastDisplayAt=now;
    renderDisplay(now);
  }
  yield();
}
