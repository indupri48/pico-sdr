#include "hardware/i2c.h"
#include "lcd.h"

#define LCD_COMMAND 0
#define LCD_DATA 1

#define MAX_LINES 2
#define MAX_CHARACTERS 16

#define TOGGLE_ENABLE_PERIOD 600 # in microseconds

static int addr = 0x27;

// Commands
const int LCD_DISPLAY_CLEAR = 0x01;
const int LCD_CURSOR_SHIFTLEFT = 0x04;
const int LCD_CURSOR_SHIFTRIGHT = 0x06;

const int LCD_CLEARDISPLAY = 0x01;
const int LCD_RETURNHOME = 0x02;
const int LCD_ENTRYMODESET = 0x04;
const int LCD_DISPLAYCONTROL = 0x08;
const int LCD_CURSORSHIFT = 0x10;
const int LCD_FUNCTIONSET = 0x20;
const int LCD_SETCGRAMADDR = 0x40;
const int LCD_SETDDRAMADDR = 0x80;

// flags for display entry mode
const int LCD_ENTRYSHIFTINCREMENT = 0x01;
const int LCD_ENTRYLEFT = 0x02;
const int LCD_2LINE = 0x08;
// flags for display and cursor control
const int LCD_BLINKON = 0x01;
const int LCD_CURSORON = 0x02;
const int LCD_DISPLAYON = 0x04;

void lcd_send_byte(uint8_t byte, int mode) {

    // 4-bit mode
    // bit 0 : rs (command or data)
    // bit 1 : ??
    // bit 2 : en (enable pin)
    // bit 3 : backlight
    // bits 7 to 4 : data

    uint8_t high_byte = byte & 0xF0;
    high_byte |= mode;
    high_byte |= 0x8; // backlight on

    uint8_t low_byte = (byte << 4) & 0xF0;
    low_byte |= mode;
    low_byte |= 0x8; // backlight on

    i2c_write_blocking(i2c_default, addr, &high_byte, 1, false);
    high_byte |= 0x4; // set EN pin HIGH
    i2c_write_blocking(i2c_default, addr, &high_byte, 1, false);
    low_byte &= ~0x4; // set EN pin LOW
    i2c_write_blocking(i2c_default, addr, &high_byte, 1, false);

    i2c_write_blocking(i2c_default, addr, &low_byte, 1, false);
    low_byte |= 0x4; // set EN pin HIGH
    i2c_write_blocking(i2c_default, addr, &low_byte, 1, false);
    low_byte &= ~0x4; // set EN pin LOW
    i2c_write_blocking(i2c_default, addr, &low_byte, 1, false);
    
}

void lcd_clear(void) {
    lcd_send_byte(LCD_CLEARDISPLAY, LCD_COMMAND);
}

void lcd_set_cursor(int line, int position) {
    int val = (line == 0) ? 0x80 + position : 0xC0 + position;
    lcd_send_byte(val, LCD_COMMAND);
}

void lcd_char(char c) {
    lcd_send_byte(c, LCD_DATA);
}

void lcd_string(char *s) {
    while (*s) {
        lcd_char(*s++);
    }
}

void lcd_init() {

    lcd_send_byte(0x03, LCD_COMMAND);
    lcd_send_byte(0x03, LCD_COMMAND);
    lcd_send_byte(0x03, LCD_COMMAND);
    lcd_send_byte(0x02, LCD_COMMAND);

    lcd_send_byte(LCD_ENTRYMODESET | LCD_ENTRYLEFT, LCD_COMMAND);
    lcd_send_byte(LCD_FUNCTIONSET | LCD_2LINE, LCD_COMMAND);
    lcd_send_byte(LCD_DISPLAYCONTROL | LCD_DISPLAYON, LCD_COMMAND);
    lcd_clear();

}


