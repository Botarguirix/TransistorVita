"""Convertidor (PC): sonidos de un mapa desde los bancos FMOD de TU copia, sin recodificar (fsb2ogg).
Uso: python sonidos.py <Content> <fsb2ogg.exe> <salida> <mapa>
Saca: las voces VO/<mapa>_*, la musica y el ambiente que piden sus guiones. Escribe <salida>/Sonidos.txt:
  evento archivo [archivo...]   (Music/MainTheme -> sus pistas MainThemeMUSIC, MainThemeDRUMS... sonando juntas)"""
import os, re, struct, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
from fsb import fsb
C, exe, sal, mapa = sys.argv[1:5]
B = C + '/Audio/AudenFMOD/Build/Desktop/'
gui = ''.join(open(C + '/Scripts/' + f, encoding='utf-8', errors='replace').read() for f in os.listdir(C + '/Scripts')
              if f.startswith(mapa) or mapa == 'Welcome01' and (f.startswith('WelcomeIntroduction') or f.startswith('WelcomeAudio')))
pedidos = set(m.strip('/') for m in re.findall(r'Play(?:Music|Ambience)\(\{\s*Name\s*=\s*"([^"]+)"', gui))
os.makedirs(sal, exist_ok=True)
eventos, tareas = {}, []
def banco(f):
    p = B + f; d = open(p, 'rb').read(); q = d.find(b'FSB5')
    _, _, hs, nt, _, _ = struct.unpack('<6I', d[q + 4:q + 28]); return p, q + 60 + hs + nt, fsb(p)
for f in ['AudenFMOD_Music.bank', 'AudenFMOD_Ambience.bank']:
    p, ini, L = banco(f)
    for ev in pedidos:
        n = ev.split('/')[-1]
        # la pista con el mismo nombre, o las que empiezan por el nombre y siguen en mayusculas (capas de la misma musica)
        ok = [x for x in L if x[6] == n] or [x for x in L if x[6].startswith(n) and re.fullmatch(r'[A-Z]+', x[6][len(n):])]
        if not ok and '_' in n:          # MainTheme_MC: las capas de MainTheme y la que dice 'forMC'
            b, v = n.rsplit('_', 1); ok = [x for x in L if x[6].startswith(b) and (re.fullmatch(r'[A-Z]+', x[6][len(b):]) or x[6].endswith('for' + v))]
        if ok: eventos[ev] = [x[6] for x in ok]; tareas += [(p, ini, x) for x in ok]
# efectos: eventos FMOD por nombre; las variantes numeradas (Footsteps_Concrete_1, _2...) se eligen al azar al sonar ('?')
GEN = ('Standard', 'Combat', 'UI', 'Camera', 'Terminal', 'PlayerProgress', 'Focus')
gui2 = gui + ''.join(open(C + '/Scripts/' + f, encoding='utf-8', errors='replace').read() for f in os.listdir(C + '/Scripts') if f.startswith(GEN))
efx = set(m.strip('/') for m in re.findall(r'PlaySound\(\{\s*Name\s*=\s*"([^"]+)"', gui2))
# combate (hito 4): los que piden las armas, unidades y obstaculos de la primera pelea en sus XML (PlayerWeapons Slam, Suppressor, PlayerUnits, Virus, Eggs)
efx |= {'SFX/Menu Sounds/PowerToggleNEW', 'SFX/Player Sounds/Weapon_Slam_Charge', 'SFX/Player Sounds/Weapon_Slam_Fire2', 'SFX/Player Sounds/Vocalizations/Muse_Attack_Light', 'SFX/Player Sounds/Vocalizations/Muse_Attack_Pull',
        'SFX/Player Sounds/GroundSlamAlt', 'SFX/Player Sounds/PlayerOnHit2', 'SFX/Player Sounds/PlayerOnHitBeam',
        'SFX/Enemy Sounds/Suppressor/SuppressorOnHit', 'SFX/Enemy Sounds/Suppressor/SuppressorDeath', 'SFX/Enemy Sounds/Suppressor/SuppressorCharge',
        'SFX/Enemy Sounds/Suppressor/SuppressorAttackLoop', 'SFX/Enemy Sounds/Suppressor/SuppressorSight', 'SFX/Enemy Sounds/Suppressor/SuppressorOnSpawn',
        'SFX/Enemy Sounds/Suppressor/SupressorFootsteps', 'SFX/Enemy Sounds/VirusColumnOnHit', 'SFX/Enemy Sounds/VirusColumnDestroy', 'SFX/Enemy Sounds/VirusColumnSpawnLarge',
        'SFX/Enemy Sounds/EggPhaseIn', 'SFX/Enemy Sounds/EggPreHatchAlt', 'SFX/Enemy Sounds/EggHatchAlt', 'SFX/Enemy Sounds/EggCollect2', 'SFX/Enemy Sounds/EnemyDeathAlt',
        'SFX/Player Sounds/FocusBegin', 'SFX/Player Sounds/FocusMoveAlt', 'SFX/Player Sounds/FocusAction', 'SFX/Player Sounds/FocusUndoAlt', 'SFX/Player Sounds/CannotFocus', 'SFX/Player Sounds/FocusRecovery', 'SFX/Player Sounds/FocusExecute', 'SFX/Player Sounds/Weapon_Snipe_Fire', 'SFX/Player Sounds/Weapon_Snipe_Charge', 'SFX/Player Sounds/FocusReady'}   # Turn() (hito 5)
