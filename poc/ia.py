# Datos de IA de las unidades (Game/Units/*.xml de la copia del usuario, con herencia) -> datos/hud/IA.txt
# El port no lleva estos valores escritos en el codigo: los lee al arrancar. Por unidad:
#   U <nombre> clave=valor ...        atributos de la unidad (Speed, Acceleration, RotationSpeed, VisionRange...)
#   T clave=valor ...                 TargetAI (a quien apunta y cuando)
#   M <Algorithm> clave=valor ...     cada MoveAI, en orden (RANDOM, PATHFIND, FLANK...)
#   A <Algorithm> clave=valor ...     cada AttackAI
#   W <arma> ...                      armas
# En los valores, los espacios van como '|' (el port los devuelve al leer)
# Herencia (InheritFrom): los atributos de la unidad se toman del primero que los tenga; las listas de IA y de armas,
# del primero que las tenga, salvo que ClearAI / ClearWeapons digan que se sustituyen (si no, se suman las del padre).
# Uso: python ia.py [salida]   (por defecto datos/hud/IA.txt; busca la copia en la ruta de Steam; TRANSISTOR=<carpeta Content> para otra)
import os, sys, xml.etree.ElementTree as ET
C = os.environ.get('TRANSISTOR', r'C:\Program Files (x86)\Steam\steamapps\common\Transistor\Content')
UD = {}
for fu in sorted(os.listdir(C + '/Game/Units')):
    if not fu.endswith('.xml'): continue
    try:
        for x in ET.fromstring(open(C + '/Game/Units/' + fu, encoding='utf-8-sig').read()):
            if x.get('Name'): UD.setdefault(x.get('Name'), x)
    except ET.ParseError as e: print('XML no valido', fu, e)

def cadena(n):
    v, s = [], set()
    while n in UD and n not in s: s.add(n); v.append(UD[n]); n = UD[n].get('InheritFrom')
    return v

def atributos(n):
    r = {}
    for x in reversed(cadena(n)):
        for k, val in x.attrib.items():
            if k not in ('Name', 'InheritFrom'): r[k] = val
        t = x.find('Thing')
        if t is not None:
            for k, val in t.attrib.items(): r['Thing.' + k] = val
        t = x.find('Life')
        if t is not None:
            for k, val in t.attrib.items(): r['Life.' + k] = val
    return r

def lista(n, tag, limpia):
    out = []
    for x in cadena(n):                   # del hijo al padre
        out = [y for y in x if y.tag == tag] + out if not out or x.get(limpia) != 'true' else out
        if x.get(limpia) == 'true' and any(y.tag == tag for y in x): break
    return out

def unaIA(n, tag):
    # TargetAI: el primero de la cadena que lo tenga, mezclado con los de sus padres si no hay ClearAI
    r = {}
    for x in reversed(cadena(n)):
        y = x.find(tag)
        if y is not None:
            if x.get('ClearAI') == 'true': r = {}
            r.update(y.attrib)
            s = y.find('SortType')
            if s is not None: r['SortType'] = s.get('Heuristic', '')
    return r

def linea(pre, d):
    return pre + ''.join(' %s=%s' % (k, str(v).replace(' ', '|')) for k, v in d.items()) + '\n'

os.makedirs('datos/hud', exist_ok=True)
SAL = sys.argv[1] if len(sys.argv) > 1 else 'datos/hud/IA.txt'
with open(SAL, 'w', encoding='utf-8') as o:
    for n in sorted(UD):
        o.write(linea('U ' + n, atributos(n)))
        t = unaIA(n, 'TargetAI')
        if t: o.write(linea('T', t))
        for m in lista(n, 'MoveAI', 'ClearAI'): o.write(linea('M ' + m.get('Algorithm', '?'), {k: v for k, v in m.attrib.items() if k != 'Algorithm'}))
        for a in lista(n, 'AttackAI', 'ClearAI'): o.write(linea('A ' + a.get('Algorithm', '?'), {k: v for k, v in a.attrib.items() if k != 'Algorithm'}))
        armas = [w.get('Name') for w in lista(n, 'Weapon', 'ClearWeapons') if w.get('Name')]
        if armas: o.write('W ' + ' '.join(armas) + '\n')
    # armas (X) y proyectiles (P) con sus atributos ya heredados; los efectos del proyectil van como E <proyectil> ...
    WD, PD = {}, {}
    for fw in sorted(os.listdir(C + '/Game/Weapons')):
        if not fw.endswith('.xml'): continue
        try:
            for x in ET.fromstring(open(C + '/Game/Weapons/' + fw, encoding='utf-8-sig').read()):
                if x.get('Name'): (WD if x.tag == 'Weapon' else PD if x.tag == 'Projectile' else {}).setdefault(x.get('Name'), x)
        except ET.ParseError as e: print('XML no valido', fw, e)
    def mezcla(D, n):
        v, s = [], set()
        while n in D and n not in s: s.add(n); v.append(D[n]); n = D[n].get('InheritFrom')
        r = {}
        for x in reversed(v):
            for k, val in x.attrib.items():
                if k not in ('Name', 'InheritFrom'): r[k] = val
            t = x.find('Thing')
            if t is not None:
                for k, val in t.attrib.items(): r['Thing.' + k] = val
        return r, v
    for n in sorted(WD):
        r, v = mezcla(WD, n); o.write(linea('X ' + n, r))
        for x in v[:1]:              # efectos del arma (los de Hide: HideStealth...; poderes.cpp)
            for e in x.findall('Effect'): o.write(linea('F ' + n, e.attrib))
    for n in sorted(PD):
        r, v = mezcla(PD, n); o.write(linea('P ' + n, r))
        for x in v[:1]:
            for e in x.findall('Effect'): o.write(linea('E ' + n, e.attrib))
print(len(UD), 'unidades en', SAL)
