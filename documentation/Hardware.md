# Hardware

## Wiring

| Part | Pin | XIAO ESP32-C3 |
|---|---|---|
| OLED | SDA | D4 (GPIO6) |
| OLED | SCL | D5 (GPIO7) |
| OLED | VCC / GND | 3V3 / GND |
| TTP233 | OUT | D2 (GPIO4) |
| TTP233 | VCC / GND | 3V3 / GND |
| Li-Po | + / - | BAT+ / BAT- |

Pins are defined in `firmware/include/HardwareConfig.h`.

## Checks before connecting the battery

1. **Polarity.** Confirm with a multimeter. Battery connectors are not wired consistently, and reversed polarity can destroy the board.
2. **Charging current.** Compare the board's charge current, from Seeed's documentation for your revision, with the maximum on the battery's datasheet. A 300 mAh cell is often limited to 150 mA (0.5C) or 300 mA (1C). If the board exceeds the limit, do not charge through it. Use a charger set for the cell. A series resistor is not a fix.
3. **Never** connect the battery to 3V3.
4. Watch the cell's temperature during the first full charge.

## Checks on first boot

- **OLED.** The firmware looks for the display at 0x3C, then 0x3D. Four taps followed by a hold shows the address found. If the picture is garbled or shifted, the controller may not be SSD1306-compatible, and `hal/OLEDDriver` needs a different driver.
- **Touch.** The module must drive OUT high while touched. If yours is active-low, change its solder jumper or invert `TouchDriver::read()`.

## Optional: battery level

The XIAO ESP32-C3 does not connect the battery to an ADC pin, so the level shows as unavailable by default. To add it:

1. Connect BAT+ to D1 (GPIO3) through a 220 kΩ resistor, and D1 to GND through another 220 kΩ resistor. This halves the voltage, which keeps it within the ADC's range.
2. Add a 100 nF capacitor from D1 to GND to steady the reading.
3. Measure D1 with a multimeter before connecting it. It should read about half the battery voltage, and never more than 2.2 V.
4. Uncomment `-DBATTERY_SENSE_PIN=3` in `firmware/platformio.ini` and rebuild.
5. Compare the voltage on the dashboard with the multimeter. If they differ, add `-DBATTERY_DIVIDER_RATIO=<battery volts / pin volts>`.

The percentage is estimated from voltage and is approximate. It reads high while charging. The board has no charge-status signal, so charging is not shown.

## Power measurements

To be filled in on the assembled device (SDD 23.4).

| Mode | Current |
|---|---|
| Active, Wi-Fi connected | |
| Quiet | |
| Sleep, Wi-Fi on | |
| Sleep, Wi-Fi off | |
| Deep sleep | |
| NVD check (peak) | |