# IA por datos (iadatos.cpp): los sonidos de las unidades que ya se mueven por datos, de sus armas y proyectiles (datos/hud/IA.txt, de ia.py)
IA_TIPOS = ('Speeder', 'Popper', 'Demolisher')
try:
    ia = [l.split() for l in open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'datos/hud/IA.txt'), encoding='utf-8')]
    uni, armas, proys, act = {}, set(), set(), None
    for l in ia:
        if not l: continue
        if l[0] == 'U': act = l[1] if l[1].startswith(IA_TIPOS) else None
        if l[0] in 'UT' and act: uni.setdefault(act, []).extend(l[2 if l[0] == 'U' else 1:])
        if l[0] == 'W' and act: armas |= set(l[1:])
    for l in ia:
        if l and l[0] == 'X' and l[1] in armas:
            for kv in l[2:]:
                k, _, v = kv.partition('=')
                if k in ('Projectile',): proys.add(v)
                if k == 'OnDeathWeapon': armas.add(v)
    for u in uni.values(): armas |= {kv.partition('=')[2] for kv in u if kv.startswith(('OnDeathWeapon=', 'OnTouchdownWeapon=', 'CollisionWeapon='))}
    armas |= {'ClusterbombGP', 'Blink', 'Jumper', 'Hide'}            # funciones de Red que se consiguen en el mapa (poderes.cpp)
    for l in ia:
        if l and l[0] == 'X' and l[1] in armas: proys |= {kv.partition('=')[2] for kv in l[2:] if kv.startswith('Projectile=')}
    for l in ia:
        if l and l[0] == 'P' and l[1] in set(proys): proys |= {kv.partition('=')[2] for kv in l[2:] if kv.startswith('SpawnOnDetonate=')}
    vals = [kv for u in uni.values() for kv in u] + [kv for l in ia if l and ((l[0] in 'XF' and l[1] in armas) or (l[0] == 'P' and l[1] in proys)) for kv in l[2:]]
    efx |= {v.replace('|', ' ').strip('/') for k, _, v in (kv.partition('=') for kv in vals) if 'Sound' in k and v.replace('|', ' ').strip('/').startswith('SFX/')}
except FileNotFoundError: pass
p, ini, L = banco('AudenFMOD_Sounds.bank')
norma = lambda t: re.sub(r'[_ ]', '', t.lower())
sinEfecto = []
for ev in efx:
    n = norma(ev.split('/')[-1])
    ok = [x for x in L if norma(x[6]) == n] or [x for x in L if norma(x[6]).startswith(n) and re.fullmatch(r'\d+[a-z]?|[a-z]', norma(x[6])[len(n):])]
    if ok: eventos[ev] = (['?'] if len(ok) > 1 else []) + [x[6] for x in ok]; tareas += [(p, ini, x) for x in ok]
    else: sinEfecto.append(ev)
