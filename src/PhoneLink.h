// Turns the display library's callbacks into things loop() can ask about.
//
// The callbacks run in the BLE or WiFi task, where drawing is not allowed, so they only set flags.
// It works with any GraphicsTransport: BLE now, WiFi or several displays by changing the sketch's
// transport.
#pragma once
#include <ESP32PhoneDisplay.h>
#include <atomic>

class PhoneLink {
public:
    void attach(GraphicsTransport &t)
    {
        t.onDisplayAvailable([this](bool on) { _available = on; if (on) _redraw = true; });
        t.onRedrawRequest([this]() { _redraw = true; });
        t.onConnected([this]()     { _available = true; _redraw = true; });
        t.onDisconnected([this]()  { _available = false; });
        t.onKey([this](uint8_t k)  { if (k == '1') _page = true; if (k == '2') _mark = true; });
    }
    bool available() const  { return _available; }
    bool redrawNeeded()     { return _redraw.exchange(false); }
    bool pagePressed()      { return _page.exchange(false); }
    bool markPressed()      { return _mark.exchange(false); }

private:
    std::atomic<bool> _available{false}, _redraw{false}, _page{false}, _mark{false};
};
