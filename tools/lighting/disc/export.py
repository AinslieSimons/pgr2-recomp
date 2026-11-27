#!/usr/bin/env python3
"""A city's solid meshes from your own disc image, as a collected cache that aobake reads.

  tools/lighting/disc/export.py ISO CITY OUT.bin [day|overcast|night]
  tools/lighting/disc/export.py --merge OUT.pre IN.pre ..

CITY as the disc names it ("Chicago", "Hong Kong"). Each draw of the pak's WMSH chunk whose material kind the game's
city programs draw becomes one mesh, keyed by the same hash of the same triangles as the game's own draw, so a bake of
it is found by the game. Placed objects (props) and the few meshes the game makes as it runs are not here: they come
from what drives collect. Beside OUT.bin, OUT.lamps lists the city's lamps for aobake --lamps. OUT.bin holds the game's geometry: keep it under .local.
"""
import collections
import os
import struct
import sys
import zlib

import numpy as np

SECTOR = 2048
# material kinds (a MAT entry's byte 4) that Chicago's drives showed the city programs drawing, all one sided; the others
# (3, 6, 9, 16, 18) never were: cutouts and see-through surfaces, which must not become solid occluders
KINDS = {0, 1, 5, 7, 8}


def disc_file(iso, want):
    """the bytes of one file of an Xbox disc image (XDVDFS), a whole dump or its game partition alone"""
    def read(at, n):
        iso.seek(at)
        return iso.read(n)

    for base in (0, 0x18300000, 0x2080000, 0xFD90000):
        head = read(base + 32 * SECTOR, SECTOR)
        if head[:20] == b"MICROSOFT*XBOX*MEDIA":
            break
    else:
        sys.exit("export: not an Xbox disc image")
    sector, size = struct.unpack_from("<II", head, 20)
    parts = want.lower().split("/")
    for depth, part in enumerate(parts):
        table, todo, seen = read(base + sector * SECTOR, size), [0], set()
        while todo:
            at = todo.pop()
            if at in seen or at + 14 > len(table):
                continue
            seen.add(at)
            left, right, first, length, _, n = struct.unpack_from("<HHIIBB", table, at)
            if left == 0xFFFF:
                continue
            if table[at + 14:at + 14 + n].decode("latin1").lower() == part:
                sector, size = first, length
                break
            todo += [c * 4 for c in (left, right) if c]
        else:
            sys.exit(f"export: no {want} on the disc")
    return read(base + sector * SECTOR, size)


def chunks(pak):
    """a pak's chunks by tag (the disc's INDX layout), the compressed ones inflated"""
    out = {}
    for i in range(struct.unpack_from("<I", pak, 12)[0]):
        tag, _, size, at = struct.unpack_from("<4sIII", pak, 16 + 16 * i)
        data = pak[at + 12:at + 12 + (size & 0x3FFFFFFF)]
        if size & 0x80000000:  # the size inflated, then the stream, which lacks its last few bytes
            data = zlib.decompressobj().decompress(data[4:])
        out[tag.decode("latin1").strip("\0")] = data
    return out


def records(mesh, buffers):
    """the WMSH chunk's mesh records: (indices, draw entries, vertex buffer)"""
    for at in range(0, len(mesh) - 12, 4):
        magic, draws, _, indices, boards, lods, buffer = struct.unpack_from("<HBBHBBI", mesh, at)
        if magic != 0x083D or not (draws and indices and lods) or buffer >= buffers:
            continue
        table = at + 12 + ((indices + 1) & ~1) * 2
        count = lods * draws + 3 * boards
        if table + count * 8 + 4 * draws > len(mesh):
            continue
        entries = [struct.unpack_from("<HHHH", mesh, table + 8 * i) for i in range(count)]
        if all(first + n <= indices for _, _, first, n in entries[:lods * draws]):
            yield np.frombuffer(mesh, np.uint16, indices, at + 12), entries[:lods * draws], buffer


def game_hash(data):
    """gpu::Hash (sdk shaders.cpp)"""
    k0, k1, all_bits = 0x9E3779B97F4A7C15, 0xE7037ED1A0B428DB, (1 << 64) - 1

    def mix(a, b):
        r = a * b
        return (r & all_bits) ^ (r >> 64)

    n = len(data)
    seed = 1469598103934665603 ^ k0
    whole = n // 16
    words = struct.unpack_from(f"<{2 * whole}Q", data)
    for i in range(whole):
        seed = mix(words[2 * i] ^ k1, words[2 * i + 1] ^ seed)
    rest = n - 16 * whole
    if rest:
        tail = data[16 * whole:]
        if rest >= 8:
            x, y = struct.unpack_from("<Q", tail)[0], struct.unpack_from("<Q", data, n - 8)[0]
        else:
            x, y = int.from_bytes(tail, "little"), 0
        seed = mix(x ^ k1, y ^ seed ^ rest)
    return mix(seed ^ k0, n ^ k1)


