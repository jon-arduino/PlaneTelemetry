// Heltec WiFi LoRa 32 V4.2 (ESP32-S3R2, SX1262, GC1109 amplifier).
// Both boards are the same.  For another board, change only this file and LoraLink's amplifier pins.
// NOT for the V4.3 or V4-R8: their amplifier and power pins differ.
#pragma once
#include <Arduino.h>

namespace board {

constexpr int BUTTON = 0;                    // PRG, low when pressed

// SX1262 radio
constexpr int LORA_NSS = 8, LORA_SCK = 9, LORA_MOSI = 10, LORA_MISO = 11;
constexpr int LORA_RST = 12, LORA_BUSY = 13, LORA_DIO1 = 14;
constexpr float LORA_TCXO_VOLTS = 1.8f;

// GC1109 amplifier.  The radio's own DIO2 switches it between sending and receiving.
constexpr int AMP_POWER  = 7;                // high = amplifier has power
constexpr int AMP_ENABLE = 2;                // high = on
constexpr int AMP_TX     = 46;               // high = amplify when sending, low = bypass

// 0.96" OLED
constexpr int OLED_SDA = 17, OLED_SCL = 18, OLED_RST = 21;
constexpr int VEXT = 36;                     // low = OLED and the Ve pins have power

// GNSS connector (L76K).  Names are from the ESP32's side.  Used from step 3 on.
constexpr int GPS_TX = 38, GPS_RX = 39;
constexpr int GPS_POWER = 34;                // low = on
constexpr int GPS_WAKE = 40, GPS_PPS = 41, GPS_RESET = 42;
constexpr uint32_t GPS_BAUD = 9600;

inline void begin()
{
    pinMode(BUTTON, INPUT_PULLUP);
    pinMode(VEXT, OUTPUT);
    digitalWrite(VEXT, LOW);
    delay(50);
}

}
