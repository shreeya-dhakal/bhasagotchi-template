// =====================================================================
//  batt — the battery-sensing test rig
//
//  A bench tool, not firmware. It reads D0 and shows what the real
//  battery code would make of it: the voltage at the pin, the cell
//  voltage that implies, a percentage off the same curve, and the
//  charging state. Turn a potentiometer and watch all four move.
//
//  WIRING — a potentiometer, three wires, no resistors:
//
//      outer leg  ->  + rail (3V3)
//      MIDDLE leg ->  D0
//      outer leg  ->  - rail (GND)
//
//  The middle leg is the slider: it reads any voltage between the two
//  outers, so the knob is a battery you can drain by hand. Nothing
//  above 3V3 must ever reach D0, which is why the + rail is used and
//  not the 5V pin.
//
//  There is no divider here on purpose. A divider exists to halve a
//  4.2V cell into something the pin survives; a pot cannot exceed
//  3V3, so it is not needed. The firmware still doubles what it
//  reads, so PIN VOLTAGE x 2 is the cell it believes in - which is
//  also why the interesting range is only half to two thirds of the
//  knob's travel.
//
//  Open in the Arduino IDE and upload. PSRAM must be OPI.
// =====================================================================
#include <Arduino_GFX_Library.h>

static const int8_t  PIN_LCD_SCK  = D8;
static const int8_t  PIN_LCD_MOSI = D10;
static const int8_t  PIN_LCD_CS   = D1;
static const int8_t  PIN_LCD_DC   = D3;
static const int8_t  PIN_LCD_RST  = -1;
static const int8_t  PIN_LCD_BL   = D9;
static const int8_t  PIN_BATTERY  = D0;      // ADC1_CH0

static const int16_t  SCREEN_W = 240, SCREEN_H = 280;
static const int16_t  SCREEN_COL_OFFSET = 0, SCREEN_ROW_OFFSET = 20;
static const uint32_t LCD_SPI_HZ = 40000000UL;

static const uint16_t COLOR_BG      = 0xFFBD;
static const uint16_t COLOR_TEXT    = 0x1908;
static const uint16_t COLOR_DIM     = 0x5B10;
static const uint16_t COLOR_ACCENT  = 0xE245;
static const uint16_t COLOR_GOOD    = 0x4D6A;

// Same numbers as battery.h, so what you tune here is what ships.
static const uint8_t  RATIO       = 2;
static const uint16_t CHARGE_MV   = 4250;
static const uint8_t  BATTERY_LOW = 15;

struct Point { uint16_t mv; uint8_t pct; };
static const Point CURVE[] = {
  {4150, 100}, {4000, 85}, {3900, 70}, {3800, 55}, {3750, 45},
  {3700, 30}, {3650, 20}, {3550, 10}, {3450, 5}, {3300, 0},
};
static const uint8_t POINTS = sizeof(CURVE) / sizeof(CURVE[0]);

static Arduino_DataBus *bus   = nullptr;
static Arduino_GFX     *panel = nullptr;

static uint16_t pinMilliVolts() {
  uint32_t total = 0;
  for (uint8_t i = 0; i < 16; i++) total += analogReadMilliVolts(PIN_BATTERY);
  return (uint16_t)(total / 16);
}

static uint8_t percentFor(uint16_t mv) {
  if (mv >= CURVE[0].mv) return 100;
  for (uint8_t i = 1; i < POINTS; i++) {
    const Point &hi = CURVE[i - 1], &lo = CURVE[i];
    if (mv >= lo.mv)
      return (uint8_t)(lo.pct + (uint32_t)(mv - lo.mv) * (hi.pct - lo.pct)
                               / (hi.mv - lo.mv));
  }
  return 0;
}

static void centered(int16_t y, const char *s, uint8_t size, uint16_t color) {
  panel->setTextSize(size);
  panel->setTextColor(color);
  panel->setCursor((SCREEN_W - (int16_t)strlen(s) * 6 * size) / 2, y);
  panel->print(s);
}

void setup() {
  Serial.begin(115200);
  // Not setTxTimeoutMs(0): on this core a zero timeout makes the USB CDC
  // discard writes whenever no host is attached, and it does not reliably
  // recover when one attaches later - the port enumerates and then stays
  // silent forever. A short timeout still never blocks the render loop
  // long enough to matter, and tools/batt/check.py needs these lines.
  Serial.setTxTimeoutMs(5);

  pinMode(PIN_LCD_BL, OUTPUT);
  digitalWrite(PIN_LCD_BL, LOW);

  bus = new Arduino_ESP32SPI(PIN_LCD_DC, PIN_LCD_CS, PIN_LCD_SCK,
                             PIN_LCD_MOSI, GFX_NOT_DEFINED);
  panel = new Arduino_ST7789(bus, PIN_LCD_RST, 0, true, SCREEN_W, SCREEN_H,
                             SCREEN_COL_OFFSET, SCREEN_ROW_OFFSET);
  panel->begin(LCD_SPI_HZ);
  digitalWrite(PIN_LCD_BL, HIGH);

  analogReadResolution(12);
  Serial.println("batt: pin mV, cell mV, percent");
}

void loop() {
  const uint16_t pin  = pinMilliVolts();
  const uint16_t cell = pin * RATIO;
  const bool charging = cell >= CHARGE_MV;
  const uint8_t pct   = percentFor(cell);
  const bool low      = !charging && pct < BATTERY_LOW;

  panel->fillScreen(COLOR_BG);

  char line[32];
  centered(24, "battery test", 2, COLOR_DIM);

  // The cell voltage, big, because it is the number you compare
  // against a multimeter when deciding whether to trust any of this.
  snprintf(line, sizeof(line), "%u.%02u V", cell / 1000, (cell % 1000) / 10);
  centered(62, line, 4, charging ? COLOR_DIM : (low ? COLOR_ACCENT : COLOR_TEXT));

  if (charging) centered(112, "CHARGING", 2, COLOR_ACCENT);
  else {
    snprintf(line, sizeof(line), "%u%%", pct);
    centered(112, line, 3, low ? COLOR_ACCENT : COLOR_GOOD);
  }

  // The bar, so a slow turn of the knob is visible as movement rather
  // than as a number flickering.
  const int16_t bx = 24, bw = SCREEN_W - 48, by = 160, bh = 22;
  panel->drawRect(bx, by, bw, bh, COLOR_DIM);
  const int16_t fill = (int16_t)((bw - 4) * pct / 100);
  if (fill > 0)
    panel->fillRect(bx + 2, by + 2, fill, bh - 4,
                    low ? COLOR_ACCENT : COLOR_GOOD);

  // What the pin actually saw, which is what you check first when the
  // number above looks wrong.
  snprintf(line, sizeof(line), "pin %u mV  x%u", pin, RATIO);
  centered(200, line, 1, COLOR_DIM);
  snprintf(line, sizeof(line), "raw %u", analogRead(PIN_BATTERY));
  centered(216, line, 1, COLOR_DIM);

  Serial.printf("pin %4u mV   cell %4u mV   %3u%%%s\n", pin, cell, pct,
                charging ? "   charging" : (low ? "   LOW" : ""));
  delay(200);
}
