"""Convertidor (PC): animaciones de efectos y objetos (Game/Animations/*.xml + texturas de los paquetes de TU copia) que piden los guiones de un mapa.
Uso: python fx.py <Content> <mapa> <salida.bin> [escala, por defecto 0.67]     (mapa Golpes: solo los efectos de los golpes, comunes a todos los mapas)
Salida 'TFX1': paginas DXT5 de 2048; animaciones con su tipo, tiempos, escala, opacidad, color, cadena (ChainTo) e hija (ChildAnimation),
y cada imagen como recorte de pagina + rectangulo respecto al ancla (en unidades del mundo)."""
import io, math, os, re, struct, sys
import xml.etree.ElementTree as ET
from PIL import Image, ImageChops
from paquetes import manifiestos, carga_atlas, limpia
C, MAPA, SAL = sys.argv[1:4]; GOLPES = MAPA == 'Golpes'; MAPA = 'Fairview01' if GOLPES else MAPA; ESC = float(sys.argv[4]) if len(sys.argv) > 4 else .67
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
if MAPA == 'Welcome01':
    gui = ''.join(open(C + '/Scripts/' + f, encoding='utf-8', errors='replace').read() for f in os.listdir(C + '/Scripts')
                  if f.startswith(MAPA) or MAPA == 'Welcome01' and f.startswith('Welcome'))
else:
    from importes import texto; gui = texto(C, MAPA)
faltan = []
pedidas = set()
for m in re.finditer(r'(PlayOverheadAnimation|PlayAnimation)\s*\(\s*\{([^}]*)\}', gui):
    n = re.search(r'Name\s*=\s*"([^"]+)"', m.group(2))
    if n and '"Player"' not in m.group(2) and n.group(1) in A: pedidas.add(n.group(1))
# las que los guiones pasan a sus propias funciones como argumento (Riser(50775, "CardCube", 50) -> PlayAnimation({ Name = riserAnimation }))
for m in re.finditer(r'\bRiser\(\s*\w+\s*,\s*"([^"]+)"', gui):
    if m.group(1) in A: pedidas.add(m.group(1))
if re.search(r'(?<!function )\bTrace(Ready|Integrate)\(', gui.replace('function TraceReady', '').replace('function TraceIntegrate', '')): pedidas.add('CardCube')      # el cubo de datos que entra en el Transistor
# las de Crash() (PlayerWeapons.xml, Slam: StartFx y los Effect BackFx/FrontFx del aturdido)
# y las de Breach() (Snipe: Graphic SnipeProjectileA con su rastro, StartFx SnipeImpact)
for n in ['SlamFlash', 'DebuffBack', 'DebuffFront', 'SnipeProjectileA', 'SnipeProjectileTrailA', 'SnipeImpact', 'ChargeSword', 'SnipeProjectileTrailB',
          'SlamProjectileA', 'SlamProjectileTrail', 'SlamProjectileTrailB']:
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
# cuerpos que en el original son un video (VideoTexture) y no imagenes sueltas: aqui van sin imagenes y con el nombre de su .vta ('VID1')
VIDEOS = {'FlusherIdle', 'FlusherRun', 'FlusherAttack', 'HaunterHealerIdle', 'HaunterAttack', 'HaunterWalk', 'HaunterDash', 'HaunterGlitch', 'HaunterProjectile', 'HaunterHeadCloaker', 'HaunterHead', 'HaunterHeadMover', 'HaunterHeadShooter', 'SybilIdle', 'SybilAttack', 'SybilCrawl', 'BerserkerTransition', 'MonsterAttackVertical', 'MonsterAttackVerticalOut', 'MonsterAttackWall', 'MonsterTail', 'MonsterHeadDeath', 'RoyceBotIdle', 'SwordPlug', 'SwordPlugFx', 'RoyceIdle', 'RoyceRun', 'RoyceAttack', 'RoyceQuickAttack', 'RoyceBlink', 'RoycePowerLost', 'RoyceDeath', 'ImprintStatueA', 'ImprintStatueB', 'ImprintStatueCube', 'Logo'}
def huevoDe(h):
    if h not in huevos:
        conI, n, vis = False, h, set()
        while n in OD and n not in vis: vis.add(n); conI = conI or OD[n].find('Interact') is not None; n = OD[n].get('InheritFrom')
        huevos[h] = (h, anim(hereda(OD, h, 'Graphic', 'Thing')), anim(hereda(OD, h, 'ActivateGraphic', 'Thing')), float(hereda(OD, h, 'HatchTime', 'Thing', 0)), hereda(OD, h, 'HatchName', 'Thing', '').replace('null', ''),
                     float(hereda(OD, h, 'Distance', 'Interact', 60)) if conI else -1, anim(hereda(OD, h, 'UserFx', 'Interact')), anim(hereda(OD, h, 'DeathFx', 'Life')))      # -1: no se puede recoger (los de los jefes)
