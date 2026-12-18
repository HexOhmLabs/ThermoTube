# HexOhm ThermoTube
![ThermoTube demonstration](ThermoTube-demo.gif)
<br>
An Arduino-based tube thermometer using a DS18B20 temperature sensor, a 72×40 SSD1315 OLED and a 15-pixel WS2812 RGB LED bar.

This repository packages the supplied `thermo_barCF.ino` firmware with hardware and operating documentation. The firmware is retained as supplied; no behavioural or hardware changes have been made in this release package.

## Hardware

| Part | Configuration |
|---|---|
| Microcontroller | Arduino Pro Mini / ATmega328P, 5 V, 16 MHz |
| OLED | SSD1315, 72×40, I²C, address `0x3C` |
| Temperature sensor | DS18B20 |
| RGB LEDs | 15 × WS2812 |
| LED data | D5 |
| Button | D3, connected to GND |
| DS18B20 data | D2 |
| DS18B20 switched supply | D4 |
| OLED SDA / SCL | A4 / A5 |

### Additional components noted in the project design

- 330 Ω series resistor on the WS2812 data line.
- 4.7 kΩ pull-up resistor on the DS18B20 data line.
- 470 µF or larger capacitor across the LED supply.

Check the actual board, sensor wiring and LED power arrangement before applying power. The firmware controls the DS18B20 supply through D4; the sensor VDD must be wired accordingly for that recovery feature to work.

## Arduino libraries

Install these libraries through the Arduino IDE Library Manager:

- **Adafruit NeoPixel**
- **OneWire**

`Wire` and `EEPROM` are included with the Arduino AVR core. The sketch contains its own small SSD1315 OLED driver and does not use `DallasTemperature` or an external `SSD1315` library.

## Build and upload

1. Open `Firmware/thermo_barCF.ino` in Arduino IDE.
2. Select **Arduino Pro or Pro Mini** (or the matching ATmega328P board definition).
3. Select **ATmega328P (5 V, 16 MHz)**.
4. Select the correct serial port and upload method for your Pro Mini.
5. Connect the display, sensor, button and LED bar according to the pin table above.

The 72×40 display settings are defined near the beginning of the sketch. `OLED_X_OFFSET` is set to `28`; `OLED_FLIP` controls orientation.

## Controls

### Normal operation

| Input | Action |
|---|---|
| 1 click | Next effect |
| 2 clicks | Enter flame mode / next flame colour |
| 3 clicks | LEDs off |
| 4 clicks | Previous flame colour |
| Long press (about 0.9 s) | Brightness menu |

A button press wakes the LEDs after they have been switched off.

### Brightness menu

- Single click: advance through the nine brightness levels.
- Double click: enter the Celsius/Fahrenheit selection screen.
- Single click on the unit screen: toggle °C / °F.
- Five seconds without input: return to normal operation.

Settings for effect, flame selection, brightness and temperature unit are stored in EEPROM.

## Firmware features

- Liquid, pointer, spectrum, rainbow and flame effects.
- 20 predefined flame palettes, calculated palettes and special flame selections.
- Temperature-based colour palette covering −5 °C to 45 °C.
- Smooth LED position movement and temperature-trend overlay.
- DS18B20 scratchpad CRC checking and recovery logic.
- OLED temperature display, error indication and optional history graph.

## Firmware notes

The supplied sketch currently treats the DS18B20 power-on value of 85 °C (`0x0550`) as a sensor-reset error. It also uses D4 to switch sensor power and expects the sensor VDD wiring to support that arrangement. These are characteristics of the supplied source, not additional hardware assumptions.

## Repository contents

```text
HexOhm-ThermoTube/
├── README.md
├── Firmware/
│   └── thermo_barCF.ino
├── Hardware/
│   └── README.md
└── Documentation/
    └── Operation.md
```

## Original project

Based on the [original project on Instructables](https://www.instructables.com/ThermoTube-for-Arduino-Using-ATmega286-046-Inch-Lc/).
The original project and its author should be credited in any public release derived from it. Confirm the original author's reuse terms before redistributing source, photographs, diagrams or enclosure files.

## License

No redistribution license is asserted by this repository package. Add a license only after confirming the rights and permissions for the firmware and other included material.
