// The three pages, and the UI object that owns them.
//
// draw() paints a whole page from the state, for a phone that has just connected or a page
// change.  update() then touches only what changed.  Neither keeps any flight data.
#pragma once
#include "../Alerts.h"
#include "../FlightState.h"
#include "Horizon.h"
#include "Ui.h"

namespace ui {

struct Model {
    const FlightState &flight;
    geo::Runway       &runway;
    const Alerts      &alerts;
    const char        *source;      // "LORA" or "SIM"
};

class Page {
public:
    virtual ~Page() = default;
    virtual void draw(ESP32PhoneDisplay &d) = 0;                       // everything that never changes
    virtual void update(ESP32PhoneDisplay &d, const Model &m, bool slow) = 0;   // slow: true twice a second or so
};

class FlightPage : public Page {
public:
    void draw(ESP32PhoneDisplay &d) override;
    void update(ESP32PhoneDisplay &d, const Model &m, bool slow) override;
private:
    static constexpr int GRID = 186;
    Horizon _horizon{ Rect{0, TOP, W, GRID - TOP - 2} };
    Cell _speed, _height, _distance, _direction, _climb, _g;
public:
    FlightPage();
};

class LandingPage : public Page {
public:
    LandingPage();
    void draw(ESP32PhoneDisplay &d) override;
    void update(ESP32PhoneDisplay &d, const Model &m, bool slow) override;
private:
    void drawViews(ESP32PhoneDisplay &d, const Model &m, const geo::Runway::Guidance &g, bool live);
    void drawHelp(ESP32PhoneDisplay &d, const Model &m);
    static constexpr int GRID = 186;
    static constexpr Rect ABOVE{0, TOP, W, 84};
    static constexpr Rect SIDE{0, TOP + 86, W, 78};
    Cell _line, _path, _toGo, _speed, _sink, _height;
    int  _helpFor = -1;            // marks the help text was drawn for, -1 = views are showing
    bool _viewsDead = false;       // the views were last drawn without live data
};

class LinkPage : public Page {
public:
    LinkPage();
    void draw(ESP32PhoneDisplay &d) override;
    void update(ESP32PhoneDisplay &d, const Model &m, bool slow) override;
private:
    static constexpr int ROWS = 12;
    Field _rows[ROWS];
    Field _lat, _lon;
};

class Ui {
public:
    explicit Ui(ESP32PhoneDisplay &d) : _d(d) {}
    void drawAll(const Model &m, uint32_t now);      // new connection, or the app came back
    void update(const Model &m, uint32_t now);       // call often: it paces itself
    void nextPage(const Model &m, uint32_t now);
    bool onLandingPage() const { return _page == 1; }
    void notice(const char *text, uint32_t now);     // in the status bar for 2 seconds

private:
    static constexpr uint32_t FAST_MS = 100, SLOW_MS = 400, NOTICE_MS = 2000;
    void drawPage(const Model &m, uint32_t now);
    void statusBar(const Model &m, uint32_t now);
    ESP32PhoneDisplay &_d;
    FlightPage  _flight;
    LandingPage _landing;
    LinkPage    _link;
    Page *const _pages[3] = { &_flight, &_landing, &_link };
    Field _bar{ 4, 5, 1, 39 };
    uint16_t _barBack = 0;
    int      _page = 0;
    char     _notice[32] = "";
    uint32_t _noticeAt = 0, _lastFast = 0, _lastSlow = 0;
};

}