def huevo(nu):         # OnDeathWeapon -> su proyectil -> SpawnOnDetonate (el huevo)
    w = uat(nu, 'OnDeathWeapon')
    if not w or w == 'null': return ''
    pr = hereda(WD, w, 'Projectile'); h = hereda(PD, pr, 'SpawnOnDetonate') if pr else None
    if not h or h not in OD: return ''
    huevoDe(h); return h
mapaT = json.load(open(f'{C}/Maps/{MAPA}.thing_text', encoding='utf-8-sig'))
nombresU = sorted({t['Name'] for t in mapaT if t.get('DataType') == 'UNIT' and t['Name'] != '_PlayerUnit'} | {n for m in re.findall(r'\["ExtraTypes"\]\s*=\s*\{([^}]*)\}', gui) for n in re.findall(r'"(\w+)"', m) if n in UD})      # y las que invoca el Summoner (Extras de los guiones)
for on in sorted({t['Name'] for t in mapaT if t.get('DataType') == 'OBSTACLE'}):      # huevos puestos en el mapa: los saca el guion con Activate (Elevators01, Monster01)
    if hereda(OD, on, 'HatchType', 'Thing') == 'UNIT' and hereda(OD, on, 'HatchName', 'Thing') in UD: huevoDe(on); nombresU.append(hereda(OD, on, 'HatchName', 'Thing'))