# combate: eventos cuyo nombre no se parece al de sus muestras; equivalencia a mano con la muestra mas parecida (APROXIMADO: sin las tablas internas de FMOD)
ALIAS = {'SFX/Menu Sounds/PanelSlideIn': ['PanelSlide'], 'SFX/Player Sounds/Weapon_Slam_Charge': ['SlamCharge'], 'SFX/Player Sounds/Weapon_Slam_Fire2': ['SlamAttack'], 'SFX/Player Sounds/SlamHit': ['SlamAttackHit'],
         'SFX/Player Sounds/PlayerOnHit2': ['PlayerOnHit_A', 'PlayerOnHit_B', 'PlayerOnHit_C', 'PlayerOnHit_D', 'PlayerOnHit_E'],
         'SFX/Enemy Sounds/Suppressor/SuppressorAttackLoop': ['SuppressorAttack_LP'], 'SFX/Enemy Sounds/Suppressor/SuppressorDeath': ['EnemyDeathExplo_A', 'EnemyDeathExplo_B', 'EnemyDeathExplo_C'],
         'SFX/Enemy Sounds/EggHatchAlt': ['EggHatch', 'EggHatch2'], 'SFX/Enemy Sounds/EggPreHatchAlt': ['EggPreHatch'], 'SFX/Enemy Sounds/EggPhaseIn': ['EggSpawn_A', 'EggSpawn_B', 'EggSpawn_C'],
         'SFX/Enemy Sounds/VirusColumnSpawnLarge': ['VirusColumnSpawn'],
         'SFX/Enemy Sounds/Popper/PopperFire': ['PopperAttack_A', 'PopperAttack_B', 'PopperAttack_C', 'PopperAttack_D', 'PopperAttack_E', 'PopperAttack_F'],
         'SFX/Enemy Sounds/Popper/PopperTargetSighted': ['PopperOnTargetSighted', 'PopperOnTargetSighted2', 'PopperOnTargetSighted3', 'PopperOnTargetSighted4'],
         'SFX/Enemy Sounds/Speeder/SpeederFire': ['SpeederAttack'], 'SFX/Enemy Sounds/Speeder/SpeederCharge2': ['SpeederChargeUp', 'SpeederChargeUp2'],
         'SFX/Enemy Sounds/Speeder/SpeederDetonate': ['SpeederDeathExplosion'],
         'SFX/Player Sounds/Weapon_Clusterbomb_Fire': ['ClusterbombPrimary'], 'SFX/Player Sounds/Weapon_Clusterbomb_DetonateAlt': ['ClusterbombSecondary', 'ClusterbombSecondary2'],
         'SFX/Player Sounds/Weapon_Blink_FireAlt': ['BlinkFire', 'BlinkFire2'],
         'SFX/Player Sounds/Weapon_Jumper_Fire': ['JumperFire'], 'SFX/Player Sounds/Weapon_Hide_Fire': ['HideFire'], 'SFX/Player Sounds/Weapon_Hide_Ambience': ['HideStealth_LP'],
         # sin evento en los datos (APROXIMADO): el rebote de Bounce() y el critico de Mask()
         'SFX/Player Sounds/Weapon_Jumper_Ricco': ['JumperRicco_A', 'JumperRicco_B', 'JumperRicco_C'], 'SFX/Player Sounds/Weapon_Hide_BackStab': ['HideBackStab'],
         'SFX/Player Sounds/FocusMoveAlt': ['FocusMove'], 'SFX/Player Sounds/FocusUndoAlt': ['FocusUndo'], 'SFX/Player Sounds/FocusRecovery': ['FocusRecovering'], 'SFX/Player Sounds/FocusExecute': ['FocusExecute'],
         'SFX/Player Sounds/Weapon_Snipe_Fire': ['SnipeFire', 'SnipeFire2'], 'SFX/Player Sounds/Weapon_Snipe_Charge': ['SnipeCharge'], 'SFX/Player Sounds/FocusReady': ['FocusReady']}
for ev, ms in ALIAS.items():
    ok = [x for x in L if x[6] in ms]
    if ok: eventos[ev] = (['?'] if len(ok) > 1 else []) + [x[6] for x in ok]; tareas += [(p, ini, x) for x in ok]; sinEfecto = [e for e in sinEfecto if e != ev]
p, ini, L = banco('VO.fsb')
# las voces de combate comunes a todos los mapas (vida baja, barra vacia, rachas...) que nombran los guiones generales y los del mapa
voComunes = set(re.findall(r'VO/([A-Za-z0-9_]+)', gui2 + gui))
for x in L:
    if x[6].startswith(mapa + '_') or x[6] in voComunes: eventos['VO/' + x[6]] = [x[6]]; tareas.append((p, ini, x))
def uno(t):
    p, ini, x = t; o = os.path.join(sal, x[6] + '.ogg')
    if os.path.exists(o): return 0
    return subprocess.run([exe, p, str(ini + x[4]), str(x[7]), str(x[1]), str(x[2]), str(x[3]), o], capture_output=True).returncode
with ThreadPoolExecutor(8) as e: mal = sum(1 for r in e.map(uno, tareas) if r)
open(os.path.join(sal, 'Sonidos.txt'), 'w', newline='\n').write(''.join(k.replace(' ', '_') + ' ' + ' '.join(v) + '\n' for k, v in sorted(eventos.items())))
print(len(eventos), 'eventos,', len(tareas), 'archivos,', mal, 'fallos; sin encontrar:', sorted(pedidos - set(eventos)), '; efectos sin muestra:', sorted(e for e in sinEfecto if 'Speeder' in e or 'Popper' in e or 'Enemy Sounds/' in e))
print('efectos:', len(efx) - len(sinEfecto), 'de', len(efx), '; sin casar:', sorted(sinEfecto)[:12])
print('%.1f MB' % (sum(os.path.getsize(os.path.join(sal, f)) for f in os.listdir(sal)) / 1e6))
