# Hardware notes

## Pin assignment

| Signal | ATmega328P pin |
|---|---|
| DS18B20 data | D2 |
| Push button | D3 to GND |
| DS18B20 switched VDD control | D4 |
| WS2812 data | D5 |
| OLED SDA | A4 |
| OLED SCL | A5 |

OLED I²C address: `0x3C`.

## Supporting components

The project documentation specifies a 330 Ω resistor in series with the WS2812 data signal, a 4.7 kΩ pull-up on the DS18B20 data line, and a 470 µF or larger capacitor across the LED supply.

## Important power note

The firmware configures D4 as `SENSOR_POWER_PIN` and switches it to control sensor power during recovery. Wire the DS18B20 VDD to the controlled supply arrangement intended by the circuit. Do not assume the sensor is powered directly and permanently from the 5 V rail if you expect firmware power-cycling to operate.

The original article's schematic should be treated as the authority for physical wiring. A new schematic has not been reconstructed in this package.
