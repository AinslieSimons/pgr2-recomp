"""Read and write the lighting export (`*.lx`). The format is described in FORMAT.md."""

import struct

import numpy as np

MAGIC = b"PGRLX001"
HEADER = struct.Struct("<8s3I3f2I7I")  # 68 bytes
FIXED = struct.Struct("<IQ9I12fI")    # what follows a record's length word, up to the positions

CITY, INPUT, ALPHATEST, BLEND, ZWRITE, COLOUR, WORLD, CAR = (1 << i for i in range(8))


class Header:
    def __init__(self, city=0, night=0, weather=0, sun_travel=(0.0, -1.0, 0.0), sun_colour=0, ambient=0):
        self.city, self.night, self.weather = city, night, weather
        self.sun_travel = tuple(float(v) for v in sun_travel)
        self.sun_colour, self.ambient = sun_colour, ambient


class Record:
    __slots__ = ("handle", "hash", "flags", "texmodes", "prim", "count", "tex", "texfmt",
                 "alpharef", "v3type", "key", "matrix", "pos", "col")

    def __init__(self, **kw):
        defaults = dict(handle=0, hash=0, flags=0, texmodes=0, prim=5, count=0, tex=0, texfmt=0,
                        alpharef=0, v3type=0, key=0,
                        matrix=np.array([1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0], np.float32),
                        pos=np.zeros((0, 3, 3), np.float32), col=None)
        defaults.update(kw)
        for name, value in defaults.items():
            setattr(self, name, value)


def read(path):
    """Returns (header, records, note). A record cut off at the end of the file is dropped."""
    with open(path, "rb") as f:
        data = f.read()
    if len(data) < HEADER.size or data[:8] != MAGIC:
        raise ValueError(f"{path}: not a PGRLX001 file")
    h = HEADER.unpack_from(data, 0)
    header = Header(h[1], h[2], h[3], h[4:7], h[7], h[8])
    records, note, at = [], "", HEADER.size
    while at < len(data):
        if at + 4 > len(data):
            note = "last record cut off"
            break
        size = struct.unpack_from("<I", data, at)[0]
        if at + 4 + size > len(data):
            note = "last record cut off"
            break
        if size < FIXED.size:
            raise ValueError(f"{path}: record at byte {at} is {size} bytes, shorter than its fixed part")
        v = FIXED.unpack_from(data, at + 4)
        tris = v[23]
        flags = v[2]
        need = FIXED.size + 36 * tris * (2 if flags & COLOUR else 1)
        if need != size:
            raise ValueError(f"{path}: record at byte {at}: size {size}, but {tris} triangles need {need}")
        start = at + 4 + FIXED.size
        pos = np.frombuffer(data, "<f4", 9 * tris, start).reshape(tris, 3, 3)
        col = np.frombuffer(data, "<f4", 9 * tris, start + 36 * tris).reshape(tris, 3, 3) \
            if flags & COLOUR else None
        records.append(Record(handle=v[0], hash=v[1], flags=flags, texmodes=v[3], prim=v[4], count=v[5],
                              tex=v[6], texfmt=v[7], alpharef=v[8], v3type=v[9], key=v[10],
                              matrix=np.array(v[11:23], np.float32),
                              pos=pos, col=col))
        at += 4 + size
    return header, records, note


def write(path, header, records):
    with open(path, "wb") as f:
        f.write(HEADER.pack(MAGIC, header.city, header.night, header.weather, *header.sun_travel,
                            header.sun_colour, header.ambient, *([0] * 7)))
        for r in records:
            tris = len(r.pos)
            flags = (r.flags | COLOUR) if r.col is not None else (r.flags & ~COLOUR)
            body = FIXED.pack(r.handle, r.hash, flags, r.texmodes, r.prim, r.count, r.tex, r.texfmt,
                              r.alpharef, r.v3type, r.key, *[float(x) for x in r.matrix], tris)
            body += np.asarray(r.pos, "<f4").tobytes()
            if r.col is not None:
                body += np.asarray(r.col, "<f4").tobytes()
            f.write(struct.pack("<I", len(body)))
            f.write(body)
