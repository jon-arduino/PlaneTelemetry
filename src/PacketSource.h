// Where the ground station gets packets from: the radio, or a pretend flight.
#pragma once
#include "FlightState.h"

struct RxPacket {
    uint8_t data[telemetry::MAX_BYTES];
    size_t  len  = 0;
    float   rssi = 0, snr = 0;
};

class PacketSource {
public:
    virtual ~PacketSource() = default;
    virtual bool begin() = 0;
    virtual bool next(RxPacket &p) = 0;        // false when there is nothing new.  Never waits.
    virtual const char *name() const = 0;
};
