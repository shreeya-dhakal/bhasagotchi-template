#ifndef BHASAGOTCHI_BATTERY_H
#define BHASAGOTCHI_BATTERY_H

#include <Arduino.h>
#include "config.h"

// =====================================================================
//  battery.h — how much is left
//
//  The reading comes from a divider off BAT+ into D0: two equal
//  resistors, so the pin sees half the cell and the firmware doubles
//  it. D0 is free because the panel's reset moved to 3V3 through a
//  10k, and it is the only ADC-capable pad that was not already busy.
//
//  BATTERY_SENSE is 0 until that divider physically exists. Until then
//  the level is whatever batterySetMock() was last told, which is how
//  the simulator renders the states below and how the emulator lets you
//  drag the level around without a cell.
//
//  WHAT IT CANNOT KNOW. While USB is attached, BAT+ is the charger's
//  output rather than the cell, so the reading pins near full whatever
//  the battery is actually doing. A reading above CHARGE_MV is
//  therefore reported as charging rather than as a percentage: it is
//  the honest answer, and it is also the only one available without a
//  second pin to sense VBUS.
// =====================================================================

// 1 on hardware, where the divider exists. The host tests define it 0
// before including this, because there is no ADC to read and the curve
// is what they are testing.
#ifndef BATTERY_SENSE
#define BATTERY_SENSE 1
#endif

static const int8_t  BATTERY_PIN   = D0;
static const uint8_t BATTERY_RATIO = 2;      // two equal resistors
static const uint16_t CHARGE_MV    = 4250;   // above a full cell = USB
static const uint8_t  BATTERY_LOW  = 15;     // below this, say so

// A lithium cell's voltage is not linear in charge, so the curve is a
// handful of measured points rather than a formula. Millivolts at the
// cell, highest first.
struct BatteryPoint { uint16_t mv; uint8_t pct; };
static const BatteryPoint BATTERY_CURVE[] = {
  {4150, 100}, {4000, 85}, {3900, 70}, {3800, 55}, {3750, 45},
  {3700, 30}, {3650, 20}, {3550, 10}, {3450, 5}, {3300, 0},
};
static const uint8_t BATTERY_POINTS =
    sizeof(BATTERY_CURVE) / sizeof(BATTERY_CURVE[0]);

static uint16_t g_batteryMock = 3900;   // used until BATTERY_SENSE is on

static void batterySetMock(uint16_t mv) { g_batteryMock = mv; }

// Millivolts at the cell, not at the pin.
static uint16_t batteryMilliVolts() {
#if BATTERY_SENSE
  // Several reads: the first after switching the ADC is the least
  // trustworthy, and the divider is a high-impedance source.
  uint32_t total = 0;
  for (uint8_t i = 0; i < 16; i++) total += analogReadMilliVolts(BATTERY_PIN);
  return (uint16_t)((total / 16) * BATTERY_RATIO);
#else
  return g_batteryMock;
#endif
}

static bool batteryCharging() { return batteryMilliVolts() >= CHARGE_MV; }

static uint8_t batteryPercent() {
  const uint16_t mv = batteryMilliVolts();
  if (mv >= BATTERY_CURVE[0].mv) return 100;
  for (uint8_t i = 1; i < BATTERY_POINTS; i++) {
    const BatteryPoint &hi = BATTERY_CURVE[i - 1];
    const BatteryPoint &lo = BATTERY_CURVE[i];
    if (mv >= lo.mv) {
      const uint16_t span = hi.mv - lo.mv;
      return (uint8_t)(lo.pct + (uint32_t)(mv - lo.mv) * (hi.pct - lo.pct) / span);
    }
  }
  return 0;
}

static bool batteryIsLow() {
  return !batteryCharging() && batteryPercent() < BATTERY_LOW;
}

#endif  // BHASAGOTCHI_BATTERY_H
