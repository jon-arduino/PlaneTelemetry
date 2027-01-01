# PlaneTelemetry

Telemetry for a model plane. An ESP32 in the plane sends attitude, position and health over LoRa. An
ESP32 on the ground shows them on an iPhone or iPad with the RemoteGFX app and
[ESP32PhoneDisplay](https://github.com/jon-arduino/ESP32PhoneDisplay). Both boards are Heltec WiFi
LoRa 32 **V4.2**.

![Flight page in a turn, landing page on final, link lost, link page](docs/screens.png)

> **Fit the LoRa antenna before powering a board.** Sending without one can destroy the amplifier.
>
> The display runs a moment behind the plane and can lose the link. Never fly by it.

## Status

| Step | |
|---|---|
| 1. Radio link between the two boards | written, compiles, **not yet tried on a board** |
| 2. Phone screens with a pretend flight | written, checked on a computer, **not yet tried on a board or phone** |
| 3. GPS at both ends (L76K), then barometers | next |
| 4. Gyro, real horizon | |
| 5. Range test, flight | |

Positions, heights and the runway are a pretend field's until step 3.

## Install

1. Put this folder in your Arduino `libraries` folder.
2. In the Library Manager, install ESP32PhoneDisplay 1.4.0 or later, RadioLib (7.8.1 was used here), Adafruit GFX Library
   and Adafruit SSD1306, with their dependencies.
3. Board settings: **ESP32S3 Dev Module**, USB CDC On Boot **Enabled**, Flash Size **16MB**,
   Partition Scheme **16M Flash (3MB APP/9.9MB FATFS)** or another with at least 2 MB for the app. PSRAM is not needed.
   Built here with ESP32 core 3.3.0.

RadioLib prints a compiler warning about USB CDC. It is harmless here.

**With PlatformIO instead**, no installing is needed: `extras/tools/esp.py run GroundStation` builds, flashes and shows
Serial. See [extras/tools](extras/tools/README.md).

## Try it

**Screens, one board.** Load `GroundStation`, open RemoteGFX and connect over BLE. The pretend flight parks,
takes off, flies a circuit and lands, and loses the link for 6 seconds each lap on purpose.
"Page" changes the page. "Mark" marks the runway, on the landing page and with the plane on the ground.

**Radio, two boards.** Load `LinkTest` on both, a few metres apart. Press PRG on one to make it the sender. The
other should show the signal and "Lost" near 0 %.

**Both together.** Leave one board as the `LinkTest` sender. Set `USE_LORA` to 1 in `GroundStation` and load it on the other.

## Where things are

| | |
|---|---|
| `src/TelemetryPacket` | the two packets, 16 and 38 bytes |
| `src/FlightState` | everything the ground knows; the screens read only this |
| `src/Geo` | distances, directions, landing guidance |
| `src/Alerts.h` | what deserves a warning, and `AlertSound` for a buzzer or the phone |
| `src/PacketSource.h` | radio (`LoraLink`) or pretend flight (`SimSource`) |
| `src/ui/` | the pages. They know nothing about LoRa or BLE |
| `src/PhoneLink.h` | display callbacks turned into flags for `loop()` |
| `src/Board.h` | every pin |

Settings: units in `src/Units.h`, radio in `src/LoraLink.h`, warning limits in `src/Alerts.h`.

## Radio

918.5 MHz, 500 kHz bandwidth, SF8, 4/5. Attitude goes out 10 times a second and status 5 times, which
uses about 42 % of the air time. Power starts at about 11 dBm for the bench; raise `chipPower` for the range test
(the amplifier adds about 11 dB, less near the top). The amplifier's receive stage makes the signal strength read about 17 dB
stronger than it is at the antenna: compare readings, and trust "Lost" and SNR more. Check the rules for your country.

## Tests

`cd tests && make test`. `make screens` draws every page to PNG.

## License

MIT, see [LICENSE](LICENSE).
