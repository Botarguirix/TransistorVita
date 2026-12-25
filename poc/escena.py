# Prueba 6: prepara un mapa real (disposicion, luces y texturas) para escena.cpp.
# Uso: python escena.py <carpeta Content del juego> <mapa> <salida.bin> <escala de textura, p. ej. 0.5> [vista.png x y]
import sys, os, json, glob, struct, math, io
import xml.etree.ElementTree as ET
from PIL import Image, ImageChops
C, MAPA, SAL, ESC = sys.argv[1], sys.argv[2], sys.argv[3], float(sys.argv[4])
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
    def b(s): s.o += 1; return s.d[s.o-1]
    def i(s): s.o += 4; return struct.unpack_from('>i', s.d, s.o-4)[0]
    def f(s): s.o += 4; return struct.unpack_from('>f', s.d, s.o-4)[0]
    def r7(s):
        n = k = 0
        while True:
            c = s.b(); n |= (c & 127) << k; k += 7
            if c < 128: return n
    def s(s):
        n = s.r7(); s.o += n; return s.d[s.o-n:s.o].decode('utf8')
REC = {}      # recorte -> (x,y,w,h, izq,arr, ancho,alto, escX,escY, atlas)
DONDE = {}    # atlas -> paquete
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
                nom = limpia(r.s()); n = r.i(); d = c[r.o:r.o+n]; r.o += n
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
    fmt, w, h, _, n = struct.unpack_from('<5i', d, r.o); x = d[r.o+20:r.o+20+n]
    if fmt == 0: return Image.frombytes('RGBA', (w, h), x, 'raw', 'BGRA')   # los datos vienen en BGRA
    cc = {4: b'DXT1', 5: b'DXT3', 6: b'DXT5'}[fmt]; bw, bh = (w+3) & ~3, (h+3) & ~3
    cab = b'DDS ' + struct.pack('<7I', 124, 0x81007, bh, bw, n, 0, 0) + bytes(44) + struct.pack('<II4s5I', 32, 4, cc, 0, 0, 0, 0, 0) + struct.pack('<5I', 0x1000, 0, 0, 0, 0)
    return Image.open(io.BytesIO(cab + x)).convert('RGBA').crop((0, 0, w, h))

OBS, ANI = {}, {}
def xml(p):
    try: return ET.fromstring(open(p, encoding='utf-8-sig').read())
    except ET.ParseError as e: print('XML no valido', os.path.basename(p), e); return []
for p in glob.glob(C + '/Game/Obstacles/*.xml'):
    for x in xml(p):
        if x.get('Name'): OBS[x.get('Name')] = x; OBS.setdefault(x.get('Name').lower(), x)      # los mapas no siempre respetan las mayusculas
for p in glob.glob(C + '/Game/Animations/*.xml'):
    for x in xml(p):
        if x.get('Name'): ANI[x.get('Name').lower()] = x
CACHE = {}
def datos(n):
    if n in CACHE: return CACHE[n]
    x = OBS.get(n)
    if x is None: x = OBS.get(n.lower())
    if x is None: return None
    r = dict(datos(x.get('InheritFrom')) or {}) if x.get('InheritFrom') else {}
    r.update(x.attrib); t = x.find('Thing')
    if t is not None:
        r.update({'T' + k: v for k, v in t.attrib.items()})
        pts = [(float(q.get('X')), float(q.get('Y'))) for q in t.findall('Point')]
        if pts: r['puntos'] = pts
        c = t.find('Color')
        if c is not None: r['color'] = [float(c.get(k, 1)) for k in ('Red', 'Green', 'Blue', 'Opacity')]
    CACHE[n] = r; return r
def grafico(g):
    g = limpia(g); a = ANI.get(g)
    if a is None or not a.get('FilePath'): return REC.get(g), None
    f = limpia(a.get('FilePath')); return REC.get(f) or REC.get(f + '0001') or REC.get(f + '0000'), a

