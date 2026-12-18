// ============================================================
//  THERMO TUBE  -  DS18B20 + 72x40 SSD1315 + 15 x WS2812
//
//  Libraries: Adafruit_NeoPixel, OneWire  (Wire, EEPROM built in)
//  SSD1315.h and DallasTemperature are no longer needed.
//
//  BUTTON (normal)
//    1 click    : next effect
//    2 clicks   : flame mode / next flame colour
//    3 clicks   : LEDs off (any press brings them back)
//    4 clicks   : previous flame colour
//    long press : brightness menu
//  BRIGHTNESS MENU
//    1 click    : next of 9 levels
//    2 clicks   : C/F screen, then 1 click changes the unit
//    5 s idle   : back to normal
// ============================================================

#include <Wire.h>
#include <EEPROM.h>
#include <OneWire.h>
#include <Adafruit_NeoPixel.h>

// ---------------- hardware ----------------
#define ONE_WIRE_BUS      2
#define BUTTON_PIN        3
#define SENSOR_POWER_PIN  4     // wire DS18B20 VDD here to allow power-cycling
#define LED_PIN           5
#define LED_COUNT         15

#define OLED_ADDR         0x3C
#define OLED_X_OFFSET     28    // 72x40 panels start at column 28
#define OLED_FLIP         0     // set to 1 if the digits are upside down
#define SHOW_GRAPH        0     // 1 = history graph under the digits

Adafruit_NeoPixel strip(LED_COUNT, LED_PIN, NEO_GRB + NEO_KHZ800);
OneWire ow(ONE_WIRE_BUS);

struct RGB { uint8_t r, g, b; };

// ============================================================
//  TEMPERATURE PALETTE  (one entry per LED, -5C ... 45C)
//  LED 7 = 20C = orange. Edit freely.
// ============================================================
const int16_t T_MIN10 = -50;
const int16_t T_MAX10 = 450;

const uint8_t TEMP_PALETTE[LED_COUNT][3] PROGMEM = {
  {  0,   0, 255},   // -5.0  blue
  {  0,  10, 255},   // -1.4
  {  0,  45, 255},   //  2.1
  {  0, 110, 255},   //  5.7  azure
  {  0, 200, 200},   //  9.3  cyan
  {  0, 255,  40},   // 12.9  green (only one)
  {230, 170,   0},   // 16.4  yellow
  {255,  75,   0},   // 20.0  ORANGE
  {255,  58,   0},   // 23.6
  {255,  42,   0},   // 27.1  deep orange
  {255,  27,   0},   // 30.7
  {255,  14,   0},   // 34.3  red-orange
  {255,   0,   0},   // 37.9  red
  {200,   0,   0},   // 41.4
  {140,   0,   8}    // 45.0  deep red
};

