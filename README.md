# Reactive MIDI Piano LED Visualizer: Color Evolution Edition

This project bridges a MIDI-enabled piano or keyboard with a WS2812B addressable LED strip. This specific version features a **Key-Press Driven Color Evolution** system: as you play, the lights smoothly transition through a curated palette of colors based purely on how many notes you hit.

## 🎹 Two Setups

The lights look the same either way. What differs is how the notes get from the piano to the Arduino.

| | Standalone (no computer) | Hairless MIDI |
|---|---|---|
| **Folder** | [`piano_lights_standalone`](piano_lights_standalone) | [`piano_lights_hairless`](piano_lights_hairless) |
| **How notes travel** | Piano → OTG adapter → Arduino | Piano → computer running Hairless MIDI → Arduino |
| **Board** | Arduino Due only | Arduino with a USB serial port, such as the Uno, Mega or Due |
| **Each time you play** | Turn on the piano | Start the computer and Hairless MIDI, and select the piano again if it was turned off |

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

Both setups need:

* **LED Strip:** WS2812B Addressable LED Strip (Configured for 74 LEDs), with its data wire on pin 5
* **MIDI Keyboard:** A piano or keyboard that sends MIDI over USB
* **Power Supply:** Adequate 5V power for the LED strip. If the lights flicker or show wrong colors, give the strip its own 5V supply and connect its ground to the Arduino's ground.

The standalone setup also needs:

* **Arduino Due:** Its native USB port can read the piano directly
* **USB OTG Adapter:** Micro-USB male to USB-A female
* **USB Charger:** 5V, 2A or more

## 🔌 Standalone Setup (No Computer)

The Due has two micro-USB ports. The **programming port** is next to the round power jack, and the **native port** is the other one.

1. In the Arduino IDE, install the **Arduino SAM Boards** package and the libraries listed below.
2. Connect the programming port to your computer, open `piano_lights_standalone/piano_lights_standalone.ino`, choose **Arduino Due (Programming Port)**, and upload.
3. Connect the piano's USB cable to the OTG adapter, and the adapter to the **native port**.
4. Move the programming port's cable from the computer to the USB charger.

From then on, just turn the piano on and off. The Arduino reconnects by itself within a few seconds.

**Libraries**

* [FastLED](https://github.com/FastLED/FastLED) **3.7.0**. Versions 3.7.8, 3.9.20 and 3.10.10 don't compile for the Due.
* [USBHost](https://github.com/arduino-libraries/USBHost) 1.0.5

**Troubleshooting:** Connect the programming port to a computer and open the Serial Monitor at `115200` to see when the piano connects. To see every note as well, set `TEST_MODE` to `1` and upload again. The lights stay off in test mode.

Tested with a Yamaha P-225. Other class-compliant USB MIDI keyboards should work when plugged in directly, without a USB hub.

## 💻 Hairless MIDI Setup

1. Open `piano_lights_hairless/piano_lights_hairless.ino` in the Arduino IDE and upload it.
2. Connect both the piano and the Arduino to the computer.
3. Open Hairless MIDI, set its baud rate to `115200`, then select the Arduino as the serial port and the piano as the MIDI input.

**Libraries**

* [FastLED](https://github.com/FastLED/FastLED) (use 3.7.0 on a Due)
* [Arduino MIDI Library](https://github.com/FortySevenEffects/arduino_midi_library)
* [Hairless MIDI](https://projectgus.github.io/hairless-midiserial/) (runs on the computer)

## ⚙️ Configuration

You can tweak the pacing of the color evolution by adjusting these variables at the top of either program:

```cpp
#define DATAPIN 5        // The pin connected to the LED strip
#define NUMLEDS 74       // Total number of LEDs
#define BRIGHTNESS 50    // Maximum brightness (0-255)

// Color Evolution Settings
double transitionThreshold = 175.0; // Notes required to complete a color fade
int holdCountMax = 25;              // Notes to hold a solid color before fading again
```
