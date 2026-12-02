#!/usr/bin/env python3
"""Compara dos PNG (8 bit RGB) y reporta los pixeles distintos.

    pngdiff.py a.png b.png [min_pct] [--max max_pct | --same max_pct]

Por defecto exige que la diferencia supere `min_pct` (0.1%): sirve para
comprobar que dos pantallas son distintas.

Con `--max max_pct` exige ademas que la diferencia NO supere ese porcentaje:
sirve para comprobar que dos pantallas son parecidas (por ejemplo, el mismo
menu en dos idiomas: solo debe cambiar el texto, no romperse la pantalla).

Con `--same max_pct` exige que la diferencia NO supere ese porcentaje (y solo
eso): sirve para comprobar que dos pantallas son practicamente identicas.

Codigo de salida: 0 si cumple, 1 si no, 2 si no se pudo leer.
"""
import struct
import sys
import zlib


def read_png(path):
    data = open(path, "rb").read()
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        raise ValueError("no es un PNG: %s" % path)
    pos = 8
    width = height = 0
    idat = b""
    while pos < len(data):
        (length,) = struct.unpack(">I", data[pos:pos + 4])
        ctype = data[pos + 4:pos + 8]
        chunk = data[pos + 8:pos + 8 + length]
        if ctype == b"IHDR":
            width, height, depth, color = struct.unpack(">IIBB", chunk[:10])
            if depth != 8 or color != 2:
                raise ValueError("solo se soportan PNG RGB de 8 bits")
        elif ctype == b"IDAT":
            idat += chunk
        elif ctype == b"IEND":
            break
        pos += 12 + length
    raw = zlib.decompress(idat)
    stride = width * 3
    out = bytearray()
    prev = bytearray(stride)
    i = 0
    for _ in range(height):
        filt = raw[i]
        i += 1
        line = bytearray(raw[i:i + stride])
        i += stride
        if filt == 1:
            for x in range(3, stride):
                line[x] = (line[x] + line[x - 3]) & 0xFF
        elif filt == 2:
            for x in range(stride):
                line[x] = (line[x] + prev[x]) & 0xFF
        elif filt == 3:
            for x in range(stride):
                a = line[x - 3] if x >= 3 else 0
                line[x] = (line[x] + ((a + prev[x]) // 2)) & 0xFF
        elif filt == 4:
            def pae(a, b, c):
                p = a + b - c
                pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                return a if pa <= pb and pa <= pc else (b if pb <= pc else c)
            for x in range(stride):
                a = line[x - 3] if x >= 3 else 0
                c = prev[x - 3] if x >= 3 else 0
                line[x] = (line[x] + pae(a, prev[x], c)) & 0xFF
        out += line
        prev = line
    return width, height, bytes(out)


def diff_pixels(path_a, path_b):
    w1, h1, p1 = read_png(path_a)
    w2, h2, p2 = read_png(path_b)
    if (w1, h1) != (w2, h2):
        raise ValueError("dimensiones distintas: %dx%d vs %dx%d" % (w1, h1, w2, h2))
    total = w1 * h1
    diff = 0
    for i in range(total):
        o = i * 3
        if p1[o:o + 3] != p2[o:o + 3]:
            diff += 1
    return diff, total


def main():
    args = [a for a in sys.argv[1:]]
    if len(args) < 2:
        print(__doc__)
        return 2
    min_pct = 0.1
    max_pct = None
    same = False
    positional = []
    i = 0
    while i < len(args):
        if args[i] == "--max" and i + 1 < len(args):
            max_pct = float(args[i + 1])
            i += 2
            continue
        if args[i] == "--same" and i + 1 < len(args):
            max_pct = float(args[i + 1])
            same = True
            i += 2
            continue
        positional.append(args[i])
        i += 1
    if positional and positional[-1].replace(".", "", 1).isdigit():
        min_pct = float(positional.pop())

    try:
        diff, total = diff_pixels(positional[0], positional[1])
    except Exception as exc:  # noqa: BLE001
        print("ERROR: %s" % exc)
        return 2

    pct = 100.0 * diff / total if total else 0.0
    print("%s vs %s -> %d/%d pixeles distintos (%.3f%%)" % (positional[0], positional[1], diff, total, pct))

    if same:
        if pct > max_pct:
            print("FALLO: la diferencia supera el maximo %.3f%% (no son la misma pantalla)" % max_pct)
            return 1
        return 0
    if pct <= min_pct:
        print("FALLO: la diferencia es menor que el minimo %.3f%%" % min_pct)
        return 1
    if max_pct is not None and pct > max_pct:
        print("FALLO: la diferencia supera el maximo %.3f%% (la pantalla se ha roto?)" % max_pct)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
