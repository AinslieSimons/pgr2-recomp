#!/usr/bin/env python3
"""Engine sound sandbox: a local web page, separate from the game and its build.

Reads each car's engine loops and curves from your own disc image into memory and serves them
to this machine only (127.0.0.1). Nothing taken from the disc is written to a file.

    python3 tools/engine-sandbox/server.py [--iso assets/pgr2.iso] [--port 8765]
"""
import argparse
import http.server
import json
import pathlib
import struct
import sys
import urllib.parse

from fmodbank import Bank

HERE = pathlib.Path(__file__).resolve().parent
# car-mod banks to offer, one path per line (a git-ignored file); --mod adds more
MOD_LIST = HERE.parent.parent / ".local" / "engine-sandbox" / "mods.txt"
STATIC = {
    "/": ("index.html", "text/html; charset=utf-8"),
    "/app.js": ("app.js", "text/javascript"),
    "/synth.js": ("synth.js", "text/javascript"),
    "/worklet.js": ("worklet.js", "text/javascript"),
    "/engines.js": ("engines.js", "text/javascript"),
    "/synth2.js": ("synth2.js", "text/javascript"),
    "/engine-sim-audio.js": ("engine-sim-audio.js", "text/javascript"),
    "/ir.js": ("ir.js", "text/javascript"),
    "/tune.js": ("tune.js", "text/javascript"),
    "/modbank.js": ("modbank.js", "text/javascript"),
}


class Disc:
    """The files in data/audio on an Xbox disc image (XDVDFS)."""

    def __init__(self, path):
        self.f = open(path, "rb")
        self.base = None
        for base in (0, 0xFD90000, 0x18300000, 0x2080000):
            if self.read(base + 32 * 2048, 20) == b"MICROSOFT*XBOX*MEDIA":
                self.base = base
                break
        if self.base is None:
            sys.exit(f"{path}: no Xbox file system found")
        self.files = {}  # lower-case path -> (offset, size, path as on the disc)
        sector, size = struct.unpack("<II", self.read(self.base + 32 * 2048 + 20, 8))
        self.walk(sector, size, "")

    def read(self, offset, size):
        self.f.seek(offset)
        return self.f.read(size)

    def walk(self, sector, size, path):
        table = self.read(self.base + sector * 2048, size)
        todo, seen = [0], set()
        while todo:
            node = todo.pop()
            if node in seen or node * 4 + 14 > len(table):
                continue
            seen.add(node)
            left, right, child, length, attr, n = struct.unpack_from("<HHIIBB", table, node * 4)
            if left == 0xFFFF:
                continue
            name = table[node * 4 + 14 : node * 4 + 14 + n].decode("latin1")
            todo += [x for x in (left, right) if x]
            full = path + name
            if attr & 0x10:
                if length and full.lower() in ("data", "data/audio"):
                    self.walk(child, length, full + "/")
            else:
                self.files[full.lower()] = (self.base + child * 2048, length, full)

    def audio(self, name):
        offset, size, _ = self.files["data/audio/" + name.lower()]
        return self.read(offset, size)

    def has(self, name):
        return "data/audio/" + name.lower() in self.files


def engine_records(data):
    """The engine loop records of a <Car>_PCM.dat.

    A record is: a 32-byte bank name, a wave id, other fields, then at +0x50 a 2-point pitch
    curve and at +0x6C an 8-point volume curve. Each curve is {u32 192 or 193, u32 count,
    u32 0, count x (rpm 0..1, value)}. The wave's slot is its id minus the bank's lowest id
    (checked against the loops' measured pitch: far better than a shuffled mapping).
    """
    records = []
    for at in range(0x4000, len(data) - 0x1C - 12 - 64, 4):
        kind, count, zero = struct.unpack_from("<III", data, at)
        if kind not in (192, 193) or count != 2 or zero:
            continue
        if struct.unpack_from("<III", data, at + 0x1C) != (kind, 8, 0):
            continue
        start = at - 0x50
        bank = data[start : start + 32].split(b"\0")[0].decode("latin1")
        pitch = struct.unpack_from("<4f", data, at + 12)
        volume = struct.unpack_from("<16f", data, at + 0x1C + 12)
        records.append({
            "bank": bank,
            "id": struct.unpack_from("<I", data, start + 32)[0],
            "set": "A" if kind == 192 else "B",
            "pitch": [[round(pitch[i], 4), round(pitch[i + 1], 4)] for i in range(0, 4, 2)],
            "volume": [[round(volume[i], 4), round(volume[i + 1], 4)] for i in range(0, 16, 2)],
        })
    lowest = {}
    for r in records:
        lowest[r["bank"]] = min(r["id"], lowest.get(r["bank"], r["id"]))
    for r in records:
        r["wave"] = r.pop("id") - lowest[r["bank"]]
    return records


