"""Convertidor (PC): animaciones de efectos y objetos (Game/Animations/*.xml + texturas de los paquetes de TU copia) que piden los guiones de un mapa.
Uso: python fx.py <Content> <mapa> <salida.bin> [escala, por defecto 0.67]
Salida 'TFX1': paginas DXT5 de 2048; animaciones con su tipo, tiempos, escala, opacidad, color, cadena (ChainTo) e hija (ChildAnimation),
y cada imagen como recorte de pagina + rectangulo respecto al ancla (en unidades del mundo)."""
import io, math, os, re, struct, sys
import xml.etree.ElementTree as ET
from PIL import Image, ImageChops
from paquetes import manifiestos, carga_atlas, limpia
C, MAPA, SAL = sys.argv[1:4]; ESC = float(sys.argv[4]) if len(sys.argv) > 4 else .67
A = {}
for f in os.listdir(C + '/Game/Animations'):
    if f.endswith('.xml'):
        try:
            for a in ET.fromstring(open(C + '/Game/Animations/' + f, encoding='utf-8-sig').read()).iter('Animation'): A.setdefault(a.get('Name'), a)
        except ET.ParseError as e: print('XML no valido', f, e)
def at(a, k, d=None):
    while a is not None:
        if a.get(k) is not None: return a.get(k)
        a = A.get(a.get('InheritFrom'))
    return d
def slides(a):
    while a is not None:
        s = [x for x in a if x.tag == 'Slide']
        if s or a.get('ClearSlides') == 'true': return s
        a = A.get(a.get('InheritFrom'))
    return []
# lo que piden los guiones del mapa (no las de Red: esas van con anims.py) y sus cadenas e hijas
gui = ''.join(open(C + '/Scripts/' + f, encoding='utf-8', errors='replace').read() for f in os.listdir(C + '/Scripts')
              if f.startswith(MAPA) or MAPA == 'Welcome01' and f.startswith('Welcome'))
pedidas = set()
for m in re.finditer(r'(PlayOverheadAnimation|PlayAnimation)\(\{([^}]*)\}', gui):
    n = re.search(r'Name\s*=\s*"([^"]+)"', m.group(2))
    if n and '"Player"' not in m.group(2) and n.group(1) in A: pedidas.add(n.group(1))
# las que los guiones pasan a sus propias funciones como argumento (Riser(50775, "CardCube", 50) -> PlayAnimation({ Name = riserAnimation }))
for m in re.finditer(r'\bRiser\(\s*\w+\s*,\s*"([^"]+)"', gui):
    if m.group(1) in A: pedidas.add(m.group(1))
# las de Crash() (PlayerWeapons.xml, Slam: StartFx y los Effect BackFx/FrontFx del aturdido)
# y las de Breach() (Snipe: Graphic SnipeProjectileA con su rastro, StartFx SnipeImpact)
for n in ['SlamFlash', 'DebuffBack', 'DebuffFront', 'SnipeProjectileA', 'SnipeProjectileTrailA', 'SnipeImpact']:
    if n in A: pedidas.add(n)
# unidades del mapa (Game/Units, con herencia): grafico (ojo/cuerpo), patas al andar, escala y altura
UD = {}
for fu in os.listdir(C + '/Game/Units'):
    if fu.endswith('.xml'):
        try:
            for x in ET.fromstring(open(C + '/Game/Units/' + fu, encoding='utf-8-sig').read()):
                if x.get('Name'): UD.setdefault(x.get('Name'), x)
        except ET.ParseError as e: print('XML no valido', fu, e)
def uat(n, k, sub=None, d=None):
    vistos = set()
    while n in UD and n not in vistos:
        vistos.add(n); x = UD[n]; y = x.find(sub) if sub else x
        if y is not None and y.get(k) is not None: return y.get(k)
        n = x.get('InheritFrom')
    return d
