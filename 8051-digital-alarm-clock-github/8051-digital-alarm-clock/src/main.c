#include <reg52.h>

/*
 * Digital Alarm Clock with 5-Minute Snooze
 * MCU: AT89S52 (11.0592 MHz)
 * RTC: DS3231
 * Display: MAX7219, six-digit common-cathode module
 * Compiler: Keil C51
 *
 * Wiring:
 * MAX7219 DIN=P1.0, CLK=P1.1, LOAD/CS=P1.2
 * Active buzzer driver=P1.3
 * DS3231 SDA=P2.0, SCL=P2.1
 * MODE=P3.0, UP=P3.1, DOWN=P3.2, SNOOZE=P3.3, STOP=P3.4
 *
 * Buttons are active-low. Connect each switch between its MCU pin and GND.
 * Use external I2C pull-ups (typically 4.7k) if not already fitted to the RTC.
 */

sbit MAX_DIN  = P1^0;
sbit MAX_CLK  = P1^1;
sbit MAX_LOAD = P1^2;
sbit BUZZER   = P1^3;

sbit RTC_SDA  = P2^0;
sbit RTC_SCL  = P2^1;

sbit BTN_MODE   = P3^0;
sbit BTN_UP     = P3^1;
sbit BTN_DOWN   = P3^2;
sbit BTN_SNOOZE = P3^3;
sbit BTN_STOP   = P3^4;

#define DS3231_WRITE  0xD0
#define DS3231_READ   0xD1

#define KEY_MODE      0x01
#define KEY_UP        0x02
#define KEY_DOWN      0x04
#define KEY_SNOOZE    0x08
#define KEY_STOP      0x10

#define SET_NORMAL       0
#define SET_CLOCK_HOUR   1
#define SET_CLOCK_MIN    2
#define SET_ALARM_HOUR   3
#define SET_ALARM_MIN    4

unsigned char hour = 0;
unsigned char minute = 0;
unsigned char second = 0;

unsigned char alarm_hour = 7;
unsigned char alarm_minute = 0;

unsigned char setting_mode = SET_NORMAL;
unsigned char alarm_active = 0;
unsigned char alarm_latched = 0;
unsigned char snooze_active = 0;
unsigned char snooze_hour = 0;
unsigned char snooze_minute = 0;

/* ---------- Timing ---------- */

void delay_ms(unsigned int ms)
{
    unsigned int i, j;
    /*
     * Approximate software delay for 11.0592 MHz.
     * Button debounce only; it is not used as the clock timebase.
     */
    for (i = 0; i < ms; i++)
        for (j = 0; j < 112; j++);
}

/* ---------- MAX7219 ---------- */

void max7219_send(unsigned char address, unsigned char data)
{
    unsigned char i;

    MAX_LOAD = 0;

    for (i = 0; i < 8; i++) {
        MAX_DIN = (address & 0x80) ? 1 : 0;
        MAX_CLK = 0;
        MAX_CLK = 1;
        address <<= 1;
    }

    for (i = 0; i < 8; i++) {
        MAX_DIN = (data & 0x80) ? 1 : 0;
        MAX_CLK = 0;
        MAX_CLK = 1;
        data <<= 1;
    }

    MAX_LOAD = 1;
}

void max7219_init(void)
{
    max7219_send(0x0F, 0x00); /* Display test off */
    max7219_send(0x09, 0x3F); /* BCD decode on for digits 1..6 */
    max7219_send(0x0B, 0x05); /* Scan digits 0..5: six digits */
    max7219_send(0x0A, 0x07); /* Intensity: 0..15 */
    max7219_send(0x0C, 0x01); /* Normal operation */

    max7219_send(1, 0);
    max7219_send(2, 0);
    max7219_send(3, 0);
    max7219_send(4, 0);
    max7219_send(5, 0);
    max7219_send(6, 0);
}

/*
 * MAX7219 digit registers:
 * 6=hour tens, 5=hour units, 4=minute tens,
 * 3=minute units, 2=second tens, 1=second units.
 * Decimal points after HH and MM form HH.MM.SS.
 */
void display_time(void)
{
    max7219_send(6, hour / 10);
    max7219_send(5, 0x80 | (hour % 10));
    max7219_send(4, minute / 10);
    max7219_send(3, 0x80 | (minute % 10));
    max7219_send(2, second / 10);
    max7219_send(1, second % 10);
}

/* ---------- I2C bit-banged driver ---------- */

void i2c_delay(void)
{
    unsigned char i;
    for (i = 0; i < 8; i++);
}

void i2c_start(void)
{
    RTC_SDA = 1;
    RTC_SCL = 1;
    i2c_delay();
    RTC_SDA = 0;
    i2c_delay();
    RTC_SCL = 0;
}