// ============================================================
//  FLAME COLOURS : ember, body, bright, tip  (12 bytes each)
// ============================================================
const uint8_t FLAMES[][4][3] PROGMEM = {
  {{120,0,0},  {255,35,0},   {255,120,0},  {255,220,70}},   //  1 wood fire
  {{80,0,0},   {200,0,0},    {255,45,0},   {255,130,0}},    //  2 embers
  {{100,10,0}, {255,80,0},   {255,160,0},  {255,240,120}},  //  3 candle
  {{0,0,90},   {0,20,255},   {0,130,255},  {170,230,255}},  //  4 gas blue
  {{0,30,60},  {0,110,180},  {60,220,255}, {255,255,255}},  //  5 ice
  {{0,50,0},   {0,190,0},    {100,255,0},  {220,255,140}},  //  6 witch green
  {{0,40,25},  {0,200,90},   {40,255,170}, {200,255,240}},  //  7 emerald
  {{40,0,80},  {120,0,220},  {200,40,255}, {255,180,255}},  //  8 purple
  {{80,0,40},  {255,0,90},   {255,60,160}, {255,190,220}},  //  9 pink
  {{90,0,0},   {255,0,40},   {255,0,160},  {180,80,255}},   // 10 synthwave
  {{0,0,100},  {110,0,200},  {255,0,90},   {255,130,0}},    // 11 sunset
  {{0,0,80},   {0,90,200},   {0,220,120},  {170,255,60}},   // 12 aurora
  {{100,0,60}, {255,0,0},    {255,110,0},  {60,255,0}},     // 13 dragon
  {{0,20,0},   {0,120,20},   {180,200,0},  {255,80,0}},     // 14 toxic
  {{60,20,0},  {180,90,0},   {255,170,0},  {255,240,150}},  // 15 gold
  {{0,0,60},   {60,0,255},   {0,180,255},  {255,255,255}},  // 16 lightning
  {{60,0,0},   {180,0,30},   {255,20,60},  {255,120,100}},  // 17 crimson
  {{20,20,20}, {80,80,90},   {180,180,200},{255,255,255}},  // 18 ghost
  {{50,0,100}, {0,60,255},   {0,255,200},  {255,120,255}},  // 19 nebula
  {{100,20,0}, {255,50,20},  {255,100,60}, {255,210,160}}   // 20 peach
};
const uint8_t FLAME_PRESETS = sizeof(FLAMES) / sizeof(FLAMES[0]);
// 21-92 are calculated: 24 hues x 3 styles (pure, shifting, contrast tip)
const uint8_t FLAME_SOLID   = FLAME_PRESETS + 72;  // table + calculated
const uint8_t FLAME_RAINBOW = FLAME_SOLID;         // 93 full spectrum
const uint8_t FLAME_THERMO  = FLAME_SOLID + 1;     // 94 follows temperature
const uint8_t FLAME_AUTO    = FLAME_SOLID + 2;     // 95 changes every 20 s
const uint8_t FLAME_COUNT   = FLAME_SOLID + 3;

// ============================================================
//  STATE
// ============================================================
enum Mode : uint8_t { M_LIQUID, M_POINTER, M_SPECTRUM, M_RAINBOW, M_FLAME, MODE_COUNT };

const uint8_t LEVELS[] = {8, 15, 25, 35, 50, 75, 100, 125, 150};
const uint8_t LEVEL_COUNT = sizeof(LEVELS);

const uint8_t DEFAULT_LEVEL = 5;     // 75
const int EE_MODE = 1, EE_FLAME = 2, EE_LEVEL = 3, EE_UNIT = 4;

enum Menu : uint8_t { MENU_NONE, MENU_BRIGHT, MENU_UNIT };

uint8_t mode = M_LIQUID, level = DEFAULT_LEVEL, flameSel = 0;
uint8_t menu = MENU_NONE;
unsigned long menuTime = 0;
bool fahrenheit = false;
bool ledsOff = false;

int16_t  temp10 = 200;
int16_t  tMinSeen = 32767, tMaxSeen = -32767;
int32_t  tSlow = 200 * 16;           // slow average, for trend detection
bool     haveReading = false;
bool     oledDirty = true;
unsigned long numberUntil = 0;       // flame number / preview showing

const uint8_t HIST = 72;             // OLED history graph
int16_t  hist[HIST];
uint8_t  histCount = 0;

// ============================================================
//  DS18B20  (non-blocking, CRC checked, self-recovering)
// ============================================================
enum SensorState : uint8_t { S_IDLE, S_CONVERT, S_POWER_OFF };
SensorState sState = S_IDLE;
unsigned long sTime = 0, lastGood = 0;
uint16_t convTime = 800, idleWait = 0;
uint8_t  failures = 0, errorCode = 1;   // 1 no answer, 2 noise, 3 sensor reset

void sensorConfig()
{
  if (!ow.reset()) return;
  ow.skip();
  ow.write(0x4E);       // write scratchpad
  ow.write(75);
  ow.write(70);
  ow.write(0x5F);       // 11 bit, 0.125C, 375 ms
}

void sensorPowerOn()
{
  pinMode(ONE_WIRE_BUS, INPUT_PULLUP);
  digitalWrite(SENSOR_POWER_PIN, HIGH);
}