def city_meshes(pak):
    """content hash -> the triangles' bytes (9 floats each, as the draw lists them), and counts"""
    c = chunks(pak)
    vertices, materials = c["GPUD"], c["MAT"]
    buffers = struct.unpack(f"<{len(c['VB']) // 4}I", c["VB"])
    words = np.frombuffer(vertices, np.uint32, len(vertices) // 4)
    out, count = {}, collections.Counter()
    for indices, entries, buffer in records(c["WMSH"], len(buffers)):
        for material, _, first, n in entries:
            entry = materials[4 + 8 * material:12 + 8 * material]
            if n < 3:
                continue
            if entry[4] not in KINDS:
                count["left out by kind"] += 1
                continue
            # the vertex's size less the baked colour's four bytes, and four more where there is a second texture
            stride = (entry[7] & 0x3F) - (4 if entry[2:4] == b"\xff\xff" else 8)
            at = buffers[buffer] + indices[first:first + n].astype(np.int64) * stride
            if stride % 4 or at.max() + 12 > len(words) * 4:
                count["unreadable"] += 1
                continue
            v = words[at[:, None] // 4 + np.arange(3)]
            tri = np.stack([v[:-2], v[1:-1], v[2:]], 1)  # a strip, every second triangle turned back
            tri[1::2] = tri[1::2][:, [1, 0, 2]]
            data = tri.tobytes()
            out[game_hash(data)] = data
            count["draws"] += 1
    return out, count


def covered(places, meshes):
    """which places have a surface of the city within 8 m above them"""
    t = np.frombuffer(b"".join(meshes.values()), np.float32).reshape(-1, 3, 3).astype(np.float64)
    a, b, c = t[:, 0], t[:, 1], t[:, 2]
    lo, hi = t.min(1), t.max(1)
    out = []
    for p in places:
        i = np.nonzero((lo[:, 0] <= p[0]) & (hi[:, 0] >= p[0]) & (lo[:, 2] <= p[2]) & (hi[:, 2] >= p[2]) & (hi[:, 1] > p[1]) & (lo[:, 1] < p[1] + 8))[0]

        def edge(u, v):
            return (v[i, 0] - u[i, 0]) * (p[2] - u[i, 2]) - (v[i, 2] - u[i, 2]) * (p[0] - u[i, 0])

        s1, s2, s3 = edge(a, b), edge(b, c), edge(c, a)
        total = s1 + s2 + s3
        inside = (((s1 >= 0) & (s2 >= 0) & (s3 >= 0)) | ((s1 <= 0) & (s2 <= 0) & (s3 <= 0))) & (np.abs(total) > 1e-6)
        y = (s2 * a[i, 1] + s3 * b[i, 1] + s1 * c[i, 1])[inside] / total[inside]
        out.append(bool(((y > p[1] + 0.02) & (y < p[1] + 8)).any()))
    return out


def lamps(pak, meshes, time):
    """the city's point lamps (the LGHT chunk: 56 bytes a light, as 0x40490 reads them): place, reach, fade. By day only
    those under a surface, the tunnels' and underpasses': in the open their light is nothing beside the sky's"""
    d = chunks(pak)["LGHT"]
    out = []
    for i in range(struct.unpack_from("<I", d)[0]):
        x, y, z, _, reach, fade = struct.unpack_from("<3fI2f", d, 4 + 56 * i)
        kind = struct.unpack_from("<I", d, 4 + 56 * i + 32)[0] & 0x1F
        if kind == 2 and 0 < reach <= 40:  # the others: a few of other kinds, one of them city wide
            out.append((x, y, z, reach, fade))
    if time != "night" and out:
        out = [lamp for lamp, under in zip(out, covered([lamp[:3] for lamp in out], meshes)) if under]
    return out


def merge(path, inputs):
    """bakes of one city's sets as one: every record of each, the first of a content kept"""
    seen, out = set(), []
    for name in inputs:
        with open(name, "rb") as f:
            d = f.read()
        at = 16
        while at + 20 <= len(d):
            content, head, _, values = struct.unpack_from("<QIII", d, at)
            # the top bit: two grids a triangle, one for each side
            n = head & 0x3FFFFFFF  # the next bit: a byte a grid after them, the grids with lamp light
            grids = 2 * n if head >> 31 else n
            end = at + 20 + 36 * n + grids * (2 if head & 0x40000000 else 1) + values + 24
            if end > len(d):
                sys.exit(f"export: {name} is cut off")
            if content not in seen:
                seen.add(content)
                out.append(d[at:end])
            at = end
        if not out:
            sys.exit(f"export: nothing in {name}")
        magic = d[:16]
    with open(path + ".new", "wb") as f:
        f.write(magic + b"".join(out))
    os.replace(path + ".new", path)
    print(f"export: {len(out)} meshes from {len(inputs)} bakes in {path}")


def main():
    if len(sys.argv) > 3 and sys.argv[1] == "--merge":
        return merge(sys.argv[2], sys.argv[3:])
    if len(sys.argv) not in (4, 5):
        sys.exit(__doc__)
    iso, city, path = sys.argv[1:4]
    time = sys.argv[4] if len(sys.argv) == 5 else "day"
    with open(iso, "rb") as f:
        pak = disc_file(f, f"Game/Areas/{city}.pak_{time}")
    meshes, count = city_meshes(pak)
    with open(path, "wb") as f:
        f.write(b"XBEAOBK1" + struct.pack("<Q", 0))
        for content, data in meshes.items():
            n = len(data) // 36
            # not baked: no values, an empty grid; seen from no place in particular; one sided, turned against the winding
            f.write(struct.pack("<QIII", content, n, 0, 0) + data + bytes(n) + struct.pack("<3fiQ", 0, 0, 0, -1, 0))
    found = lamps(pak, meshes, time)
    with open(os.path.splitext(path)[0] + ".lamps", "w") as f:
        f.write("".join("%.4f %.4f %.4f %.3f %.3f\n" % lamp for lamp in found))
    print(f"export: {len(found)} lamps")
    total = sum(len(d) // 36 for d in meshes.values())
    print(f"export: {city} ({time}): {len(meshes)} meshes, {total} triangles; {dict(count)}")


if __name__ == "__main__":
    main()
