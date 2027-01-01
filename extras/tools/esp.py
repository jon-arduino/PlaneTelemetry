#!/usr/bin/env python3
"""Build and flash this project's sketches with PlatformIO.

    extras/tools/esp.py boards                   known boards, and what is plugged in
    extras/tools/esp.py build GroundStation      compile only; no board needed
    extras/tools/esp.py run LinkTest             compile, flash, show Serial (Ctrl-C ends)
    extras/tools/esp.py run GroundStation --lora the ground station, listening to the radio
    extras/tools/esp.py run                      the same, picking the sketch from a menu

The board is detected from the chip on USB; --board and --port override.
Nothing is written inside the repository: builds go to ~/.cache/plane-telemetry.

WiFi details, for sketches that use WiFi, come from ~/.esp_wifi_credentials:

    WIFI_SSID="name"
    WIFI_PASSWORD="password"
    SOFTAP_PASSWORD="password for the board's own access point"

They go only into the copy in the cache.  Passwords are shown as *** in everything printed.

Exit code: 0 done, 1 --until was not seen, 2 could not run.

Modelled on ESP32PhoneDisplay/extras/tools/esp.py.
"""
import argparse, json, os, re, shutil, subprocess, sys, time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]            # PlaneTelemetry
CACHE = Path.home() / ".cache" / "plane-telemetry"
PACKAGES = CACHE / "packages"                         # this project's own compiler and platform: a pinned
PLATFORMS = CACHE / "platforms"                       # one in ~/.platformio could change other projects
CREDENTIALS = Path.home() / ".esp_wifi_credentials"
PIO_HOME = Path.home() / ".platformio"
BOARDS = json.loads(Path(__file__).with_name("boards.json").read_text())
ESPRESSIF_VID = 0x303A                                # the chip's own USB port
# USB serial chips found on ESP boards: Espressif, CP210x, CH34x, FTDI
BOARD_VIDS = {ESPRESSIF_VID, 0x10C4, 0x1A86, 0x0403}
SOURCES = (".ino", ".h", ".hpp", ".c", ".cpp")

# Pinned: other versions of the platform bring a different ESP32 core (8.0.0 has 3.3.12).
PLATFORM = "espressif32 @ 8.0.0"

# Parts of the ESP32 core, {name: folder}, that the libraries below include inside an #if.
# PlatformIO's library finder cannot evaluate those, so they are named and their folders given.
CORE_LIBS = {"Networking": "Network", "SPI": "SPI", "Wire": "Wire"}
CORE_LIB_FLAGS = [f"-I${{platformio.packages_dir}}/framework-arduinoespressif32/libraries/{folder}/src"
                  for folder in CORE_LIBS.values()]

# The display libraries name their own dependencies without an owner.  Those come first here, so
# that PlatformIO finds them installed and does not pick a namesake.
LIB_DEPS = [
    "h2zero/NimBLE-Arduino @ ^2.3.9",
    "ESP32Async/AsyncTCP @ ^3.3.8",
    "adafruit/Adafruit BusIO",
    "adafruit/Adafruit GFX Library @ ^1.11.9",
    "adafruit/Adafruit SSD1306 @ ^2.5.9",
    "jgromes/RadioLib @ ^7.8.1",
    "https://github.com/jon-arduino/ESP32PhoneDisplay.git#v1.4.0",
]
WEB_DEPS = [                                          # only for a sketch that draws in a browser
    "ESP32Async/ESPAsyncWebServer",
    "https://github.com/jon-arduino/ESP32WebDisplay.git#v1.4.0",
]
WEB_INCLUDE = r'^\s*#\s*include\s*[<"](?:ESP32WebDisplay|(?:transport/)?WebTransport)\b'

secrets_seen = set()


class CannotRun(Exception):
    pass


def c_string(s):
    return s.replace("\\", "\\\\").replace('"', '\\"')


def keep_secret(password):
    """Hide it from now on, also as it looks inside C source (in a compiler message)."""
    if password:
        secrets_seen.update({password, c_string(password)})


def redact(text):
    for s in sorted(secrets_seen, key=len, reverse=True):
        text = text.replace(s, "***")
    return text


def say(text=""):
    print(redact(str(text)), flush=True)


def pio():
    local = PIO_HOME / "penv" / "bin" / "pio"
    found = str(local) if local.exists() else shutil.which("pio")
    if not found:
        raise CannotRun("PlatformIO not found (looked in ~/.platformio and PATH)")
    return found


def pio_python():
    p = PIO_HOME / "penv" / "bin" / "python"
    return str(p) if p.exists() else sys.executable


