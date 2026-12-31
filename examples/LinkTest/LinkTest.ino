// LinkTest: do the two boards hear each other, and how well?
//
// Load this on both boards.  Each starts as RECEIVER.  Press PRG on one to make it the SENDER.
// The sender flies a pretend circuit and sends the plane's real packets at the real rate, so it
// also stands in for the plane when the other board runs GroundStation with USE_LORA 1.
//
// FIT THE LORA ANTENNA BEFORE POWERING A BOARD: sending without one can destroy the amplifier.
#include <PlaneTelemetry.h>
#include <Board.h>
#include <LoraLink.h>
#include <Oled.h>

LoraLink    radio;             // settings are in LoraLink.h, the same for both boards
Oled        oled;
SimFlight   sim;
FlightState heard;

bool     sender = false;
bool     radioOk = false;
uint16_t seq = 0;
uint32_t sent = 0, sendErrors = 0;

bool buttonPressed()
{
    static bool was = false;
    static uint32_t changed = 0;
    const bool down = digitalRead(board::BUTTON) == LOW;
    if (down == was || millis() - changed < 30) return false;
    changed = millis();
    was = down;
    return down;
}

void sendPacket(const uint8_t *data, size_t len)
{
    if (radio.send(data, len)) sent++;
    else sendErrors++;
}

// Every 100 ms: attitude.  Every other time: status as well.
void runSender()
{
    static uint32_t last = millis();
    static bool odd = false;
    if (millis() - last < 100) return;
    last += 100;
    if (millis() - last > 1000) last = millis();
    for (int i = 0; i < 5; i++) sim.step(0.02f);

    uint8_t data[telemetry::MAX_BYTES];
    auto a = sim.attitude(millis());
    a.seq = seq++;
    sendPacket(data, telemetry::encode(a, data));
    odd = !odd;
    if (odd) {
        auto s = sim.status(millis());
        s.seq = seq++;
        sendPacket(data, telemetry::encode(s, data));
    }
}

void runReceiver()
{
    RxPacket p;
    while (radio.next(p)) heard.receive(p.data, p.len, p.rssi, p.snr, millis());
    heard.update(millis());
}

void showStatus()
{
    static uint32_t last = 0;
    if (millis() - last < 500) return;
    last = millis();
    char a[24] = "", b[24] = "", c[24] = "";
    if (!radioOk) {
        snprintf(a, sizeof a, "RadioLib error %d", radio.error());
        oled.show("RADIO?", a);
    } else if (sender) {
        snprintf(a, sizeof a, "Sent   %lu", (unsigned long)sent);
        snprintf(b, sizeof b, "Errors %lu", (unsigned long)sendErrors);
        oled.show("SENDER", a, b);
    } else if (!heard.linkSeen()) {
        oled.show("RECEIVER", "Nothing heard yet", "PRG = be the sender");
    } else {
        snprintf(a, sizeof a, "%.0f dBm  SNR %.1f", heard.rssi(), heard.snr());
        snprintf(b, sizeof b, "Lost %d%%", heard.lossPercent());
        snprintf(c, sizeof c, "Got %lu  bad %lu", (unsigned long)heard.packets(), (unsigned long)radio.damaged());
        oled.show(heard.linkLost() ? "LOST" : "RECEIVER", a, b, c);
        Serial.printf("rssi %.0f  snr %.1f  lost %d%%  packets %lu  damaged %lu\n", heard.rssi(), heard.snr(),
                      heard.lossPercent(), (unsigned long)heard.packets(), (unsigned long)radio.damaged());
    }
}

// Kept through a restart, lost at power-off.
RTC_NOINIT_ATTR uint32_t savedRole;
constexpr uint32_t ROLE_SENDER = 0x53454E44;

void setup()
{
    Serial.begin(115200);
    board::begin();
    oled.begin();
    sender = savedRole == ROLE_SENDER;
    radioOk = sender ? radio.beginSender() : radio.begin();
}

void loop()
{
    // Sending and receiving set the radio up differently, so changing over restarts the board.
    if (buttonPressed()) {
        savedRole = sender ? 0 : ROLE_SENDER;
        delay(50);
        ESP.restart();
    }
    if (radioOk) { if (sender) runSender(); else runReceiver(); }
    showStatus();
    delay(1);
}
