// Everything the ground knows about the flight.  The screens read this and nothing else.
// No Arduino code: time comes in as an argument, so the tests can run a flight in an instant.
#pragma once
#include "Geo.h"
#include "TelemetryPacket.h"

// Where the ground station is, from its own GPS and barometer.
struct GroundFix {
    bool       valid   = false;
    geo::Point position;
    float      gpsAlt  = 0;
    float      baroAlt = 0;        // NAN without a barometer
};

class FlightState {
public:
    static constexpr uint32_t ATTITUDE_STALE_MS = 500;
    static constexpr uint32_t STATUS_STALE_MS   = 1500;
    static constexpr uint32_t LINK_LOST_MS      = 3000;

    // Feed it.  receive() returns false for a packet that is not ours.
    bool receive(const uint8_t *data, size_t len, float rssi, float snr, uint32_t now);
    void setGround(const GroundFix &g) { _ground = g; }
    void update(uint32_t now);                     // call often: ages, and the height zero

    // After a restart, the last position kept from before.
    void restorePosition(const geo::Point &p) { if (!_statusSeen) { _last = p; _positionKnown = true; } }

    // ── What the screens show ─────────────────────────────────────────────────
    bool linkSeen() const       { return _packets > 0; }
    bool linkLost() const       { return linkSeen() && _now - _lastAny > LINK_LOST_MS; }
    uint32_t age() const        { return linkSeen() ? _now - _lastAny : 0; }
    bool attitudeFresh() const  { return _attitudeSeen && _now - _lastAttitude <= ATTITUDE_STALE_MS; }
    bool statusFresh() const    { return _statusSeen && _now - _lastStatus <= STATUS_STALE_MS; }

    const telemetry::Attitude &attitude() const { return _attitude; }
    const telemetry::Status   &status() const   { return _status; }
    bool  positionKnown() const                 { return _positionKnown; }
    const geo::Point &lastPosition() const      { return _last; }    // as last received
    geo::Point position() const;                                     // carried forward by speed and course

    bool  rangeKnown() const    { return _positionKnown && _ground.valid; }
    float distance() const;                        // m, over the ground
    float bearing() const;                         // degrees true, from the ground station
    const GroundFix &ground() const { return _ground; }

    float height() const;                          // m above the ground station, NAN if unknown
    bool  heightFromBaro() const;
    bool  airborne() const      { return _airborne; }

    float rssi() const          { return _rssi; }
    float snr() const           { return _snr; }
    int   lossPercent() const;                     // over the last 64 packets
    uint32_t packets() const    { return _packets; }

    float maxHeight() const     { return _maxHeight; }
    float maxSpeed() const      { return _maxSpeed; }
    float maxDistance() const   { return _maxDistance; }

private:
    void  count(uint16_t seq);
    float baroHeight() const;                      // plane minus ground station, before zeroing
    float gpsHeight() const;

    telemetry::Attitude _attitude;
    telemetry::Status   _status;
    GroundFix  _ground;
    geo::Point _last;
    bool _positionKnown = false, _attitudeSeen = false, _statusSeen = false, _airborne = false;
    uint32_t _now = 0, _lastAny = 0, _lastAttitude = 0, _lastStatus = 0, _stillSince = 0;
    float _baroZero = 0, _gpsZero = 0;             // what they read with the plane on the ground
    bool  _baroZeroSet = false, _gpsZeroSet = false;
    float _rssi = 0, _snr = 0;
    uint32_t _packets = 0;
    uint16_t _seq = 0;
    uint64_t _history = 0;         // one bit per sequence number, 1 = arrived
    int      _historyLen = 0;
    float _maxHeight = 0, _maxSpeed = 0, _maxDistance = 0;
};