# ── sketches ──────────────────────────────────────────────────────────────────
def sketches():
    """{name: path}"""
    return {d.name: d for d in sorted((ROOT / "examples").glob("*")) if (d / f"{d.name}.ino").exists()}


def find_sketch(name):
    known = sketches()
    if name in known:
        return known[name]
    close = [n for n in known if name.lower() in n.lower()]
    if len(close) == 1:
        return known[close[0]]
    raise CannotRun(f"no sketch '{name}' (there are: {', '.join(known)})")


def choose_sketch():
    """Show a numbered list and return the path picked."""
    names = list(sketches())
    if not sys.stdin.isatty():
        raise CannotRun(f"which sketch? {', '.join(names)}")
    for number, name in enumerate(names, 1):
        say(f"{number:3}  {name}")
    while True:
        try:
            answer = input("\nNumber or name (Enter to quit): ").strip()
        except (EOFError, KeyboardInterrupt):
            answer = ""
        if not answer:
            raise CannotRun("nothing chosen")
        if answer.isdigit() and 1 <= int(answer) <= len(names):
            answer = names[int(answer) - 1]
        try:
            return find_sketch(answer)
        except CannotRun as e:
            say(e)


# ── board and port ────────────────────────────────────────────────────────────
def usb_ports():
    try:
        from serial.tools import list_ports
    except ImportError:
        raise CannotRun("pyserial is missing; install PlatformIO, or: pip install pyserial")
    return [p for p in list_ports.comports() if p.vid is not None]


def describe(port):
    return port.device + (f"  (serial {port.serial_number})" if port.serial_number else "")


def pick_port(wanted):
    ports = usb_ports()
    if wanted:
        for p in ports:
            if p.device == wanted:
                return p
        raise CannotRun(f"no USB serial port {wanted}")
    # hubs and display adapters also show up as serial ports
    others = [p.device for p in ports if p.vid not in BOARD_VIDS]
    ports = [p for p in ports if p.vid in BOARD_VIDS]
    if len(ports) == 1:
        return ports[0]
    if not ports:
        raise CannotRun("no board found on USB (a data cable?)" +
                        (f"; other ports, use --port if one is it: {', '.join(others)}" if others else ""))
    raise CannotRun("more than one board; pick with --port:\n" + "\n".join(f"    {describe(p)}" for p in ports))


def esptool():
    """Command that runs PlatformIO's esptool, fetched the first time if need be."""
    def find():
        for folder in (PACKAGES / "tool-esptool", PIO_HOME / "packages" / "tool-esptool",
                       PIO_HOME / "packages" / "tool-esptoolpy"):        # the last: older platforms
            if (folder / "esptool.py").exists():
                return [pio_python(), str(folder / "esptool.py")]
            if (folder / "esptool").is_file():
                return [str(folder / "esptool")]
        if subprocess.run([pio_python(), "-c", "import esptool"], capture_output=True).returncode == 0:
            return [pio_python(), "-m", "esptool"]
        return None

    found = find()
    if not found:
        say("fetching esptool, which reads the chip type ...")
        subprocess.run([pio(), "pkg", "install", "-g", "-t", "platformio/tool-esptool"], capture_output=True,
                       env={**os.environ, "PLATFORMIO_PACKAGES_DIR": str(PACKAGES)})
        found = find()
    if not found:
        raise CannotRun("no esptool to read the chip type with; use --board")
    return found


def parse_chip(text):
    """(chip, MB of PSRAM in the chip's package or None) from what esptool prints"""
    chip = re.search(r"(?:Chip is|Chip type:|Detecting chip type\.*)\s*(ESP32(?:-(?:S2|S3|C2|C3|C5|C6|H2|P4))?)", text)
    psram = re.search(r"PSRAM (\d+)MB", text)
    return chip and chip.group(1), int(psram.group(1)) if psram else None


def detect_board(port):
    try:
        r = subprocess.run(esptool() + ["--port", port.device, "chip_id"], capture_output=True, text=True, timeout=60)
    except subprocess.TimeoutExpired:
        raise CannotRun(f"no answer from the board on {port.device}; use --board")
    chip, psram = parse_chip(r.stdout)
    if not chip:
        raise CannotRun("could not read the chip type; use --board\n" + (r.stdout + r.stderr)[-600:])
    for name, b in BOARDS.items():
        # Different boards share a chip, so the PSRAM inside it must match too.
        if b["chip"] == chip and b.get("psram_mb") in (None, psram):
            say(f"board: {name} ({chip} on {port.device})")
            return name
    what = chip + (f" with {psram} MB PSRAM" if psram else " with no PSRAM reported")
    raise CannotRun(f"{what} on {port.device} is not a board in boards.json.\n"
                    f"If you are sure it is one of them, name it: --board {'|'.join(BOARDS)}")