if MAPA.startswith('Sandbox') and os.path.exists(f'{C}/Scripts/{MAPA}.scripts'):      # los retos sacan a sus enemigos con SpawnUnit: los nombra el guion del propio mapa
    suyo = re.sub(r'--.*', '', open(f'{C}/Scripts/{MAPA}.scripts', encoding='utf-8-sig', errors='replace').read())
    nombresU += sorted({n for n in re.findall(r'\b(?:Enemy)?Name"?\]?\s*=\s*"(\w+)"', suyo) if n in UD and 'Player' not in n and n != 'InvisibleTarget' and n not in nombresU})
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
    if pr and anim(hereda(PD, pr, 'DetonateGraphic')): pedidas.add(anim(hereda(PD, pr, 'DetonateGraphic')))
    num = [fw('ChargeTime', 0), fw('ClipSize', 1), fw('Cooldown', 0), fw('ReloadTime', 0), fw('WeaponRange', 0), dano, fp('Range', 0), fw('NumProjectiles', 1),
           float(moveAI(nu, 'SuccessDistance', 0)), float(uat(nu, 'VisionRange', None, 900)), float(uat(nu, 'RotationSpeed', None, 360))]
    unidades.append((nu, gr, pa, next((t.get('Scale', 1) for t in mapaT if nu.startswith('Monster') and t['Name'] == nu), 0) or float(uat(nu, 'MinScale', 'Thing', 0) or uat(nu, 'Scale', 'Thing', 1)), float(uat(nu, 'OffsetZ', 'Thing', 0)), float(uat(nu, 'Health', 'Life', 0)), float(uat(nu, 'Speed', None, 0)), extra, num, hv))
    for g in [gr, pa] + extra:
        if g: pedidas.add(g)
    # cuerpo de video: tambien el de cargar, el de volver y el de aparecer; y lo que suelta al nacer (OnSpawnWeapon)
    if at(A[gr], 'VideoTexture') in VIDEOS:
        for g in [anim(hereda(WD, w, 'ChargeGraphic')) if w else '', anim(hereda(WD, w, 'IdleGraphic')) if w else '', anim(uat(nu, 'PhaseInGraphic'))]:
            if g: pedidas.add(g)
        sw = uat(nu, 'OnSpawnWeapon'); sp = hereda(WD, sw, 'Projectile') if sw else None; sh = hereda(PD, sp, 'SpawnOnDetonate') if sp else None
        if sh in OD:
            huevoDe(sh)
            if huevos[sh][4]: nombresU.append(huevos[sh][4])
    # Haunter: cabeza (y su humo), andar, niebla del sigilo y lo que suelta (el Haunt); del Haunt, aparecer y el estallido de su arma al morir
    if nu.startswith('Haunt'):
        so = hereda(PD, pr, 'SpawnOnDetonate') if pr else None; ex = hereda(WD, uat(nu, 'OnDeathWeapon'), 'Projectile') if nu == 'Haunt' else None
        for g in [anim(uat(nu, 'WeaponTrackingAnimation')), anim(uat(nu, 'MoveGraphic')), anim(uat(nu, 'ActivateGraphic')), anim(hereda(PD, ex, 'DetonateGraphic')) if ex else ''] + (['StealthCloudHaunter'] if nu == 'HaunterCloaker' else ['HaunterDash'] if nu == 'HaunterMover' else []):
            if g: pedidas.add(g)
        if so in UD and so not in hechas: nombresU.append(so)
    # Royce (royce.cpp): su cuerpo en cada momento, sus avisos y, de cada funcion, lo que se ve al cargarla, al soltarla y al estallar
    if nu == 'Royce':
        pedidas.update(g for g in ('RoyceIdleTemp', 'RoyceRunTemp', 'RoycePowerLost', 'RoyceDeath', 'RoyceReloading', 'RoyceReloadComplete', 'PlayerOnHitLonger', 'OrbUpgradeDamageFieldFX', 'LoadBombLoop', 'ArcSpawner') if g in A)
        for x in [w_ for w_ in WD if re.match(r'Royce(Slam|Snipe|SnipeOrb|Orb|Blink|Jumper|Tracker|Hide|ClusterbombGP|Bomb|BombExplode)$', w_)]:
            q = hereda(WD, x, 'Projectile')
            for g in [anim(hereda(WD, x, k)) for k in ('ChargeGraphic', 'Graphic', 'ChargeFx', 'FireFx')] + [anim(hereda(PD, q, k)) for k in ('Graphic', 'StartFx', 'DetonateGraphic', 'DissipateGraphic')]:
                if g: pedidas.add(g)
    if nu == 'Demolisher' and 'HookTrail' in A: pedidas.add('HookTrail')      # su gancho (jefe.cpp)
    # la espina (Monster01): el arma al caer (la cola clavada) y lo que suelta el golpe; la cabeza: cargar, disparar, su rayo y el aliento que deja huevos
    if nu.startswith('Monster'):
        lsw = uat(nu, 'LastStandWeapon'); extraW = [x for x in (w, uat(nu, 'OnTouchdownWeapon'), lsw) if x and x != 'null']; prs = []
        for x in extraW:
            for k in ('Graphic', 'ChargeGraphic', 'IdleGraphic', 'FireFx', 'ChargeFx'):
                if anim(hereda(WD, x, k)): pedidas.add(anim(hereda(WD, x, k)))
            if hereda(WD, x, 'Projectile'): prs.append(hereda(WD, x, 'Projectile'))
        while prs:
            q = prs.pop(); so = hereda(PD, q, 'SpawnOnDetonate')
            for k in ('Graphic', 'StartFx', 'StartFx2', 'DetonateGraphic'):
                if anim(hereda(PD, q, k)): pedidas.add(anim(hereda(PD, q, k)))
            if so in PD: prs.append(so)
            elif so in OD: huevoDe(so); nombresU += [huevos[so][4]] if huevos[so][4] else []
        for g in ('MonsterTail', 'MonsterTorsoDead', 'MonsterHeadDeath'):
            if g in A: pedidas.add(g)
    # arma al morir de la bomba (BombExplode): mecha y estallido
    dw = uat(nu, 'OnDeathWeapon')
    if nu.startswith('BombUnit') and dw and dw != 'null':
        dp = hereda(WD, dw, 'Projectile')
        for k in ('TrippedGraphic', 'DetonateGraphic'):
            if dp and anim(hereda(PD, dp, k)): pedidas.add(anim(hereda(PD, dp, k)))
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
for n in ['CombatOver_' + u for u in sorted({'Sybil' if u[0].startswith('Berserker') else re.sub(r'Level\d$', '', u[0]) for u in unidades} | {'Suppressor', 'Speeder', 'Popper', 'Demolisher'})] + [anim(uat(u[0], 'DeathFx', 'Life')) for u in unidades if u[0] == 'Summoner'] + (['ZonerFlashFlare', 'ZonerDodge'] if any(u[0].startswith('Zoner') for u in unidades) else []) + ['CombatOver_Checkoff', 'CombatOver_XpPipFull', 'CombatOver_XpPipEmpty', 'StealthCloud', 'Terminal_FashionWeek01', 'Terminal_FashionWeek03', 'Terminal_MascotLogo01', 'Terminal_MascotLogo03']:
    if n in A: pedidas.add(n)
