#ifdef ESP32
#include "LoraLink.h"
#include "Board.h"

static TaskHandle_t s_task = nullptr;

void IRAM_ATTR LoraLink::onRadio()
{
    BaseType_t woken = pdFALSE;
    if (s_task) vTaskNotifyGiveFromISR(s_task, &woken);
    portYIELD_FROM_ISR(woken);
}

bool LoraLink::start()
{
    using namespace board;
    // Amplifier first: without power it blocks the antenna in both directions, and sending would
    // still look successful.
    pinMode(AMP_POWER, OUTPUT);   digitalWrite(AMP_POWER, HIGH);
    pinMode(AMP_ENABLE, OUTPUT);  digitalWrite(AMP_ENABLE, HIGH);
    pinMode(AMP_TX, OUTPUT);      digitalWrite(AMP_TX, HIGH);
    delay(5);

    _spi.begin(LORA_SCK, LORA_MISO, LORA_MOSI, LORA_NSS);
    _radio = new Module(LORA_NSS, LORA_DIO1, LORA_RST, LORA_BUSY, _spi);
    const int8_t power = _s.chipPower > LoraSettings::MAX_CHIP_POWER ? LoraSettings::MAX_CHIP_POWER : _s.chipPower;
    _error = _radio.begin(_s.frequency, _s.bandwidth, _s.spreading, _s.codingRate, _s.syncWord, power, 8, LORA_TCXO_VOLTS);
    if (_error == RADIOLIB_ERR_NONE) _error = _radio.setDio2AsRfSwitch(true);
    if (_error == RADIOLIB_ERR_NONE) _error = _radio.setCRC(2);
    if (_error != RADIOLIB_ERR_NONE) Serial.printf("[LoRa] start failed, RadioLib error %d\n", _error);
    return _error == RADIOLIB_ERR_NONE;
}

bool LoraLink::beginSender() { return start(); }

bool LoraLink::begin()
{
    if (!start()) return false;
    _queue = xQueueCreate(16, sizeof(RxPacket));
    if (!_queue || xTaskCreatePinnedToCore(taskEntry, "lora", 4096, this, 5, &s_task, 1) != pdPASS) {
        Serial.println("[LoRa] no memory for the receiver");
        return false;
    }
    _radio.setPacketReceivedAction(onRadio);
    _error = _radio.startReceive();
    return _error == RADIOLIB_ERR_NONE;
}

bool LoraLink::send(const uint8_t *data, size_t len)
{
    _error = _radio.transmit(data, len);
    return _error == RADIOLIB_ERR_NONE;
}

void LoraLink::receiveLoop()
{
    for (;;) {
        // The timeout restarts a receiver that has gone quiet; harmless when the plane is off.
        if (!ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(5000))) { _radio.startReceive(); continue; }
        RxPacket p;
        const size_t len = _radio.getPacketLength();
        if (len == 0 || len > sizeof p.data) {           // somebody else's
            _radio.startReceive();
            continue;
        }
        const int state = _radio.readData(p.data, len);
        p.len  = len;
        p.rssi = _radio.getRSSI();
        p.snr  = _radio.getSNR();
        _radio.startReceive();
        if (state == RADIOLIB_ERR_NONE) xQueueSend(_queue, &p, 0);
        else _damaged = _damaged + 1;
    }
}

bool LoraLink::next(RxPacket &p) { return _queue && xQueueReceive(_queue, &p, 0) == pdTRUE; }
#endif
