// Shared drawing pieces.  A Field remembers what it shows and draws only when that changes,
// which is what keeps BLE traffic low.
#pragma once
#include <ESP32PhoneDisplay.h>
#include <cstdint>

namespace ui {

constexpr int W = 240, H = 320;
constexpr int BAR_H = 18;                 // status bar, on every page
constexpr int TOP = BAR_H + 2;            // pages start here

constexpr uint16_t BLACK = 0x0000, WHITE = 0xFFFF, RED = 0xF800, GREEN = 0x07E0, YELLOW = 0xFFE0;
constexpr uint16_t GREY = 0x8410, DIM = 0x4208, LINE = 0x2945, CYAN = 0x07FF, AMBER = 0xFD20;
constexpr uint16_t SKY = 0x2C9D, EARTH = 0x7A45, NAVY = 0x1127;

constexpr int CHAR_W = 6, CHAR_H = 8;     // built-in font at size 1

// One piece of fixed-width text.  Its background colour overwrites the old text, so nothing
// needs clearing first.
class Field {
public:
    Field(int x, int y, int size, int chars, bool alignRight = false)
        : _x(x), _y(y), _size(size), _chars(chars < MAX ? chars : MAX), _right(alignRight) {}
    void forget() { _drawn = false; }
    void show(ESP32PhoneDisplay &d, const char *text, uint16_t color, uint16_t back = BLACK);
private:
    static constexpr int MAX = 40;
    int _x, _y, _size, _chars;
    bool _right, _drawn = false;
    char _text[MAX + 1] = "";
    uint16_t _color = 0, _back = 0;
};

// A labelled reading in a 120 x 44 cell.
class Cell {
public:
    Cell(int column, int y, const char *label, const char *unit)
        : _x(column * 120), _y(y), _label(label), _unit(unit), _value(column * 120 + 6, y + 15, 3, 5) {}
    void frame(ESP32PhoneDisplay &d);                 // label, unit, border; forgets the value
    void show(ESP32PhoneDisplay &d, const char *text, uint16_t color) { _value.show(d, text, color); }
    void number(ESP32PhoneDisplay &d, float v, int decimals, uint16_t color);     // NAN shows as --
    static constexpr int HEIGHT = 44;
private:
    int _x, _y;
    const char *_label, *_unit;
    Field _value;
};

void formatNumber(char *out, size_t size, float v, int decimals);

struct Rect { int x, y, w, h; };

// Line cut off at the edges of a rectangle: the display itself only clips at the screen's edge.
void clippedLine(ESP32PhoneDisplay &d, const Rect &r, float x0, float y0, float x1, float y1, uint16_t color);

}