import json
# armas y proyectiles (Game/Weapons, con herencia; Weapon y Projectile van por separado porque comparten nombres)
WD, PD = {}, {}
for fw in os.listdir(C + '/Game/Weapons'):
    if fw.endswith('.xml'):
        try:
            for x in ET.fromstring(open(C + '/Game/Weapons/' + fw, encoding='utf-8-sig').read()):
                if x.get('Name'): (WD if x.tag == 'Weapon' else PD if x.tag == 'Projectile' else {}).setdefault(x.get('Name'), x)
        except ET.ParseError as e: print('XML no valido', fw, e)
# obstaculos (Game/Obstacles, con herencia): los que tienen vida (cubos del virus) y los huevos
OD = {}
for fo in os.listdir(C + '/Game/Obstacles'):
    if fo.endswith('.xml'):
        try:
            for x in ET.fromstring(open(C + '/Game/Obstacles/' + fo, encoding='utf-8-sig').read()):
                if x.get('Name'): OD.setdefault(x.get('Name'), x)
        except ET.ParseError as e: print('XML no valido', fo, e)
def hereda(D, n, k, sub=None, d=None):
    vistos = set()
    while n in D and n not in vistos:
        vistos.add(n); x = D[n]; y = x.find(sub) if sub else x
        if y is not None and y.get(k) is not None: return y.get(k)
        n = x.get('InheritFrom')
    return d
def uat(n, k, sub=None, d=None): return hereda(UD, n, k, sub, d)
def anim(n):           # nombre de animacion valido o ''
    return n if n and n != 'null' and n in A else ''
def moveAI(n, k, d):   # el ultimo MoveAI con ese dato (el de perseguir)
    vistos = set()
    while n in UD and n not in vistos:
        vistos.add(n); v = [m.get(k) for m in UD[n].findall('MoveAI') if m.get(k) is not None]
        if v: return v[-1]
        n = UD[n].get('InheritFrom')
    return d
huevos, obstaculos = {}, []
def huevo(nu):         # OnDeathWeapon -> su proyectil -> SpawnOnDetonate (el huevo)
    w = uat(nu, 'OnDeathWeapon')
    if not w or w == 'null': return ''
    pr = hereda(WD, w, 'Projectile'); h = hereda(PD, pr, 'SpawnOnDetonate') if pr else None
    if not h or h not in OD: return ''
    if h not in huevos:
        hn = hereda(OD, h, 'HatchName', 'Thing', '')
        huevos[h] = (h, anim(hereda(OD, h, 'Graphic', 'Thing')), anim(hereda(OD, h, 'ActivateGraphic', 'Thing')), float(hereda(OD, h, 'HatchTime', 'Thing', 0)), hn,
                     float(hereda(OD, h, 'Distance', 'Interact', 60)), anim(hereda(OD, h, 'UserFx', 'Interact')), anim(hereda(OD, h, 'DeathFx', 'Life')))
    return h
