#include "Screens.h"
#include "../Units.h"
#include <cmath>
#include <cstdio>
#include <cstring>

namespace ui {

using telemetry::Status;

// ── Flight ───────────────────────────────────────────────────────────────────

FlightPage::FlightPage()
    : _speed    (0, GRID,                    "SPEED",    units::SPEED),
      _height   (1, GRID,                    "HEIGHT",   units::LENGTH),
      _distance (0, GRID + Cell::HEIGHT,     "DISTANCE", units::LENGTH),
      _direction(1, GRID + Cell::HEIGHT,     "LOOK",     "deg"),
      _climb    (0, GRID + 2 * Cell::HEIGHT, "CLIMB",    UNITS_METRIC ? "m/s" : "ft/s"),
      _g        (1, GRID + 2 * Cell::HEIGHT, "G-FORCE",  "g") {}

void FlightPage::draw(ESP32PhoneDisplay &d)
{
    _horizon.forget();
    for (Cell *c : { &_speed, &_height, &_distance, &_direction, &_climb, &_g }) c->frame(d);
}

void FlightPage::update(ESP32PhoneDisplay &d, const Model &m, bool slow)
{
    const FlightState &f = m.flight;
    _horizon.update(d, f.attitudeFresh(), f.attitude().roll, f.attitude().pitch);
    if (!slow) return;

    const Status &s = f.status();
    const bool seen = f.linkSeen();
    const uint16_t color = f.statusFresh() ? WHITE : GREY;
    _speed.number(d, seen ? units::speed(s.groundSpeed) : NAN, 0, color);
    _height.number(d, units::length(f.height()), 0, color);
    _distance.number(d, f.rangeKnown() ? units::length(f.distance()) : NAN, 0, color);
    char t[16] = "--";
    if (f.rangeKnown()) snprintf(t, sizeof t, "%03d%s", (int)lroundf(f.bearing()) % 360, geo::compass(f.bearing()));
    _direction.show(d, t, color);
    _climb.number(d, seen ? units::length(s.climb) : NAN, 0, color);
    _g.number(d, seen ? f.attitude().gLoad : NAN, 1, f.attitudeFresh() ? WHITE : GREY);
}

// ── Landing ──────────────────────────────────────────────────────────────────

constexpr Rect LandingPage::ABOVE;
constexpr Rect LandingPage::SIDE;

LandingPage::LandingPage()
    : _line  (0, GRID,                    "LINE",      units::LENGTH),
      _path  (1, GRID,                    "PATH",      units::LENGTH),
      _toGo  (0, GRID + Cell::HEIGHT,     "TO RUNWAY", units::LENGTH),
      _speed (1, GRID + Cell::HEIGHT,     "SPEED",     units::SPEED),
      _sink  (0, GRID + 2 * Cell::HEIGHT, "CLIMB",     UNITS_METRIC ? "m/s" : "ft/s"),
      _height(1, GRID + 2 * Cell::HEIGHT, "HEIGHT",    units::LENGTH) {}

void LandingPage::draw(ESP32PhoneDisplay &d)
{
    _helpFor = -1;
    _viewsDead = false;
    for (Cell *c : { &_line, &_path, &_toGo, &_speed, &_sink, &_height }) c->frame(d);
}

void LandingPage::update(ESP32PhoneDisplay &d, const Model &m, bool slow)
{
    if (!slow) return;
    const FlightState &f = m.flight;
    const Status &s = f.status();
    const bool live = f.statusFresh() && f.positionKnown();
    const uint16_t color = live ? WHITE : GREY;
    const bool ready = m.runway.ready() && f.positionKnown();
    geo::Runway::Guidance g;
    if (ready) g = m.runway.guide(f.position(), f.height(), s.course, s.groundSpeed);

    if (!m.runway.ready()) {
        if (_helpFor != m.runway.marks()) drawHelp(d, m);
    } else if (live || !_viewsDead || _helpFor >= 0) {
        _helpFor = -1;
        _viewsDead = !live;
        drawViews(d, m, g, live);
    }

    // Which side it is on, not which way to steer.  Colours only while the plane is on approach.
    // (a wedge that widens with distance): the circuit's other legs are not a bad approach.
    const bool approach = live && ready && f.airborne() && g.toGo > 0 && fabsf(g.right) < 20 + g.toGo * 0.3f;
    char t[16] = "--";
    if (ready) {
        const int v = (int)lroundf(units::length(fabsf(g.right)));
        snprintf(t, sizeof t, v > 999 ? "far" : "%d%c", v, g.right < 0 ? 'L' : 'R');
    }
    _line.show(d, t, !approach ? color : fabsf(g.right) < 5 ? GREEN : fabsf(g.right) < 12 ? YELLOW : RED);
    strcpy(t, "--");
    if (ready && std::isfinite(g.path)) {
        const int v = (int)lroundf(units::length(fabsf(g.path)));
        snprintf(t, sizeof t, "%d%s", v > 999 ? 999 : v, g.path < 0 ? "LO" : "HI");
    }
    _path.show(d, t, !approach ? color : fabsf(g.path) < 4 ? GREEN : g.path < 0 ? RED : YELLOW);
    _toGo.number(d, ready ? units::length(g.toGo) : NAN, 0, color);
    _speed.number(d, f.linkSeen() ? units::speed(s.groundSpeed) : NAN, 0, color);
    _sink.number(d, f.linkSeen() ? units::length(s.climb) : NAN, 0, color);
    _height.number(d, units::length(f.height()), 0, color);
}

void LandingPage::drawHelp(ESP32PhoneDisplay &d, const Model &m)
{
    _helpFor = m.runway.marks();
    d.fillRect(0, TOP, W, GRID - TOP - 1, BLACK);
    d.setTextSize(2);
    d.setTextColor(CYAN);
    d.setCursor(10, TOP + 14);
    d.print("Mark the runway");
    d.setTextSize(1);
    d.setTextColor(WHITE);
    const char *const lines[2][4] = {
        { "1. Carry the ground station to one", "   end of the runway, on its centre", "   line, and wait a few seconds.", "2. Press Mark." },
        { "First end marked.", "Now carry it to the other end,", "wait a few seconds,", "and press Mark again." } };
    for (int i = 0; i < 4; i++) {
        d.setCursor(10, (int16_t)(TOP + 48 + 16 * i));
        d.print(lines[_helpFor ? 1 : 0][i]);
    }
}

// Both views run left to right along the approach: the plane comes in from the left.
void LandingPage::drawViews(ESP32PhoneDisplay &d, const Model &m, const geo::Runway::Guidance &g, bool live)
{
    const float runway = m.runway.length();
    float span = 100;                                       // m of approach shown
    while (span < 800 && g.toGo > span * 0.95f) span *= 2;
    const float scale = (W - 12) / (span + runway);         // pixels per metre
    const float threshold = 6 + span * scale;
    const auto px = [&](float toGo) { return threshold - toGo * scale; };
    const uint16_t plane = live ? YELLOW : GREY;

    // From above.  Sideways is stretched 3 times, or small errors would not show.
    d.fillRect((int16_t)ABOVE.x, (int16_t)ABOVE.y, (int16_t)ABOVE.w, (int16_t)ABOVE.h, NAVY);
    const float mid = ABOVE.y + ABOVE.h / 2.0f, wide = 3 * scale;
    d.fillRect((int16_t)threshold, (int16_t)(mid - 5), (int16_t)(runway * scale), 11, GREY);
    for (float x = 6; x < threshold - 4; x += 12) d.drawFastHLine((int16_t)x, (int16_t)mid, 6, CYAN);
    const float ax = px(g.toGo), ay = mid + g.right * wide;
    const auto inside = [](const Rect &r, float x, float y) { return x >= r.x + 5 && x < r.x + r.w - 5 && y >= r.y + 5 && y < r.y + r.h - 5; };
    if (inside(ABOVE, ax, ay)) {
        d.fillTriangle((int16_t)(ax + 7), (int16_t)ay, (int16_t)(ax - 5), (int16_t)(ay - 5), (int16_t)(ax - 5), (int16_t)(ay + 5), plane);
    } else {
        d.setTextSize(1);
        d.setTextColor(GREY);
        d.setCursor(4, (int16_t)(ABOVE.y + ABOVE.h - 11));
        d.print("plane outside this view");
    }

    // From the side.  Height is stretched to fit the glide path in the picture.
    d.fillRect((int16_t)SIDE.x, (int16_t)SIDE.y, (int16_t)SIDE.w, (int16_t)SIDE.h, NAVY);
    const float slope = tanf(m.runway.slopeDegrees * (float)(M_PI / 180));
    const float floor = SIDE.y + SIDE.h - 9.0f;
    const float tall = (SIDE.h - 22) / ((span + m.runway.touchdown) * slope);
    d.drawFastHLine(0, (int16_t)floor, W, EARTH);
    d.fillRect((int16_t)threshold, (int16_t)floor, (int16_t)(runway * scale), 4, GREY);
    d.drawLine((int16_t)px(-m.runway.touchdown), (int16_t)floor, (int16_t)px(span),
               (int16_t)(floor - (span + m.runway.touchdown) * slope * tall), CYAN);
    const float sy = floor - g.height * tall;
    if (std::isfinite(g.height) && inside(SIDE, ax, sy - 3))
        d.fillTriangle((int16_t)(ax + 7), (int16_t)(sy - 1), (int16_t)(ax - 5), (int16_t)(sy - 6), (int16_t)(ax - 5), (int16_t)(sy + 1), plane);

    d.setTextSize(1);
    d.setTextColor(GREY);
    d.setCursor(4, (int16_t)(ABOVE.y + 3));
    d.print("FROM ABOVE");
    d.setCursor((int16_t)(W - 8 * CHAR_W - 4), (int16_t)(ABOVE.y + 3));
    char t[12];
    snprintf(t, sizeof t, "HDG %03d", (int)lroundf(g.heading) % 360);
    d.print(t);
    d.setCursor((int16_t)(W - 9 * CHAR_W - 4), (int16_t)(SIDE.y + 3));
    d.print("FROM SIDE");
}

// ── Link and find ────────────────────────────────────────────────────────────

namespace {
const char *const LINK_LABELS[] = { "Last heard", "Signal", "SNR", "Lost", "Satellites", "GPS quality",
                                    "Battery", "Temperature", "Peak G", "Max height", "Max speed", "Max distance" };
constexpr int LINK_Y = 84, LINK_STEP = 19;
}

LinkPage::LinkPage()
    : _rows{ {120, LINK_Y, 1, 18}, {120, LINK_Y + LINK_STEP, 1, 18}, {120, LINK_Y + 2 * LINK_STEP, 1, 18},
             {120, LINK_Y + 3 * LINK_STEP, 1, 18}, {120, LINK_Y + 4 * LINK_STEP, 1, 18}, {120, LINK_Y + 5 * LINK_STEP, 1, 18},
             {120, LINK_Y + 6 * LINK_STEP, 1, 18}, {120, LINK_Y + 7 * LINK_STEP, 1, 18}, {120, LINK_Y + 8 * LINK_STEP, 1, 18},
             {120, LINK_Y + 9 * LINK_STEP, 1, 18}, {120, LINK_Y + 10 * LINK_STEP, 1, 18}, {120, LINK_Y + 11 * LINK_STEP, 1, 18} },
      _lat(10, 38, 2, 18), _lon(10, 58, 2, 18) {}

void LinkPage::draw(ESP32PhoneDisplay &d)
{
    d.setTextSize(1);
    d.setTextColor(CYAN);
    d.setCursor(10, TOP + 5);
    d.print("LAST POSITION OF THE PLANE");
    d.setTextColor(GREY);
    for (int i = 0; i < ROWS; i++) {
        d.setCursor(10, (int16_t)(LINK_Y + i * LINK_STEP));
        d.print(LINK_LABELS[i]);
        _rows[i].forget();
    }
    _lat.forget();
    _lon.forget();
}

void LinkPage::update(ESP32PhoneDisplay &d, const Model &m, bool slow)
{
    if (!slow) return;
    const FlightState &f = m.flight;
    const Status &s = f.status();
    char t[ROWS][24], n[12];
    for (auto &x : t) strcpy(x, "--");

    char lat[20] = "no position yet", lon[20] = "";
    if (f.positionKnown()) {
        snprintf(lat, sizeof lat, "%.6f", f.lastPosition().latE7 / 1e7);
        snprintf(lon, sizeof lon, "%.6f", f.lastPosition().lonE7 / 1e7);
    }
    const uint16_t where = f.statusFresh() ? WHITE : AMBER;
    _lat.show(d, lat, where);
    _lon.show(d, lon, where);

    if (f.linkSeen()) {
        if (f.age() < 1000) strcpy(t[0], "now");
        else snprintf(t[0], sizeof t[0], "%lu s ago", (unsigned long)(f.age() / 1000));
        snprintf(t[1], sizeof t[1], "%.0f dBm", (double)f.rssi());
        snprintf(t[2], sizeof t[2], "%.1f dB", (double)f.snr());
        snprintf(t[3], sizeof t[3], "%d %%", f.lossPercent());
        snprintf(t[4], sizeof t[4], "%u%s", s.satellites, s.gpsFix ? "" : " (no fix)");
        formatNumber(n, sizeof n, s.hdop, 1);
        snprintf(t[5], sizeof t[5], "%s HDOP", n);
        formatNumber(n, sizeof n, s.battery, 1);
        snprintf(t[6], sizeof t[6], "%s V", n);
        formatNumber(n, sizeof n, UNITS_METRIC ? s.temperature : s.temperature * 1.8f + 32, 0);
        snprintf(t[7], sizeof t[7], "%s %s", n, UNITS_METRIC ? "C" : "F");
        formatNumber(n, sizeof n, s.peakG, 1);
        snprintf(t[8], sizeof t[8], "%s g", n);
        snprintf(t[9], sizeof t[9], "%.0f %s", (double)units::length(f.maxHeight()), units::LENGTH);
        snprintf(t[10], sizeof t[10], "%.0f %s", (double)units::speed(f.maxSpeed()), units::SPEED);
        snprintf(t[11], sizeof t[11], "%.0f %s", (double)units::length(f.maxDistance()), units::LENGTH);
    }
    for (int i = 0; i < ROWS; i++) _rows[i].show(d, t[i], f.linkLost() ? GREY : WHITE);
}

// ── All pages ────────────────────────────────────────────────────────────────

void Ui::notice(const char *text, uint32_t now)
{
    snprintf(_notice, sizeof _notice, "%s", text);
    _noticeAt = now;
}

void Ui::statusBar(const Model &m, uint32_t now)
{
    const FlightState &f = m.flight;
    char t[48];
    uint16_t color = WHITE, back = NAVY;
    if (_notice[0] && now - _noticeAt >= NOTICE_MS) _notice[0] = 0;

    const Alert a = m.alerts.current();
    if (_notice[0]) {
        snprintf(t, sizeof t, "%s", _notice);
        color = BLACK;
        back = CYAN;
    } else if (a == Alert::LinkLost) {
        snprintf(t, sizeof t, "LINK LOST   last heard %lu s ago", (unsigned long)(f.age() / 1000));
        back = RED;
    } else if (!f.linkSeen()) {
        snprintf(t, sizeof t, "%s  waiting for the plane", m.source);
        back = DIM;
    } else {
        char v[8];
        formatNumber(v, sizeof v, f.status().battery, 1);
        const int link = 100 - f.lossPercent();
        if (a != Alert::None) { snprintf(t, sizeof t, "%s   %sV  link %d%%", alertText(a), v, link); back = RED; }
        else snprintf(t, sizeof t, "%s  link %3d%%   %2u sats   %sV", m.source, link, f.status().satellites, v);
    }
    if (back != _barBack) {
        _d.fillRect(0, 0, W, BAR_H, back);
        _barBack = back;
        _bar.forget();
    }
    _bar.show(_d, t, color, back);
}

void Ui::drawPage(const Model &m, uint32_t now)
{
    _d.fillScreen(BLACK);
    _barBack = BLACK;                 // never a bar colour, so the bar is drawn
    _pages[_page]->draw(_d);
    _pages[_page]->update(_d, m, true);
    statusBar(m, now);
    _d.flush();
    _lastFast = _lastSlow = now;
}

void Ui::drawAll(const Model &m, uint32_t now)
{
    _d.begin(W, H);
    _d.setTitle("Plane Telemetry");
    _d.setButton1("Page");
    _d.setButton2("Mark");
    _d.setTextWrap(false);
    drawPage(m, now);
}

void Ui::nextPage(const Model &m, uint32_t now)
{
    _page = (_page + 1) % 3;
    drawPage(m, now);
}

void Ui::update(const Model &m, uint32_t now)
{
    if (now - _lastFast < FAST_MS) return;
    _lastFast = now;
    const bool slow = now - _lastSlow >= SLOW_MS;
    if (slow) { _lastSlow = now; statusBar(m, now); }
    _pages[_page]->update(_d, m, slow);
    _d.flush();
}

}