void sensorFail(uint8_t code)
{
  errorCode = code;
  if (failures < 255) failures++;
  sTime = millis();
  sState = S_IDLE;
  idleWait = 250;

  if (failures >= 2)
  {
    // full recovery: power off and hold data low so it cannot
    // stay alive through the data line
    digitalWrite(SENSOR_POWER_PIN, LOW);
    digitalWrite(ONE_WIRE_BUS, LOW);
    pinMode(ONE_WIRE_BUS, OUTPUT);
    sState = S_POWER_OFF;
  }
  oledDirty = true;
}

void acceptReading(int16_t value)
{
  value = constrain(value, T_MIN10, T_MAX10);
  if (!haveReading) tSlow = (int32_t)value * 16;
  if (value != temp10 || !haveReading || failures) oledDirty = true;

  temp10 = value;
  haveReading = true;
  failures = 0;
  lastGood = millis();
  tSlow += ((int32_t)value * 16 - tSlow) / 8;
  tMinSeen = min(tMinSeen, value);
  tMaxSeen = max(tMaxSeen, value);
}

void serviceSensor()
{
  unsigned long now = millis();

  if (sState == S_POWER_OFF)
  {
    if (now - sTime >= 300)
    {
      sensorPowerOn();
      sState = S_IDLE;
      sTime = now;
      idleWait = 100;
    }
    return;
  }

  if (sState == S_IDLE)
  {
    if (now - sTime < idleWait) return;
    if (failures) sensorConfig();
    if (!ow.reset()) { sensorFail(1); return; }
    ow.skip();
    ow.write(0x44);                    // start conversion
    sState = S_CONVERT;
    sTime = now;
    return;
  }

  if (now - sTime < convTime) return;

  uint8_t d[9];
  if (!ow.reset()) { sensorFail(1); return; }
  ow.skip();
  ow.write(0xBE);                      // read scratchpad
  for (uint8_t i = 0; i < 9; i++) d[i] = ow.read();

  // config byte test also rejects an all-zero (shorted) bus
  if (OneWire::crc8(d, 8) != d[8] || (d[4] & 0x9F) != 0x1F)
  {
    sensorFail(2);
    return;
  }

  convTime = (d[4] == 0x5F) ? 400 : 800;   // some clones stay at 12 bit
  int16_t raw = (int16_t)(((uint16_t)d[1] << 8) | d[0]);

  if (raw == 0x0550) { sensorFail(3); return; }   // 85C = power-on value

  acceptReading((int16_t)(((int32_t)raw * 10 + 8) >> 4));
  sState = S_IDLE;
  sTime = now;
  idleWait = 100;
}

// ============================================================
//  OLED  (own tiny driver, no frame buffer)
// ============================================================
const uint8_t FONT[][5] PROGMEM = {
  {0x3E,0x51,0x49,0x45,0x3E}, {0x00,0x42,0x7F,0x40,0x00},
  {0x42,0x61,0x51,0x49,0x46}, {0x21,0x41,0x45,0x4B,0x31},
  {0x18,0x14,0x12,0x7F,0x10}, {0x27,0x45,0x45,0x45,0x39},
  {0x3C,0x4A,0x49,0x49,0x30}, {0x01,0x71,0x09,0x05,0x03},
  {0x36,0x49,0x49,0x49,0x36}, {0x06,0x49,0x49,0x29,0x1E},
  {0x7F,0x49,0x49,0x49,0x41},   // 10 = E
  {0x7C,0x08,0x04,0x04,0x08},   // 11 = r
  {0x3E,0x41,0x41,0x41,0x22},   // 12 = C
  {0x7F,0x09,0x09,0x09,0x01}    // 13 = F
};
const uint8_t G_E = 10, G_R = 11, G_C = 12, G_F = 13;
const uint8_t G_DOT = 14, G_MINUS = 15, G_HUNDRED = 16;

uint8_t pageBuf[72];
uint8_t curPage;

void oledInit()
{
  static const uint8_t init[] PROGMEM = {
    0xD5,0x80, 0xA8,0x27, 0xD3,0x00, 0x40, 0x8D,0x14, 0x20,0x02,
#if OLED_FLIP
    0xA0, 0xC0,
#else
    0xA1, 0xC8,
#endif
    0xDA,0x12, 0x81,0x7F, 0xD9,0x22, 0xDB,0x20, 0x2E, 0xA4, 0xA6,
    0xAD,0x30, 0xAF
  };
  Wire.beginTransmission(OLED_ADDR);
  Wire.write(0x00);
  for (uint8_t i = 0; i < sizeof(init); i++) Wire.write(pgm_read_byte(&init[i]));
  Wire.endTransmission();
}

