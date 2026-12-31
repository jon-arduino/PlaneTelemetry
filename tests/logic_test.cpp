// Packets, geometry, runway guidance, flight state and alerts.  Runs on a computer.
#include "PlaneTelemetry.h"
#include "SimSource.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
using namespace telemetry;
static int checks = 0, failed = 0;
#define CHECK(x) do { checks++; if (!(x)) { failed++; printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #x); } } while (0)
#define NEAR(a, b, tol) do { checks++; const double A = (a), B = (b); if (!(std::fabs(A - B) <= (tol))) { failed++; printf("FAIL %s:%d  %s = %g, expected %g\n", __FILE__, __LINE__, #a, A, B); } } while (0)

static void packets()
{
    uint8_t b[MAX_BYTES];
    Packet p;
    Attitude a; a.seq = 65535; a.timeMs = 1234; a.roll = -179.99f; a.pitch = 45.5f; a.gLoad = -2.5f; a.baroAlt = 1634.7f;
    CHECK(encode(a, b) == ATTITUDE_BYTES);
    CHECK(decode(b, ATTITUDE_BYTES, p) && p.kind == Kind::Attitude);
    CHECK(p.attitude.seq == 65535 && p.attitude.timeMs == 1234);
    NEAR(p.attitude.roll, -179.99, 0.006); NEAR(p.attitude.pitch, 45.5, 0.006); NEAR(p.attitude.gLoad, -2.5, 0.006); NEAR(p.attitude.baroAlt, 1634.7, 0.06);

    Status s; s.seq = 7; s.timeMs = 4000000000u; s.latE7 = -337654321; s.lonE7 = -1799999999; s.gpsAlt = -12.3f; s.baroAlt = NAN;
    s.groundSpeed = 33.3f; s.course = 359.99f; s.climb = -5.25f; s.battery = 12.61f; s.temperature = -20.5f; s.peakG = 6.1f; s.satellites = 22; s.hdop = 1.2f; s.gpsFix = true;
    CHECK(encode(s, b) == STATUS_BYTES);
    CHECK(decode(b, STATUS_BYTES, p) && p.kind == Kind::Status);
    const Status &r = p.status;
    CHECK(r.seq == 7 && r.timeMs == 4000000000u && r.latE7 == s.latE7 && r.lonE7 == s.lonE7 && r.satellites == 22 && r.gpsFix);
    CHECK(std::isnan(r.baroAlt));
    NEAR(r.gpsAlt, -12.3, .06); NEAR(r.groundSpeed, 33.3, .006); NEAR(r.course, 359.99, .006); NEAR(r.climb, -5.25, .006);
    NEAR(r.battery, 12.61, .001); NEAR(r.temperature, -20.5, .06); NEAR(r.peakG, 6.1, .006); NEAR(r.hdop, 1.2, .01);

    for (size_t i = 0; i < STATUS_BYTES * 8; i++) { b[i / 8] ^= 1 << (i % 8); CHECK(!decode(b, STATUS_BYTES, p)); b[i / 8] ^= 1 << (i % 8); }
    for (size_t n = 0; n < STATUS_BYTES; n++) CHECK(!decode(b, n, p));
    a.gLoad = 1e9f; a.roll = INFINITY; encode(a, b); decode(b, ATTITUDE_BYTES, p);
    NEAR(p.attitude.gLoad, 327.67, .01); CHECK(std::isnan(p.attitude.roll));
}