def bank_entries(data):
    if data[:4] != b"WBND" or struct.unpack_from("<I", data, 4)[0] != 1:
        raise ValueError("not a version 1 wave bank")
    count = struct.unpack_from("<I", data, 12)[0]
    base = 0x50 + 20 * count
    entries = []
    for i in range(count):
        fmt, offset, length = struct.unpack_from("<III", data, 0x50 + 20 * i)
        entries.append({
            "adpcm": bool(fmt & 1),
            "channels": (fmt >> 1) & 7,
            "rate": (fmt >> 4) & 0x3FFFFFF,
            "data": data[base + offset : base + offset + length],
        })
    return entries


INDEX_STEP = [-1, -1, -1, -1, 2, 4, 6, 8] * 2
STEP = [
    7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97,
    107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796,
    876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428,
    4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350,
    22385, 24623, 27086, 29794, 32767,
]


def decode_adpcm(data):
    """Mono Xbox ADPCM (36-byte blocks of 64 samples) to 16-bit PCM."""
    out = []
    for block in range(0, len(data) // 36 * 36, 36):
        value, index = struct.unpack_from("<hB", data, block)
        index = min(index, 88)
        for byte in data[block + 4 : block + 36]:
            for nibble in (byte & 15, byte >> 4):
                step = STEP[index]
                delta = step >> 3
                if nibble & 4:
                    delta += step
                if nibble & 2:
                    delta += step >> 1
                if nibble & 1:
                    delta += step >> 2
                value = max(-32768, min(32767, value - delta if nibble & 8 else value + delta))
                index = max(0, min(88, index + INDEX_STEP[nibble]))
                out.append(value)
    return struct.pack("<%dh" % len(out), *out)


def wav(entry):
    if entry["channels"] != 1:
        raise ValueError("only mono loops are handled")
    pcm = decode_adpcm(entry["data"]) if entry["adpcm"] else entry["data"]
    rate = entry["rate"]
    return (b"RIFF" + struct.pack("<I", 36 + len(pcm)) + b"WAVEfmt "
            + struct.pack("<IHHIIHH", 16, 1, 1, rate, rate * 2, 2, 16)
            + b"data" + struct.pack("<I", len(pcm)) + pcm)


class Cars:
    def __init__(self, disc):
        self.disc = disc
        self.names = sorted(
            (full[len("data/audio/") : -len("_PCM.dat")] for key, (_, _, full) in disc.files.items()
             if key.startswith("data/audio/") and key.endswith("_pcm.dat")),
            key=str.lower)
        self.banks = {}

    def bank(self, name):
        if name not in self.banks:
            self.banks[name] = bank_entries(self.disc.audio(name + ".xwb"))
        return self.banks[name]

    def car(self, name):
        if name not in self.names:
            raise KeyError(name)
        slots = []
        records = engine_records(self.disc.audio(name + "_PCM.dat"))
        if records and self.disc.has(records[0]["bank"] + ".xwb"):
            # A few banks hold one extra ADPCM wave that no engine record uses. When it comes first
            # (GT40_2002, Mustang), the records' lowest id is wave 1, not wave 0.
            bank = self.bank(records[0]["bank"])
            if (len(bank) == len(records) + 1 and bank[0]["adpcm"] and not bank[-1]["adpcm"]
                    and sorted(r["wave"] for r in records) == list(range(len(records)))):
                for r in records:
                    r["wave"] += 1
        for r in records:
            if not self.disc.has(r["bank"] + ".xwb") or r["wave"] >= len(self.bank(r["bank"])):
                continue
            r["adpcm"] = self.bank(r["bank"])[r["wave"]]["adpcm"]
            slots.append(r)
        return {"name": name, "slots": slots}


class Mods:
    """The mod banks named on the command line or in MOD_LIST; the page can only pick from these."""

    def __init__(self, paths):
        self.paths = []
        for path in paths:
            path = pathlib.Path(path).expanduser().resolve()
            if path.is_file() and path.suffix.lower() == ".bank" and path not in self.paths:
                self.paths.append(path)
            else:
                print(f"mod bank skipped (not a .bank file, or listed twice): {path}", file=sys.stderr)
        self.open = {}

    def bank(self, number):
        if not 0 <= number < len(self.paths):
            raise KeyError(number)
        if number not in self.open:
            self.open[number] = Bank(self.paths[number])
        return self.open[number]

    def mix(self, number):
        bank = self.bank(number)
        views = bank.engine()
        waves = sorted({x["wave"] for tracks in views.values() for t in tracks for x in t["loops"]})
        return {"name": bank.path.stem, "views": views,
                "sounds": {w: bank.sounds[w]["name"] for w in waves}}


def handler(cars, mods):
    class Handler(http.server.BaseHTTPRequestHandler):
        def send(self, body, kind, status=200):
            self.send_response(status)
            self.send_header("Content-Type", kind)
            self.send_header("Content-Length", str(len(body)))
            self.send_header("Cache-Control", "no-store")
            self.end_headers()
            self.wfile.write(body)

        def do_GET(self):
            # Only answer pages that were opened by a local address.
            if self.headers.get("Host", "").rsplit(":", 1)[0] not in ("127.0.0.1", "localhost"):
                return self.send(b"local use only", "text/plain", 403)
            url = urllib.parse.urlparse(self.path)
            query = dict(urllib.parse.parse_qsl(url.query))
            try:
                if url.path in STATIC:
                    file, kind = STATIC[url.path]
                    return self.send((HERE / file).read_bytes(), kind)
                if url.path == "/api/cars":
                    return self.send(json.dumps(cars.names).encode(), "application/json")
                if url.path == "/api/car":
                    return self.send(json.dumps(cars.car(query["name"])).encode(), "application/json")
                if url.path == "/api/mods":
                    return self.send(json.dumps([p.stem for p in mods.paths]).encode(), "application/json")
                if url.path == "/api/mod":
                    return self.send(json.dumps(mods.mix(int(query["bank"]))).encode(), "application/json")
                if url.path == "/api/modwave":
                    sound = int(query["wave"])
                    if sound < 0:
                        raise IndexError(sound)
                    return self.send(mods.bank(int(query["bank"])).wav(sound), "audio/wav")
                if url.path == "/api/wave":
                    entry = cars.bank(query["bank"])[int(query["wave"])]
                    return self.send(wav(entry), "audio/wav")
            except (KeyError, IndexError, ValueError, OSError, struct.error) as error:
                return self.send(f"not found: {error}".encode(), "text/plain", 404)
            self.send(b"not found", "text/plain", 404)

        def log_message(self, *args):
            pass

    return Handler


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--iso", default=str(HERE.parent.parent / "assets" / "pgr2.iso"))
    ap.add_argument("--port", type=int, default=8765)
    ap.add_argument("--mod", action="append", default=[], help="a car mod's .bank (GUIDs.txt beside it)")
    args = ap.parse_args()
    listed = [x.strip() for x in MOD_LIST.read_text().splitlines()] if MOD_LIST.exists() else []
    mods = Mods([x for x in listed if x and not x.startswith("#")] + args.mod)
    cars = Cars(Disc(args.iso))
    server = http.server.ThreadingHTTPServer(("127.0.0.1", args.port), handler(cars, mods))
    print(f"{len(cars.names)} cars. Open http://127.0.0.1:{args.port}/  (Ctrl+C stops)", flush=True)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass


if __name__ == "__main__":
    main()
