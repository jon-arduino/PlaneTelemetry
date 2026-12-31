#include "Horizon.h"
#include <cmath>

namespace ui {
namespace {
constexpr float PIXELS_PER_DEGREE = 2.4f;
constexpr float DEG = (float)(M_PI / 180);
struct P { float x, y; };
}

void Horizon::update(ESP32PhoneDisplay &d, bool fresh, float roll, float pitch)
{
    if (!fresh || !std::isfinite(roll) || !std::isfinite(pitch)) {
        if (_shown != Shown::NoData) drawNoData(d);
        _shown = Shown::NoData;
        return;
    }
    if (_shown == Shown::Attitude && fabsf(roll - _roll) < 0.4f && fabsf(pitch - _pitch) < 0.4f) return;
    _roll = roll;
    _pitch = pitch;
    _shown = Shown::Attitude;
    drawAttitude(d, roll, pitch);
}

void Horizon::drawNoData(ESP32PhoneDisplay &d)
{
    d.fillRect((int16_t)_r.x, (int16_t)_r.y, (int16_t)_r.w, (int16_t)_r.h, DIM);
    d.setTextSize(2);
    d.setTextColor(GREY);
    d.setCursor((int16_t)(_r.x + _r.w / 2 - 11 * CHAR_W), (int16_t)(_r.y + _r.h / 2 - CHAR_H));
    d.print("NO ATTITUDE");
}

void Horizon::drawAttitude(ESP32PhoneDisplay &d, float roll, float pitch)
{
    const float cx = _r.x + _r.w / 2.0f, cy = _r.y + _r.h / 2.0f;
    const float s = sinf(roll * DEG), c = cosf(roll * DEG);
    // Screen y points down.  "up" is the world's up as the plane sees it, "side" runs along the horizon.
    const P up{ -s, -c }, side{ c, -s };
    const float drop = pitch * PIXELS_PER_DEGREE;            // nose up: the horizon sinks
    const P mid{ cx - up.x * drop, cy - up.y * drop };

    d.fillRect((int16_t)_r.x, (int16_t)_r.y, (int16_t)_r.w, (int16_t)_r.h, SKY);

    // Ground: the part of the rectangle below the horizon, as a fan of triangles.
    const float L = (float)_r.x, T = (float)_r.y, R = L + _r.w - 1, B = T + _r.h - 1;
    const P corner[4] = { {L, T}, {R, T}, {R, B}, {L, B} };
    P poly[6];
    int n = 0;
    for (int i = 0; i < 4; i++) {
        const P &a = corner[i], &b = corner[(i + 1) & 3];
        const float ha = (a.x - mid.x) * up.x + (a.y - mid.y) * up.y;
        const float hb = (b.x - mid.x) * up.x + (b.y - mid.y) * up.y;
        if (ha <= 0) poly[n++] = a;
        if ((ha < 0 && hb > 0) || (ha > 0 && hb < 0)) {
            const float t = ha / (ha - hb);
            poly[n++] = { a.x + t * (b.x - a.x), a.y + t * (b.y - a.y) };
        }
    }
    for (int i = 1; i + 1 < n; i++)
        d.fillTriangle((int16_t)lroundf(poly[0].x), (int16_t)lroundf(poly[0].y),
                       (int16_t)lroundf(poly[i].x), (int16_t)lroundf(poly[i].y),
                       (int16_t)lroundf(poly[i + 1].x), (int16_t)lroundf(poly[i + 1].y), EARTH);

    const float reach = (float)(_r.w + _r.h);
    clippedLine(d, _r, mid.x - side.x * reach, mid.y - side.y * reach, mid.x + side.x * reach, mid.y + side.y * reach, WHITE);

    // Pitch ladder every 10 degrees; only the steps near the middle can be on screen.
    const int nearest = (int)lroundf(pitch / 10);
    for (int k = nearest - 2; k <= nearest + 2; k++) {
        if (k == 0 || k < -9 || k > 9) continue;
        const float along = k * 10 * PIXELS_PER_DEGREE, half = (k & 1) ? 14.0f : 26.0f;
        const P m{ mid.x + up.x * along, mid.y + up.y * along };
        clippedLine(d, _r, m.x - side.x * half, m.y - side.y * half, m.x + side.x * half, m.y + side.y * half, WHITE);
    }

    // Bank scale: marks fixed to the plane, pointer to the world's up.
    const float radius = _r.h / 2.0f - 4;
    for (int a : { -60, -30, 0, 30, 60 }) {
        const float x = sinf(a * DEG), y = -cosf(a * DEG);
        const float in = a ? radius - 6 : radius - 9;
        clippedLine(d, _r, cx + x * in, cy + y * in, cx + x * radius, cy + y * radius, WHITE);
    }
    const P tip{ cx + up.x * (radius - 10), cy + up.y * (radius - 10) };
    const P base{ tip.x - up.x * 9, tip.y - up.y * 9 };
    d.fillTriangle((int16_t)lroundf(tip.x), (int16_t)lroundf(tip.y),
                   (int16_t)lroundf(base.x - side.x * 6), (int16_t)lroundf(base.y - side.y * 6),
                   (int16_t)lroundf(base.x + side.x * 6), (int16_t)lroundf(base.y + side.y * 6), YELLOW);

    // The plane: fixed in the middle.
    const int x = (int)cx, y = (int)cy;
    d.fillRect((int16_t)(x - 50), (int16_t)(y - 1), 32, 3, YELLOW);
    d.fillRect((int16_t)(x + 19), (int16_t)(y - 1), 32, 3, YELLOW);
    d.fillRect((int16_t)(x - 2), (int16_t)(y - 2), 5, 5, YELLOW);
}

}
