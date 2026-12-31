// A pretend flight: parked, take-off, one circuit, approach, landing, and round again.
// It fills in the same packets the real plane will send.
#pragma once
#include "FlightState.h"
#include "TelemetryPacket.h"

class SimFlight {
public:
    SimFlight();
    void step(float dt);                       // seconds, 0.05 or less

    telemetry::Attitude attitude(uint32_t ms) const;
    telemetry::Status   status(uint32_t ms) const;

    // The field: runway ends, and the ground station beside it.
    geo::Point runwayStart() const { return _start; }
    geo::Point runwayEnd() const;
    GroundFix  ground() const;

    float lap() const { return _t; }           // seconds since parked
    bool  parked() const { return _phase == Parked; }

private:
    enum Phase { Parked, TakeOff, Circuit, Final, Rollout };
    void reset();
    void steer(float x, float y, float dt);

    geo::Point _start;
    Phase _phase = Parked;
    int   _leg = 0;
    float _t = 0, _x = 0, _y = 0, _z = 0;      // m: along the runway, right of it, up
    float _heading = 0;                        // degrees, 0 = along the runway
    float _v = 0, _climb = 0, _roll = 0, _pitch = 0, _g = 1, _peakG = 1, _battery = 12.5f;
};
