#include "Ui.h"
#include <cmath>
#include <cstdio>
#include <cstring>

namespace ui {

void Field::show(ESP32PhoneDisplay &d, const char *text, uint16_t color, uint16_t back)
{
    char t[MAX + 1];
    if (_right) snprintf(t, sizeof t, "%*.*s", _chars, _chars, text);
    else        snprintf(t, sizeof t, "%-*.*s", _chars, _chars, text);
    if (_drawn && color == _color && back == _back && !strcmp(t, _text)) return;
    strcpy(_text, t);
    _color = color;
    _back = back;
    _drawn = true;
    d.setTextSize((uint8_t)_size);
    d.setTextColor(color, back);
    d.setCursor((int16_t)_x, (int16_t)_y);
    d.print(t);
}

void formatNumber(char *out, size_t size, float v, int decimals)
{
    if (!std::isfinite(v)) { snprintf(out, size, "--"); return; }
    const float half = decimals ? 0.05f : 0.5f;
    if (fabsf(v) < half) v = 0;                       // no "-0"
    snprintf(out, size, "%.*f", decimals, (double)v);
}

void Cell::frame(ESP32PhoneDisplay &d)
{
    d.drawRect((int16_t)_x, (int16_t)_y, 120, HEIGHT + 1, LINE);
    d.setTextSize(1);
    d.setTextColor(GREY);
    d.setCursor((int16_t)(_x + 6), (int16_t)(_y + 4));
    d.print(_label);
    d.setCursor((int16_t)(_x + 114 - (int)strlen(_unit) * CHAR_W), (int16_t)(_y + 4));
    d.print(_unit);
    _value.forget();
}

void Cell::number(ESP32PhoneDisplay &d, float v, int decimals, uint16_t color)
{
    char t[16];
    formatNumber(t, sizeof t, v, decimals);
    show(d, t, color);
}

void clippedLine(ESP32PhoneDisplay &d, const Rect &r, float x0, float y0, float x1, float y1, uint16_t color)
{
    float t0 = 0, t1 = 1;                             // Liang-Barsky
    const float dx = x1 - x0, dy = y1 - y0;
    const float p[4] = { -dx, dx, -dy, dy };
    const float q[4] = { x0 - r.x, r.x + r.w - 1 - x0, y0 - r.y, r.y + r.h - 1 - y0 };
    for (int i = 0; i < 4; i++) {
        if (p[i] == 0) { if (q[i] < 0) return; continue; }
        const float t = q[i] / p[i];
        if (p[i] < 0) { if (t > t0) t0 = t; } else if (t < t1) t1 = t;
    }
    if (t0 > t1) return;
    d.drawLine((int16_t)lroundf(x0 + t0 * dx), (int16_t)lroundf(y0 + t0 * dy),
               (int16_t)lroundf(x0 + t1 * dx), (int16_t)lroundf(y0 + t1 * dy), color);
}

}
