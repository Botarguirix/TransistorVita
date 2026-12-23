# Prueba 5b: convierte mapas reales del juego a un binario simple para motor.cpp.
# Uso: python mapas.py <carpeta Content del juego> datos/mapas
import sys, os, json, glob, struct, math
import xml.etree.ElementTree as ET
C, OUT = sys.argv[1], sys.argv[2]
os.makedirs(OUT, exist_ok=True)
BS = chr(92)
limpia = lambda s: s.replace('/', BS).replace(BS * 2, BS).lower()

# --- recortes de los atlas: nombre -> (recorte, origen, tamano, escala, atlas)
REC = {}
def manifiesto(p):
    d = open(p, 'rb').read(); o = [4]
    def b(): o[0] += 1; return d[o[0]-1]
    def i(): o[0] += 4; return struct.unpack_from('>i', d, o[0]-4)[0]
    def f(): o[0] += 4; return struct.unpack_from('>f', d, o[0]-4)[0]
    def s():
        n = k = 0
        while True:
            c = b(); n |= (c & 127) << k; k += 7
            if c < 128: break
        o[0] += n; return d[o[0]-n:o[0]].decode('utf8')
    while o[0] < len(d):
        t = b()
        if t == 222:
            i(); n = i(); v = 0
            if n == 2142336875: v = i(); n = i()
            L = []
            for _ in range(n):
                nom = limpia(s()); r = [i() for _ in range(8)]; e = (f(), f()); fl = b() if v else 0
                if not (v > 1 and fl & 2): L.append((nom, r, e))
            b(); at = s()
            for nom, r, e in L: REC.setdefault(nom, (r, e, at))
        elif t == 204: s()
        elif t == 238: i(); i(); nom = limpia(s()); w = i(); h = i(); REC.setdefault(nom, ([0,0,w,h,0,0,w,h], (1.,1.), nom))
        elif t == 190: continue
        else: break
for p in glob.glob(C + '/Win/Packages/720p/*.pkg_manifest'): manifiesto(p)

# los XML del juego no siempre son estrictos
def xml(p):
    try: return ET.fromstring(open(p, encoding='utf-8-sig').read())
    except ET.ParseError as e: print('XML no valido', os.path.basename(p), e); return []
OBS, ANI = {}, {}
for p in glob.glob(C + '/Game/Obstacles/*.xml'):
    for x in xml(p):
        if x.get('Name'): OBS[x.get('Name')] = x; OBS.setdefault(x.get('Name').lower(), x)
for p in glob.glob(C + '/Game/Animations/*.xml'):
    for x in xml(p):
        if x.get('Name') and x.get('FilePath'): ANI[x.get('Name').lower()] = x
CACHE = {}
def datos(n):
    if n in CACHE: return CACHE[n]
    x = OBS.get(n)
    if x is None: x = OBS.get(n.lower())
    if x is None: return None
    r = dict(datos(x.get('InheritFrom')) or {}) if x.get('InheritFrom') else {}
    r.update({k: v for k, v in x.attrib.items()})
    t = x.find('Thing')
    if t is not None:
        r.update({'T' + k: v for k, v in t.attrib.items()})
        pts = [(float(q.get('X')), float(q.get('Y'))) for q in t.findall('Point')]
        if pts: r['puntos'] = pts
        elif t.get('ClearGeometry') == 'true': r.pop('puntos', None)
    CACHE[n] = r
    return r
def grafico(g):
    g = limpia(g); a = ANI.get(g)
    if a is None: return REC.get(g)
    f = limpia(a.get('FilePath'))
    return REC.get(f) or REC.get(f + '0001') or REC.get(f + '0000')

