// The radio.  Both boards must use the same settings, so they are all here.
//
// Receiving runs in its own task: drawing on a slow phone may hold loop() up for longer than the
// time between two packets, and the radio keeps only the latest one.
#pragma once
#include "PacketSource.h"
#include <RadioLib.h>
#include <SPI.h>

struct LoraSettings {
    float   frequency = 918.5f;      // MHz.  US band; between the LoRaWAN channels.  Check your own country.
    float   bandwidth = 500.0f;      // kHz
    uint8_t spreading = 8;           // 7 = faster and shorter range, 9 = slower and longer range
    uint8_t codingRate = 5;          // 4/5
    uint8_t syncWord  = 0x12;        // private network
    int8_t  chipPower = 0;           // dBm out of the SX1262.  The amplifier adds about 11: 0 is about 11 dBm,
                                     // enough for the bench and the garden.
    static constexpr int8_t MAX_CHIP_POWER = 17;     // about 27 dBm
};

class LoraLink : public PacketSource {
public:
    explicit LoraLink(const LoraSettings &s = LoraSettings()) : _s(s) {}
    ~LoraLink() override = default;

    bool beginSender();                              // plane
    bool begin() override;                           // ground: starts the receiving task
    bool send(const uint8_t *data, size_t len);      // waits until it is out, 25 to 40 ms
    bool next(RxPacket &p) override;
    const char *name() const override { return "LORA"; }

    int      error() const   { return _error; }      // RadioLib status, 0 = fine
    uint32_t damaged() const { return _damaged; }    // arrived, but failed the radio's own check

private:
    bool start();
    static void onRadio();
    static void taskEntry(void *self) { static_cast<LoraLink *>(self)->receiveLoop(); }
    void receiveLoop();

    LoraSettings  _s;
    SPIClass      _spi{ FSPI };
    SX1262        _radio = nullptr;
    QueueHandle_t _queue = nullptr;
    volatile uint32_t _damaged = 0;
    int           _error = 0;
};
