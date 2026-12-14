#include <FastLED.h>
#include <MIDI.h>


// ---- User Settings --------------------------
#define DATAPIN 5
#define NUMLEDS 74
#define BRIGHTNESS 50
#define BAUDRATE 115200 // For Hairless
#define NOTESTART 21
// ----------------------------------------

// Continuous Controller Numbers
static const uint8_t
redCC   = 21,
greenCC = 22,
blueCC  = 23;

// Settings
static const uint8_t
Pin = DATAPIN,
NumLEDs = NUMLEDS,
minNote = NOTESTART,
maxNote = minNote + NumLEDs,
maxBright = BRIGHTNESS;

const uint8_t colorCount = 5;
// LED Color Values - Chill Blue, Gold, Red, Green, Purple
const uint8_t colorR[colorCount] = {27, 255, 255, 0, 128};
const uint8_t colorG[colorCount] = {156, 215, 0, 255, 0};
const uint8_t colorB[colorCount] = {255, 0, 0, 0, 128};

uint8_t currentColorIndex = 0; // Index of current color
uint8_t targetColorIndex = 0;  // Index of target color
uint8_t rVal, gVal, bVal;      // Current RGB values

int notePressCount = 0; // Counter for notes pressed
double transitionThreshold = 175.0; // How many notes before reaching target color

int holdCount = 0; // Counter to hold the color
boolean holdingColor = false; // Flag to indicate holding color
int holdCountMax = 25; // How many notes we're holding

// Build the LED strip
CRGB leds[NumLEDs];
boolean ledState[NumLEDs];

// Create the MIDI Instance
struct CustomBaud : public midi::DefaultSettings {
  static const long BaudRate = BAUDRATE;
};
MIDI_CREATE_CUSTOM_INSTANCE(HardwareSerial, Serial, MIDI, CustomBaud);

// Select a random color that's different from the current one
uint8_t selectRandomColor(uint8_t currentColor) {
  uint8_t newColor;
  do {
    newColor = random(colorCount);
  } while (newColor == currentColor);
  
  return newColor;
}

void setup() {
  FastLED.addLeds<WS2812B, Pin, GRB>(leds, NumLEDs);
  FastLED.setBrightness(maxBright);
  
  // Seed the random number generator
  randomSeed(analogRead(0));
  
  // Pick a random starting color
  currentColorIndex = random(colorCount);
  // Set initial color values
  rVal = colorR[currentColorIndex];
  gVal = colorG[currentColorIndex];
  bVal = colorB[currentColorIndex];
  
  // Pick a random target color (different from current)
  targetColorIndex = selectRandomColor(currentColorIndex);
  
  FastLED.show();

  MIDI.setHandleNoteOn(handleNoteOn);
  MIDI.setHandleNoteOff(handleNoteOff);
  MIDI.setHandleControlChange(handleControlChange);
  MIDI.begin(MIDI_CHANNEL_OMNI);
}

void loop() {
  MIDI.read(); // Check for MIDI messages every loop
}

boolean checkHoldColor() {
  if (holdingColor) {
    holdCount++;
    if (holdCount >= holdCountMax) {
      holdCount = 0;
      holdingColor = false;
      
      // When we finish holding, set current color to target
      currentColorIndex = targetColorIndex;
      // And select a new random target color
      targetColorIndex = selectRandomColor(currentColorIndex);
    }
    return true;
  }
  return false;
}


// Update the RGB values based on the notePressCount
void updateColor() {
  // Hold at the targeted color for couple of notes before transitioning back
  if (checkHoldColor()) {
    return;
  }

  double ratio = (double)notePressCount / transitionThreshold;
  ratio = constrain(ratio, 0.0, 1.0);

  // Transition from current color to target color
  rVal = colorR[currentColorIndex] + ratio * (colorR[targetColorIndex] - colorR[currentColorIndex]);
  gVal = colorG[currentColorIndex] + ratio * (colorG[targetColorIndex] - colorG[currentColorIndex]);
  bVal = colorB[currentColorIndex] + ratio * (colorB[targetColorIndex] - colorB[currentColorIndex]);

  if (notePressCount >= transitionThreshold) {
    notePressCount = 0;
    holdingColor = true; // Start holding the color
  }
}


void handleNoteOn(byte channel, byte note, byte velocity) {
  notePressCount++;
  updateColor();

  int myNum = round((note - minNote)*.83);
  ledON(myNum);
  ledON(myNum + 1);
  show();
}

void handleNoteOff(byte channel, byte note, byte velocity) {
  int myNum = round((note - minNote)*.83);
  ledOFF(myNum);
  ledOFF(myNum + 1);
  show();
}

void handleControlChange(byte channel, byte number, byte value) {
  switch (number) {
    case redCC:
      rVal = map(value, 0, 127, 0, 255);
      redraw();
      break;
    case greenCC:
      gVal = map(value, 0, 127, 0, 255);
      redraw();
      break;
    case blueCC:
      bVal = map(value, 0, 127, 0, 255);
      redraw();
      break;
  }
}

void ledON(uint8_t index) {
  ledState[index] = 1;
  setLED(index, rVal, gVal, bVal);
}

void ledOFF(uint8_t index) {
  ledState[index] = 0;
  setLED(index, 0, 0, 0);
}

void setLED(uint8_t index, uint8_t r, uint8_t g, uint8_t b) {
  leds[index].r = r;
  leds[index].g = g;
  leds[index].b = b;
} 

void redraw() {
  for (int i = 0; i < NumLEDs; i++) {
    if (ledState[i] == 1) {
      ledON(i);
    }
  }
  show();
}

void show() {
  FastLED.show();
}