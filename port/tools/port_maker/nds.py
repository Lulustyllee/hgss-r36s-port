"""Leitura e montagem dos formatos do DS usados pelo gerador (NitroFS, NARC e textos)."""
import struct


def nitrofs(rom):
    """{caminho: (inicio, fim)} dos arquivos da ROM."""
    fnt, _, fat, _ = struct.unpack_from("<4I", rom, 0x40)
    out = {}

    def walk(d, path):
        o, fid = struct.unpack_from("<IH", rom, fnt + 8 * (d & 0xFFF))
        o += fnt
        while rom[o]:
            n = rom[o]
            name = rom[o + 1:o + 1 + (n & 127)].decode("ascii")
            o += 1 + (n & 127)
            if n & 128:
                walk(struct.unpack_from("<H", rom, o)[0], path + name + "/")
                o += 2
            else:
                out[path + name] = struct.unpack_from("<II", rom, fat + 8 * fid)
                fid += 1
    walk(0xF000, "")
    return out


def narc_read(d):
    b = d.find(b"BTAF"); g = d.find(b"GMIF") + 8
    n = struct.unpack_from("<H", d, b + 8)[0]
    return [d[g + s:g + e] for s, e in struct.iter_unpack("<II", d[b + 12:b + 12 + 8 * n])]


def narc_write(orig, members, pad=b"\xff"):
    """Remonta um NARC com o cabecalho e os nomes do original."""
    b = orig.find(b"BTAF"); g = orig.find(b"GMIF")
    tab, img = bytearray(), bytearray()
    for m in members:
        img += pad * (-len(img) % 4)
        tab += struct.pack("<II", len(img), len(img) + len(m))
        img += m
    img += pad * (-len(img) % 4)
    d = bytearray(orig[:g])
    d[b + 12:b + 12 + len(tab)] = tab
    d += b"GMIF" + struct.pack("<I", len(img) + 8) + img
    struct.pack_into("<I", d, 8, len(d))
    return bytes(d)


def _xor(words, i):
    k = 0x91BD3 * (i + 1) & 0xFFFF
    out = []
    for w in words:
        out.append(w ^ k)
        k = k + 0x493D & 0xFFFF
    return out


def msg_read(bank):
    """(chave, [lista de u16 por mensagem])"""
    n, key = struct.unpack_from("<HH", bank)
    out = []
    for i in range(n):
        k = key * 0x2FD * (i + 1) & 0xFFFF
        o, l = (v ^ (k | k << 16) for v in struct.unpack_from("<II", bank, 4 + 8 * i))
        out.append(_xor(struct.unpack_from(f"<{l}H", bank, o), i))
    return key, out


def msg_write(key, msgs):
    head, body, o = bytearray(struct.pack("<HH", len(msgs), key)), bytearray(), 4 + 8 * len(msgs)
    for i, m in enumerate(msgs):
        k = key * 0x2FD * (i + 1) & 0xFFFF
        k |= k << 16
        head += struct.pack("<II", o ^ k, len(m) ^ k)
        body += struct.pack(f"<{len(m)}H", *_xor(m, i))
        o += 2 * len(m)
    return bytes(head + body)
