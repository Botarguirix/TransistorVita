"""Lista de videos de Red que piden las animaciones de las funciones y de los guiones: <video> <direcciones> <imagenes por direccion>.
Uso: python videosred.py <Content> <carpeta de los .vta> <salida> <Anims*.txt>..."""
import struct, sys, xml.etree.ElementTree as ET
C, V, SAL = sys.argv[1:4]
A = {a.get('Name'): a for a in ET.fromstring(open(C + '/Game/Animations/MuseAnimations.xml', encoding='utf-8-sig').read()).iter('Animation')}
def at(a, k):
    while a is not None:
        if a.get(k) is not None: return a.get(k)
        a = A.get(a.get('InheritFrom'))
d = {}
for f in sys.argv[4:]:
    for l in open(f):
        n, v = l.split()[:2]
        if v not in ('MuseIdle', 'MuseRun', 'MuseStop', 'MuseFidget', 'MuseAttack', 'MuseBlink'): d[v] = int(at(A[n], 'NumAngles') or 1)      # esos ya los carga el juego
with open(SAL, 'w', newline='\n') as o:
    for v, k in d.items(): o.write(f"{v} {k} {struct.unpack('<4s3I', open(f'{V}/{v}_67.vta', 'rb').read(16))[3] // k}\n")