void i2c_stop(void)
{
    RTC_SDA = 0;
    RTC_SCL = 1;
    i2c_delay();
    RTC_SDA = 1;
    i2c_delay();
}

/* Returns 1 when the slave ACKs, otherwise 0. */
bit i2c_write_byte(unsigned char value)
{
    unsigned char i;
    bit ack;

    for (i = 0; i < 8; i++) {
        RTC_SDA = (value & 0x80) ? 1 : 0;
        RTC_SCL = 1;
        i2c_delay();
        RTC_SCL = 0;
        value <<= 1;
    }

    RTC_SDA = 1;             /* Release SDA for ACK */
    RTC_SCL = 1;
    i2c_delay();
    ack = (RTC_SDA == 0);
    RTC_SCL = 0;

    return ack;
}

unsigned char i2c_read_byte(bit send_ack)
{
    unsigned char i;
    unsigned char value = 0;

    RTC_SDA = 1;             /* Release SDA */

    for (i = 0; i < 8; i++) {
        value <<= 1;
        RTC_SCL = 1;
        i2c_delay();
        if (RTC_SDA)
            value |= 0x01;
        RTC_SCL = 0;
        i2c_delay();
    }

    /* ACK low when more bytes are required; NACK high on final byte. */
    RTC_SDA = send_ack ? 0 : 1;
    RTC_SCL = 1;
    i2c_delay();
    RTC_SCL = 0;
    RTC_SDA = 1;

    return value;
}

/* ---------- DS3231 RTC ---------- */

unsigned char bcd_to_dec(unsigned char value)
{
    return (unsigned char)(((value >> 4) * 10) + (value & 0x0F));
}

unsigned char dec_to_bcd(unsigned char value)
{
    return (unsigned char)(((value / 10) << 4) | (value % 10));
}

bit rtc_write_register(unsigned char reg, unsigned char value)
{
    bit ok = 1;

    i2c_start();
    if (!i2c_write_byte(DS3231_WRITE)) ok = 0;
    if (!i2c_write_byte(reg)) ok = 0;
    if (!i2c_write_byte(value)) ok = 0;
    i2c_stop();

    return ok;
}

/* Read seconds, minutes and hours in one burst for a consistent time snapshot. */
bit rtc_read_time(void)
{
    unsigned char raw_seconds, raw_minutes, raw_hours;
    bit ok = 1;

    i2c_start();
    if (!i2c_write_byte(DS3231_WRITE)) ok = 0;
    if (!i2c_write_byte(0x00)) ok = 0;

    i2c_start();
    if (!i2c_write_byte(DS3231_READ)) ok = 0;

    raw_seconds = i2c_read_byte(1);
    raw_minutes = i2c_read_byte(1);
    raw_hours   = i2c_read_byte(0); /* NACK final byte */
    i2c_stop();

    if (!ok)
        return 0;

    second = bcd_to_dec(raw_seconds & 0x7F);
    minute = bcd_to_dec(raw_minutes & 0x7F);

    /* DS3231 24-hour mode: bit 6 must be zero. */
    if (raw_hours & 0x40)
        return 0; /* 12-hour mode detected; configure RTC for 24-hour mode. */

    hour = bcd_to_dec(raw_hours & 0x3F);

    if (hour > 23 || minute > 59 || second > 59)
        return 0;

    return 1;
}

bit rtc_write_time(void)
{
    bit ok = 1;

    /* DS3231 register 0x02 bit 6=0 selects 24-hour mode. */
    if (!rtc_write_register(0x00, dec_to_bcd(second))) ok = 0;
    if (!rtc_write_register(0x01, dec_to_bcd(minute))) ok = 0;
    if (!rtc_write_register(0x02, dec_to_bcd(hour))) ok = 0;

    return ok;
}

void rtc_init(void)
{
    unsigned char control;

    /* Read control register and clear EOSC (bit 7), preserving other settings. */
    i2c_start();
    i2c_write_byte(DS3231_WRITE);
    i2c_write_byte(0x0E);
    i2c_start();
    i2c_write_byte(DS3231_READ);
    control = i2c_read_byte(0);
    i2c_stop();

    control &= 0x7F;
    rtc_write_register(0x0E, control);
}

/* ---------- Button handling ---------- */

/*
 * Returns a bit mask for newly pressed buttons.
 * A key is reported once per press, after a simple debounce delay.
 */
unsigned char read_buttons(void)
{
    static unsigned char previous = 0x1F;
    unsigned char current;
    unsigned char pressed = 0;

    current = P3 & 0x1F;

    if (current != previous) {
        delay_ms(20);
        current = P3 & 0x1F;

        pressed = previous & (unsigned char)(~current);
        previous = current;
    }

    return pressed;
}

/* ---------- Setting adjustment ---------- */

