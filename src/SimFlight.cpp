#include "SimFlight.h"
#include <cmath>

namespace {
constexpr float RUNWAY_HEADING = 60;           // degrees true
constexpr float RUNWAY_LENGTH  = 150;          // m
constexpr float FIELD_ALT      = 1600;         // m above sea level
constexpr float CRUISE_HEIGHT  = 45;
constexpr float CRUISE_SPEED   = 18;
constexpr float APPROACH_SPEED = 12;
constexpr float G = 9.81f, DEG = (float)(M_PI / 180);
// The circuit's corners, to the left of the runway.
constexpr float LEGS[][2] = { {260, 0}, {340, -170}, {-60, -190}, {-330, -170}, {-340, -20} };
constexpr int   LEG_COUNT = 5;
float approach(float v, float target, float by) { return v < target ? fminf(v + by, target) : fmaxf(v - by, target); }
}

SimFlight::SimFlight() { _start = { 400000000, -1050000000 }; reset(); }

void SimFlight::reset()
{
    _phase = Parked;
    _leg = 0;
    _t = _y = _z = _heading = _v = _climb = _roll = _pitch = 0;
    _x = 5;
    _g = 1;
}

geo::Point SimFlight::runwayEnd() const
{
    const float h = RUNWAY_HEADING * DEG;
    return geo::move(_start, { RUNWAY_LENGTH * sinf(h), RUNWAY_LENGTH * cosf(h) });
}

GroundFix SimFlight::ground() const            // 15 m right of the runway, 40 m along it
{
    const float h = RUNWAY_HEADING * DEG;
    GroundFix g;
    g.valid = true;
    g.position = geo::move(_start, { 40 * sinf(h) + 15 * cosf(h), 40 * cosf(h) - 15 * sinf(h) });
    g.gpsAlt = FIELD_ALT + 2.5f;               // GPS heights disagree by a few metres
    g.baroAlt = FIELD_ALT + 31.4f;             // barometers by a fixed amount
    return g;
}

void SimFlight::steer(float x, float y, float dt)
{
    const float want = atan2f(y - _y, x - _x) / DEG;
    const float bank = fmaxf(-40, fminf(40, 1.6f * geo::wrap180(want - _heading)));
    _roll = approach(_roll, bank, 60 * dt);
    _heading = geo::wrap180(_heading + G * tanf(_roll * DEG) / fmaxf(_v, 5) / DEG * dt);
}

void SimFlight::step(float dt)
{
    _t += dt;
    const float gust = sinf(_t * 1.7f) + 0.6f * sinf(_t * 4.1f);
    float targetClimb = 0;

    switch (_phase) {
    case Parked:
        if (_t > 12) _phase = TakeOff;
        break;
    case TakeOff:
        _v = approach(_v, CRUISE_SPEED, 5 * dt);
        if (_v > 11) targetClimb = 4;
        if (_x > 150) _phase = Circuit;
        break;
    case Circuit:
        _v = approach(_v, _leg >= 3 ? 14 : CRUISE_SPEED, 2 * dt);
        targetClimb = fmaxf(-2, fminf(4, (CRUISE_HEIGHT - (_leg >= 4 ? 12 : 0) - _z) * 0.5f));
        steer(LEGS[_leg][0], LEGS[_leg][1], dt);
        if (hypotf(LEGS[_leg][0] - _x, LEGS[_leg][1] - _y) < 35 && ++_leg == LEG_COUNT) _phase = Final;
        break;
    case Final: {
        _v = approach(_v, APPROACH_SPEED, 1.5f * dt);
        steer(fminf(_x + 60, 400), 0, dt);
        _roll += gust * 12 * dt;
        const float path = fmaxf(0, (10 - _x) * tanf(5 * DEG));
        targetClimb = fmaxf(-3, fminf(1, (path - _z) * 0.8f - _v * tanf(5 * DEG) + 0.5f * gust));
        if (_z < 1.2f) targetClimb = -0.4f;                // flare
        if (_z <= 0.02f) { _z = 0; _phase = Rollout; }
        break;
    }
    case Rollout:
        _v = approach(_v, 0, 3 * dt);
        _heading = approach(_heading, 0, 10 * dt);
        if (_v == 0 && _z == 0 && _roll == 0) { _t = 0; if (_x > 0) { const float p = _peakG, b = _battery; reset(); _peakG = p; _battery = b; } }
        break;
    }

    if (_phase == Rollout || _phase == Parked || (_phase == TakeOff && _z <= 0 && targetClimb == 0)) {
        _climb = 0; _z = 0;
        _roll = approach(_roll, 0, 30 * dt);
        _pitch = approach(_pitch, 0, 20 * dt);
        _g = 1;
    } else {
        const float before = _climb;
        _climb = approach(_climb, targetClimb, 4 * dt);
        _z = fmaxf(0, _z + _climb * dt);
        _pitch = approach(_pitch, atan2f(_climb, _v) / DEG + 3 + 1.5f * gust, 25 * dt);
        _g = 1 / cosf(_roll * DEG) + (_climb - before) / dt / G + 0.05f * gust;
        _peakG = fmaxf(_peakG, _g);
        _battery = fmaxf(9.9f, _battery - 0.004f * dt);
    }
    _x += _v * cosf(_heading * DEG) * dt;
    _y += _v * sinf(_heading * DEG) * dt;
}

telemetry::Attitude SimFlight::attitude(uint32_t ms) const
{
    telemetry::Attitude a;
    a.timeMs = (uint16_t)ms;
    a.roll = _roll;
    a.pitch = _pitch;
    a.gLoad = _g;
    a.baroAlt = FIELD_ALT + 30 + _z;
    return a;
}

telemetry::Status SimFlight::status(uint32_t ms) const
{
    const float h = RUNWAY_HEADING * DEG;
    const geo::Point p = geo::move(_start, { _x * sinf(h) + _y * cosf(h), _x * cosf(h) - _y * sinf(h) });
    telemetry::Status s;
    s.timeMs = ms;
    s.latE7 = p.latE7;
    s.lonE7 = p.lonE7;
    s.gpsAlt = FIELD_ALT + _z;
    s.baroAlt = FIELD_ALT + 30 + _z;
    s.groundSpeed = _v;
    s.course = geo::wrap360(_heading + RUNWAY_HEADING);
    s.climb = _climb;
    s.battery = _battery;
    s.temperature = 21;
    s.peakG = _peakG;
    s.satellites = 14;
    s.hdop = 0.9f;
    s.gpsFix = true;
    return s;
}
