// Decides what deserves a warning.  How it is shown or heard is somebody else's job: the status
// bar shows current(), and an AlertSound (a buzzer now, the phone later) is told of new ones.
#pragma once
#include "FlightState.h"

enum class Alert : uint8_t { None, GpsLost, LowSpeed, LowBattery, LinkLost };   // least urgent first

inline const char *alertText(Alert a)
{
    switch (a) {
        case Alert::LinkLost:   return "LINK LOST";
        case Alert::LowBattery: return "LOW BATTERY";
        case Alert::LowSpeed:   return "LOW SPEED";
        case Alert::GpsLost:    return "NO GPS";
        default:                return "";
    }
}

class AlertSound {
public:
    virtual ~AlertSound() = default;
    virtual void play(Alert a) = 0;
};

class Alerts {
public:
    float lowBattery = 10.5f;        // V, for a 3-cell pack.  0 = off
    float lowSpeed   = 0;            // m/s over the ground, only in flight.  0 = off: set it for your plane

    void setSound(AlertSound *s) { _sound = s; }
    Alert current() const { return _current; }

    void update(const FlightState &f, uint32_t now)
    {
        Alert a = Alert::None;
        if (f.linkLost()) a = Alert::LinkLost;
        else if (f.statusFresh()) {
            const telemetry::Status &s = f.status();
            if (s.battery > 0.5f && s.battery < lowBattery)              a = Alert::LowBattery;
            else if (f.airborne() && lowSpeed > 0 && s.groundSpeed < lowSpeed) a = Alert::LowSpeed;
            else if (!s.gpsFix)                                          a = Alert::GpsLost;
        }
        const bool fresh = a != _current;
        _current = a;
        if (a != Alert::None && _sound && (fresh || now - _lastPlay >= REPEAT_MS)) {
            _lastPlay = now;
            _sound->play(a);
        }
    }

private:
    static constexpr uint32_t REPEAT_MS = 5000;
    AlertSound *_sound = nullptr;
    Alert    _current = Alert::None;
    uint32_t _lastPlay = 0;
};