void oledSendPage()
{
  Wire.beginTransmission(OLED_ADDR);
  Wire.write(0x00);
  Wire.write(0xB0 | curPage);
  Wire.write(OLED_X_OFFSET & 0x0F);
  Wire.write(0x10 | (OLED_X_OFFSET >> 4));
  Wire.endTransmission();

  for (uint8_t x = 0; x < 72; x += 16)
  {
    Wire.beginTransmission(OLED_ADDR);
    Wire.write(0x40);
    for (uint8_t i = x; i < x + 16 && i < 72; i++) Wire.write(pageBuf[i]);
    Wire.endTransmission();
  }
}

void pix(int8_t x, int8_t y)
{
  if (x < 0 || x >= 72 || y < 0 || (y >> 3) != curPage) return;
  pageBuf[x] |= 1 << (y & 7);
}

void box(int8_t x, int8_t y, uint8_t w, uint8_t h)
{
  for (uint8_t i = 0; i < w; i++)
    for (uint8_t j = 0; j < h; j++) pix(x + i, y + j);
}

uint8_t glyphWidth(uint8_t g)
{
  return g == G_DOT ? 4 : (g == G_MINUS || g == G_HUNDRED) ? 9 : 15;
}

void drawGlyph(uint8_t g, int8_t x, int8_t y)     // 3x wide, 4x tall
{
  if (g == G_DOT)   { box(x, y + 24, 4, 4); return; }
  if (g == G_MINUS) { box(x, y + 12, 9, 4); return; }
  uint8_t first = 0, cols = 5;
  if (g == G_HUNDRED) { g = 1; first = 1; cols = 3; }   // slim "1" for 100F+
  for (uint8_t c = 0; c < cols; c++)
  {
    uint8_t bits = pgm_read_byte(&FONT[g][first + c]);
    for (uint8_t r = 0; r < 7; r++)
      if (bits & (1 << r)) box(x + c * 3, y + r * 4, 3, 4);
  }
}

void drawGraph()                                   // bottom 8 pixels
{
  if (histCount < 2) return;
  int16_t lo = hist[0], hi = hist[0];
  for (uint8_t i = 1; i < histCount; i++)
  {
    lo = min(lo, hist[i]);
    hi = max(hi, hist[i]);
  }
  if (hi - lo < 10) { lo -= (10 - (hi - lo)) / 2; hi = lo + 10; }

  int8_t prev = 0;
  for (uint8_t i = 0; i < histCount; i++)
  {
    int8_t y = 39 - (int32_t)(hist[i] - lo) * 7 / (hi - lo);
    if (i == 0) prev = y;
    for (int8_t k = min(prev, y); k <= max(prev, y); k++)
      pix(72 - histCount + i, k);
    prev = y;
  }
}

