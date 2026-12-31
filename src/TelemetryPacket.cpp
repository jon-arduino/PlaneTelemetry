#include "TelemetryPacket.h"
#include <cmath>

namespace telemetry {
namespace {

constexpr int16_t  NONE_I16 = INT16_MIN;
constexpr uint16_t NONE_U16 = UINT16_MAX;

uint16_t crc16(const uint8_t *p, size_t n)       // CRC-16/CCITT-FALSE
{
    uint16_t crc = 0xFFFF;
    while (n--) {
        crc ^= (uint16_t)(*p++ << 8);
        for (int i = 0; i < 8; i++) crc = (crc & 0x8000) ? (uint16_t)((crc << 1) ^ 0x1021) : (uint16_t)(crc << 1);
    }
    return crc;
}

// Little endian, whatever the compiler does with structs.
struct Writer {
    uint8_t *p;
    void u8(uint8_t v)   { *p++ = v; }
    void u16(uint16_t v) { u8((uint8_t)v); u8((uint8_t)(v >> 8)); }
    void u32(uint32_t v) { u16((uint16_t)v); u16((uint16_t)(v >> 16)); }
    // Scaled numbers are limited to the field's range: a wild reading must not wrap round.
    void i16(float v, float scale) {
        if (!std::isfinite(v)) { u16((uint16_t)NONE_I16); return; }
        const float x = std::round(v * scale);
        u16((uint16_t)(int16_t)(x < -32767 ? -32767 : x > 32767 ? 32767 : x));
    }
    void u16(float v, float scale, float offset) {
        if (!std::isfinite(v)) { u16(NONE_U16); return; }
        const float x = std::round((v + offset) * scale);
        u16((uint16_t)(x < 0 ? 0 : x > 65534 ? 65534 : x));
    }
};

struct Reader {
    const uint8_t *p;
    uint8_t  u8()  { return *p++; }
    uint16_t u16() { const uint16_t a = u8(); return (uint16_t)(a | (u8() << 8)); }
    uint32_t u32() { const uint32_t a = u16(); return a | ((uint32_t)u16() << 16); }
    float i16(float scale) { const int16_t v = (int16_t)u16(); return v == NONE_I16 ? NAN : v / scale; }
    float u16(float scale, float offset) { const uint16_t v = u16(); return v == NONE_U16 ? NAN : v / scale - offset; }
};

constexpr float ALT_OFFSET = 1000;               // altitudes: -1000 .. 5553 m in 0.1 m steps

void header(Writer &w, Kind kind, uint16_t seq)
{
    w.u8(CRAFT_ID);
    w.u8((uint8_t)(VERSION << 4 | (uint8_t)kind));
    w.u16(seq);
}

size_t finish(Writer &w, uint8_t *start)
{
    w.u16(crc16(start, (size_t)(w.p - start)));
    return (size_t)(w.p - start);
}

}

size_t encode(const Attitude &a, uint8_t *out)
{
    Writer w{out};
    header(w, Kind::Attitude, a.seq);
    w.u16(a.timeMs);
    w.i16(a.roll, 100);
    w.i16(a.pitch, 100);
    w.i16(a.gLoad, 100);
    w.u16(a.baroAlt, 10, ALT_OFFSET);
    return finish(w, out);
}

size_t encode(const Status &s, uint8_t *out)
{
    Writer w{out};
    header(w, Kind::Status, s.seq);
    w.u32(s.timeMs);
    w.u32((uint32_t)s.latE7);
    w.u32((uint32_t)s.lonE7);
    w.u16(s.gpsAlt, 10, ALT_OFFSET);
    w.u16(s.baroAlt, 10, ALT_OFFSET);
    w.u16(s.groundSpeed, 100, 0);
    w.u16(s.course, 100, 0);
    w.i16(s.climb, 100);
    w.u16(s.battery, 1000, 0);
    w.i16(s.temperature, 10);
    w.i16(s.peakG, 100);
    w.u8((uint8_t)((s.gpsFix ? 0x80 : 0) | (s.satellites & 0x7F)));
    const float h = std::isfinite(s.hdop) ? s.hdop * 10 : 255;
    w.u8((uint8_t)(h < 0 ? 0 : h > 255 ? 255 : std::round(h)));
    w.u16(0);                                    // spare
    return finish(w, out);
}

bool decode(const uint8_t *data, size_t len, Packet &out)
{
    out.kind = Kind::None;
    if (len != ATTITUDE_BYTES && len != STATUS_BYTES) return false;
    if (data[0] != CRAFT_ID || data[1] >> 4 != VERSION) return false;
    Reader tail{data + len - 2};
    if (tail.u16() != crc16(data, len - 2)) return false;

    const Kind kind = (Kind)(data[1] & 0x0F);
    Reader r{data + 2};
    if (kind == Kind::Attitude && len == ATTITUDE_BYTES) {
        Attitude &a = out.attitude;
        a.seq     = r.u16();
        a.timeMs  = r.u16();
        a.roll    = r.i16(100);
        a.pitch   = r.i16(100);
        a.gLoad   = r.i16(100);
        a.baroAlt = r.u16(10, ALT_OFFSET);
    } else if (kind == Kind::Status && len == STATUS_BYTES) {
        Status &s = out.status;
        s.seq         = r.u16();
        s.timeMs      = r.u32();
        s.latE7       = (int32_t)r.u32();
        s.lonE7       = (int32_t)r.u32();
        s.gpsAlt      = r.u16(10, ALT_OFFSET);
        s.baroAlt     = r.u16(10, ALT_OFFSET);
        s.groundSpeed = r.u16(100, 0);
        s.course      = r.u16(100, 0);
        s.climb       = r.i16(100);
        s.battery     = r.u16(1000, 0);
        s.temperature = r.i16(10);
        s.peakG       = r.i16(100);
        const uint8_t sats = r.u8();
        s.gpsFix      = sats & 0x80;
        s.satellites  = sats & 0x7F;
        s.hdop        = r.u8() / 10.0f;
    } else {
        return false;
    }
    out.kind = kind;
    return true;
}

}
