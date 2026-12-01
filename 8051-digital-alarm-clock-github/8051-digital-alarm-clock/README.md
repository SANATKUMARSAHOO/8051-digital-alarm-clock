# 8051 Digital Alarm Clock with 5-Minute Snooze

An Embedded C project for an **AT89S52 (8051) microcontroller**, **DS3231 RTC**, and **MAX7219 six-digit seven-segment display**.

## Features

- 24-hour real-time clock display in `HH.MM.SS` format
- DS3231 battery-backed timekeeping
- User-adjustable hours and minutes
- User-configurable alarm hours and minutes
- Active buzzer alarm
- Five-minute snooze
- Stop/dismiss button
- MAX7219 handles display multiplexing

## Hardware

| Part | Quantity |
|---|---:|
| AT89S52 | 1 |
| DS3231 RTC module with backup battery | 1 |
| MAX7219 six-digit common-cathode display module | 1 |
| 11.0592 MHz crystal | 1 |
| 33 pF capacitors | 2 |
| 5 V active buzzer | 1 |
| BC547 or equivalent NPN transistor | 1 |
| 1 kΩ base resistor | 1 |
| Tactile push buttons | 5 |
| 4.7 kΩ I2C pull-ups | 2, if not already fitted |
| Regulated 5 V supply | 1 |
| Breadboard/PCB and jumper wires | As required |

**Important:** The MAX7219 is intended for common-cathode displays. Confirm the display module's pin labels and supply voltage before wiring.

## Pin connections

### MAX7219

| MAX7219 | AT89S52 |
|---|---|
| DIN | P1.0 |
| CLK | P1.1 |
| LOAD/CS | P1.2 |
| VCC | +5 V |
| GND | GND |

### DS3231

| DS3231 | AT89S52 |
|---|---|
| SDA | P2.0 |
| SCL | P2.1 |
| VCC | +5 V (module-dependent; check board) |
| GND | GND |

Use 4.7 kΩ pull-ups from SDA and SCL to the appropriate logic supply if the RTC board does not already include them. All modules must share ground.

### Buttons

Each button connects its assigned MCU pin to GND. Inputs are active-low.

| Button | AT89S52 |
|---|---|
| MODE | P3.0 |
| UP | P3.1 |
| DOWN | P3.2 |
| SNOOZE | P3.3 |
| STOP | P3.4 |

### Buzzer driver

- P1.3 to 1 kΩ resistor to BC547 base
- BC547 emitter to GND
- BC547 collector to buzzer negative
- Buzzer positive to +5 V

Check the buzzer's current rating. Use a suitable transistor and protection components for the selected buzzer.

### AT89S52 minimum system

- Pin 40 (VCC) to +5 V
- Pin 20 (GND) to GND
- Pin 31 (EA) to +5 V
- 11.0592 MHz crystal between pins 18 and 19
- 33 pF capacitor from each crystal pin to GND
- Reset circuit on pin 9 according to the AT89S52 datasheet

Use a regulated 5 V supply and verify polarity before inserting the IC.

## Button operation

| Button | Function |
|---|---|
| MODE, first press | Set clock hours |
| MODE, second press | Set clock minutes |
| MODE, third press | Set alarm hours |
| MODE, fourth press | Set alarm minutes |
| MODE, fifth press | Return to clock display |
| UP | Increase selected value |
| DOWN | Decrease selected value |
| SNOOZE | Silence active alarm for five minutes |
| STOP | Dismiss active alarm |

The default alarm is 07:00. The clock time is stored by the DS3231. Alarm settings are currently held in RAM and return to 07:00 after a complete power loss.

## Build with Keil µVision 5

1. Create a new project and select **Atmel AT89S52**.
2. Add `src/main.c` to the project.
3. Set the target crystal frequency to 11.0592 MHz.
4. In **Options for Target → Output**, enable **Create HEX File**.
5. Build the project.
6. Program the resulting HEX file into the AT89S52 using a programmer that explicitly supports this device.

The firmware uses Keil C51 syntax and the `reg52.h` device header.

## Bring-up and test sequence

1. Verify the 5 V rail and common ground.
2. Test the MAX7219 module independently.
3. Check DS3231 I2C wiring and verify the RTC is in 24-hour mode.
4. Set the clock with MODE/UP/DOWN.
5. Set the alarm to approximately two minutes ahead.
6. Verify the buzzer activates.
7. Press SNOOZE and verify it reactivates five minutes later.
8. Press STOP and verify the buzzer remains off for that alarm occurrence.
9. Remove main power briefly and verify the RTC retains time from its backup battery.

## Important limitations / next improvements

- Alarm time is not yet saved to non-volatile memory; it resets to 07:00 after power loss.
- The firmware expects the DS3231 hour register to be in 24-hour mode. Configure the RTC accordingly before use.
- The software delay is approximate and is used for button debounce, not timekeeping. The DS3231 is the time source.
- Validate the circuit and firmware on a current-limited 5 V supply before extended operation.
- Test I2C ACK handling, button bounce, alarm minute boundaries, snooze across midnight, and the exact display module before relying on the device.
- Add EEPROM storage (for example, a suitable I2C EEPROM) if alarm settings must survive power loss.

## Repository layout

```text
8051-digital-alarm-clock/
├── src/
│   └── main.c
├── docs/
│   └── wiring.md
├── .gitignore
├── LICENSE
└── README.md
```

## License

MIT. See [LICENSE](LICENSE).