def vacio(n):          # sin dibujo propio: solo hace nacer su VisualFx, y lleva el de ese
    fp = limpia(at(A[n], 'FilePath', '')); return fp in ('blank', 'blank_invisible') and anim(at(A[n], 'VisualFx')) and n.startswith('Monster')
if GOLPES:             # ImpactGraphic y CriticalFx de los proyectiles (Weapons.xml), y OnTouchdownFxAnim de las unidades con su VisualFx
    pedidas = {'EnemyDeathSplatter', 'EnemyDeathLight', 'VirusOnHit', 'VirusCritRings', 'UppercutLandSmoke', 'UppercutLand'} | {n for n in ('PingProjectile PingMuzzle HookTrail HookTrailEnd HookMuzzleFlare WormProjectile ArcPoison SummonChargeGlow FlusherIdle FlusherRun FlusherAttack EggShield EggLegsCorrupt EggPickupCorrupt CharmCharge CharmProjectile CharmChargeRelease HealAoECharge HealAoE LoadBomb LoadBombChargeGather LoadBombTripped LoadBombDetonate OrbProjectileD OrbProjectileDCharge UppercutPillar VoidCharge VoidFuse VoidBlast SummonChargeSpawner FlusherIdle FlusherRun FlusherAttack').split() if n in A}; unidades, huevos, obstaculos, mapaT, gui, faltan = [], {}, [], [], '', []
cola = list(pedidas)
while cola:
    n = cola.pop()
    for k in ('ChainTo', 'ChildAnimation') + (('VisualFx',) if at(A[n], 'VideoTexture') in VIDEOS and not n.startswith('Haunter') else ()):
        h = at(A[n], k)
        if h and h != 'null' and h in A and h not in pedidas: pedidas.add(h); cola.append(h)