mapaT = json.load(open(f'{C}/Maps/{MAPA}.thing_text', encoding='utf-8-sig'))
nombresU = sorted({t['Name'] for t in mapaT if t.get('DataType') == 'UNIT' and t['Name'] != '_PlayerUnit'})
unidades, hechas = [], set()
while nombresU:
    nu = nombresU.pop(0)
    if nu in hechas: continue
    hechas.add(nu)
    gr = uat(nu, 'Graphic', 'Thing'); pa = uat(nu, 'WalkLegs')
    if not gr or gr not in A: faltan.append('unidad ' + nu); continue
    pa = pa if pa and pa != 'null' and pa in A else ''
    w = None
    vistos = set(); n = nu
    while n in UD and n not in vistos and w is None:
        vistos.add(n); e = UD[n].find('Weapon'); w = e.get('Name') if e is not None else None; n = UD[n].get('InheritFrom')
    pr = hereda(WD, w, 'Projectile') if w else None
    fw = lambda k, d: float(hereda(WD, w, k, None, d)) if w else 0.
    fp = lambda k, d: float(hereda(PD, pr, k, None, d)) if pr else 0.
    dano = fp('Damage', 0) or (fp('DamageLow', 0) + fp('DamageHigh', 0)) / 2
    hv = huevo(nu)
    if hv and huevos[hv][4] and huevos[hv][4] not in hechas: nombresU.append(huevos[hv][4])     # lo que nace del huevo
    extra = [anim(hereda(WD, w, 'Graphic')) if w else '', anim(uat(nu, 'HitGraphic', 'Life')), anim(uat(nu, 'DeathGraphic', 'Life')), anim(uat(nu, 'HatchGraphic', 'Thing')),
             anim(hereda(PD, pr, 'Graphic')) if pr else '', anim(hereda(WD, w, 'FireFx')) if w else '']
    num = [fw('ChargeTime', 0), fw('ClipSize', 1), fw('Cooldown', 0), fw('ReloadTime', 0), fw('WeaponRange', 0), dano, fp('Range', 0), fw('NumProjectiles', 1),
           float(moveAI(nu, 'SuccessDistance', 0)), float(uat(nu, 'VisionRange', None, 900)), float(uat(nu, 'RotationSpeed', None, 360))]
    unidades.append((nu, gr, pa, float(uat(nu, 'MinScale', 'Thing', 1)), float(uat(nu, 'OffsetZ', 'Thing', 0)), float(uat(nu, 'Health', 'Life', 0)), float(uat(nu, 'Speed', None, 0)), extra, num, hv))
    for g in [gr, pa] + extra:
        if g: pedidas.add(g)
    # arma al tocar el suelo (OnTouchdownWeapon, el salto del Demolisher): su grafico y el de la detonacion de su proyectil
    tw = uat(nu, 'OnTouchdownWeapon')
    if tw and tw != 'null':
        tp = hereda(WD, tw, 'Projectile')
        for g in [anim(hereda(WD, tw, 'Graphic')), anim(hereda(PD, tp, 'DetonateGraphic')) if tp else '']:
            if g: pedidas.add(g)
for h in huevos.values():
    for g in (h[1], h[2], h[6], h[7]):
        if g: pedidas.add(g)
# obstaculos del mapa que se pueden romper (Life con Health y sin Invulnerable)
for on in sorted({t['Name'] for t in mapaT if t.get('DataType') == 'OBSTACLE'}):
    hp = float(hereda(OD, on, 'Health', 'Life', 0) or 0)
    if hp <= 0 or hereda(OD, on, 'Invulnerable', 'Life', 'false') == 'true': continue
    cad, n = [], on
    while n in OD and n not in cad: cad.append(n); n = OD[n].get('InheritFrom')
    if '1_BaseVulnerableObstacle' not in cad: continue        # solo los que el original deja romper (no los cuerpos de la intro)
    pts = []
    vistos = set(); n = on
    while n in OD and n not in vistos and not pts:
        vistos.add(n); th = OD[n].find('Thing'); pts = [(float(p.get('X')), float(p.get('Y'))) for p in th.findall('Point')] if th is not None else []; n = OD[n].get('InheritFrom')
    radio = max((math.hypot(x, y) for x, y in pts), default=40)
    hit, muerte = anim(hereda(OD, on, 'HitFx', 'Life')), anim(hereda(OD, on, 'DeathGraphic', 'Life'))
    for g in (hit, muerte):
        if g: pedidas.add(g)
    obstaculos.append((on, hp, float(hereda(OD, on, 'HealthFractionRegen', 'Life', 0)), float(hereda(OD, on, 'RespawnTimeMin', 'Life', 0)), float(hereda(OD, on, 'RespawnTimeMax', 'Life', 0)), radio, hit, muerte))
# funciones de Red que se consiguen en el mapa (poderes.cpp): los graficos de su arma y de sus proyectiles (y de lo que sueltan al estallar)
for w in ('ClusterbombGP', 'Blink', 'Jumper', 'Hide'):
    pr = hereda(WD, w, 'Projectile'); prs = [pr] if pr else []
    if pr and hereda(PD, pr, 'SpawnOnDetonate') not in (None, 'null'): prs.append(hereda(PD, pr, 'SpawnOnDetonate'))
    efs = [e.get('BackFx') for e in WD[w].findall('Effect')]      # Hide: StealthCloudSpawner (HideStealth)
    for g in [anim(hereda(WD, w, 'FireFx'))] + [anim(e) for e in efs if e] + [anim(hereda(PD, q, k)) for q in prs for k in ('Graphic', 'DetonateGraphic', 'DissipateGraphic')]:
        if g: pedidas.add(g)
