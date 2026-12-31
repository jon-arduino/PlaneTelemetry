// Flies the simulated flight and writes what the display library would send to a phone, as
// tests/render.js wants it: a "SHOT name" index beside the raw bytes.
#include "PlaneTelemetry.h"
#include "SimSource.h"
#include "ui/Screens.h"
#include <cstdio>
#include <vector>
HostSerial Serial;
class Capture : public GraphicsTransport {
public:
    std::vector<uint8_t> bytes;
    void send(const uint8_t *d, uint16_t n) override { bytes.insert(bytes.end(), d, d + n); }
    bool canSend() const override { return true; }
};
static uint32_t now = 0;
int main(int argc, char **argv)
{
    const char *out = argc > 1 ? argv[1] : "stream.bin";
    Capture tx; ESP32PhoneDisplay d(tx); ui::Ui ui(d);
    SimSource sim([]() -> uint32_t { return now; });
    FlightState f; geo::Runway r; Alerts a;
    const ui::Model m{ f, r, a, "SIM" };
    r.set(sim.flight().runwayStart(), sim.flight().runwayEnd());
    sim.begin();
    ui.drawAll(m, 0);
    std::string index;
    auto shot = [&](const char *n) { index += std::to_string(tx.bytes.size()) + " " + n + "\n"; };
    shot("0-waiting");
    size_t pageStart = 0, worst = 0; uint32_t pageAt = 0; int page = 0;
    const char *names[] = { "flight", "landing", "link" };
    auto rate = [&] { if (now > pageAt) printf("%-8s %5.0f bytes/s over %u s, largest second %zu\n", names[page], 1000.0 * (tx.bytes.size() - pageStart) / (now - pageAt), (now - pageAt) / 1000, worst); };
    auto next = [&] { rate(); const size_t b = tx.bytes.size(); ui.nextPage(m, now); page = (page + 1) % 3; printf("  whole %s page: %zu bytes\n", names[page], tx.bytes.size() - b); pageStart = tx.bytes.size(); pageAt = now; worst = 0; };
    size_t second = 0;
    for (now = 10; now < 150000; now += 10) {
        RxPacket p; while (sim.next(p)) f.receive(p.data, p.len, p.rssi, p.snr, now);
        f.setGround(sim.flight().ground()); f.update(now); a.update(f, now); ui.update(m, now);
        if (now % 1000 == 0) { const size_t n = tx.bytes.size() - second; second = tx.bytes.size(); if (now - pageAt > 1000 && n > worst) worst = n; }
        if (now == 21000) shot("1-climb");
        if (now == 28000) shot("2-turn");
        if (now == 42500) shot("3-link-lost");
        if (now == 43000) { next(); shot("4-landing-lost"); }
        if (now == 60000) shot("5-landing-base");
        static bool fin = false, near = false, done = false;
        const auto g = r.guide(f.position(), f.height(), f.status().course, f.status().groundSpeed);
        const bool in = f.airborne() && now > 45000 && fabsf(geo::wrap180(f.status().course - g.heading)) < 20 && g.toGo > 0 && fabsf(g.right) < 30;
        if (in && g.toGo < 150 && !fin) { fin = true; shot("6-final"); }
        if (in && g.toGo < 45 && !near) { near = true; shot("7-short-final"); }
        if (near && !f.airborne() && !done) { done = true; r.clear(); ui.notice("Runway cleared, mark it again", now); }
        if (done && page == 1 && now % 1000 == 0) { static int k = 0; if (++k == 2) shot("8-mark"); if (k == 3) { next(); shot("9-link"); } }
    }
    rate();
    FILE *o = fopen(out, "wb"); fwrite(tx.bytes.data(), 1, tx.bytes.size(), o); fclose(o);
    o = fopen((std::string(out) + ".index").c_str(), "w"); fputs(index.c_str(), o); fclose(o);
}
