# Wiring reference

This document is a quick wiring checklist. See the root `README.md` for full build and safety notes.

## Signal map

| Signal | AT89S52 pin |
|---|---|
| MAX7219 DIN | P1.0 |
| MAX7219 CLK | P1.1 |
| MAX7219 LOAD/CS | P1.2 |
| Buzzer driver input | P1.3 |
| DS3231 SDA | P2.0 |
| DS3231 SCL | P2.1 |
| MODE | P3.0 |
| UP | P3.1 |
| DOWN | P3.2 |
| SNOOZE | P3.3 |
| STOP | P3.4 |

## Power and grounding

- Use a regulated 5 V supply suitable for the complete circuit.
- Connect all module grounds and the AT89S52 ground together.
- Check the DS3231 breakout board's permitted supply voltage.
- Check the MAX7219 module's supply and display type.
- Place local decoupling capacitors near the MCU and display driver.
- Do not connect the buzzer directly to an MCU pin; use a transistor driver.

## 8051 clock/reset

- 11.0592 MHz crystal between XTAL1 and XTAL2.
- 33 pF capacitor from each crystal terminal to ground.
- EA (pin 31) tied high for internal program memory.
- Use the reset network recommended by the AT89S52 datasheet.