def choose_board(args):
    """(board name, port info or None)"""
    if args.board and args.board not in BOARDS:
        raise CannotRun(f"unknown board '{args.board}' (see: esp.py boards)")
    if args.command == "build":
        if args.board:
            return args.board, None
        if len(BOARDS) == 1 and not args.port:
            return next(iter(BOARDS)), None
    port = pick_port(args.port)
    return args.board or detect_board(port), port


# ── building ──────────────────────────────────────────────────────────────────
def credentials():
    values = {}
    if CREDENTIALS.exists():
        for line in CREDENTIALS.read_text().splitlines():
            m = re.match(r'\s*(\w+)\s*=\s*"?(.*?)"?\s*$', line)
            if m:
                values[m.group(1)] = m.group(2)
    for key in ("WIFI_PASSWORD", "SOFTAP_PASSWORD"):
        keep_secret(values.get(key))
    return values


PLACEHOLDERS = {"YOUR_SSID": "WIFI_SSID", "YOUR_PASSWORD": "WIFI_PASSWORD", "YOUR_AP_PASSWORD": "SOFTAP_PASSWORD"}


def copy_sources(source, target, cred):
    """Copy a folder's sources, WiFi details filled in.  Returns (all text, missing keys)."""
    everything, missing = [], set()
    for f in sorted(source.rglob("*")):
        if f.suffix not in SOURCES or f.name == "secrets.h" or not f.is_file():
            continue
        text = f.read_text(errors="surrogateescape")
        everything.append(text)

        def fill(m):
            key = PLACEHOLDERS[m.group(1)]
            if not cred.get(key):
                missing.add(key)
                return m.group(0)
            return f'"{c_string(cred[key])}"'

        text = re.sub(r'"(YOUR_SSID|YOUR_PASSWORD|YOUR_AP_PASSWORD)"', fill, text)
        out = target / f.relative_to(source)
        out.parent.mkdir(parents=True, exist_ok=True)
        out.write_text(text, errors="surrogateescape")
    return "\n".join(everything), missing


def prepare(sketch, board, lora=False):
    """Make a throw-away PlatformIO project for one sketch and one board."""
    project = CACHE / "projects" / f"{sketch.name}{'-lora' if lora else ''}-{board}"
    for old in ("src", "lib"):
        shutil.rmtree(project / old, ignore_errors=True)

    cred = credentials()
    text, missing = copy_sources(sketch, project / "src", cred)
    # The shared code goes in as a plain library, without library.properties: its "depends" line is
    # for the Arduino IDE, and LIB_DEPS below says the same with exact versions.
    library = project / "lib" / ROOT.name
    shared, missing_too = copy_sources(ROOT / "src", library / "src", cred)
    (library / "library.json").write_text(json.dumps({"name": ROOT.name, "version": "0.0.0"}) + "\n")
    missing |= missing_too

    if (sketch / "secrets.h.example").exists():
        own = sketch / "secrets.h"
        if cred.get("WIFI_SSID") and cred.get("WIFI_PASSWORD"):
            (project / "src" / "secrets.h").write_text(
                "#pragma once\n"
                f'#define WIFI_SSID     "{c_string(cred["WIFI_SSID"])}"\n'
                f'#define WIFI_PASSWORD "{c_string(cred["WIFI_PASSWORD"])}"\n')
        elif own.exists():
            for quoted in re.findall(r'PASSWORD\s+"((?:[^"\\]|\\.)+)"', own.read_text()):
                keep_secret(quoted)
                keep_secret(re.sub(r"\\(.)", r"\1", quoted))
            shutil.copy(own, project / "src" / "secrets.h")
        else:
            missing |= {"WIFI_SSID", "WIFI_PASSWORD"}
    if missing:
        raise CannotRun(f"{sketch.name} needs {', '.join(sorted(missing))} in {CREDENTIALS} (see esp.py --help)")

    flags = CORE_LIB_FLAGS + BOARDS[board].get("flags", [])
    if lora:
        if not re.search(r"#\s*ifndef\s+USE_LORA\b", text):
            raise CannotRun(f"{sketch.name} has no USE_LORA setting, so --lora means nothing for it")
        flags.append("-DUSE_LORA=1")
    web = re.search(WEB_INCLUDE, text + "\n" + shared, re.M)
    deps = list(CORE_LIBS) + LIB_DEPS + (WEB_DEPS if web else [])

    # Sketches share one set of libraries.  Browser sketches have their own: PlatformIO removes what
    # the current sketch does not list.
    ini = ["[platformio]", f"platforms_dir = {PLATFORMS}", f"packages_dir = {PACKAGES}",
           f"libdeps_dir = {CACHE / ('libdeps-web' if web else 'libdeps')}", "",
           f"[env:{board}]", f"platform = {PLATFORM}", "framework = arduino",
           "lib_ldf_mode = deep+", "monitor_speed = 115200"]
    ini += [f"{k} = {v}" for k, v in BOARDS[board]["options"].items()]
    ini += ["lib_deps ="] + [f"    {d}" for d in deps]
    if flags:
        ini += ["build_flags ="] + [f"    {f}" for f in flags]
    (project / "platformio.ini").write_text("\n".join(ini) + "\n")
    return project


