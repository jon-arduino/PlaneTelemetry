#include "Geo.h"
#include <cmath>

namespace geo {
namespace {
constexpr double RAD = M_PI / 180.0;
constexpr double M_PER_E7 = 6371008.8 * RAD * 1e-7;     // metres in 1e-7 degree of latitude
}

Offset offset(const Point &from, const Point &to)
{
    // Subtract as whole numbers first: a float cannot hold a full longitude to better than a metre.
    const double lat = (from.latE7 * 0.5 + to.latE7 * 0.5) * 1e-7 * RAD;
    int64_t dLon = (int64_t)to.lonE7 - from.lonE7;
    if (dLon >  1800000000LL) dLon -= 3600000000LL;
    if (dLon < -1800000000LL) dLon += 3600000000LL;
    return { (float)(dLon * M_PER_E7 * cos(lat)), (float)(((int64_t)to.latE7 - from.latE7) * M_PER_E7) };
}

Point move(const Point &from, const Offset &by)
{
    Point p;
    p.latE7 = from.latE7 + (int32_t)lround(by.north / M_PER_E7);
    const double lat = (from.latE7 * 0.5 + p.latE7 * 0.5) * 1e-7 * RAD;
    p.lonE7 = from.lonE7 + (int32_t)lround(by.east / (M_PER_E7 * cos(lat)));
    return p;
}

float distance(const Offset &o) { return hypotf(o.east, o.north); }
float bearing(const Offset &o)  { return wrap360(atan2f(o.east, o.north) * (float)(1 / RAD)); }

float wrap360(float d) { d = fmodf(d, 360.0f); if (d < 0) d += 360.0f; return d >= 360.0f ? 0 : d; }
float wrap180(float d) { d = wrap360(d); return d > 180.0f ? d - 360.0f : d; }

const char *compass(float deg)
{
    static const char *const names[] = { "N", "NE", "E", "SE", "S", "SW", "W", "NW" };
    return names[(int)(wrap360(deg + 22.5f) / 45.0f) & 7];
}

void Runway::mark(const Point &p)
{
    if (_marks == 1 && distance(offset(_a, p)) < MIN_LENGTH) return;
    if (_marks == 1) { set(_a, p); return; }
    _a = p;
    _marks = 1;
}

void Runway::set(const Point &a, const Point &b) { _a = a; _b = b; _marks = 2; _reverse = false; }

float Runway::length() const { return ready() ? distance(offset(_a, _b)) : 0; }

Runway::Guidance Runway::guide(const Point &plane, float height, float course, float speed)
{
    Guidance g;
    if (!ready()) return g;
    const float forward = bearing(offset(_a, _b));
    if (speed > 3 && std::isfinite(course)) {
        const float c = cosf((course - forward) * (float)RAD);
        if (fabsf(c) > 0.3f) _reverse = c < 0;          // flying across it changes nothing
    }
    const Point &threshold = _reverse ? _b : _a;
    g.heading = _reverse ? wrap360(forward + 180) : forward;
    const float h = g.heading * (float)RAD;
    const Offset o = offset(threshold, plane);
    g.toGo   = -(o.east * sinf(h) + o.north * cosf(h));
    g.right  =   o.east * cosf(h) - o.north * sinf(h);
    g.height = height;
    const float run = g.toGo + touchdown;
    g.path   = height - (run > 0 ? run * tanf(slopeDegrees * (float)RAD) : 0);
    return g;
}

}
