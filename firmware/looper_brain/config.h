// Calibration of this box, and default settings
#pragma once

struct Axis { byte ch; int rest; int full; };
struct Stick { Axis up; Axis right; byte push; };  // push = bit number
struct Pot { byte ch; int minRaw; int maxRaw; };

// Tracks 1-8, mic stick, track stick
const Stick STICKS[10] PROGMEM = {
  {{14, 502, 0}, {15, 518, 0}, 9},
  {{12, 526, 0}, {13, 526, 0}, 8},
  {{10, 483, 0}, {11, 508, 0}, 7},
  {{8, 520, 0}, {9, 508, 0}, 6},
  {{6, 524, 0}, {7, 509, 0}, 5},
  {{4, 507, 0}, {5, 506, 0}, 4},
  {{2, 515, 0}, {3, 509, 0}, 3},
  {{0, 501, 0}, {1, 512, 0}, 2},
  {{16, 502, 1022}, {19, 505, 1022}, 0},
  {{17, 509, 1021}, {18, 506, 1021}, 1},
};

// CC 20-35: big knobs, mic sends, track sends, sliders 1-8
const Pot POTS[16] PROGMEM = {
  {20, 1022, 0}, {27, 1023, 0},
  {21, 1023, 0}, {22, 1023, 0}, {23, 1023, 0},
  {24, 1023, 0}, {25, 1023, 0}, {26, 1023, 0},
  {28, 1023, 0}, {29, 1023, 0}, {30, 1023, 0}, {31, 1023, 0},
  {32, 1023, 0}, {33, 1023, 0}, {34, 1023, 0}, {35, 1023, 0},
};

// hold times, press/release and brightness are SuperConfig settings
const byte UP_PCT = 50;           // track Up (record) fires here
   // super hold Down: clear all
#define MAX_MA 1800               // LEDs have their own 2 A supply