CAPAS = ['BACKGROUND','BACKGROUND_HIGH','SUBTERRAIN','TERRAIN','DECAL','DECAL_HIGH','GROUND','FLYING','OVERLAY','SUBTITLES','CUSTOM']
MAT = {'Default': (1, 1, .5), 'Unlit': (0, 0, .5), 'Emissive': (0, 1, .5), 'VirusUnit': (.25, .5, .5)}
things = json.load(open(f'{C}/Maps/{MAPA}.thing_text', encoding='utf-8-sig'))
mt = json.load(open(f'{C}/Maps/{MAPA}.map_text', encoding='utf-8-sig'))
terr = {l['Name']: i for i, l in enumerate(mt['TerrainLayerData'])}
dib, luces, uni, pol, sin = [], [], [], [], {}
cosas = []      # todo lo que los guiones pueden nombrar: Id, nombre, grupos, posicion (inactivos incluidos: Activate los saca)
for t in things:
    x, y = t['Location']['X'], t['Location']['Y']
    cosas.append((t['Id'], t['Name'], t.get('GroupNames') or [], x, y, t['OffsetZ'], 1 if t['Active'] else 0, t['DataType']))
    if not t['Active'] and t['DataType'] != 'OBSTACLE': continue
    if t['LightRadius'] > 0 and t['Active']:
        k = t['LightIntensity'] / 255; c = t['LightColor']; luces.append((x, y * 2, -(t['OffsetZ'] + t['LightZ']), t['LightRadius'], c['R']*k, c['G']*k, c['B']*k))
    if t['DataType'] == 'UNIT': uni.append((x, y)); continue
    if t['DataType'] != 'OBSTACLE': continue
    d = datos(t['Name'])
    if d is None: sin[t['Name']] = 1; continue
    e = t['Scale'] * float(d.get('TScale', 1)); ang = math.radians(t['Angle']); P = []
    for px, py in d.get('puntos', []):
        px = -px if t['FlipHorizontal'] else px; py = -py if t['FlipVertical'] else py
        c, s = math.cos(-ang), math.sin(-ang); P.append((x + (px*c - py*s)*e, y + (px*s + py*c)*e))
    if t['FlipHorizontal'] != t['FlipVertical']: P.reverse()
    if P and d.get('StopsUnits') == 'true' and t['Collision'] and t['ParallaxAmount'] == 1: pol.append(P)
    if t['Name'].startswith('_') or t['Name'] == 'Light3D' or d.get('TInvisible') == 'true' or d.get('Invisible') == 'true': continue
    g, a = grafico(d.get('TGraphic', ''))
    col = [t['Color'][k] / 255 for k in 'RGBA']
    if 'color' in d: col = [p*q for p, q in zip(col, d['color'])]
    if a is not None: col = [p * float(a.get(k, 1)) for p, k in zip(col, ('Red', 'Green', 'Blue', 'Opacity'))]      # la animacion tiene su color y su opacidad (0 en los emisores de brillos)
    if col[3] <= 0: continue
    if g is None: sin[t['Name']] = 1; continue
    sx, sy = g[8], g[9]; w, h = g[2]*sx*e, g[3]*sy*e                 # tamano en unidades del mapa
    ax, ay = (float(a.get('OriginX', g[6]/2)), float(a.get('OriginY', g[7]/2))) if a is not None else (g[6]/2, g[7]/2)
    fx, fy = t['FlipHorizontal'], t['FlipVertical']
    ox = ax - g[4]*sx
    oy = ay - g[5]*sy
    if fx: ox = g[2]*sx - ox
    if fy: oy = g[3]*sy - oy
    m = t['Material']; m = (m['Ambient'], m['Diffuse'], m['Directionality']) if m else MAT.get(d.get('TMaterial'), MAT['Default'])
    capa = CAPAS.index(t['DrawLayer']) if t['DrawLayer'] in CAPAS else 6
    offx, offy = float(d.get('TOffsetX', 0))*e, float(d.get('TOffsetY', 0))*e
    if P:                      # Y mayor entre el punto mas a la izquierda y el mas a la derecha
        iz = de = P[0]
        for p in P:
            if p[0] < iz[0]: iz = p
            if p[0] > de[0]: de = p
        alto = max(iz[1], de[1])
    else: alto = y + g[7]*e/2
    if capa == 3: clave = (terr.get(t['CustomDrawLayer'], terr.get('Default', 0)))
    else: clave = 0
    if capa in (2, 4, 5, 7): alto = e * 1000          # estas capas se ordenan por tamano
    if t['Name'].startswith('Auden_Title'): alto = 1e6 + int(t['Name'][11:13])      # la pintura del principio: nueve capas que van por su numero, no por la altura de cada imagen
    orden = (capa, clave, alto + t['SortModifier'], x, t['SortIndex'])
    plano = d.get('TMeshType') == 'Flat'
    dib.append((orden, g, x, y, offx, offy, t['OffsetZ'], w, h, ox*e, oy*e, -ang, t['ParallaxAmount'], col, m, fx, fy, plano, t['Id'], t['Active']))
dib.sort(key=lambda q: ((0,) if q[0][0] == 3 else (1,)) + q[0])
print(MAPA, len(dib), 'objetos;', len(luces), 'luces;', len(pol), 'poligonos; sin dato', list(sin)[:6])

# texturas usadas, en sus recortes
usadas = {q[1][10] for q in dib}; IM = {}
for pkg in sorted({DONDE[a] for a in usadas}):
    for nom, d in texturas(pkg, usadas):
        if nom not in IM: IM[nom] = imagen(d)