def stream(cmd):
    """Run it, showing its output with passwords hidden.  Returns the exit code."""
    p = subprocess.Popen(cmd, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                         text=True, errors="replace")
    try:
        for line in p.stdout:
            print(redact(line), end="", flush=True)
    except KeyboardInterrupt:
        p.terminate()
        p.wait()
        raise CannotRun("stopped")
    return p.wait()


def build(sketch, board, port=None, lora=False):
    """Compile, and flash too if there is a port."""
    project = prepare(sketch, board, lora)
    cmd = [pio(), "run", "-d", str(project), "-e", board]
    if port:
        cmd += ["-t", "upload", "--upload-port", port.device]
    say(f"{'flashing' if port else 'building'} {sketch.name}{' (LoRa)' if lora else ''} for {board} ...")
    if stream(cmd):
        raise CannotRun(f"{sketch.name} did not {'flash' if port else 'build'}")


# ── serial ────────────────────────────────────────────────────────────────────
def monitor(device, seconds=None, until=None):
    """Reset the board and show what it prints.  Returns the match of `until`, or None."""
    import serial

    def open_port():
        s = serial.Serial()
        s.port, s.baudrate, s.timeout = device, 115200, 0.3
        s.dtr, s.rts = False, False
        s.open()
        return s

    s, reset, pending = None, False, b""
    start = time.time()
    end = start + seconds if seconds else None
    try:
        while end is None or time.time() < end:
            try:
                if s is None:
                    s = open_port()
                if not reset:
                    reset = True
                    s.rts = True
                    time.sleep(0.1)
                    s.rts = False
                pending += s.read(256)
            except (serial.SerialException, OSError) as e:    # native USB drops out during a reset
                if s is None and not reset and time.time() - start > 10:
                    raise CannotRun(f"cannot open {device}: {e}")
                if s is not None:
                    try:
                        s.close()
                    except (serial.SerialException, OSError):
                        pass
                s = None
                time.sleep(0.3)
                continue
            while b"\n" in pending:
                raw, pending = pending.split(b"\n", 1)
                line = raw.decode(errors="replace").rstrip("\r")
                say(line)
                if until and (m := re.search(until, line)):
                    return m
    except KeyboardInterrupt:
        pass
    finally:
        if s:
            s.close()
    return None


# ── command line ──────────────────────────────────────────────────────────────
def show_boards():
    for name, b in BOARDS.items():
        say(f"{name:10} {b['about']}")
    try:
        ports = [p for p in usb_ports() if p.vid in BOARD_VIDS]
    except CannotRun:
        return
    say("\nplugged in:" if ports else "\nnothing plugged in")
    for p in ports:
        say(f"  {describe(p)}")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("command", choices=["boards", "build", "run"])
    ap.add_argument("name", nargs="?", help="sketch name, or part of it")
    ap.add_argument("--board")
    ap.add_argument("--port")
    ap.add_argument("--lora", action="store_true", help="GroundStation: packets from the radio, not a pretend flight")
    ap.add_argument("--seconds", type=int, help="run: stop reading Serial after this long")
    ap.add_argument("--until", help="run: stop reading Serial at a line matching this")
    args = ap.parse_args()

    # pyserial comes with PlatformIO's own Python
    try:
        import serial  # noqa: F401
    except ImportError:
        if Path(pio_python()).absolute() != Path(sys.executable).absolute() and not os.environ.get("PLANE_ESP_PY"):
            os.environ["PLANE_ESP_PY"] = "1"
            os.execv(pio_python(), [pio_python()] + sys.argv)

    if args.command == "boards":
        show_boards()
        return 0

    sketch = find_sketch(args.name) if args.name else choose_sketch()
    CACHE.mkdir(parents=True, exist_ok=True)
    CACHE.chmod(0o700)                                # sources and firmware may hold the WiFi password
    board, port = choose_board(args)
    if args.command == "build":
        build(sketch, board, lora=args.lora)
        return 0
    build(sketch, board, port, lora=args.lora)
    m = monitor(port.device, seconds=args.seconds, until=args.until)
    return 1 if args.until and not m else 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except CannotRun as e:
        say(f"error: {e}")
        sys.exit(2)
