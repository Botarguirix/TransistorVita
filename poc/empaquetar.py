"""Extrae texturas de los paquetes 720p de TU copia de Transistor y las deja en dos paquetes de prueba:
A = tal cual (720p); B = reducidas al 75 % (544p) y todas en DXT5. No se publica nada de lo que genera.
Uso: python empaquetar.py <carpeta Content/Win/Packages> <salida>
Formato: 'TXP1', n; por textura: ancho, alto, formato (0 RGBA, 6 DXT5), bytes, datos."""
import io, os, struct, sys
from PIL import Image

PAQUETES = ['Fairview_world', '_PlayerUnit', 'GUI']


def lzf(src):
    out = bytearray(); i = 0; n = len(src)
    while i < n:
        c = src[i]; i += 1
        if c < 32:
            out += src[i:i + c + 1]; i += c + 1
        else:
            l = c >> 5
            if l == 7:
                l += src[i]; i += 1
            ref = len(out) - ((c & 31) << 8) - src[i] - 1; i += 1
            l += 2
            while l:
                k = min(l, len(out) - ref)
                out += out[ref:ref + k]; ref += k; l -= k
    return bytes(out)


def trozos(path):
    d = open(path, 'rb').read(); p = 4
    while p < len(d):
        marca = d[p]; p += 1
        if marca:
            size = struct.unpack('>I', d[p:p + 4])[0]; p += 4
            yield lzf(d[p:p + size]); p += size
        else:
            yield d[p:]; return


def r7(b, p):
    v = s = 0
    while True:
        c = b[p]; p += 1; v |= (c & 127) << s; s += 7
        if c < 128:
            return v, p


def texturas(buf):
    p = buf.find(b'XNB')
    while p >= 0:
        try:
            q = p + 10
            n, q = r7(buf, q)
            if 0 < n < 5:
                nombres = []
                for _ in range(n):
                    l, q = r7(buf, q); nombres.append(buf[q:q + l]); q += l + 4
                _, q = r7(buf, q); _, q = r7(buf, q)
                if b'Texture2D' in nombres[0]:
                    fmt, w, h, _, size = struct.unpack('<iiiii', buf[q:q + 20])
                    yield fmt, w, h, buf[q + 20:q + 20 + size]
        except (IndexError, struct.error):
            pass
        p = buf.find(b'XNB', p + 3)


def cabecera_dds(w, h, size):
    return (b'DDS ' + struct.pack('<7I', 124, 0x81007, h, w, size, 0, 0) + bytes(44)
            + struct.pack('<II4s5I', 32, 4, b'DXT5', 0, 0, 0, 0, 0) + struct.pack('<5I', 0x1000, 0, 0, 0, 0))


def reducir(fmt, w, h, data):
    if fmt == 6:
        bw, bh = (w + 3) & ~3, (h + 3) & ~3
        im = Image.open(io.BytesIO(cabecera_dds(bw, bh, len(data)) + data)).convert('RGBA').crop((0, 0, w, h))
    else:
        im = Image.frombytes('RGBA', (w, h), data)
    nw, nh = max(4, round(w * 0.75 / 4) * 4), max(4, round(h * 0.75 / 4) * 4)
    out = io.BytesIO()
    im.resize((nw, nh), Image.BILINEAR).save(out, 'DDS', pixel_format='DXT5')
    return 6, nw, nh, out.getvalue()[128:]


def main(origen, salida):
    os.makedirs(salida, exist_ok=True)
    a, b = [], []
    for nombre in PAQUETES:
        antes = len(a)
        for c in trozos(os.path.join(origen, '720p', nombre + '.pkg')):
            for fmt, w, h, data in texturas(c):
                if fmt not in (0, 6):
                    continue
                a.append((fmt, w, h, data)); b.append(reducir(fmt, w, h, data))
        print(nombre, len(a) - antes, 'texturas')
    for letra, lista in (('A', a), ('B', b)):
        with open(os.path.join(salida, 'pack_%s.bin' % letra), 'wb') as f:
            f.write(b'TXP1' + struct.pack('<I', len(lista)))
            for fmt, w, h, data in lista:
                f.write(struct.pack('<4I', w, h, fmt, len(data)) + data)
        print('pack', letra, round(sum(len(t[3]) for t in lista) / 1e6, 1), 'MB', len(lista), 'texturas, lado maximo', max(max(t[1], t[2]) for t in lista))


main(sys.argv[1], sys.argv[2])
