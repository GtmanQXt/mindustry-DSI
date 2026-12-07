"""Reads the parts of a Mindustry map (.msav, versions 11 to 13) that the
DSi port uses: meta (rules), content names, floors, ores and blocks.
Mirrors SaveVersion.read() / readMap() of the original."""
import struct
import zlib


class Reader:
    def __init__(self, data):
        self.d, self.p = data, 0

    def take(self, n):
        b = self.d[self.p:self.p + n]
        self.p += n
        return b

    def i32(self): return struct.unpack(">i", self.take(4))[0]
    def i16(self): return struct.unpack(">h", self.take(2))[0]
    def u16(self): return struct.unpack(">H", self.take(2))[0]
    def u8(self): return self.take(1)[0]
    def i8(self): return struct.unpack(">b", self.take(1))[0]
    def utf(self): return self.take(self.u16()).decode("utf-8")

    def skip_chunk(self):
        n = self.i32()
        self.p += n


def read(path):
    r = Reader(zlib.decompress(open(path, "rb").read()))
    assert r.take(4) == b"MSAV"
    version = r.i32()
    assert 11 <= version <= 13, version
    # meta: a string map
    end = r.i32() + r.p
    meta = {}
    for _ in range(r.i16()):
        k = r.utf()
        meta[k] = r.utf()
    r.p = end
    if version >= 12:   # patches (Save11: after the content header)
        r.skip_chunk()
    # content header: names of the blocks by id
    end = r.i32() + r.p
    names = {}
    for _ in range(r.u8()):
        ctype = r.i8()
        names[ctype] = [r.utf() for _ in range(r.i16())]
    r.p = end
    blocks = names[1]   # ContentType.block
    if version == 11:
        r.skip_chunk()
    # map
    end = r.i32() + r.p
    w, h = r.u16(), r.u16()
    floor, ore, block = [None] * (w * h), [None] * (w * h), [None] * (w * h)
    i = 0
    while i < w * h:
        f, o, n = r.i16(), r.i16(), r.u8()
        for j in range(i, i + n + 1):
            floor[j], ore[j] = blocks[f], blocks[o] if o > 0 else None
        i += n + 1
    i = 0
    centers, healths = [], []
    while i < w * h:
        b = blocks[r.i16()]
        packed = r.u8()
        had_entity, had_data = packed & 1, packed & 4
        if had_data:
            r.take(7)
        center = True
        if had_entity:
            center = r.u8() != 0
        block[i] = b
        if had_entity:
            if center:
                # the chunk: revision, then Building.readBase(): health
                # (float), rotation, team (0 derelict, 1 sharded, 2 crux)
                n = r.i32()
                rot, team = r.d[r.p + 5] & 0x7f, r.d[r.p + 6]
                health = struct.unpack(">f", bytes(r.d[r.p + 1:r.p + 5]))[0]
                centers.append((i % w, i // w, b, team, rot))
                healths.append(health)
                r.p += n
            i += 1
        elif not had_data:
            n = r.u8()
            for j in range(i + 1, i + n + 1):
                block[j] = b
            i += n + 1
        else:
            i += 1
    r.p = end
    return dict(version=version, meta=meta, w=w, h=h, floor=floor, ore=ore, block=block, buildings=centers, healths=healths)