if MAPA == 'Farewell01': pedidas |= {'ImprintStatueA', 'ImprintStatueB', 'ImprintCube', 'LogoAnimation'}      # los bloques que se borran y el logo del final
if MAPA == 'SandboxShowdown01':      # la copia oscura: el cuerpo de Red, con los videos que ya se convierten para ella
    VIDEOS |= {'MuseIdle', 'MuseRun', 'MuseAttack', 'MuseQuickAttack', 'MuseSustainedAttack', 'MusePostAttackDisable', 'MuseSummon', 'MuseUppercut', 'MusePowerLost', 'MuseBlink'}
    pedidas |= {'MuseIdle', 'MuseRun', 'MuseCharge', 'MuseFire', 'MuseQuickAttack', 'MuseQuickCast', 'MuseQuickCastCharge', 'MuseBlinkFireFast', 'MuseSustainedFireFast', 'MusePostAttackDisable', 'MuseFloatingAttack', 'MuseFloatingCharge', 'MuseUppercutCharge', 'MuseUppercutFire', 'MuseQuickAttackLongerCharge', 'MuseQuickAttackLongerFire', 'MuseSummonCharge', 'MuseSummonFire', 'MusePowerLost'}
REC, DONDE = manifiestos(C)
TIPOS = {'BOOK': 0, 'SLIDE': 1, 'CONSTANT': 2}
anims, usados = [], set(); ANGULOS, PEQUE = {}, set()      # direcciones que quedan de las reducidas; imagenes que se guardan a menos tamano
for n in sorted(pedidas):
    a = A[at(A[n], 'VisualFx')] if vacio(n) else A[n]; t = at(a, 'Type', 'CONSTANT'); fp = limpia(at(a, 'FilePath', ''))
    if t not in TIPOS or not fp: faltan.append(n); continue
    if at(a, 'VideoTexture') in VIDEOS: anims.append((n, a, t, [])); continue
    nf = int(at(a, 'NumFrames', 1)) * max(1, int(at(a, 'NumAngles', 1)))
    if t == 'CONSTANT': imgs = [fp if fp in REC else fp + '0001' if fp + '0001' in REC else fp + '0000']
    else: imgs = [fp + '%04d' % (i + 1) for i in range(nf)]
    # cuerpos con solo parte de sus direcciones (MinValidAngle, MaxValidAngle): una de cada dos; las que no existen, la de InvalidAngleDefault
    if t == 'BOOK' and int(at(a, 'NumAngles', 1)) >= 128 and int(at(a, 'InvalidAngleDefault', at(a, 'NumAngles')) if 'Torso' in n else at(a, 'InvalidAngleDefault', 0)):
        hay = [i for i in range(0, nf, 2) if imgs[i] in REC]; base = 3 * nf // 4
        if hay: imgs = [imgs[min(hay, key=lambda j: abs(j - (i if i in hay else base)))] for i in range(0, nf, 2)]; ANGULOS[n] = nf // 2; PEQUE.update(imgs)
    if not imgs or not all(i in REC for i in imgs): faltan.append(n); continue
    usados |= {REC[i][10] for i in imgs}
    anims.append((n, a, t, imgs))
