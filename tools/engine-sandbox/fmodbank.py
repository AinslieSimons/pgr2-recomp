"""Reads the engine mix from an Assetto Corsa style FMOD bank, in memory.

Only banks whose audio is stored as plain 16-bit PCM (FSB5 codec 2) are read. Nothing is decrypted
or unpacked to disk. The layout here was worked out from one bank (FMOD Studio's file format is
not published), so another bank may not read. What is taken from the event data:

  PMLB  a parameter's layout in an event: which instruments play over which parameter range
  WAIB  an instrument's audio (-> WAV -> the sound's number in the audio block)
  INST  an instrument's track, and its autopitch: the parameter and the revs it was recorded at
  CTRL / CURV  automation: an instrument's fades, and each track's volume (dB) by parameter
"""
import collections
import pathlib
import re
import struct
import uuid

RATES = {1: 8000, 2: 11000, 3: 11025, 4: 16000, 5: 22050, 6: 24000, 7: 32000, 8: 44100, 9: 48000, 10: 96000}


def u16(b, at):
    return struct.unpack_from("<H", b, at)[0]


def u32(b, at):
    return struct.unpack_from("<I", b, at)[0]


def f32(b, at):
    return struct.unpack_from("<f", b, at)[0]


class Bank:
    def __init__(self, path):
        self.path = pathlib.Path(path)
        d = self.data = self.path.read_bytes()
        if d[:4] != b"RIFF" or d[8:12] != b"FEV ":
            raise ValueError("not an FMOD Studio bank")
        self.chunks = collections.defaultdict(list)
        self.walk(12, len(d), None)
        self.read_sounds()
        self.read_events()

    def walk(self, at, end, parent):
        d = self.data
        while at + 8 <= end:
            tag, size = d[at : at + 4], u32(d, at + 4)
            if not all(32 <= c < 127 for c in tag) or at + 8 + size > end + 1:
                return
            is_list = tag == b"LIST"
            node = {"tag": (d[at + 8 : at + 12] if is_list else tag).decode("latin1"),
                    "at": at + (12 if is_list else 8), "size": size - (4 if is_list else 0), "kids": [], "parent": parent}
            if parent:
                parent["kids"].append(node)
            self.chunks[node["tag"]].append(node)
            if is_list:
                self.walk(at + 12, at + 8 + size, node)
            at += 8 + size + (size & 1)

    def body(self, node):
        return self.data[node["at"] : node["at"] + node["size"]]

    def bodies(self, tag):
        return [self.body(n) for n in self.chunks[tag]]

    def read_sounds(self):
        d = self.data
        start = d.find(b"FSB5")
        if start < 0:
            raise ValueError("no readable audio block: the bank may be protected, which this does not undo")
        version, count, headers, names, size, codec = struct.unpack_from("<6I", d, start + 4)
        if codec != 2:
            raise ValueError(f"the audio is not plain 16-bit PCM (codec {codec}); only that is read")
        first = start + (0x3C if version == 1 else 0x40)
        at, sounds = first, []
        for _ in range(count):
            value = struct.unpack_from("<Q", d, at)[0]
            at += 8
            more = value & 1
            sound = {"rate": RATES.get((value >> 1) & 15), "channels": (1, 2, 6, 8)[(value >> 5) & 3],
                     "offset": ((value >> 7) & 0x7FFFFFF) * 32, "frames": value >> 34}
            while more:
                chunk = u32(d, at)
                at += 4
                more, length, kind = chunk & 1, (chunk >> 1) & 0xFFFFFF, chunk >> 25
                if kind == 1:
                    sound["channels"] = d[at]
                elif kind == 2:
                    sound["rate"] = u32(d, at)
                at += length
            sounds.append(sound)
        table, audio = first + headers, first + headers + names
        for i, sound in enumerate(sounds):
            name_at = table + u32(d, table + 4 * i)
            sound["name"] = d[name_at : d.index(b"\0", name_at)].decode("latin1")
            sound["at"] = audio + sound.pop("offset")
            if not sound["rate"] or sound["at"] + sound["frames"] * sound["channels"] * 2 > len(d):
                raise ValueError("the audio block does not add up")
        self.sounds = sounds

    def wav(self, index):
        s = self.sounds[index]
        pcm = self.data[s["at"] : s["at"] + s["frames"] * s["channels"] * 2]
        return (b"RIFF" + struct.pack("<I", 36 + len(pcm)) + b"WAVEfmt "
                + struct.pack("<IHHIIHH", 16, 1, s["channels"], s["rate"], s["rate"] * s["channels"] * 2, s["channels"] * 2, 16)
                + b"data" + struct.pack("<I", len(pcm)) + pcm)

    def read_events(self):
        self.parameters = {b[:16]: b[23:].split(b"\0")[0].decode("latin1") for b in self.bodies("PRMB")}
        self.waves = {b[:16]: u32(b, 22) for b in self.bodies("WAV ")}
        self.instruments = {self.body(n)[:16]: n for n in self.chunks["WAIB"]}
        self.tracks = {b[:16] for b in self.bodies("GBSB")}
        self.curves = {}
        for b in self.bodies("CURV"):
            count, stride = u16(b, 32) >> 1, u16(b, 34)
            self.curves[b[:16]] = [[round(f32(b, 36 + i * stride), 3), round(f32(b, 40 + i * stride), 3)] for i in range(count)]
        self.layouts = []  # (layout id, parameter name, event id, [(instrument, start, length)])
        self.layout_names = {}
        for b in self.bodies("PMLB"):
            name = self.parameters.get(b[16:32]) or self.parameters.get(b[:16])
            self.layout_names[b[:16]] = name
            rows = []
            if len(b) >= 52:
                count, stride = u16(b, 48) >> 1, u16(b, 50)
                rows = [(b[52 + i * stride : 68 + i * stride], f32(b, 68 + i * stride), f32(b, 72 + i * stride))
                        for i in range(count) if 76 + i * stride <= len(b)]
            self.layouts.append((b[:16], name, b[32:48], rows))
        self.automation = collections.defaultdict(list)  # target -> [(property, parameter, curve)]
        for b in self.bodies("CTRL"):
            if b[:16] in self.curves:
                driver = self.layout_names.get(b[32:48]) or self.parameters.get(b[32:48])
                self.automation[b[16:32]].append((u32(b, len(b) - 4), driver, self.curves[b[:16]]))

    def engine_event(self, event):
        """The looping instruments an event places on its 'rpms' parameter, grouped by track."""
        tracks = collections.OrderedDict()
        for _, name, owner, rows in self.layouts:
            if owner != event or name != "rpms":
                continue
            for key, start, length in rows:
                node = self.instruments.get(key)
                if node is None:
                    continue  # a random group of sounds: not read
                wave = self.waves.get(self.body(node)[16:32])
                if wave is None or wave >= len(self.sounds):
                    continue
                track, recorded = None, None
                for sibling in node["parent"]["kids"]:
                    if sibling["tag"] != "INST":
                        continue
                    props = self.body(sibling)
                    track = next((t for t in self.tracks if t in props), track)
                    for parameter, pname in self.parameters.items():
                        k = props.find(parameter)
                        if pname == "rpms" and k >= 0:
                            recorded = round(f32(props, k + 16), 1)
                fades = [curve for prop, driver, curve in self.automation[key] if driver == "rpms" and prop == 4]
                tracks.setdefault(track, []).append({
                    "wave": wave, "start": round(start, 1), "end": round(start + length, 1),
                    "recorded": recorded if recorded and recorded > 100 else None, "fades": fades})
        result, used = [], collections.Counter()
        for track, loops in tracks.items():
            prefixes = collections.Counter(
                re.sub(r"(_Insert \d+|_\d+[a-z]?)$", "", self.sounds[x["wave"]]["name"]) for x in loops)
            label = prefixes.most_common(1)[0][0]
            used[label] += 1
            # a track's volume automation, in dB, one curve per parameter (property 0)
            volume = {driver: curve for prop, driver, curve in self.automation.get(track, []) if prop == 0 and driver}
            result.append({"label": label if used[label] == 1 else f"{label} ({used[label]})",
                           "volume": volume, "loops": loops})
        return result

    def engine(self):
        """{"ext": tracks, "int": tracks} for engine_ext / engine_int, named by the bank's GUIDs.txt."""
        guids = self.path.parent / "GUIDs.txt"
        if not guids.exists():
            raise ValueError("GUIDs.txt is not next to the bank, so its engine events cannot be found")
        views = {}
        for line in guids.read_text(errors="replace").splitlines():
            found = re.match(r"\{([0-9a-fA-F-]{36})\}\s+event:/cars/.*/engine_(ext|int)\s*$", line)
            if found:
                tracks = self.engine_event(uuid.UUID(found[1]).bytes_le)
                if tracks:
                    views[found[2]] = tracks
        if not views:
            raise ValueError("no engine_ext or engine_int event with sounds on 'rpms' was found")
        return views
