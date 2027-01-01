// GroundStation: receives the plane's telemetry and shows it on an iPhone or iPad over BLE.
// Open RemoteGFX, connect to the board.  "Page" changes the page, "Mark" marks the runway.
//
// USE_LORA 0: a pretend flight inside this board.  Needs no radio and no second board.
// USE_LORA 1: packets from the radio, from the other board running LinkTest as SENDER.
//
// Until the GPS is added (step 3), this board's own position and the runway are the pretend field's.
#ifndef USE_LORA            // extras/tools/esp.py --lora sets it
#define USE_LORA 0
#endif

#include <PlaneTelemetry.h>
#include <Board.h>
#include <Oled.h>
#include <PhoneLink.h>
#include <SavedPosition.h>
#include <SimSource.h>
#include <ui/Screens.h>
#include <transport/BleTransport.h>
#if USE_LORA
#include <LoraLink.h>
LoraLink source;
#else
SimSource source([]() -> uint32_t { return millis(); });
#endif

BleTransport      transport;             // to change to WiFi, change this and its include
ESP32PhoneDisplay display(transport);
PhoneLink         phone;

FlightState   flight;
geo::Runway   runway;
Alerts        alerts;                    // alerts.setSound() takes a buzzer, or the phone's beep later
SimFlight     field;                     // only for where the pretend field is
SavedPosition saved;
Oled          oled;
ui::Ui        screens(display);
const ui::Model model{ flight, runway, alerts, source.name() };
bool sourceOk = false;

GroundFix groundFix() { return field.ground(); }          // step 3: this board's GPS and barometer

// Step 3: simply groundFix().position.  The pretend field has nowhere to carry the board to.
geo::Point markPosition() { return runway.marks() == 1 ? field.runwayEnd() : field.runwayStart(); }

void markRunway()
{
    const uint32_t now = millis();
    if (!screens.onLandingPage())   { screens.notice("Mark works on the landing page", now); return; }
    if (flight.airborne())          { screens.notice("Not while the plane is flying", now); return; }
    if (!flight.ground().valid)     { screens.notice("Wait for the ground GPS", now); return; }
    const int before = runway.marks();
    if (before == 2) { runway.clear(); screens.notice("Runway cleared, mark it again", now); return; }
    runway.mark(markPosition());
    if (runway.marks() == before)   screens.notice("Too close to the first end", now);
    else screens.notice(runway.ready() ? "Runway marked" : "First end marked", now);
}

void showOled()
{
    static uint32_t last = 0;
    if (millis() - last < 1000) return;
    last = millis();
    char a[24], b[48];
    snprintf(a, sizeof a, "Phone: %s", phone.available() ? "connected" : "waiting");
    if (!sourceOk)               snprintf(b, sizeof b, "Radio failed");
    else if (!flight.linkSeen()) snprintf(b, sizeof b, "Plane: waiting");
    else snprintf(b, sizeof b, "Plane: %.0f dBm %d%%", flight.rssi(), 100 - flight.lossPercent());
    oled.show("GROUND", a, b, USE_LORA ? "Source: LoRa" : "Source: simulated");
}

void setup()
{
    Serial.begin(115200);
    board::begin();
    oled.begin();
    runway.set(field.runwayStart(), field.runwayEnd());
#if USE_LORA
    saved.restore(flight);
#endif
    sourceOk = source.begin();
    phone.attach(transport);
    transport.begin();
}

void loop()
{
    RxPacket p;
    while (sourceOk && source.next(p)) flight.receive(p.data, p.len, p.rssi, p.snr, millis());
    const uint32_t now = millis();
    flight.setGround(groundFix());
    flight.update(now);
    alerts.update(flight, now);
#if USE_LORA
    saved.update(flight, now);
#endif

    if (phone.available()) {
        if (phone.redrawNeeded()) screens.drawAll(model, now);
        if (phone.pagePressed())  screens.nextPage(model, now);
        if (phone.markPressed())  markRunway();
        screens.update(model, now);
    }
    showOled();
    delay(2);
}
