# Reactive MIDI Piano LED Visualizer: Color Evolution Edition

This project bridges a MIDI-enabled piano or keyboard with a WS2812B addressable LED strip. This specific version features a **Key-Press Driven Color Evolution** system: as you play, the lights smoothly transition through a curated palette of colors based purely on how many notes you hit.

## 🌟 Features

* **Key-Press Color Evolution:** The colors don't change based on a timer—they change based on your playing! The system counts every note you press and slowly morphs the LED color towards a new target over the course of 175 keystrokes.
* **Curated Random Palette:** The lights cycle randomly through 5 distinct, vibrant colors: Chill Blue, Gold, Red, Green, and Purple. 
* **Color Holding:** Once a transition completes, the system "holds" on that solid color for 25 keystrokes, letting you enjoy the pure color before seamlessly beginning the morph to the next random color.
* **Instant Reactivity:** Lights illuminate the exact moment a key is pressed and turn off the moment it is released.
* **Smart Key Alignment:** Uses a `0.83` scaling multiplier to perfectly map an 88-key piano to a 74-LED strip, preventing the lights from drifting out of sync with higher notes.
* **Enhanced Visibility:** Lights up **two adjacent LEDs** for every single key press, creating a wider, more prominent block of light.

## 🎨 How the Color Shifting Works

Instead of shifting lights physically across the strip, this code shifts the **RGB color palette** globally as you play:
1. **Boot:** The system picks a random starting color and a random target color.
2. **The Climb (175 Notes):** Every time you strike a key, the current color inches closer to the target color. 
3. **The Hold (25 Notes):** Once you hit 175 notes, the target color is reached. The system locks this color in for the next 25 notes.
4. **The Reset:** After the hold phase, the current color becomes the new baseline, a new random target is selected, and the 175-note transition begins again.

## 🛠 Hardware Requirements

* **Microcontroller:** FastLED-compatible board (Arduino Uno, Mega, ESP32, Teensy, etc.)
* **LED Strip:** WS2812B Addressable LED Strip (Configured for 74 LEDs)
* **MIDI Keyboard:** Capable of sending MIDI Note On/Off data
* **Power Supply:** Adequate 5V power supply for the LED strip

## 💻 Software Dependencies

* [FastLED Library](https://github.com/FastLED/FastLED)
* [Arduino MIDI Library](https://github.com/FortySevenEffects/arduino_midi_library)
* [Hairless MIDI](https://projectgus.github.io/hairless-midiserial/): Uses a custom baud rate of `115200` to allow MIDI data to travel over standard USB.

## ⚙️ Configuration

You can tweak the pacing of the color evolution by adjusting these variables at the top of the code:

```cpp
#define DATAPIN 5        // The pin connected to the LED strip
#define NUMLEDS 74       // Total number of LEDs
#define BRIGHTNESS 50    // Maximum brightness (0-255)

// Color Evolution Settings
double transitionThreshold = 175.0; // Notes required to complete a color fade
int holdCountMax = 25;              // Notes to hold a solid color before fading again
```
