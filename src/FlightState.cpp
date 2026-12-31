#include "FlightState.h"
#include <cmath>

using namespace telemetry;

namespace {
constexpr float    FLYING_SPEED  = 8;       // m/s
constexpr float    FLYING_HEIGHT = 10;      // m
constexpr float    STILL_SPEED   = 1;       // m/s
constexpr float    GROUND_BAND   = 6;       // m: "landed" needs a height this close to zero
constexpr float    GROUND_BAND_GPS = 9;     // the same when only GPS tells the height
constexpr uint32_t STILL_MS      = 3000;
}

void FlightState::count(uint16_t seq)
{
    const int16_t step = (int16_t)(seq - _seq);
    if (_packets == 0 || step <= 0 || step > 1000) {   // first packet, or the plane restarted
        _history = 1;
        _historyLen = 1;
    } else {
        _history = step >= 64 ? 1 : (_history << step) | 1;
        _historyLen = _historyLen + step > 64 ? 64 : _historyLen + step;
    }
    _seq = seq;
    _packets++;
}

int FlightState::lossPercent() const
{
    if (!_historyLen) return 0;
    const uint64_t mask = _historyLen == 64 ? ~0ULL : (1ULL << _historyLen) - 1;
    const int got = __builtin_popcountll(_history & mask);
    return (100 * (_historyLen - got) + _historyLen / 2) / _historyLen;
}

bool FlightState::receive(const uint8_t *data, size_t len, float rssi, float snr, uint32_t now)
{
    Packet p;
    if (!decode(data, len, p)) return false;
    count(p.kind == Kind::Attitude ? p.attitude.seq : p.status.seq);
    _rssi = rssi;
    _snr  = snr;
    _now = _lastAny = now;
    if (p.kind == Kind::Attitude) {
        _attitude = p.attitude;
        _lastAttitude = now;
        _attitudeSeen = true;
    } else {
        _status = p.status;
        _lastStatus = now;
        _statusSeen = true;
        if (_status.gpsFix) {
            _last = { _status.latE7, _status.lonE7 };
            _positionKnown = true;
        }
    }
    update(now);
    return true;
}

bool FlightState::heightFromBaro() const
{
    return std::isfinite(_ground.baroAlt) && _ground.valid && _statusSeen && std::isfinite(_status.baroAlt);
}

float FlightState::baroHeight() const
{
    if (!heightFromBaro()) return NAN;
    const bool fast = _attitudeSeen && std::isfinite(_attitude.baroAlt) && (int32_t)(_lastAttitude - _lastStatus) >= 0;
    return (fast ? _attitude.baroAlt : _status.baroAlt) - _ground.baroAlt;
}

float FlightState::gpsHeight() const
{
    return _ground.valid && _statusSeen && _status.gpsFix ? _status.gpsAlt - _ground.gpsAlt : NAN;
}

// Two barometers can disagree by tens of metres, always by about the same amount.  Until the plane
// has stood on the ground and shown how much, GPS is the better guide.
float FlightState::height() const
{
    if (_baroZeroSet && heightFromBaro()) return baroHeight() - _baroZero;
    return gpsHeight() - (_gpsZeroSet ? _gpsZero : 0);
}

void FlightState::update(uint32_t now)
{
    _now = now;
    if (!statusFresh()) { _stillSince = now; return; }

    const float h = height(), v = _status.groundSpeed;
    if (v > FLYING_SPEED || h > FLYING_HEIGHT) _airborne = true;

    // The plane standing on the ground is height zero.  A plane can also hang still in a strong
    // wind: once airborne, being still is not enough, it must be back near the ground too.
    const bool precise = _baroZeroSet && heightFromBaro();
    const bool still = v < STILL_SPEED && (!_airborne || fabsf(h) < (precise ? GROUND_BAND : GROUND_BAND_GPS));
    if (!still) _stillSince = now;
    else if (now - _stillSince >= STILL_MS) {
        _airborne = false;
        const float baro = baroHeight(), gps = gpsHeight();
        if (std::isfinite(baro)) { _baroZero = baro; _baroZeroSet = true; }
        if (std::isfinite(gps))  { _gpsZero = gps;   _gpsZeroSet = true; }
    }

    if (_airborne) {
        if (h > _maxHeight) _maxHeight = h;
        if (v > _maxSpeed)  _maxSpeed = v;
        if (rangeKnown() && distance() > _maxDistance) _maxDistance = distance();
    }
}

geo::Point FlightState::position() const
{
    if (!statusFresh() || !_status.gpsFix || !(_status.groundSpeed > 1) || !std::isfinite(_status.course)) return _last;
    const float run = _status.groundSpeed * (_now - _lastStatus) / 1000.0f;
    const float c = _status.course * (float)(M_PI / 180);
    return geo::move(_last, { run * sinf(c), run * cosf(c) });
}

float FlightState::distance() const { return geo::distance(geo::offset(_ground.position, position())); }
float FlightState::bearing()  const { return geo::bearing(geo::offset(_ground.position, position())); }