void updateOLED()
{
  unsigned long now = millis();
  bool fault = haveReading ? (now - lastGood >= 3000) : (now >= 3000);
  bool number = (long)(numberUntil - now) > 0;
  uint8_t screen = menu == MENU_UNIT ? 3 : number ? 2 : fault ? 1 : 0;
  static uint8_t lastScreen = 0;
  if (screen != lastScreen) { lastScreen = screen; oledDirty = true; }
  if (screen == 0 && !haveReading) return;
  if (!oledDirty) return;
  oledDirty = false;

  uint8_t g[5], n = 0;
  if (screen == 3)
  {
    g[n++] = fahrenheit ? G_F : G_C;
  }
  else if (screen == 2)
  {
    uint8_t v = flameSel + 1;
    if (v >= 10) g[n++] = v / 10;
    g[n++] = v % 10;
  }
  else if (screen == 1)
  {
    g[n++] = G_E; g[n++] = G_R; g[n++] = errorCode;
  }
  else
  {
    int16_t v = temp10;
    if (fahrenheit) v = ((int32_t)v * 9 + (v < 0 ? -2 : 2)) / 5 + 320;
    if (v < 0) { g[n++] = G_MINUS; v = -v; }
    if (v >= 1000) g[n++] = G_HUNDRED;
    if (v >= 100) g[n++] = (v / 100) % 10;
    g[n++] = (v / 10) % 10;
    g[n++] = G_DOT;
    g[n++] = v % 10;
  }

  uint8_t width = (n - 1) * 3;
  for (uint8_t i = 0; i < n; i++) width += glyphWidth(g[i]);

  for (curPage = 0; curPage < 5; curPage++)
  {
    memset(pageBuf, 0, sizeof(pageBuf));
    int8_t x = (72 - width) / 2;
    int8_t y = (SHOW_GRAPH && screen == 0) ? 1 : 6;
    for (uint8_t i = 0; i < n; i++)
    {
      drawGlyph(g[i], x, y);
      x += glyphWidth(g[i]) + 3;
    }
    if (SHOW_GRAPH && screen == 0) drawGraph();
    oledSendPage();
  }
}

// ============================================================
//  COLOUR HELPERS
// ============================================================
uint8_t mix8(uint8_t a, uint8_t b, uint8_t t)
{
  return a + (((int16_t)b - a) * (int32_t)t) / 255;
}

RGB mix(RGB a, RGB b, uint8_t t)
{
  return { mix8(a.r, b.r, t), mix8(a.g, b.g, t), mix8(a.b, b.b, t) };
}

RGB scale(RGB c, uint8_t s)
{
  return mix({0, 0, 0}, c, s);
}

void put(uint8_t i, RGB c)
{
  strip.setPixelColor(i, c.r, c.g, c.b);
}

RGB readRGB(const uint8_t *p)
{
  return { pgm_read_byte(p), pgm_read_byte(p + 1), pgm_read_byte(p + 2) };
}

// position in LEDs x 256  ->  smoothly blended palette colour
RGB paletteAt(uint16_t pos)
{
  uint8_t i = pos >> 8;
  if (i >= LED_COUNT - 1) return readRGB(TEMP_PALETTE[LED_COUNT - 1]);
  return mix(readRGB(TEMP_PALETTE[i]), readRGB(TEMP_PALETTE[i + 1]), pos & 255);
}

uint16_t tempToPos(int16_t t)
{
  t = constrain(t, T_MIN10, T_MAX10);
  return (int32_t)(t - T_MIN10) * ((LED_COUNT - 1) * 256L) / (T_MAX10 - T_MIN10);
}

uint8_t pulse(uint16_t periodMs)        // smooth 0..255..0
{
  uint8_t phase = (millis() % periodMs) * 256UL / periodMs;
  return Adafruit_NeoPixel::sine8(phase);
}

// ============================================================
//  EFFECTS
// ============================================================
uint16_t shownPos = 0;                  // eased temperature position

void effectLiquid()
{
  uint16_t pos = shownPos + 128;        // surface
  for (uint8_t i = 0; i < LED_COUNT; i++)
  {
    uint16_t base = (uint16_t)i << 8;
    if (base <= pos)
    {
      uint8_t shimmer = 200 + pulse(2600 + i * 170) / 5;
      put(i, scale(paletteAt(base), shimmer));
    }
    else if (base - pos < 256)
      put(i, scale(paletteAt(base), 255 - (base - pos)));
  }
}

void effectPointer()
{
  RGB c = paletteAt(shownPos);
  for (uint8_t i = 0; i < LED_COUNT; i++)
  {
    int16_t dist = abs((int16_t)((uint16_t)i << 8) - (int16_t)shownPos);
    if (dist < 640)
    {
      uint16_t k = 255 - dist * 2 / 5;
      put(i, scale(c, k * k / 255));
    }
  }
  if (haveReading)                      // dim min / max memory
  {
    uint8_t lo = (tempToPos(tMinSeen) + 128) >> 8;
    uint8_t hi = (tempToPos(tMaxSeen) + 128) >> 8;
    if (!strip.getPixelColor(lo)) put(lo, {0, 0, 40});
    if (!strip.getPixelColor(hi)) put(hi, {40, 0, 0});
  }
}

