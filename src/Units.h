// What the pilot reads.  Everything inside the project is metric (m, m/s); only the screens convert.
#pragma once

#ifndef UNITS_METRIC
#define UNITS_METRIC 0        // 0 = feet and mph, 1 = metres and km/h
#endif

namespace units {
#if UNITS_METRIC
inline float length(float m)     { return m; }
inline float speed(float ms)     { return ms * 3.6f; }
inline constexpr const char *LENGTH = "m";
inline constexpr const char *SPEED  = "km/h";
#else
inline float length(float m)     { return m * 3.28084f; }
inline float speed(float ms)     { return ms * 2.23694f; }
inline constexpr const char *LENGTH = "ft";
inline constexpr const char *SPEED  = "mph";
#endif
}