static void geometry()
{
    const geo::Point den{ 398561000, -1046737000 };
    const geo::Offset o = geo::offset(den, geo::move(den, { 300, -400 }));
    NEAR(o.east, 300, .02); NEAR(o.north, -400, .02); NEAR(geo::distance(o), 500, .02); NEAR(geo::bearing(o), 143.13, .01);
    // One degree of latitude, and of longitude at 60 north (half as long)
    NEAR(geo::distance(geo::offset({ 0, 0 }, { 10000000, 0 })), 111195, 5);
    NEAR(geo::distance(geo::offset({ 600000000, 0 }, { 600000000, 1000000 })), 5560, 2);
    NEAR(geo::distance(geo::offset({ 0, 1799999000 }, { 0, -1799999000 })), 22.2, .1);       // across the date line
    NEAR(geo::wrap180(350), -10, 1e-4); NEAR(geo::wrap360(-10), 350, 1e-4);
    CHECK(!strcmp(geo::compass(359), "N") && !strcmp(geo::compass(44), "NE") && !strcmp(geo::compass(270), "W"));

    // Runway pointing north, 100 m long
    const geo::Point a = den, b = geo::move(den, { 0, 100 });
    geo::Runway r; r.mark(a); CHECK(!r.ready()); r.mark(geo::move(a, { 5, 0 })); CHECK(!r.ready()); r.mark(b); CHECK(r.ready()); NEAR(r.length(), 100, .05);
    auto g = r.guide(geo::move(a, { 8, -90 }), 10, 2, 12);              // landing north, 90 m out, 8 m east = right
    NEAR(g.toGo, 90, .1); NEAR(g.right, 8, .05); NEAR(g.path, 10 - 100 * tan(5 * M_PI / 180), .02); NEAR(g.heading, 0, .1);
    g = r.guide(geo::move(b, { 8, 90 }), 10, 181, 12);                  // landing south: east is now left
    NEAR(g.toGo, 90, .1); NEAR(g.right, -8, .05); NEAR(g.heading, 180, .1);
    g = r.guide(geo::move(b, { 8, 90 }), 10, 90, 12); NEAR(g.heading, 180, .1);     // crossing keeps it
    g = r.guide(geo::move(b, { 8, 90 }), 10, 0, 1);   NEAR(g.heading, 180, .1);     // so does standing still
}

static Status standing() { Status s; s.gpsFix = true; s.latE7 = 400000000; s.lonE7 = -1050000000; s.battery = 12; s.gpsAlt = 1600; s.baroAlt = 1632; return s; }
static void feed(FlightState &f, Status s, uint16_t seq, uint32_t now) { uint8_t b[MAX_BYTES]; s.seq = seq; f.receive(b, encode(s, b), -80, 5, now); }

static void state()
{
    FlightState f; GroundFix g; g.valid = true; g.position = { 400000000, -1050000000 }; g.gpsAlt = 1602; g.baroAlt = 1600; f.setGround(g);
    CHECK(!f.linkSeen() && !f.linkLost() && !f.positionKnown());
    uint32_t t = 1000; uint16_t q = 65500; Status s = standing();
    for (int i = 0; i < 25; i++, t += 200) feed(f, s, q++, t);          // 5 s parked
    NEAR(f.height(), 0, .06); CHECK(!f.airborne());                      // 32 m of barometer difference taken out
    // A hover into the wind at 30 m must not become the new zero
    s.baroAlt += 30; s.groundSpeed = 0;
    for (int i = 0; i < 50; i++, t += 200) feed(f, s, q++, t);          // the sequence wraps here
    NEAR(f.height(), 30, .11); CHECK(f.airborne()); CHECK(f.lossPercent() == 0); NEAR(f.maxHeight(), 30, .11);
    // Landed, with the barometer 2 m adrift by then
    s.baroAlt -= 28;
    for (int i = 0; i < 25; i++, t += 200) feed(f, s, q++, t);
    CHECK(!f.airborne()); NEAR(f.height(), 0, .06);
    for (int i = 0; i < 64; i++, t += 200) { q++; feed(f, s, q++, t); } CHECK(f.lossPercent() == 50);
    feed(f, s, 0, t); CHECK(f.lossPercent() == 0);                       // plane restarted

    // Position is carried forward between packets, but not for ever
    s.groundSpeed = 20; s.course = 90; feed(f, s, 1, t); f.update(t + 500);
    NEAR(f.distance(), 10, .1); NEAR(f.bearing(), 90, .2);
    f.update(t + 5000); CHECK(f.linkLost() && !f.statusFresh()); NEAR(f.distance(), 0, .1); CHECK(f.age() == 5000);
    // No barometer in the plane: GPS height
    FlightState n; n.setGround(g); s.baroAlt = NAN; s.gpsAlt = 1652; feed(n, s, 1, 10); NEAR(n.height(), 50, .1);
    // Ground station switched on in mid-flight: GPS height until it lands, then the barometer
    FlightState j; j.setGround(g); s = standing(); s.gpsAlt = 1642; s.baroAlt = 1672; s.groundSpeed = 15; t = 1000; q = 0;
    for (int i = 0; i < 10; i++, t += 200) feed(j, s, q++, t);
    CHECK(j.airborne()); NEAR(j.height(), 40, .1);
    s.gpsAlt = 1605; s.baroAlt = 1632; s.groundSpeed = 0;
    for (int i = 0; i < 25; i++, t += 200) feed(j, s, q++, t);
    CHECK(!j.airborne()); NEAR(j.height(), 0, .06);
    // No ground fix: no range, no height
    FlightState m; feed(m, s, 1, 10); CHECK(!m.rangeKnown() && std::isnan(m.height()));
    FlightState k; k.restorePosition({ 1, 2 }); CHECK(k.positionKnown() && k.lastPosition().lonE7 == 2 && !k.linkSeen());
}