# resumen al acabar una pelea (CombatScripts: CombatEndPresentation): enemigos del mapa, marca y barra de experiencia; y la niebla de Mask()
for n in ['CombatOver_' + u for u in ('Suppressor', 'Speeder', 'Popper', 'Demolisher')] + ['CombatOver_Checkoff', 'CombatOver_XpPipFull', 'CombatOver_XpPipEmpty', 'StealthCloud', 'Terminal_FashionWeek01', 'Terminal_FashionWeek03', 'Terminal_MascotLogo01', 'Terminal_MascotLogo03']:
    if n in A: pedidas.add(n)
cola = list(pedidas)
while cola:
    n = cola.pop()
    for k in ('ChainTo', 'ChildAnimation'):
        h = at(A[n], k)
        if h and h != 'null' and h in A and h not in pedidas: pedidas.add(h); cola.append(h)
REC, DONDE = manifiestos(C)
TIPOS = {'BOOK': 0, 'SLIDE': 1, 'CONSTANT': 2}
anims, usados, faltan = [], set(), []
for n in sorted(pedidas):
    a = A[n]; t = at(a, 'Type', 'CONSTANT'); fp = limpia(at(a, 'FilePath', ''))
    if t not in TIPOS or not fp: faltan.append(n); continue
    nf = int(at(a, 'NumFrames', 1)) * max(1, int(at(a, 'NumAngles', 1)))
    if t == 'CONSTANT': imgs = [fp if fp in REC else fp + '0001' if fp + '0001' in REC else fp + '0000']
    else: imgs = [fp + '%04d' % (i + 1) for i in range(nf)]
    if not all(i in REC for i in imgs): faltan.append(n); continue
    usados |= {REC[i][10] for i in imgs}
    anims.append((n, a, t, imgs))
# flyers (FlyerSettings.xml) que arrancan los guiones del mapa: StartFlyers({ Name = ... })
FL = {}
for x in ET.fromstring(open(C + '/Game/FlyerSettings.xml', encoding='utf-8-sig').read()).iter('FlyerSettings'): FL[x.get('Name')] = x
flyers = []
for n in sorted(set(re.findall(r'StartFlyers\(\{[^}]*Name\s*=\s*"([^"]+)"', gui))):
    x = FL.get(n)
    if x is None: faltan.append('flyer ' + n); continue
    tex = []
    for t in x.iter('Texture'):
        p = limpia(t.get('Path', ''))
        if p in REC: tex.append((p, [float(t.get(k, 1)) for k in ('Red', 'Green', 'Blue')]))
    if not tex: faltan.append('flyer ' + n); continue
    usados |= {REC[p][10] for p, _ in tex}
    flyers.append((n, x, tex))
IM = carga_atlas(C, DONDE, usados)
# reempaquetado de los recortes en paginas de 2048 (como escena.py, sin el rectangulo opaco)
recs = {}
for _, _, _, imgs in anims:
    for i in imgs: recs.setdefault(i, None)
for _, _, tex in flyers:
    for p, _ in tex: recs.setdefault(p, None)
lista = []
for i in recs:
    g = REC[i]; im = IM[g[10]].crop((g[0], g[1], g[0] + g[2], g[1] + g[3]))
    im = im.resize((max(1, round(g[2] * ESC)), max(1, round(g[3] * ESC))), Image.BOX)
    r_, g_, b_, a_ = im.split(); im = Image.merge('RGBA', [ImageChops.multiply(c, a_) for c in (r_, g_, b_)] + [a_])   # alfa premultiplicada (la capa de interfaz mezcla asi)
    lista.append((i, im))