void effectSpectrum()
{
  for (uint8_t i = 0; i < LED_COUNT; i++)
  {
    int16_t dist = abs((int16_t)((uint16_t)i << 8) - (int16_t)shownPos);
    RGB c = scale(paletteAt((uint16_t)i << 8), 110);
    if (dist < 256)
      c = mix(c, {255, 255, 255},
              (uint16_t)(255 - dist) * (120 + pulse(1200) / 2) / 255);
    put(i, c);
  }
}

void effectRainbow()
{
  uint16_t base = millis() * 6;
  for (uint8_t i = 0; i < LED_COUNT; i++)
    strip.setPixelColor(i,
      strip.gamma32(strip.ColorHSV(base + i * (65535U / LED_COUNT))));
  put((shownPos + 128) >> 8,
      scale({255, 255, 255}, 80 + pulse(1100) * 175UL / 255));
}

// ---------------- flame ----------------
uint8_t heat[LED_COUNT], glow[LED_COUNT];

void simulateFire()
{
  uint8_t height = ((shownPos + 128) >> 8) + 1;
  uint8_t cool = 26 + (LED_COUNT - height) * 3;

  for (uint8_t i = 0; i < LED_COUNT; i++)
  {
    uint8_t c = random(cool);
    heat[i] = heat[i] > c ? heat[i] - c : 0;
  }
  for (uint8_t i = LED_COUNT - 1; i >= 2; i--)        // heat rises
    heat[i] = (heat[i - 1] + 2 * heat[i - 2]) / 3;
  heat[1] = (heat[1] + 2 * heat[0]) / 3;

  heat[0] = random(150, 230);                          // coals
  if (random(100) < 55)                                // new flare
  {
    uint8_t p = random(3);
    heat[p] = min(255, heat[p] + (int)random(60, 160));
  }
  if (random(100) < 9 && height > 3)                   // flying spark
  {
    uint8_t p = random(3, height);
    heat[p] = min(255, heat[p] + (int)random(50, 110));
  }
}

RGB presetColor(uint8_t preset, uint8_t h)
{
  if (preset >= FLAME_PRESETS)          // calculated hue flames
  {
    uint8_t k = preset - FLAME_PRESETS;
    uint8_t style = k / 24;
    uint16_t hue = (k % 24) * 2730U;    // 15 degree steps
    if (style == 1) hue += h * 48U;                     // shifts upward
    if (style == 2 && h > 170) hue += (h - 170) * 385U; // contrast tip
    uint16_t v = h < 170 ? h * 3 / 2 : 255;
    uint8_t s = h > 215 ? 255 - (h - 215) * 3 : 255;
    uint32_t c = strip.ColorHSV(hue, s, v * v / 255);
    return { (uint8_t)(c >> 16), (uint8_t)(c >> 8), (uint8_t)c };
  }
  RGB from = {0, 0, 0};
  uint8_t seg = h >> 6;                 // 0..3
  uint8_t t = (h & 63) << 2;
  if (seg) from = readRGB(FLAMES[preset][seg - 1]);
  return mix(from, readRGB(FLAMES[preset][seg]), t);
}

RGB flameColor(uint8_t led, uint8_t h)
{
  if (flameSel == FLAME_RAINBOW)
  {
    uint32_t c = strip.ColorHSV(led * 3600U + millis() * 3, 255, h);
    return { (uint8_t)(c >> 16), (uint8_t)(c >> 8), (uint8_t)c };
  }
  if (flameSel == FLAME_THERMO)
  {
    RGB c = paletteAt(shownPos);
    if (h < 190) return scale(c, h * 255U / 190);
    return mix(c, {255, 230, 180}, (h - 190) * 3);
  }
  if (flameSel == FLAME_AUTO)
  {
    unsigned long now = millis();
    uint8_t a = (now / 20000UL) % FLAME_SOLID;
    uint16_t in = now % 20000UL;
    if (in < 17000) return presetColor(a, h);
    return mix(presetColor(a, h),               // 3 s crossfade
               presetColor((a + 1) % FLAME_SOLID, h),
               (uint32_t)(in - 17000) * 255 / 3000);
  }
  return presetColor(flameSel, h);
}

