// The packets the plane sends.  No Arduino code here, so the tests run it on a computer.
//
// Two kinds share one sequence number:
//   Attitude  16 bytes, 10 a second: what the horizon needs, and height
//   Status    38 bytes,  5 a second: position, speed, battery, health
//
// A sensor that is missing or has no reading sends the "none" value of its field, which arrives
// as NAN.  A barometer can therefore be added later without changing the format.
#pragma once
#include <cstddef>
#include <cstdint>

namespace telemetry {

constexpr uint8_t CRAFT_ID = 0xA7;       // change it to tell two planes apart
constexpr uint8_t VERSION  = 1;

constexpr size_t ATTITUDE_BYTES = 16;
constexpr size_t STATUS_BYTES   = 38;
constexpr size_t MAX_BYTES      = STATUS_BYTES;

enum class Kind : uint8_t { None = 0, Attitude = 1, Status = 2 };

struct Attitude {
    uint16_t seq     = 0;
    uint16_t timeMs  = 0;      // low 16 bits of the plane's millis()
    float    roll    = 0;      // degrees, right wing down is positive
    float    pitch   = 0;      // degrees, nose up is positive
    float    gLoad   = 1;      // g, along the plane's vertical axis
    float    baroAlt = 0;      // m, from standard pressure: only differences mean anything
};

struct Status {
    uint16_t seq         = 0;
    uint32_t timeMs      = 0;
    int32_t  latE7       = 0;  // degrees * 1e7
    int32_t  lonE7       = 0;
    float    gpsAlt      = 0;  // m above sea level
    float    baroAlt     = 0;  // m, as in Attitude
    float    groundSpeed = 0;  // m/s
    float    course      = 0;  // degrees true, 0..360
    float    climb       = 0;  // m/s, up is positive
    float    battery     = 0;  // V
    float    temperature = 0;  // C
    float    peakG       = 1;  // largest since power-on
    uint8_t  satellites  = 0;
    float    hdop        = 0;
    bool     gpsFix      = false;
};

struct Packet {
    Kind     kind = Kind::None;
    Attitude attitude;         // valid when kind is Attitude
    Status   status;           // valid when kind is Status
};

// Each returns the number of bytes written.  out must hold MAX_BYTES.
size_t encode(const Attitude &a, uint8_t *out);
size_t encode(const Status &s, uint8_t *out);

// False for anything that is not a whole, undamaged packet of ours.
bool decode(const uint8_t *data, size_t len, Packet &out);

}
