"""Junta en un solo archivo los .ogg que pide Sonidos.txt y aun no estan sueltos en la consola (subir cientos de archivos de uno en uno tarda mucho).
Uso: python paquete_son.py <datos/son> <salida.pak> [lista de los que ya estan]
Formato 'PAK1', n; por archivo: nombre[48] (sin .ogg), posicion, bytes; y los datos."""
import os, struct, sys
D, sal = sys.argv[1:3]; ya = set(open(sys.argv[3]).read().split()) if len(sys.argv) > 3 and os.path.exists(sys.argv[3]) else set()
pide = set()
for l in open(D + '/Sonidos.txt', encoding='utf-8'): pide |= {x for x in l.split()[1:] if x != '?'}
fs = [n for n in sorted(pide) if n + '.ogg' not in ya and os.path.exists('%s/%s.ogg' % (D, n))]
pos = 8 + 56 * len(fs); cab = b'PAK1' + struct.pack('<I', len(fs)); dat = []
for n in fs: d = open('%s/%s.ogg' % (D, n), 'rb').read(); cab += struct.pack('<48s2I', n.encode()[:47], pos, len(d)); pos += len(d); dat.append(d)
open(sal, 'wb').write(cab + b''.join(dat)); print(len(fs), 'sonidos, %.1f MB' % (pos / 1e6))