void effectFlame()
{
  static unsigned long lastSim = 0;
  static int16_t sway = 0, swayTarget = 0;

  if (millis() - lastSim >= 50)
  {
    lastSim = millis();
    simulateFire();
    if (random(100) < 25) swayTarget = random(-300, 400);
  }
  sway += (swayTarget - sway) / 6;

  int16_t tip = (int16_t)shownPos + 256 + sway;       // flickering top

  for (uint8_t i = 0; i < LED_COUNT; i++)
  {
    int16_t over = (int16_t)((uint16_t)i << 8) - (tip - 512);
    int16_t env = 255;
    if (over > 0) env = over >= 1024 ? 0 : 255 - over / 4;

    uint8_t target = (uint16_t)heat[i] * env / 255;
    if (i < 3 && target < 90) target = 90;
    glow[i] = (glow[i] + target + 1) / 2;              // soften
    put(i, flameColor(i, glow[i]));
  }
}

// comet runs up while warming (touch it!), down while cooling
void trendOverlay()
{
  int32_t delta = (int32_t)temp10 * 16 - tSlow;
  if (abs(delta) < 56) return;                         // about 0.35C

  uint8_t head = (millis() / 55) % (LED_COUNT + 6);
  for (uint8_t k = 0; k < 3; k++)
  {
    int8_t p = (int8_t)head - k;
    if (p < 0 || p >= LED_COUNT) continue;
    uint8_t led = delta > 0 ? p : LED_COUNT - 1 - p;
    uint32_t c = strip.getPixelColor(led);
    RGB now = { (uint8_t)(c >> 16), (uint8_t)(c >> 8), (uint8_t)c };
    RGB tint = delta > 0 ? RGB{255, 220, 160} : RGB{150, 200, 255};
    put(led, mix(now, tint, 200 >> k));
  }
}

void effectBrightness()
{
  uint8_t lit = (uint16_t)(level + 1) * LED_COUNT / LEVEL_COUNT;
  RGB c = {255, 255, 255};
  if (menu == MENU_UNIT) c = {0, 180, 255};      // cyan = unit screen
  for (uint8_t i = 0; i < lit; i++) put(i, c);
}

void updateLEDs()
{
  int16_t diff = (int16_t)tempToPos(temp10) - (int16_t)shownPos;
  shownPos += diff / 12;

  strip.clear();
  if (ledsOff) { }
  else if (menu != MENU_NONE) effectBrightness();
  else switch (mode)
  {
    case M_LIQUID:   effectLiquid();   trendOverlay(); break;
    case M_POINTER:  effectPointer();  trendOverlay(); break;
    case M_SPECTRUM: effectSpectrum(); trendOverlay(); break;
    case M_RAINBOW:  effectRainbow();  break;
    default:         effectFlame();    break;
  }
  strip.show();
}

// preview of the chosen flame: ember at the bottom, tip at the top
void showFlamePreview()
{
  for (uint8_t i = 0; i < LED_COUNT; i++)
    put(i, flameColor(i, 50 + i * 205U / (LED_COUNT - 1)));
  strip.show();
}

// ============================================================
//  BUTTON
// ============================================================
void nextBrightness()
{
  level = (level + 1) % LEVEL_COUNT;
  strip.setBrightness(LEVELS[level]);
  EEPROM.update(EE_LEVEL, level);
}

void toggleUnit()
{
  fahrenheit = !fahrenheit;
  EEPROM.update(EE_UNIT, fahrenheit);
  oledDirty = true;
}

void stepFlame(uint8_t step)
{
  unsigned long now = millis();
  if (mode == M_FLAME) flameSel = (flameSel + step) % FLAME_COUNT;
  mode = M_FLAME;
  EEPROM.update(EE_FLAME, flameSel);
  EEPROM.update(EE_MODE, mode);
  numberUntil = now + 1200;
  oledDirty = true;
  showFlamePreview();
}

