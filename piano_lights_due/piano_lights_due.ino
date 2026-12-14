// Piano LED lights for the Arduino Due, with no computer involved.
//
// Native USB port:  OTG adapter -> USB cable -> piano
// Programming port: phone charger (or a computer, to upload and see messages)
//
// Libraries: USBHost 1.0.5 and FastLED 3.7.0. FastLED 3.7.8, 3.9.20 and 3.10.10
// were tried and don't compile with the Due's compiler.

#include <FastLED.h>
#include <Usb.h>
#include "DueUsbMidi.h"

// ---- User Settings --------------------------
#ifndef TEST_MODE
#define TEST_MODE 0 // 1 = print notes to the Serial Monitor (115200), lights off
#endif
#define DATAPIN 5
#define NUMLEDS 74
#define BRIGHTNESS 50
#define NOTESTART 21
// ---------------------------------------------

// Continuous Controller Numbers
static const uint8_t redCC = 21, greenCC = 22, blueCC = 23;

const uint8_t colorCount = 5;
// LED Color Values - Chill Blue, Gold, Red, Green, Purple
const uint8_t colorR[colorCount] = {27, 255, 255, 0, 128};
const uint8_t colorG[colorCount] = {156, 215, 0, 255, 0};
const uint8_t colorB[colorCount] = {255, 0, 0, 0, 128};

uint8_t currentColorIndex = 0;
uint8_t targetColorIndex = 0;
uint8_t rVal, gVal, bVal; // Current RGB values

int notePressCount = 0;
double transitionThreshold = 175.0; // How many notes before reaching target color

int holdCount = 0;
bool holdingColor = false;
int holdCountMax = 25; // How many notes we're holding the target color

CRGB leds[NUMLEDS];
bool ledState[NUMLEDS];
bool ledsChanged = false;

USBHost usb;
DueUsbMidi midi(usb); // must come after usb
bool wasConnected = false;

void setup() {
  Serial.begin(115200);

  if (!TEST_MODE) {
    FastLED.addLeds<WS2812B, DATAPIN, GRB>(leds, NUMLEDS);
    FastLED.setBrightness(BRIGHTNESS);
  }

  randomSeed(analogRead(0));
  currentColorIndex = random(colorCount);
  rVal = colorR[currentColorIndex];
  gVal = colorG[currentColorIndex];
  bVal = colorB[currentColorIndex];
  targetColorIndex = selectRandomColor(currentColorIndex);

  clearLights();
  Serial.println("Ready. Waiting for the piano...");
}

void loop() {
  midi.update(handleMidi);
  reportConnection();

  // Update the strip once per batch of notes, so chords light up together.
  if (ledsChanged) {
    ledsChanged = false;
    if (!TEST_MODE) FastLED.show();
  }
}

void reportConnection() {
  static uint32_t reportedFailures = 0;
  if (midi.failedAttempts != reportedFailures) {
    reportedFailures = midi.failedAttempts;
    Serial.print("Connection failed, retrying. Error 0x");
    Serial.print(midi.lastError, HEX);
    printDevice();
  }

  static uint32_t reportedDips = 0;
  static uint32_t lastDipReport = 0;
  if (midi.powerDips() != reportedDips && millis() - lastDipReport > 1000) {
    reportedDips = midi.powerDips();
    lastDipReport = millis();
    Serial.print("USB power dips so far: ");
    Serial.println(reportedDips);
  }

  static uint32_t reportedLost = 0;
  if (midi.lostConnections != reportedLost) {
    reportedLost = midi.lostConnections;
    Serial.println("Connection stopped working. Restarting the USB port.");
  }

  if (midi.connected() == wasConnected) return;
  wasConnected = midi.connected();
  if (wasConnected) {
    Serial.print("Piano connected.");
    printDevice();
  } else {
    Serial.println("Piano disconnected.");
    clearLights(); // the piano can't send note-offs once it's off
  }
}

void printDevice() {
  Serial.print(" Device ");
  Serial.print(midi.vendorId, HEX);
  Serial.print(":");
  Serial.print(midi.productId, HEX);
  Serial.print(", description ");
  Serial.print(midi.descriptorLength);
  Serial.println(" bytes");
}

void handleMidi(uint8_t status, uint8_t data1, uint8_t data2) {
  uint8_t type = status & 0xF0;

  if (TEST_MODE) {
    if (type == 0x90 && data2 > 0) Serial.print("Note on  ");
    else if (type == 0x80 || type == 0x90) Serial.print("Note off ");
    else if (type == 0xB0) Serial.print("Control  ");
    else return;
    Serial.print(data1);
    Serial.print("  value ");
    Serial.println(data2);
    return;
  }

  // A note-on with zero velocity means note-off.
  if (type == 0x90 && data2 > 0) handleNoteOn(data1);
  else if (type == 0x80 || type == 0x90) handleNoteOff(data1);
  else if (type == 0xB0) handleControlChange(data1, data2);
}

// Select a random color that's different from the current one
uint8_t selectRandomColor(uint8_t currentColor) {
  uint8_t newColor;
  do {
    newColor = random(colorCount);
  } while (newColor == currentColor);
  return newColor;
}

bool checkHoldColor() {
  if (!holdingColor) return false;

  holdCount++;
  if (holdCount >= holdCountMax) {
    holdCount = 0;
    holdingColor = false;
    currentColorIndex = targetColorIndex;
    targetColorIndex = selectRandomColor(currentColorIndex);
  }
  return true;
}

// Update the RGB values based on the notePressCount
void updateColor() {
  if (checkHoldColor()) return;

  double ratio = constrain(notePressCount / transitionThreshold, 0.0, 1.0);
  rVal = colorR[currentColorIndex] + ratio * (colorR[targetColorIndex] - colorR[currentColorIndex]);
  gVal = colorG[currentColorIndex] + ratio * (colorG[targetColorIndex] - colorG[currentColorIndex]);
  bVal = colorB[currentColorIndex] + ratio * (colorB[targetColorIndex] - colorB[currentColorIndex]);

  if (notePressCount >= transitionThreshold) {
    notePressCount = 0;
    holdingColor = true;
  }
}

int noteToLed(uint8_t note) {
  return round((note - NOTESTART) * .83);
}

void handleNoteOn(uint8_t note) {
  notePressCount++;
  updateColor();

  int led = noteToLed(note);
  setLight(led, true);
  setLight(led + 1, true);
}

void handleNoteOff(uint8_t note) {
  int led = noteToLed(note);
  setLight(led, false);
  setLight(led + 1, false);
}

void handleControlChange(uint8_t number, uint8_t value) {
  switch (number) {
    case redCC:   rVal = map(value, 0, 127, 0, 255); break;
    case greenCC: gVal = map(value, 0, 127, 0, 255); break;
    case blueCC:  bVal = map(value, 0, 127, 0, 255); break;
    default: return;
  }
  for (int i = 0; i < NUMLEDS; i++) {
    if (ledState[i]) setLight(i, true);
  }
}

void setLight(int index, bool on) {
  if (index < 0 || index >= NUMLEDS) return; // e.g. transposed beyond the strip
  ledState[index] = on;
  leds[index] = on ? CRGB(rVal, gVal, bVal) : CRGB(0, 0, 0);
  ledsChanged = true;
}

void clearLights() {
  for (int i = 0; i < NUMLEDS; i++) setLight(i, false);
}
