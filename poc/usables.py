# Alcance de uso de cada obstaculo usable (su <Interact>, con la herencia de InheritFrom): Distance y AutoUseDistance.
# Uso: python usables.py <carpeta Content del juego> <salida.txt>   -> lineas "Nombre Distance AutoUseDistance UseableInPlanning"
import sys, glob
import xml.etree.ElementTree as ET
C, OUT = sys.argv[1], sys.argv[2]
OB = {}
for f in glob.glob(C + '/Game/Obstacles/*.xml'):
    try: r = ET.parse(f).getroot()
    except ET.ParseError: continue
    for o in r.iter('Obstacle'):
        if o.get('Name'): OB[o.get('Name')] = o
CACHE = {}
def inter(n, prof=0):
    if n in CACHE: return CACHE[n]
    o = OB.get(n); r = None
    if o is not None and prof < 30:
        base = inter(o.get('InheritFrom'), prof + 1) if o.get('InheritFrom') else None
        i = o.find('Interact')
        if i is not None: r = dict(base or {}); r.update(i.attrib)
        else: r = base
    CACHE[n] = r; return r
n = 0
with open(OUT, 'w', encoding='utf-8') as f:
    for k in sorted(OB):
        i = inter(k)
        if i is None: continue
        f.write('%s %s %s %d\n' % (k, i.get('Distance', '100'), i.get('AutoUseDistance', '0'), i.get('UseableInPlanning', 'true') != 'false')); n += 1
print(n, 'usables')