lista.sort(key=lambda t: -t[1].height); TAM = 2048; paginas = []; px = py = fila = TAM
for i, im in lista:
    w, h = (im.width + 7) & ~3, (im.height + 7) & ~3
    if px + w > TAM: px = 0; py += fila; fila = h
    if not paginas or py + h > TAM: paginas.append(Image.new('RGBA', (TAM, TAM))); px = py = 0; fila = h
    paginas[-1].paste(im, (px + 2, py + 2)); recs[i] = (len(paginas) - 1, px + 2, py + 2, im.width, im.height); px += w
if paginas: paginas[-1] = paginas[-1].crop((0, 0, TAM, min(TAM, (py + fila + 63) & ~63)))
f = lambda a, k, d: float(at(a, k, d))
with open(SAL, 'wb') as o:
    o.write(struct.pack('<4s2I', b'TFX1', len(paginas), len(anims)))
    for p in paginas:
        b = io.BytesIO(); p.save(b, 'DDS', pixel_format='DXT5'); d = b.getvalue()[128:]; o.write(struct.pack('<3I', p.width, p.height, len(d)) + d)
    for n, a, t, imgs in anims:
        nom = lambda s: (s if s and s != 'null' else '').encode()[:63]
        # tiempos: BOOK, una imagen por fotograma de 60 o repartidas en Duration/DurationFrames; SLIDE, DurationFrames de cada Slide; CONSTANT, Duration
        sl = [int(x.get('DurationFrames', 1)) for x in slides(a)] if t == 'SLIDE' else []
        dur = f(a, 'Duration', 0) or f(a, 'DurationFrames', 0) / 60
        cab = struct.pack('<64s64s64sBBBB12f', n.encode()[:63], nom(at(a, 'ChainTo')), nom(at(a, 'ChildAnimation')), TIPOS[t], at(a, 'Loop', 'false') == 'true',
                          max(1, int(at(a, 'NumAngles', 1))), 0,
                          f(a, 'DefaultScale', 1), f(a, 'OffsetX', 0), f(a, 'OffsetY', 0), dur, f(a, 'StartOpacity', f(a, 'Opacity', 1)), f(a, 'EndOpacity', f(a, 'Opacity', 1)),
                          f(a, 'StartScale', 1), f(a, 'EndScale', f(a, 'StartScale', 1)), f(a, 'Red', 1), f(a, 'Green', 1), f(a, 'Blue', 1), f(a, 'PlaySpeed', 1))
        o.write(cab + struct.pack('<2I', len(imgs), len(sl)) + struct.pack('<%dH' % len(sl), *sl))
        for i in imgs:
            g = REC[i]; pg, X, Y, w, h = recs[i]; al = paginas[pg].height
            ex, ey = g[8] or 1, g[9] or 1     # escala del atlas de 720p respecto al mundo; g[4:6] recorte de bordes (atlas), g[6:8] tamano original (mundo)
            x0 = g[4] * ex - f(a, 'OriginX', g[6] / 2); y0 = g[5] * ey - f(a, 'OriginY', g[7] / 2)   # como escena.py
            o.write(struct.pack('<I8f', pg, X / TAM, Y / al, (X + w) / TAM, (Y + h) / al, x0, y0, x0 + g[2] * ex, y0 + g[3] * ey))
    # 'FLY1': ajustes de cada flyer (RainComponent/Flyer), angulos ya en radianes; luego capas (opacidad, escala, velocidad) y texturas con su color
    # 'UNI2': tipos de unidad del mapa (y los que nacen de sus huevos): graficos, escala, altura, vida, velocidad; ataque, golpe, muerte, nacimiento, proyectil y fogonazo;
    # arma (carga, cargador, enfriamiento, recarga, alcance, dano por proyectil, alcance del proyectil, proyectiles), distancia a la que para, vision, giro; y su huevo
    o.write(b'UNI2' + struct.pack('<I', len(unidades)))
    for nu, gr, pa, es, oz, hp, ve, ex, num, hv in unidades:
        o.write(struct.pack('<64s64s64s4f', nu.encode()[:63], gr.encode()[:63], pa.encode()[:63], es, oz, hp, ve) + b''.join(struct.pack('<64s', x.encode()[:63]) for x in ex)
                + struct.pack('<11f', *num) + struct.pack('<64s', hv.encode()[:63]))
    # 'HUE1': huevos (grafico, aparicion, segundos hasta nacer, que nace, distancia para recogerlo, efecto al recogerlo, al nacer)
    o.write(b'HUE1' + struct.pack('<I', len(huevos)))
    for h, g, ga, t, hn, d, fx_, df in huevos.values(): o.write(struct.pack('<64s64s64sf64sf64s64s', h.encode()[:63], g.encode(), ga.encode(), t, hn.encode()[:63], d, fx_.encode(), df.encode()))
    # 'OBS1': obstaculos con vida (vida, regeneracion por s en fraccion, reaparicion min/max, radio, efecto al golpear, grafico al morir)
    o.write(b'OBS1' + struct.pack('<I', len(obstaculos)))
    for on, hp, rg, r0, r1, ra, hit, mu in obstaculos: o.write(struct.pack('<64s5f64s64s', on.encode()[:63], hp, rg, r0, r1, ra, hit.encode(), mu.encode()))
    # 'IAU1': la IA con la que empieza cada unidad del mapa (UseTargetAI, UseMoveAI, UseAttackAI); los guiones la encienden o apagan despues
    ias = [(t['Id'], (1 if t.get('UseTargetAI') else 0) | (2 if t.get('UseMoveAI') else 0) | (4 if t.get('UseAttackAI') else 0)) for t in mapaT if t.get('DataType') == 'UNIT' and t['Name'] != '_PlayerUnit']
    o.write(b'IAU1' + struct.pack('<I', len(ias)) + b''.join(struct.pack('<2I', *x) for x in ias))
    o.write(b'FLY1' + struct.pack('<I', len(flyers)))
    for n, x, tex in flyers:
        g = lambda k, d: float(x.get(k, d)); b = lambda k, d: (x.get(k, d) == 'true')
        capas = [(float(c.get('Opacity', 1)), float(c.get('Scale', 1)), float(c.get('Speed', 1))) for c in x.iter('Layer')] or [(1, 1, 1)]
        o.write(struct.pack('<64sI10f', n.encode()[:63], int(x.get('MaxFlyers', 1)), g('MinTimeBetweenSpawns', 0), g('Speed', 0), g('MinSpeed', 0), g('MaxSpeed', 0),
                            math.radians(g('MinAngle', 0)), math.radians(g('MaxAngle', 0)), math.radians(g('MinRotation', 0)), math.radians(g('MaxRotation', 0)), g('MinLifetime', 0), g('MaxLifetime', 0))
                + struct.pack('<2f', g('FadeInTime', 0), g('FadeOutTime', 1))
                + bytes([b('UseWorldLocation', 'false'), b('CameraWrap', 'true'), b('SpawnAtScreenEdges', 'true'), b('UseLightEffect', 'false'), b('RandomFlipHorizontal', 'false'), b('RandomFlipVertical', 'false'), 0, 0])
                + struct.pack('<2I', len(capas), len(tex)))
        for c in capas: o.write(struct.pack('<3f', *c))
        for p, col in tex:
            gg = REC[p]; pg, X, Y, w, h = recs[p]; al = paginas[pg].height; ex, ey = gg[8] or 1, gg[9] or 1
            x0 = gg[4] * ex - gg[6] / 2; y0 = gg[5] * ey - gg[7] / 2
            o.write(struct.pack('<I8f3f', pg, X / TAM, Y / al, (X + w) / TAM, (Y + h) / al, x0, y0, x0 + gg[2] * ex, y0 + gg[3] * ey, *col))
tam = os.path.getsize(SAL)
print(len(unidades), 'unidades,', len(huevos), 'huevos,', len(obstaculos), 'obstaculos con vida,', len(anims), 'animaciones,', len(flyers), 'flyers,', len(recs), 'imagenes,', len(paginas), 'paginas, %.1f MB' % (tam / 1e6), '; sin datos:', faltan)
