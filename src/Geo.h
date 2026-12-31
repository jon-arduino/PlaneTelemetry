// Distances and directions between two nearby points (a few km), and landing guidance.
#pragma once
#include <cstdint>

namespace geo {

struct Point { int32_t latE7 = 0, lonE7 = 0; };
struct Offset { float east = 0, north = 0; };           // m

Offset offset(const Point &from, const Point &to);
Point  move(const Point &from, const Offset &by);
float  distance(const Offset &o);
float  bearing(const Offset &o);                        // degrees true, 0..360
float  wrap360(float deg);
float  wrap180(float deg);                              // -180..180
const char *compass(float deg);                         // "N", "NE", ...

// Landing guidance from the two ends of the runway.  It serves whichever direction the plane is
// flying, so a downwind leg shows the far end until the plane turns round.
class Runway {
public:
    void mark(const Point &p);         // first press: one end.  second: the other.  third: start again
    void set(const Point &a, const Point &b);
    void clear() { _marks = 0; }
    int  marks() const { return _marks; }
    bool ready() const { return _marks == 2; }
    float length() const;
    static constexpr float MIN_LENGTH = 20;      // m: shorter gives no usable direction

    struct Guidance {
        float toGo   = 0;      // m to the threshold along the centre line, negative once past it
        float right  = 0;      // m right of the centre line, as the plane sees it
        float path   = 0;      // m above (+) or below (-) the glide path
        float height = 0;      // m above the runway
        float heading = 0;     // landing direction, degrees true
    };
    // course and speed choose the direction of landing; below 3 m/s the last choice stays.
    Guidance guide(const Point &plane, float height, float course, float speed);

    float slopeDegrees  = 5;   // the glide path
    float touchdown     = 10;  // m past the threshold, where the glide path meets the ground

private:
    Point _a, _b;
    int   _marks = 0;
    bool  _reverse = false;
};

}