void increase_setting(void)
{
    if (setting_mode == SET_CLOCK_HOUR)
        hour = (hour + 1) % 24;
    else if (setting_mode == SET_CLOCK_MIN)
        minute = (minute + 1) % 60;
    else if (setting_mode == SET_ALARM_HOUR)
        alarm_hour = (alarm_hour + 1) % 24;
    else if (setting_mode == SET_ALARM_MIN)
        alarm_minute = (alarm_minute + 1) % 60;

    if (setting_mode == SET_CLOCK_HOUR ||
        setting_mode == SET_CLOCK_MIN) {
        second = 0;
        rtc_write_time();
    }

    if (setting_mode == SET_ALARM_HOUR ||
        setting_mode == SET_ALARM_MIN) {
        alarm_latched = 0;
        alarm_active = 0;
        snooze_active = 0;
        BUZZER = 0;
    }
}

void decrease_setting(void)
{
    if (setting_mode == SET_CLOCK_HOUR)
        hour = (hour == 0) ? 23 : hour - 1;
    else if (setting_mode == SET_CLOCK_MIN)
        minute = (minute == 0) ? 59 : minute - 1;
    else if (setting_mode == SET_ALARM_HOUR)
        alarm_hour = (alarm_hour == 0) ? 23 : alarm_hour - 1;
    else if (setting_mode == SET_ALARM_MIN)
        alarm_minute = (alarm_minute == 0) ? 59 : alarm_minute - 1;

    if (setting_mode == SET_CLOCK_HOUR ||
        setting_mode == SET_CLOCK_MIN) {
        second = 0;
        rtc_write_time();
    }

    if (setting_mode == SET_ALARM_HOUR ||
        setting_mode == SET_ALARM_MIN) {
        alarm_latched = 0;
        alarm_active = 0;
        snooze_active = 0;
        BUZZER = 0;
    }
}

/* ---------- Alarm and snooze ---------- */

void start_snooze(void)
{
    BUZZER = 0;
    alarm_active = 0;

    snooze_minute = minute + 5;
    snooze_hour = hour;

    if (snooze_minute >= 60) {
        snooze_minute -= 60;
        snooze_hour++;
        if (snooze_hour >= 24)
            snooze_hour = 0;
    }

    snooze_active = 1;
    alarm_latched = 1;
}

void dismiss_alarm(void)
{
    BUZZER = 0;
    alarm_active = 0;
    snooze_active = 0;
    alarm_latched = 1;
}

void check_alarm(void)
{
    /* Release the one-shot lock after the original alarm minute has passed. */
    if (hour != alarm_hour || minute != alarm_minute) {
        if (!snooze_active && !alarm_active)
            alarm_latched = 0;
    }

    if (setting_mode != SET_NORMAL)
        return;

    /* Original alarm: trigger once at the start of the configured minute. */
    if (!alarm_latched && !snooze_active &&
        hour == alarm_hour && minute == alarm_minute &&
        second == 0) {
        alarm_active = 1;
        alarm_latched = 1;
        BUZZER = 1;
    }

    /* Snooze: trigger five minutes after the snooze button was pressed. */
    if (snooze_active &&
        hour == snooze_hour && minute == snooze_minute &&
        second == 0) {
        snooze_active = 0;
        alarm_active = 1;
        BUZZER = 1;
        alarm_latched = 1;
    }
}

/* ---------- Main ---------- */

void main(void)
{
    unsigned char keys;

    BUZZER = 0;
    P3 = 0xFF;

    RTC_SDA = 1;
    RTC_SCL = 1;

    max7219_init();
    rtc_init();

    /* Wait for a valid RTC read. Set clock using MODE if it is not correct. */
    while (!rtc_read_time()) {
        max7219_send(1, 0x0F); /* Display dash-like diagnostic pattern */
        max7219_send(2, 0x0F);
        max7219_send(3, 0x0F);
        max7219_send(4, 0x0F);
        max7219_send(5, 0x0F);
        max7219_send(6, 0x0F);
        delay_ms(500);
    }

    while (1) {
        if (!rtc_read_time()) {
            BUZZER = 0; /* Fail safe on RTC communication error */
            delay_ms(100);
            continue;
        }

        display_time();
        check_alarm();

        keys = read_buttons();

        if (keys & KEY_MODE) {
            setting_mode++;
            if (setting_mode > SET_ALARM_MIN)
                setting_mode = SET_NORMAL;
        }

        if ((keys & KEY_UP) && setting_mode != SET_NORMAL)
            increase_setting();

        if ((keys & KEY_DOWN) && setting_mode != SET_NORMAL)
            decrease_setting();

        if ((keys & KEY_SNOOZE) && alarm_active)
            start_snooze();

        if (keys & KEY_STOP)
            dismiss_alarm();

        delay_ms(20);
    }
}
