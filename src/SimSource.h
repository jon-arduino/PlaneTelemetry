// A pretend flight on the ground board itself: no radio and no plane needed.
// It loses a few packets, and the whole link for 6 seconds once a lap, to show how that looks.
#pragma once
#include "PacketSource.h"
#include "SimFlight.h"

class SimSource : public PacketSource {
public:
    using Clock = uint32_t (*)();
    explicit SimSource(Clock clock) : _clock(clock) {}
    bool begin() override { _last = _clock(); return true; }
    bool next(RxPacket &p) override
    {
        const uint32_t now = _clock();
        if (now - _last > 1000) _last = now - 1000;           // never catch up more than a second
        while (now - _last >= STEP_MS) {
            _last += STEP_MS;
            _sim.step(STEP_MS / 1000.0f);
            _tick++;
            const bool attitude = _tick % 5 == 0, status = _tick % 10 == 3;
            if (!attitude && !status) continue;
            const uint16_t seq = _seq++;
            if (attitude) { auto a = _sim.attitude(now); a.seq = seq; p.len = telemetry::encode(a, p.data); }
            else          { auto s = _sim.status(now);   s.seq = seq; p.len = telemetry::encode(s, p.data); }
            if (_sim.lap() > 38 && _sim.lap() < 44) continue;
            _random = _random * 1103515245u + 12345u;
            if ((_random >> 16) % 100 < 3) continue;
            p.rssi = -70 - (float)((_random >> 20) % 6);
            p.snr = 9;
            return true;
        }
        return false;
    }
    const char *name() const override { return "SIM"; }
    const SimFlight &flight() const { return _sim; }
private:
    static constexpr uint32_t STEP_MS = 20;
    Clock     _clock;
    SimFlight _sim;
    uint32_t  _last = 0, _tick = 0, _random = 1;
    uint16_t  _seq = 0;
};
