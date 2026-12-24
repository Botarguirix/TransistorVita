"""Lectura de los paquetes de texturas del juego (Content/Win/Packages/720p) de TU copia. Lo usan fx.py (y la misma logica esta en escena.py).
REC[recorte] = [x, y, w, h, izq, arr, ancho, alto, escX, escY, atlas]; DONDE[atlas] = paquete."""
import glob, io, struct
from PIL import Image
BS = chr(92)
limpia = lambda s: s.replace('/', BS).replace(BS * 2, BS).lower()
def lzf(src):
    out = bytearray(); i = 0; n = len(src)
    while i < n:
        c = src[i]; i += 1
        if c < 32: out += src[i:i + c + 1]; i += c + 1
        else:
            l = c >> 5
            if l == 7: l += src[i]; i += 1
            ref = len(out) - ((c & 31) << 8) - src[i] - 1; i += 1; l += 2
            while l:
                k = min(l, len(out) - ref); out += out[ref:ref + k]; ref += k; l -= k
    return bytes(out)
def trozos(path):
    d = open(path, 'rb').read(); p = 4
    while p < len(d):
        m = d[p]; p += 1
        if m: n = struct.unpack('>I', d[p:p + 4])[0]; p += 4; yield lzf(d[p:p + n]); p += n
        else: yield d[p:]; return
class Lec:
    def __init__(s, d, o=0): s.d, s.o = d, o
    def b(s): s.o += 1; return s.d[s.o - 1]
    def i(s): s.o += 4; return struct.unpack_from('>i', s.d, s.o - 4)[0]
    def f(s): s.o += 4; return struct.unpack_from('>f', s.d, s.o - 4)[0]
    def r7(s):
        n = k = 0
        while True:
            c = s.b(); n |= (c & 127) << k; k += 7
            if c < 128: return n
    def s(s):
        n = s.r7(); s.o += n; return s.d[s.o - n:s.o].decode('utf8')
def manifiestos(C):
    REC, DONDE = {}, {}
    for p in sorted(glob.glob(C + '/Win/Packages/720p/*.pkg_manifest')):
        r = Lec(open(p, 'rb').read(), 4)
        while r.o < len(r.d):
            t = r.b()
            if t == 222:
                r.i(); n = r.i(); v = 0
                if n == 2142336875: v = r.i(); n = r.i()
                L = []
                for _ in range(n):
                    nom = limpia(r.s()); q = [r.i() for _ in range(8)]; e = [r.f(), r.f()]; fl = r.b() if v else 0
                    if not (v > 1 and fl & 2): L.append((nom, q, e))
                r.b(); at = limpia(r.s()); DONDE.setdefault(at, p[:-9])
                for nom, q, e in L: REC.setdefault(nom, q + e + [at])
            elif t == 204: r.s()
            elif t == 238: r.i(); r.i(); r.s(); r.i(); r.i()
            elif t == 190: continue
            else: break
    return REC, DONDE
def texturas(pkg, faltan):
    for c in trozos(pkg):
        r = Lec(c)
        while r.o < len(c):
            t = r.b()
            if t == 222:
                r.i(); n = r.i(); v = 0
                if n == 2142336875: v = r.i(); n = r.i()
                for _ in range(n): r.s(); r.o += 40; r.o += 1 if v else 0
                if r.b() == 221: r.s(); continue
                t = 173
            if t == 173:
                nom = limpia(r.s()); n = r.i(); d = c[r.o:r.o + n]; r.o += n
                if nom in faltan: yield nom, d
            elif t == 187: r.b(); r.s()
            elif t == 204: r.s()
            elif t == 238: r.i(); r.i(); r.s(); r.i(); r.i()
            else: break
def imagen(d):
    if d[:3] != b'XNB': raise ValueError('no es XNB')
    r = Lec(d, 10)
    for _ in range(r.r7()): r.s(); r.o += 4
    r.r7(); r.r7()
    fmt, w, h, _, n = struct.unpack_from('<5i', d, r.o); x = d[r.o + 20:r.o + 20 + n]
    if fmt == 0: return Image.frombytes('RGBA', (w, h), x, 'raw', 'BGRA')   # los datos vienen en BGRA
    cc = {4: b'DXT1', 5: b'DXT3', 6: b'DXT5'}[fmt]; bw, bh = (w + 3) & ~3, (h + 3) & ~3
    cab = b'DDS ' + struct.pack('<7I', 124, 0x81007, bh, bw, n, 0, 0) + bytes(44) + struct.pack('<II4s5I', 32, 4, cc, 0, 0, 0, 0, 0) + struct.pack('<5I', 0x1000, 0, 0, 0, 0)
    return Image.open(io.BytesIO(cab + x)).convert('RGBA').crop((0, 0, w, h))
def carga_atlas(C, DONDE, usados):
    IM = {}
    for pkg in sorted({DONDE[a] for a in usados if a in DONDE}):
        for nom, d in texturas(pkg, usados):
            if nom not in IM: IM[nom] = imagen(d)
    for pkg in sorted(glob.glob(C + '/Win/Packages/720p/*.pkg')):
        if len(IM) == len(usados): break
        for nom, d in texturas(pkg, usados):
            if nom not in IM: IM[nom] = imagen(d)
    return IM