void runClicks(uint8_t clicks)
{
  if (menu == MENU_BRIGHT)
  {
    if (clicks == 1) nextBrightness();
    else if (clicks == 2) menu = MENU_UNIT;
    menuTime = millis();
    return;
  }

  switch (clicks)
  {
    case 1:
      mode = (mode + 1) % MODE_COUNT;
      EEPROM.update(EE_MODE, mode);
      break;
    case 2: stepFlame(1); break;
    case 3: ledsOff = true; numberUntil = millis(); break;
    case 4: stepFlame(FLAME_COUNT - 1); break;
  }
}

void handleButton()
{
  static bool stable = HIGH, last = HIGH, longDone = true;
  static uint8_t clicks = 0;
  static unsigned long changed = 0, pressed = 0, released = 0, woke = 0;
  static bool justWoke = false;

  unsigned long now = millis();
  bool raw = digitalRead(BUTTON_PIN);
  if (raw != last) { last = raw; changed = now; }

  if (now - changed >= 30 && raw != stable)
  {
    stable = raw;
    if (stable == LOW)
    {
      pressed = now;
      longDone = false;
      menuTime = now;
      // the press that wakes the LEDs (and quick repeats) does nothing else
      if (ledsOff || (justWoke && now - woke < 400))
      {
        ledsOff = false;
        justWoke = true;
        woke = now;
        longDone = true;
      }
      else justWoke = false;
    }
    else
    {
      if (justWoke) woke = now;
      if (!longDone)
      {
        if (menu == MENU_UNIT) { toggleUnit(); menuTime = now; }
        else { clicks++; released = now; }
      }
    }
  }

  if (stable == LOW && !longDone && now - pressed >= 900)
  {
    longDone = true;
    clicks = 0;
    menu = MENU_BRIGHT;
    menuTime = now;
  }

  if (clicks && stable == HIGH && now - released >= 320)
  {
    runClicks(clicks);
    clicks = 0;
  }

  if (menu != MENU_NONE && stable == HIGH && !clicks && now - menuTime >= 5000)
    menu = MENU_NONE;
}

// ============================================================
//  SETUP / LOOP
// ============================================================
void setup()
{
  pinMode(BUTTON_PIN, INPUT_PULLUP);
  pinMode(SENSOR_POWER_PIN, OUTPUT);
  sensorPowerOn();

  level = EEPROM.read(EE_LEVEL);
  if (level >= LEVEL_COUNT) level = DEFAULT_LEVEL;
  fahrenheit = EEPROM.read(EE_UNIT) == 1;
  mode = EEPROM.read(EE_MODE);
  if (mode >= MODE_COUNT) mode = M_LIQUID;
  flameSel = EEPROM.read(EE_FLAME);
  if (flameSel >= FLAME_COUNT) flameSel = 0;

  strip.begin();
  strip.setBrightness(LEVELS[level]);
  strip.show();

  Wire.begin();
  Wire.setClock(400000);
#ifdef WIRE_HAS_TIMEOUT
  Wire.setWireTimeout(25000, true);     // never hang on a glitched bus
#endif
  delay(100);
  oledInit();
  for (curPage = 0; curPage < 5; curPage++) oledSendPage();   // clear

  randomSeed(analogRead(A0) ^ micros());
  sensorConfig();
}

void loop()
{
  static unsigned long tLed = 0, tOled = 0, tHist = 0, tInit = 0;

  serviceSensor();
  handleButton();

  unsigned long now = millis();

  if (now - tLed >= 20)
  {
    tLed = now;
    if ((long)(now - numberUntil) >= 0) updateLEDs();
  }

  if (haveReading && !failures && (histCount == 0 || now - tHist >= 5000))
  {
    tHist = now;
    if (histCount < HIST) histCount++;
    else memmove(hist, hist + 1, (HIST - 1) * sizeof(hist[0]));
    hist[histCount - 1] = temp10;
    oledDirty = true;
  }

  if (now - tInit >= 15000)             // repair OLED after static zaps
  {
    tInit = now;
    oledInit();
    oledDirty = true;
  }

  if (now - tOled >= 200)
  {
    tOled = now;
    updateOLED();
  }
}