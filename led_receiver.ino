#include <FastLED.h>

#define NUM_LEDS 42
#define DATA_PIN 6
#define MAX_MA   1000   // Safe for USB power; raise to 1000+ only with an external 5V supply

CRGB leds[NUM_LEDS];

// Frame from the PC: 0xAA 0x55, then 42 x (R, G, B) = 126 bytes
void setup() {
  Serial.begin(115200);
  Serial.setTimeout(20);
  FastLED.addLeds<WS2812B, DATA_PIN, GRB>(leds, NUM_LEDS);
  FastLED.setMaxPowerInVoltsAndMilliamps(5, MAX_MA);

  // Brief startup sweep check across all 42 LEDs
  fill_solid(leds, NUM_LEDS, CRGB(0, 30, 0));
  FastLED.show();
  delay(500);

  FastLED.clear();
  leds[0] = CRGB(0, 40, 0);   // dim green on LED 1 = sketch is running
  FastLED.show();
}

void loop() {
  static bool sawFirstHeader = false;

  while (Serial.available() > 0) {
    uint8_t b = Serial.read();

    if (!sawFirstHeader) {
      sawFirstHeader = (b == 0xAA);
      continue;
    }

    if (b == 0xAA) {
      continue;
    }

    sawFirstHeader = false;
    if (b != 0x55) {
      continue;
    }

    const size_t frameBytes = NUM_LEDS * 3;
    if (Serial.readBytes((uint8_t*)leds, frameBytes) == frameBytes) {
      FastLED.show();
    }
  }
}
