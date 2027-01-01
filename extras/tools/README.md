# Tools

`esp.py` builds the sketches in `examples/`, flashes them and shows Serial, using PlatformIO.
`boards.json` lists the boards it knows. It is modelled on the script of the same name in
[ESP32PhoneDisplay](https://github.com/jon-arduino/ESP32PhoneDisplay/tree/main/extras/tools).

> **Fit the LoRa antenna before powering a board.** Sending without one can destroy the amplifier.

## Commands

Run them from the `PlaneTelemetry` folder.

    extras/tools/esp.py boards                     # known boards, and what is plugged in
    extras/tools/esp.py build GroundStation        # compile only; no board needed
    extras/tools/esp.py run GroundStation          # compile, flash, show Serial; Ctrl-C ends
    extras/tools/esp.py run GroundStation --lora   # listen to the radio, not a pretend flight
    extras/tools/esp.py run LinkTest --port /dev/cu.usbmodem101
    extras/tools/esp.py run                        # pick from a menu

Part of a name is enough. `--seconds 30` or `--until <text>` ends the Serial output by itself.
It opens no windows.

**Two boards plugged in:** it lists both ports with the boards' serial numbers; choose with `--port`.

## Setup

Only PlatformIO. The first build downloads the ESP32 compiler and the libraries, which takes several
minutes and a few GB of disk. Nothing else needs installing, and your own copies of the libraries are not
used: it takes the released versions named in `LIB_DEPS` at the top of `esp.py`.

Everything goes in `~/.cache/plane-telemetry`, apart from your other PlatformIO projects and outside this
repository. Delete that folder at any time to start clean.

**WiFi details** are needed only by a sketch that uses WiFi; none does yet. Such a sketch contains
`"YOUR_SSID"` and `"YOUR_PASSWORD"`, and the script fills them in, in the cached copy only, from
`~/.esp_wifi_credentials`:

    WIFI_SSID="name"
    WIFI_PASSWORD="password"

Passwords are shown as `***`. The cache does hold them, and is readable only by you.

## Adding a board

Add an entry to `boards.json`, and its pins to `src/Board.h`:

- `about`: one line, shown by `esp.py boards`
- `chip`: the name esptool reports, for example `ESP32-S3`
- `psram_mb` (optional): PSRAM inside the chip, to tell boards with the same chip apart
- `options`: lines for `platformio.ini`
- `flags` (optional): compiler flags

## If something goes wrong

- `no board found on USB`: a charge-only cable, or an unusual USB serial chip: name it with `--port`
- `is not a board in boards.json`: a different board. Only if you are sure it is a Heltec V4.2, add `--board heltec_v4`
- `could not read the chip type`: the wrong port, or another program has Serial open. Or hold PRG, tap RST, release PRG, and try again
- nothing on Serial: `GroundStation` prints only problems; look at the OLED