for pkg in sorted(glob.glob(C + '/Win/Packages/720p/*.pkg')):
    if len(IM) == len(usadas): break
    for nom, d in texturas(pkg, usadas):
        if nom not in IM: IM[nom] = imagen(d)
print('atlas', len(usadas), 'encontrados', len(IM), 'pixeles', sum(i.width*i.height for i in IM.values())/1e6, 'M; recortes', len({id(q[1]) for q in dib}), sum(g[2]*g[3] for g in {id(q[1]): q[1] for q in dib}.values())/1e6, 'M; mayor recorte', max((max(q[1][2:4]) for q in dib)), 'tamanos', sorted({i.size for i in IM.values()})[-4:])
dib = [q for q in dib if q[1][10] in IM]

# --- reempaquetado: solo los recortes usados, en paginas de 2048
def opaco(al):                 # mayor rectangulo opaco del recorte, en fracciones
    W, H = al.width // 8, al.height // 8
    if W < 2 or H < 2: return (0, 0, 0, 0)
    m = al.crop((0, 0, W*8, H*8)).point(lambda v: 255 if v >= 250 else 0).resize((W, H), Image.BOX).tobytes()
    mejor = (0,); alt = [0]*(W+1)
    for y in range(H):
        for x in range(W): alt[x] = alt[x]+1 if m[y*W+x] == 255 else 0
        pila = []
        for x in range(W+1):
            ini = x
            while pila and pila[-1][1] >= alt[x]:
                ini, hh = pila.pop()
                if hh*(x-ini) > mejor[0]: mejor = (hh*(x-ini), ini, y+1-hh, x, y+1)
            pila.append((ini, alt[x]))
    if mejor[0] < 12: return (0, 0, 0, 0)
    _, x0, y0, x1, y1 = mejor; return ((x0*8+1)/al.width, (y0*8+1)/al.height, (x1*8-1)/al.width, (y1*8-1)/al.height)
TAM = 2048; rec = {}
for q in dib: rec.setdefault(tuple(q[1]), None)
lista = []
for g in rec:
    im = IM[g[10]].crop((g[0], g[1], g[0]+g[2], g[1]+g[3])); op = opaco(im.getchannel('A'))
    lista.append((g, im.resize((max(1, round(g[2]*ESC)), max(1, round(g[3]*ESC))), Image.LANCZOS if g[2] < 1 else Image.BOX if ESC <= .5 else Image.BILINEAR), op))
lista.sort(key=lambda t: -t[1].height); paginas = []; px = py = fila = TAM
for g, im, op in lista:
    w, h = (im.width+7) & ~3, (im.height+7) & ~3
    if px + w > TAM: px = 0; py += fila; fila = h
    if not paginas or py + h > TAM: paginas.append(Image.new('RGBA', (TAM, TAM))); px = py = 0; fila = h
    # borde repetido para que el filtrado no coja vecinos
    pg = paginas[-1]; X, Y = px+2, py+2
    pg.paste(im.crop((0, 0, im.width, 1)).resize((im.width, 2)), (X, Y-2)); pg.paste(im.crop((0, im.height-1, im.width, im.height)).resize((im.width, 2)), (X, Y+im.height))
    pg.paste(im.crop((0, 0, 1, im.height)).resize((2, im.height)), (X-2, Y)); pg.paste(im.crop((im.width-1, 0, im.width, im.height)).resize((2, im.height)), (X+im.width, Y))
    pg.paste(im, (X, Y)); rec[g] = (len(paginas)-1, X, Y, im.width, im.height, op); px += w
