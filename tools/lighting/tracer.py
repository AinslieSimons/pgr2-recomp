"""Any-hit ray casting against up to 32 classes of triangles, through raytrace.swift (Metal).

The Swift program is compiled once into the temporary folder and fed through pipes, so no geometry
reaches the disk.
"""

import hashlib
import os
import struct
import subprocess
import tempfile

import numpy as np

SOURCE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "raytrace.swift")


def binary():
    with open(SOURCE, "rb") as f:
        digest = hashlib.sha256(f.read()).hexdigest()[:16]
    folder = os.path.join(tempfile.gettempdir(), "pgr2-lighting")
    path = os.path.join(folder, "raytrace-" + digest)
    if not os.path.exists(path):
        os.makedirs(folder, exist_ok=True)
        partial = path + f".{os.getpid()}"
        subprocess.run(["swiftc", "-O", SOURCE, "-o", partial], check=True)
        os.replace(partial, path)
    return path


class Tracer:
    def __init__(self):
        self.process = subprocess.Popen([binary()], stdin=subprocess.PIPE, stdout=subprocess.PIPE)
        self.rays = 0
        self.classes = 0

    def close(self):
        if self.process:
            self.process.stdin.close()
            self.process.wait()
            self.process = None

    def __enter__(self):
        return self

    def __exit__(self, *exc):
        self.close()

    def _reply(self, count):
        data = self.process.stdout.read(count)
        if len(data) != count:
            raise RuntimeError("the ray caster stopped (see its message above)")
        return data

    def geometry(self, class_triangles):
        """class_triangles: a list (<= 32) of float32 arrays of shape (T, 3, 3)."""
        assert len(class_triangles) <= 32
        w = self.process.stdin
        w.write(struct.pack("<II", 1, len(class_triangles)))
        for tris in class_triangles:
            w.write(struct.pack("<I", len(tris)))
            w.write(np.ascontiguousarray(tris, "<f4").tobytes())
        w.flush()
        self._reply(4)
        self.classes = len(class_triangles)

    def trace(self, origins, dirs, tmin=0.01, tmax=3000.0, mask=0xFFFFFFFF):
        """Returns uint32 (len(dirs), len(origins)): bit c set where class c blocks the ray."""
        origins = np.ascontiguousarray(origins, "<f4").reshape(-1, 3)
        dirs = np.ascontiguousarray(dirs, "<f4").reshape(-1, 3)
        n, d = len(origins), len(dirs)
        if n == 0 or d == 0:
            return np.zeros((d, n), np.uint32)
        w = self.process.stdin
        w.write(struct.pack("<IIIffI", 2, n, d, tmin, tmax, mask & 0xFFFFFFFF))
        w.write(origins.tobytes())
        w.write(dirs.tobytes())
        w.flush()
        data = self._reply(n * d * 4)
        self.rays += n * d * bin(mask & ((1 << self.classes) - 1)).count("1")
        return np.frombuffer(data, "<u4").reshape(d, n)
