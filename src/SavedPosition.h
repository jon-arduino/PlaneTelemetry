// Keeps the plane's last position through a power cut, to help find it.
#pragma once
#include "FlightState.h"
#include <Preferences.h>

class SavedPosition {
public:
    void restore(FlightState &f)
    {
        _store.begin("plane", false);
        geo::Point p;
        if (_store.getBytes("last", &p, sizeof p) == sizeof p) f.restorePosition(p);
    }
    // Saves when the link is lost, and every 30 s in flight.  Call from loop().
    void update(const FlightState &f, uint32_t now)
    {
        const bool lost = f.linkLost();
        const bool due = (lost && !_wasLost) || (f.airborne() && f.statusFresh() && now - _savedAt > 30000);
        _wasLost = lost;
        if (!due || !f.positionKnown()) return;
        const geo::Point p = f.lastPosition();
        _store.putBytes("last", &p, sizeof p);
        _savedAt = now;
    }
private:
    Preferences _store;
    uint32_t _savedAt = 0;
    bool _wasLost = false;
};