# Solo choca la capa GROUND: TERRAIN y FLYING son adorno (el telon de Stage01 cuelga sobre la alfombra). APROXIMADO; medido en los 31 mapas, sin fugas
ALTO_PASO = 200     # APROXIMADO: lo que flota mas alto que Red (fachadas, copas) no corta el paso; en Stage01 una pieza a 1129 cerraba la escalera 13672
CAPAS = ['BACKGROUND','BACKGROUND_HIGH','SUBTERRAIN','TERRAIN','DECAL','DECAL_HIGH','GROUND','FLYING','OVERLAY','SUBTITLES','CUSTOM']
for m in sys.argv[3:] or ['Welcome01']:
    things = json.load(open(f'{C}/Maps/{m}.thing_text', encoding='utf-8-sig'))
    mt = json.load(open(f'{C}/Maps/{m}.map_text', encoding='utf-8-sig'))
    terr = {l['Name']: i for i, l in enumerate(mt['TerrainLayerData'])}
    atl = {}; dib = []; pol = []; polId = []; uni = []; sin = {}; 
    for t in things:
        act = t['Active']       # las inactivas solo dan sus choques, marcados como apagados hasta que un guion las active
        if not act and t['DataType'] != 'OBSTACLE': continue
        x, y = t['Location']['X'], t['Location']['Y']
        if t['DataType'] == 'UNIT': uni.append((x, y, t['Name'] == '_PlayerUnit')); continue
        if t['DataType'] != 'OBSTACLE': continue
        d = datos(t['Name'])
        if d is None: sin[t['Name']] = 1; continue
        e = t['Scale'] * float(d.get('TScale', 1)); pts = d.get('puntos')
        P = []
        if pts:
            c, s = math.cos(-math.radians(t['Angle'])), math.sin(-math.radians(t['Angle']))
            for px, py in pts:
                if t['FlipHorizontal']: px = -px
                if t['FlipVertical']: py = -py
                P.append((x + (px*c - py*s)*e, y + (px*s + py*c)*e))
            if t['FlipHorizontal'] != t['FlipVertical']: P.reverse()
        if P and d.get('StopsUnits') == 'true' and t['Collision'] and not t['IgnoreGridManager'] and t['ParallaxAmount'] == 1.0 and t['OffsetZ'] <= ALTO_PASO and t['DrawLayer'] == 'GROUND': pol.append(P); polId.append(t['Id'] | (0 if act else 0x80000000))
        if not act: continue
        g = grafico(d.get('TGraphic', ''))
        if t['Color']['A'] == 0 or d.get('TInvisible') == 'true' or d.get('Invisible') == 'true': continue
        if t['Name'].startswith('_'): continue     # ayudas del editor (zonas de paso)
        if g is None: sin[t['Name']] = 1; continue
        r, esc, at = g
        capa = CAPAS.index(t['DrawLayer']) if t['DrawLayer'] in CAPAS else CAPAS.index(d.get('TDefaultDrawLayer', 'GROUND'))
        a = atl.setdefault(at, len(atl))
        ox, oy = float(d.get('TOffsetX', 0)), float(d.get('TOffsetY', 0))
        alto = max(p[1] for p in P) if P else y + r[7]*e/2
        score = (capa << 60) | ((terr.get(t['CustomDrawLayer'], 0) & 255) << 52) | ((int(alto + 524287 + t['SortModifier']) & 0xFFFFF) << 32) | ((int(x + 524287) & 0xFFFFF) << 12) | (t['SortIndex'] & 0xFFF)
        col = t['Color']
        dib.append(struct.pack('<QfffffffffffffIHBB', score, x, y, ox*e, oy*e, t['OffsetZ'], -math.radians(t['Angle']), e, t['ParallaxAmount'],
            r[6], r[7], esc[0], esc[1], 0, col['R'] | col['G'] << 8 | col['B'] << 16 | col['A'] << 24, a, capa,
            (1 if t['FlipHorizontal'] else 0) | (2 if t['FlipVertical'] else 0) | (4 if d.get('TMeshType') == 'Flat' else 0))
            + struct.pack('<4h', *r[:4]) + struct.pack('<2h', *r[4:6]) + b'\0\0\0\0')
    with open(f'{OUT}/{m}.bin', 'wb') as f:
        f.write(struct.pack('<4sIIII', b'TRM1', len(dib), len(pol), len(uni), len(atl)))
        for b in dib: f.write(b)
        for P in pol:
            f.write(struct.pack('<I', len(P)))
            for p in P: f.write(struct.pack('<2f', *p))
        for u in uni: f.write(struct.pack('<2fI', *u))
    with open(f'{OUT}/{m}_choques_ids.bin', 'wb') as f:      # Id de la cosa de cada poligono, en el mismo orden (Delete/Activate de los guiones); bit 31 = empieza inactiva
        f.write(struct.pack('<4sI', b'TCI1', len(polId)) + struct.pack('<%dI' % len(polId), *polId))
    print(m, 'things', len(things), 'dibujables', len(dib), 'poligonos', len(pol), 'unidades', len(uni), 'atlas', len(atl), 'sin dato', len(sin), list(sin)[:8], 'bytes/dib', len(dib[0]))