# flyers (FlyerSettings.xml) que arrancan los guiones del mapa: StartFlyers({ Name = ... })
FL = {}
for x in ET.fromstring(open(C + '/Game/FlyerSettings.xml', encoding='utf-8-sig').read()).iter('FlyerSettings'): FL[x.get('Name')] = x
flyers = []
for n in sorted(set(re.findall(r'StartFlyers\s*\(\s*\{[^}]*Name\s*=\s*"([^"]+)"', gui) + re.findall(r'sceneFlyers\s*=\s*"([^"]+)"', gui))):      # tambien los que van en la tabla de la escena (world_scripts)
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
    e = ESC * (.6 if i in PEQUE else 1); im = im.resize((max(1, round(g[2] * e)), max(1, round(g[3] * e))), Image.BOX)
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
        sl = [min(65535, int(x.get('DurationFrames', 1))) for x in slides(a)] if t == 'SLIDE' else []
        dur = f(a, 'Duration', 0) or f(a, 'DurationFrames', 0) / 60 or (f(a, 'RandomDurationMin', 0) + f(a, 'RandomDurationMax', 0)) / 2      # al azar: la media
        # compuertas de la Cuna: color de Start/End (la media) y opacidad por Opacity (APROXIMADO); LoopFramesOnly: solo se repiten las imagenes, la animacion acaba
        cuna = n.startswith('CradleGate'); co = {k: f(a, k, (f(a, 'Start' + k, 1) + f(a, 'End' + k, 1)) / 2 if cuna else 1) for k in ('Red', 'Green', 'Blue')}
        kop = f(a, 'Opacity', 1) if cuna and at(a, 'StartOpacity') is not None else 1
        # la espada enchufada: su desplazamiento va con la escala de la pieza que la recibe (UseAttachedScale=false: la imagen, no)
        kd = next((t['Scale'] for t in mapaT if t['Name'] == 'FairviewCradle01B'), 1) if n.startswith('SwordPlug') else 1
        cab = struct.pack('<64s64s64sBBBB12f', n.encode()[:63], nom(at(a, 'ChainTo')), nom(at(a, 'ChildAnimation') if at(a, 'ChildAnimation') not in (None, 'null') or imgs or not at(a, 'VideoTexture') in VIDEOS else at(A.get(at(a, 'VisualFx')), 'ChildAnimation')), TIPOS[t], 1 if (at(a, 'Loop', 'false') == 'true' or n == 'RoyceIdleTemp') and not (cuna and at(a, 'LoopFramesOnly') == 'true') else 2 if at(a, 'HoldLastFrame', 'false') == 'true' or n in ('MonsterTail', 'MonsterTailEmbedded', 'MonsterTailReturnToIdle', 'MonsterHeadDeath2') else 0,
                          ANGULOS.get(n, max(1, int(at(a, 'NumAngles', 1)))), at(a, 'PlayBackwards', 'false') == 'true',
                          f(a, 'DefaultScale', 1), f(a, 'OffsetX', 0) * kd, f(a, 'OffsetY', 0) * kd, dur, f(a, 'StartOpacity', f(a, 'Opacity', 1)) * kop, f(a, 'EndOpacity', f(a, 'Opacity', 1)) * kop,
                          f(a, 'StartScale', 1), f(a, 'EndScale', f(a, 'StartScale', 1)), co['Red'], co['Green'], co['Blue'], f(a, 'PlaySpeed', 1))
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
    # 'VID1': animaciones cuyo cuerpo es un video: nombre, video, imagenes por direccion y altura (OffsetZ)
    vs = [(n, at(a, 'VideoTexture'), len(slides(a)) if t == 'SLIDE' else int(at(a, 'NumFrames', 1)), f(a, 'OffsetZ', 0)) for n, a, t, imgs in anims if not imgs]
    if vs: o.write(b'VID1' + struct.pack('<I', len(vs)) + b''.join(struct.pack('<64s64sIf', n.encode(), v.encode(), k, z) for n, v, k, z in vs))
    # 'CUE1': donde queda el cuello en cada imagen del video (FrameData/*.sga, JSON): ahi va la cabeza del Haunter
    import json; cu = [v for v in sorted({v for _, v, _, _ in vs}) if v.startswith('Haunter') and os.path.exists(C + '/Game/Animations/FrameData/' + v + '.sga')]
    if cu: o.write(b'CUE1' + struct.pack('<I', len(cu)))
    for v in cu:
        fr = json.load(open(C + '/Game/Animations/FrameData/' + v + '.sga'))['Frames']; o.write(struct.pack('<64sI', v.encode(), len(fr)) + b''.join(struct.pack('<2h', round(q['X'] * 1e4), round(q['Y'] * 1e4)) for q in fr))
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