ult = (py + fila + 63) & ~63
paginas[-1] = paginas[-1].crop((0, 0, TAM, min(TAM, ult)))
with open(SAL, 'wb') as f:
    amb = [mt['AmbientLightColor'][k] for k in 'XYZ']
    f.write(struct.pack('<4s4I3f', b'TRE1', len(paginas), len(dib), len(luces), len(uni), *amb)); tot = 0
    for p in paginas:
        o = io.BytesIO(); p.save(o, 'DDS', pixel_format='DXT5'); b = o.getvalue()[128:]; tot += len(b); f.write(struct.pack('<3I', p.width, p.height, len(b)) + b)
    for l in luces: f.write(struct.pack('<7f', *l))
    for u in uni: f.write(struct.pack('<2f', *u))
    for (od, g, x, y, offx, offy, z, w, h, ox, oy, rot, par, col, m, fx, fy, plano, ide, act) in dib:
        pag, X, Y, iw, ih, op = rec[tuple(g)]; alto = paginas[pag].height
        u0, v0, u1, v1 = X/TAM, Y/alto, (X+iw)/TAM, (Y+ih)/alto; a0, b0, a1, b1 = op
        if fx: u0, u1 = u1, u0; a0, a1 = 1-a1, 1-a0
        if fy: v0, v1 = v1, v0; b0, b1 = 1-b1, 1-b0
        if op[2] == 0 or col[3] < 1: a0 = b0 = a1 = b1 = 0
        c, s = math.cos(rot), math.sin(rot); esq = []
        for qx, qy in ((-ox, -oy), (w-ox, -oy), (-ox, h-oy), (w-ox, h-oy)): esq += [offx + qx*c - qy*s, offy + qx*s + qy*c - z*math.sqrt(3)/2]
        f.write(struct.pack('<28fII', x, y, par, z, *esq, u0, v0, u1, v1, a0, b0, a1, b1, *col, *m, od[2], pag, (1 if plano else 0) | od[0] << 8 | (0 if act else 1 << 16)))   # bit 16: inactivo (oculto hasta Activate)   # relleno = clave de orden; plano lleva la capa en el byte 2
    dibu = {q[18]: i for i, q in enumerate(dib)}
    f.write(b'COSA' + struct.pack('<I', len(cosas)))
    for (ide, nom, gr, x, y, z, act, tipo) in cosas:
        nb = nom.encode('utf-8')[:255]; f.write(struct.pack('<I3fiBB', ide, x, y, z, dibu.get(ide, -1), act, ('OBSTACLE', 'UNIT').index(tipo) if tipo in ('OBSTACLE', 'UNIT') else 2) + bytes([len(nb)]) + nb + bytes([len(gr)]))
        for g in gr: gb = g.encode('utf-8')[:255]; f.write(bytes([len(gb)]) + gb)
print('cosas', len(cosas), 'inactivas', sum(1 for c in cosas if not c[6]))
print('escena:', len(paginas), 'paginas,', round(tot/1e6, 1), 'MB de texturas,', len(rec), 'recortes, opacos', sum(1 for r in rec.values() if r[5][2]))

if len(sys.argv) > 5:          # vista previa en el PC, a 960x540
    cx, cy = float(sys.argv[6]), float(sys.argv[7]); amb = [mt['AmbientLightColor'][k] for k in 'XYZ']
    out = Image.new('RGBA', (960, 540), (0, 0, 0, 255)); n = 0
    for (_, g, x, y, offx, offy, z, w, h, ox, oy, rot, par, col, m, fx, fy, plano, ide, act) in dib:
        if not act: continue
        px, py = x + offx, y + offy
        X = 480 + ((x - cx)/par + (px - x)) * .5; Y = 270 + ((y - cy)/par + (py - y) - z*math.sqrt(3)/2) * .5
        R = math.hypot(w, h) * .5
        if X + R < 0 or Y + R < 0 or X - R > 960 or Y - R > 540: continue
        W, H = max(1, round(w/2)), max(1, round(h/2))
        if W > 6000 or H > 6000: continue
        s = IM[g[10]].crop((g[0], g[1], g[0]+g[2], g[1]+g[3]))
        if fx: s = s.transpose(Image.FLIP_LEFT_RIGHT)
        if fy: s = s.transpose(Image.FLIP_TOP_BOTTOM)
        P3 = (px, py*2, -z) if plano else (px, y*2, -z); lz = [(1-m[0]) + m[0]*c for c in amb]
        for (lx, ly, lzz, r, cr, cg, cb) in luces:
            dd = math.dist(P3, (lx, ly, lzz)) + 1e-3; at = ((r/(r+dd))**2 - .005)/.995
            nd = ((0, 0, -1) if plano else (0, 1, 0)); dt = sum(a*b for a, b in zip(nd, ((lx-P3[0])/dd, (ly-P3[1])/dd, (lzz-P3[2])/dd))) * m[2] + 1 - m[2]
            f = max(0, at*dt)*m[1]; lz = [lz[0]+cr*f, lz[1]+cg*f, lz[2]+cb*f]
        k = [lz[i]*col[i] for i in range(3)] + [col[3]]
        s = s.resize((W, H), Image.BILINEAR); s = Image.merge('RGBA', [c.point(lambda v, kk=kk: min(255, int(v*kk))) for c, kk in zip(s.split(), k)])
        ccx, ccy = W/2 - ox/2, H/2 - oy/2      # centro respecto al origen
        if rot:
            c, sn = math.cos(rot), math.sin(rot); ccx, ccy = ccx*c - ccy*sn, ccx*sn + ccy*c
            s = s.rotate(-math.degrees(rot), expand=True, resample=Image.BILINEAR)
        capa = Image.new('RGBA', out.size); capa.paste(s, (round(X + ccx - s.width/2), round(Y + ccy - s.height/2))); out = Image.alpha_composite(out, capa); n += 1
    out.convert('RGB').save(sys.argv[5]); print('vista', n, 'objetos')
