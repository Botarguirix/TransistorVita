"""Convertidor (PC): fuentes originales (SpriteFont XNB de TU copia, Content/Win/Fonts/en) a un formato simple para la Vita.
Uso: python fuentes.py <Content> <salida> Fuente...      (p. ej. RalewaySemiBold22 RalewaySemiBold32)
Salida <Fuente>.fnt: 'TFN1', formato GL (5 = DXT3, 6 = DXT5, 0 = RGBA), ancho, alto, bytes, imagen;
  interlineado (i32), espacio (f32), n; n letras: codigo (u32), recorte en el atlas (4 x i16), caja (4 x i16), kerning (3 x f32)."""
import struct, sys
C, sal, nombres = sys.argv[1], sys.argv[2], sys.argv[3:]
def lee(p):
    d = open(p, 'rb').read(); o = [10]
    assert d[:4] == b'XNBw' and d[5] & 0x80 == 0, 'XNB comprimido: no previsto'
    def v7():
        r = s = 0
        while True:
            b = d[o[0]]; o[0] += 1; r |= (b & 127) << s; s += 7
            if b < 128: return r
    def i32(): x = struct.unpack_from('<i', d, o[0])[0]; o[0] += 4; return x
    def f32(): x = struct.unpack_from('<f', d, o[0])[0]; o[0] += 4; return x
    def char():                           # CharReader: un caracter en UTF-8
        b = d[o[0]]; n = 1 if b < 0x80 else 2 if b < 0xe0 else 3 if b < 0xf0 else 4
        c = d[o[0]:o[0] + n].decode('utf-8'); o[0] += n; return ord(c)
    for _ in range(v7()): l = v7(); o[0] += l + 4
    v7(); v7(); v7()                      # compartidos, SpriteFont, Texture2D
    fmt, w, h, mips = struct.unpack_from('<4I', d, o[0]); o[0] += 16
    tam = i32(); img = d[o[0]:o[0] + tam]; o[0] += tam
    for _ in range(mips - 1): o[0] += i32()
    def lista(f):
        v7(); return [f() for _ in range(i32())]
    rect = lambda: struct.unpack_from('<4i', d, (o.__setitem__(0, o[0] + 16), o[0] - 16)[1])
    recortes = lista(rect); cajas = lista(rect); letras = lista(char)
    inter = i32(); esp = f32()
    kern = lista(lambda: (f32(), f32(), f32()))
    return fmt, w, h, img, inter, esp, letras, recortes, cajas, kern
for n in nombres:
    fmt, w, h, img, inter, esp, letras, rec, caj, ker = lee(C + '/Win/Fonts/en/' + n + '.xnb')
    out = struct.pack('<4s4I', b'TFN1', fmt, w, h, len(img)) + img + struct.pack('<ifI', inter, esp, len(letras))
    for c, r, b, k in zip(letras, rec, caj, ker): out += struct.pack('<I8h3f', c, *r, *b, *k)
    open(sal + '/' + n + '.fnt', 'wb').write(out)
    print(n, 'formato', fmt, '%dx%d' % (w, h), len(letras), 'letras, interlineado', inter, ', tiene ñ:', 0xf1 in letras, '¿:', 0xbf in letras, 'á:', 0xe1 in letras)
