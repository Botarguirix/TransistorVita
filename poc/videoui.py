"""Convertidor (PC): videos de la interfaz (.vta de bik2vta al 50 %) con una imagen de cada dos, para gastar la mitad de memoria (recorte del port).
Uso: python videoui.py <carpeta con los .vta> <salida VidUI.bin> nombre [nombre...]
Salida 'VUI1', n; por video: nombre[48], ancho, alto, imagenes, bytes; y despues, seguidos, sus (n+1) posiciones y bloques LZ4."""
import struct, sys
D, sal, noms = sys.argv[1], sys.argv[2], sys.argv[3:]
cab, cuerpo = b'', b''
for n in noms:
    d = open('%s/%s.vta' % (D, n), 'rb').read(); _, w, h, k = struct.unpack('<4I', d[:16]); pos = struct.unpack('<%dI' % (k + 1), d[16:16 + 4 * (k + 1)])
    ult = k - 1; ids = sorted(set(list(range(ult, -1, -2)) + [0]))      # la ultima siempre esta (se queda fija)
    bl = [d[pos[i]:pos[i + 1]] for i in ids]; p = [0]
    for b in bl: p.append(p[-1] + len(b))
    c = struct.pack('<%dI' % len(p), *p) + b''.join(bl)
    cab += struct.pack('<48s4I', n.encode(), w, h, len(ids), len(c)); cuerpo += c
    print(n, w, h, len(ids), '%.1f MB' % (len(c) / 1e6))
open(sal, 'wb').write(b'VUI1' + struct.pack('<I', len(noms)) + cab + cuerpo); print('%.1f MB' % ((len(cab) + len(cuerpo)) / 1e6))