struct Sound : AlertSound { int n = 0; Alert last = Alert::None; void play(Alert a) override { n++; last = a; } };
static void alertRules()
{
    FlightState f; Alerts a; Sound so; a.setSound(&so);
    a.update(f, 0); CHECK(a.current() == Alert::None);
    Status s = standing(); feed(f, s, 1, 100); a.update(f, 100); CHECK(a.current() == Alert::None && so.n == 0);
    s.battery = 10; feed(f, s, 2, 200); a.update(f, 200); a.update(f, 300); CHECK(a.current() == Alert::LowBattery && so.n == 1);
    f.update(9000); a.update(f, 9000); CHECK(a.current() == Alert::LinkLost && so.n == 2 && so.last == Alert::LinkLost);
    a.update(f, 14100); CHECK(so.n == 3);
    s.battery = 12; s.gpsFix = false; feed(f, s, 3, 15000); a.update(f, 15000); CHECK(a.current() == Alert::GpsLost);
}

static uint32_t fake = 0;
static void wholeFlight()
{
    SimSource sim([]() -> uint32_t { return fake; });
    FlightState f; geo::Runway r; r.set(sim.flight().runwayStart(), sim.flight().runwayEnd());
    sim.begin(); f.setGround(sim.flight().ground());
    int landings = 0, lost = 0; bool wasLost = false, wasUp = false; float worstLine = 0, worstPath = 0;
    for (; fake < 400000; fake += 10) {
        RxPacket p; while (sim.next(p)) CHECK(f.receive(p.data, p.len, p.rssi, p.snr, fake));
        f.update(fake);
        if (f.linkLost() && !wasLost) lost++;
        wasLost = f.linkLost();
        if (!f.airborne() && wasUp) { landings++; NEAR(f.height(), 0, .3); }
        wasUp = f.airborne();
        if (f.airborne() && f.statusFresh()) {
            const auto g = r.guide(f.position(), f.height(), f.status().course, f.status().groundSpeed);
            if (g.toGo > 0 && g.toGo < 100 && f.status().groundSpeed > 8 && fabsf(geo::wrap180(f.status().course - g.heading)) < 30 && f.height() < 20) {
                worstLine = fmaxf(worstLine, fabsf(g.right)); worstPath = fmaxf(worstPath, fabsf(g.path));
            }
        }
    }
    printf("simulated %u s: %d landings, %d link losses, max height %.0f m, speed %.0f m/s, distance %.0f m; last 100 m within %.1f m of the line, %.1f m of the path\n",
           fake / 1000, landings, lost, f.maxHeight(), f.maxSpeed(), f.maxDistance(), worstLine, worstPath);
    CHECK(landings >= 2); CHECK(lost >= 2); CHECK(worstLine < 15 && worstPath < 5);
}

int main() { packets(); geometry(); state(); alertRules(); wholeFlight(); printf("%d checks, %d failed\n", checks, failed); return failed ? 1 : 0; }
