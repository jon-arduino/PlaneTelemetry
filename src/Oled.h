// The board's own small screen: four lines of status text.
#pragma once
#include "Board.h"
#define NO_ADAFRUIT_SSD1306_COLOR_COMPATIBILITY      // it would define BLACK and WHITE as macros
#include <Adafruit_SSD1306.h>
#include <Wire.h>

class Oled {
public:
    bool begin()
    {
        Wire.begin(board::OLED_SDA, board::OLED_SCL);
        _ok = _d.begin(SSD1306_SWITCHCAPVCC, 0x3C, true, false);
        if (!_ok) Serial.println("[OLED] not found");
        return _ok;
    }
    // The first line is large.
    void show(const char *title, const char *a = "", const char *b = "", const char *c = "")
    {
        if (!_ok) return;
        _d.clearDisplay();
        _d.setTextColor(SSD1306_WHITE);
        _d.setTextWrap(false);
        _d.setTextSize(2);
        _d.setCursor(0, 0);
        _d.print(title);
        _d.setTextSize(1);
        const char *const lines[] = { a, b, c };
        for (int i = 0; i < 3; i++) { _d.setCursor(0, 24 + 14 * i); _d.print(lines[i]); }
        _d.display();
    }
private:
    Adafruit_SSD1306 _d{ 128, 64, &Wire, board::OLED_RST };
    bool _ok = false;
};
