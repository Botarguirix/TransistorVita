"""Convertidor (PC): sonidos de un mapa desde los bancos FMOD de TU copia, sin recodificar (fsb2ogg).
Uso: python sonidos.py <Content> <fsb2ogg.exe> <salida> <mapa>
Saca: las voces VO/<mapa>_*, la musica y el ambiente que piden sus guiones. Escribe <salida>/Sonidos.txt:
  evento archivo [archivo...]   (Music/MainTheme -> sus pistas MainThemeMUSIC, MainThemeDRUMS... sonando juntas)"""
import os, re, struct, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
from fsb import fsb
C, exe, sal, mapa = sys.argv[1:5]
B = C + '/Audio/AudenFMOD/Build/Desktop/'
if mapa == 'Welcome01':
    gui = ''.join(open(C + '/Scripts/' + f, encoding='utf-8', errors='replace').read() for f in os.listdir(C + '/Scripts')
                  if f.startswith(mapa) or mapa == 'Welcome01' and (f.startswith('WelcomeIntroduction') or f.startswith('WelcomeAudio')))
else:
    from importes import texto; gui = texto(C, mapa)
pedidos = set(m.strip('/') for m in re.findall(r'Play(?:Music|Ambience)\s*\(\s*\{\s*Name\s*=\s*"([^"]+)"', gui))
if mapa != 'Welcome01': pedidos |= {m for m in re.findall(r'"/?(Music/[A-Za-z0-9_]+)"', gui) if not m.lower().endswith('_3d')}      # musicas que los guiones guardan en una variable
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
            b, v = n.rsplit('_', 1); ok = [x for x in L if x[6].startswith(b) and (re.fullmatch(r'[A-Z]+', x[6][len(b):]) or x[6].endswith('for' + v))] or [x for x in L if x[6] == b]
        if not ok and re.search(r'\d$', n):          # MotorcycleAmbience2: la muestra sin el numero de version
            ok = [x for x in L if x[6] == re.sub(r'\d+$', '', n)]
        # version numerada (TrailerSong -> TrailerSongV3) y capas en minusculas (Lounge -> LoungeDrums...; las DIRTY son otra mezcla)
        b = re.sub(r'_(MC|3d|3D)$', '', n); ok = ok or [x for x in L if re.fullmatch(re.escape(b) + r'(Long)?V\d+', x[6])]
        capas = [x for x in L if re.fullmatch(re.escape(b) + r'(Drums|Vocals|Guitars|Keys)', x[6])]; ok = capas + ok if capas else ok
        if not ok: ok = [x for x in L if re.fullmatch(re.escape(b) + r'(MUSIC|DRUMS|VOCALS|GUITARS|KEYS)', x[6], re.I)]      # SoftJazzyVIRUS_MC -> SoftJazzyVirusMUSIC, ...
        if ok: eventos[ev] = [x[6] for x in ok]; tareas += [(p, ini, x) for x in ok]
# efectos: eventos FMOD por nombre; las variantes numeradas (Footsteps_Concrete_1, _2...) se eligen al azar al sonar ('?')
GEN = ('Standard', 'Combat', 'UI', 'Camera', 'Terminal', 'PlayerProgress', 'Focus')
gui2 = gui + ''.join(open(C + '/Scripts/' + f, encoding='utf-8', errors='replace').read() for f in os.listdir(C + '/Scripts') if f.startswith(GEN))
efx = set(m.strip('/') for m in re.findall(r'PlaySound\s*\(\s*\{\s*Name\s*=\s*"([^"]+)"', gui2))
if '"Summoner"' in gui: efx |= {'SFX/Enemy Sounds/Summoner/SummonerOnDeath', 'SFX/Enemy Sounds/Summoner/SummonerOnHit'}
if 'RoyceSlam' in gui:      # el duelo con Royce: sus funciones y sus voces
    efx |= {'SFX/Player Sounds/' + n for n in ('Weapon_Orb_Fire', 'Weapon_Orb_Charge', 'Weapon_Tracker_Fire', 'Weapon_Jumper_Fire', 'Weapon_Jumper_Ricco', 'Weapon_Bomb_Fire', 'Weapon_Bomb_Charge', 'Weapon_Bomb_Detonate', 'Weapon_Bomb_Fuse', 'Weapon_Snipe_FireAlt', 'Weapon_Clusterbomb_Fire', 'WeaponDetonate2', 'Chord')}
    efx |= set(re.findall(r'SFX/Enemy Sounds/Royce/\w+', gui))
if 'Demolisher' in gui: efx.add('SFX/Enemy Sounds/Demolisher/DemolisherTractorBeam')      # su gancho
efx |= {'SFX/World Sounds/SandboxDoorUse', 'SFX/Enemy Sounds/Flusher/FlusherFire', 'SFX/Enemy Sounds/EnemyPhaseIn', 'PeacemakerDeath', 'SFX/Enemy Sounds/EnergyShieldOnHit'}
efx |= {m.strip('/') for m in re.findall(r'PlaySpeech\s*\(\s*\{\s*Name\s*=\s*"(/?SFX/[^"]+)"', gui)}      # quejidos y risas
# combate (hito 4): los que piden las armas, unidades y obstaculos de la primera pelea en sus XML (PlayerWeapons Slam, Suppressor, PlayerUnits, Virus, Eggs)
efx |= {'SFX/Menu Sounds/PowerToggleNEW', 'SFX/Player Sounds/Weapon_Slam_Charge', 'SFX/Player Sounds/Weapon_Slam_Fire2', 'SFX/Player Sounds/Vocalizations/Muse_Attack_Light', 'SFX/Player Sounds/Vocalizations/Muse_Attack_Pull',
        'SFX/Player Sounds/GroundSlamAlt', 'SFX/Player Sounds/PlayerOnHit2', 'SFX/Player Sounds/PlayerOnHitBeam',
        'SFX/Enemy Sounds/Suppressor/SuppressorOnHit', 'SFX/Enemy Sounds/Suppressor/SuppressorDeath', 'SFX/Enemy Sounds/Suppressor/SuppressorCharge',
        'SFX/Enemy Sounds/Suppressor/SuppressorAttackLoop', 'SFX/Enemy Sounds/Suppressor/SuppressorSight', 'SFX/Enemy Sounds/Suppressor/SuppressorOnSpawn',
        'SFX/Enemy Sounds/Suppressor/SupressorFootsteps', 'SFX/Enemy Sounds/VirusColumnOnHit', 'SFX/Enemy Sounds/VirusColumnDestroy', 'SFX/Enemy Sounds/VirusColumnSpawnLarge',
        'SFX/Enemy Sounds/EggPhaseIn', 'SFX/Enemy Sounds/EggPreHatchAlt', 'SFX/Enemy Sounds/EggHatchAlt', 'SFX/Enemy Sounds/EggCollect2', 'SFX/Enemy Sounds/EnemyDeathAlt',
        'SFX/Player Sounds/FocusBegin', 'SFX/Player Sounds/FocusMoveAlt', 'SFX/Player Sounds/FocusAction', 'SFX/Player Sounds/FocusUndoAlt', 'SFX/Player Sounds/CannotFocus', 'SFX/Player Sounds/FocusRecovery', 'SFX/Player Sounds/FocusExecute', 'SFX/Player Sounds/Weapon_Snipe_Fire', 'SFX/Player Sounds/Weapon_Snipe_Charge', 'SFX/Player Sounds/FocusReady'}   # Turn() (hito 5)
# IA por datos (iadatos.cpp): los sonidos de las unidades que ya se mueven por datos, de sus armas y proyectiles (datos/hud/IA.txt, de ia.py)
IA_TIPOS = ('Haunt', 'Berserker', 'Speeder', 'Popper', 'Demolisher', 'Lobber', 'Zoner', 'Shielder', 'Priest', 'Flusher', 'Summoner') + (('Monster',) if mapa == 'Monster01' else ())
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
    if mapa == 'Monster01': armas |= {'MonsterBeam', 'MonsterBreath', 'MonsterStomp', 'MonsterStompTouchdown', 'MonsterSurpriseAttack'}; proys.add('MonsterBeamBlast')      # espina.cpp
    if 'Zoner' in uni: armas |= {'ZonerFlash', 'ZonerDodge'}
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
# algunas voces (Sybil_N, Flashback_N) no estan en VO.fsb sino en este banco
for n in set(re.findall(r'VO/([A-Za-z0-9_]+)', gui2)):
    for x in L:
        if x[6] == n: eventos['VO/' + n] = [n]; tareas.append((p, ini, x))
for ev in efx:
    n = norma(ev.split('/')[-1])
    ok = [x for x in L if norma(x[6]) == n] or [x for x in L if norma(x[6]).startswith(n) and re.fullmatch(r'\d+[a-z]?|[a-z]', norma(x[6])[len(n):])]
    if ok: eventos[ev] = (['?'] if len(ok) > 1 else []) + [x[6] for x in ok]; tareas += [(p, ini, x) for x in ok]
    else: sinEfecto.append(ev)
# combate: eventos cuyo nombre no se parece al de sus muestras; equivalencia a mano con la muestra mas parecida (APROXIMADO: sin las tablas internas de FMOD)
ALIAS = {**{'SFX/Player Sounds/Weapon_' + a: b for a, b in {      # las funciones de Red (funciones.cpp); Ping() y Purge() no tienen muestra con su nombre: equivalencia APROXIMADA
             'Sidearm_FireAlt': ['TrackerFireTail'], 'Sidearm_Fire': ['TrackerFireTail'], 'Hook_Fire': ['HookFire'], 'Hook_Impact': ['HookOnHit'], 'Tracker_Fire': ['TrackerFire', 'TrackerFire2'], 'Charm_Charge': ['CharmCharge'], 'Charm_Fire': ['CharmFire'], 'Charm_Impact': ['CharmOnHit'],
             'Heal_Charge': ['HealCharge'], 'Heal_FireAlt': ['HealFire', 'HealFire2'], 'Bomb_Charge': ['BombSummonCharge'], 'Bomb_Fire': ['BombSummon'], 'Bomb_Fuse': ['BombAboutToExplode'], 'Bomb_Detonate': ['BombExplode'], 'Orb_Charge': ['OrbCharge'], 'Orb_Fire': ['OrbFire'],
             'Uppercut_Charge': ['UppercutCharge'], 'Uppercut_Fire3': ['UppercutFire3'], 'Might_Charge': ['MightCharge'], 'Might_Fire': ['MightFire'], 'Might_Detonate': ['MightExplode'], 'Summon_Charge': ['SummonCharge'], 'Summon_Fire': ['SummonCast']}.items()},
         'SFX/Player Sounds/Vocalizations/Muse_Attack_Heavy': ['Muse_Attack_Heavy_*'], 'SFX/Player Sounds/FootstepsConcrete': ['FootstepsHard*'], 'SFX/Player Sounds/Weapon_Might_Fuse': ['MightAboutToExplode'], 'SFX/Player Sounds/FocusDisrupted': ['TurnDisrupted'],
         'SFX/World Sounds/WindAmbienceFlying': ['GliderWhooshingAmbience_LP'], 'SFX/Motorcycle Sounds/GliderWhoosh': ['GliderWhooshingUp_*'], 'SFX/Enemy Sounds/VirusPlantDeath': ['VirusPlantPop_*'],
         'SFX/World Sounds/CradleAmbience': ['CradleAmbient_LP'], 'SFX/World Sounds/CradleInteract': ['Cradle'], 'SFX/Enemy Sounds/EnemyDeathLarge': ['EnemyDeathExplo_*'], 'SFX/World Sounds/ToiletFlush2': ['Toilet'],
         'SFX/Enemy Sounds/Monster/MonsterTailSlam': ['MonsterTailSlam_*'], 'SFX/OLD SOUNDS/SpearThrow': ['SpearThrow'],
         'SFX/Enemy Sounds/Haunt/HauntDetonate': ['HauntExplode'], 'SFX/Enemy Sounds/Monster/MonsterBeamAttack': ['MonsterBeamAttack%d' % i for i in range(1, 8)], 'SFX/Enemy Sounds/Monster/MonsterFire': ['MonsterBeamAttack_*'], 'SFX/Enemy Sounds/Monster/MonsterFireDetonate': ['MonsterBeamDetonation_*'],
         'Music/Stingers/Stinger_Monster': ['MonsterStinger*'],
         'SFX/Enemy Sounds/Flusher/FlusherFire': ['FlusherAttack*'],
         'SFX/Enemy Sounds/Flusher/FlusherPetFire': ['FlusherAttack*'],
         'SFX/Enemy Sounds/Monster/MonsterRoarDistant': ['MonsterDistantRoar_*'],
         'SFX/Enemy Sounds/Monster/MonsterRoar': ['MonsterNearRoar*'],
         'SFX/Enemy Sounds/Suppressor/SuppressorOnHit': ['SupressorOnHit*'],
         'SFX/Enemy Sounds/Suppressor/SuppressorOnSpawn': ['SupressorSpawn*'],
         'SFX/Enemy Sounds/Suppressor/SuppressorSight': ['SupressorSight*'],
         'SFX/Enemy Sounds/Suppressor/SupressorFootsteps': ['SupressorFootstep*'],
         'SFX/Enemy Sounds/EnemyPhaseInLarge': ['EnemyPhaseIn'],
         'SFX/Enemy Sounds/EnemyOnHit2': ['EnemyOnHit_*'],
         'SFX/Enemy Sounds/Priest/PriestAmbience': ['PriestAmbient_LP'],
         'SFX/Enemy Sounds/Demolisher/DemolisherAmbience': ['DemolisherAmbient_LP'],
         'SFX/Enemy Sounds/Lobber/LobberFire': ['LobberProjectileLaunch'], 'SFX/Enemy Sounds/Lobber/LobberDetonate': ['LobberProjectileDetonate'], 'SFX/Enemy Sounds/EnemyDeathAlt': ['EnemyDeath'],
         'SFX/Enemy Sounds/Zoner/ZonerFire': ['ZonerAttack_A', 'ZonerAttack_B', 'ZonerAttack_C'], 'SFX/Enemy Sounds/Zoner/ZonerFlashBang': ['ZonerCameraFlash'],
         'SFX/World Sounds/SandboxDoorUse': ['SandBoxDoorOpen_'], 'SFX/World Sounds/BackdoorAmbience': ['SandboxAmbience'], 'SFX/Enemy Sounds/EnergyShieldOnHit': ['EnergyShieldBreak_%s' % i for i in 'ABCD'],
         'SFX/Enemy Sounds/Sybil/SybilFire': ['SybilAttack'], 'SFX/Enemy Sounds/Sybil/Sybil_Emote_Attack_Light': ['Sybil_Attack_Light_%d' % i for i in range(1, 8)],
         'SFX/Enemy Sounds/Sybil/Sybil_Emote_Attack_Heavy': ['Sybil_Attack_Heavy_%d' % i for i in range(1, 11)],
         'SFX/Player Sounds/Weapon_Heal_Charge': ['HealCharge'], 'SFX/Enemy Sounds/Priest/PriestHealingLoop': ['PriestHealing_LP'],
         'SFX/Player Sounds/CombatModeInitiatedAlt': ['CombatModeInitiated'], 'UI/ElbowPing2D': ['ElbowPing'], 'SFX/World Sounds/BirdFlutter': ['BirdFlap1', 'BirdFlap2', 'BirdFlap3'],
         'SFX/Motorcycle Sounds/MotorcycleAccelerate2': ['MotorcycleAccelerate'], 'SFX/Motorcycle Sounds/MotorcycleEnd3': ['MotorcycleEnd'], 'SFX/Motorcycle Sounds/MotorcycleSpeedBurst2': ['MotorcycleRevUp'],
         'SFX/Motorcycle Sounds/MotorcycleArrival2': ['MotorcycleRevDown'], 'SFX/World Sounds/WindBlowing': ['Wind_BlowingLoop1'], 'SFX/World Sounds/CountryAmbience2': ['CountryAmbience'],
         'SFX/Menu Sounds/PanelSlideIn': ['PanelSlide'], 'SFX/Player Sounds/Weapon_Slam_Charge': ['SlamCharge'], 'SFX/Player Sounds/Weapon_Slam_Fire2': ['SlamAttack'], 'SFX/Player Sounds/SlamHit': ['SlamAttackHit'],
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
         **{'SFX/Player Sounds/Vocalizations/Farewell_Humming_0%d' % i: ['EndThemeHumming%d' % i] for i in range(1, 8)}, 'SFX/Player Sounds/Vocalizations/Muse_Emote_AngryBreathing2': ['Muse_Emote_AngryBreathing'],
         # las de Royce (algunas, por equivalencia aproximada)
         'SFX/Player Sounds/Weapon_Snipe_FireAlt': ['SnipeFire', 'SnipeFire2'], 'SFX/Player Sounds/Weapon_Orb_Charge': ['OrbCharge'], 'SFX/Player Sounds/Weapon_Orb_Fire': ['OrbFire'], 'SFX/Player Sounds/Weapon_Tracker_Fire': ['TrackerFire', 'TrackerFire2'],
         'SFX/Player Sounds/Weapon_Bomb_Charge': ['BombSummonCharge'], 'SFX/Player Sounds/Weapon_Bomb_Fire': ['BombSummon'], 'SFX/Player Sounds/Weapon_Bomb_Fuse': ['BombAboutToExplode'], 'SFX/Player Sounds/Weapon_Bomb_Detonate': ['BombExplode'],
         'SFX/Player Sounds/Chord': ['Chord%d' % i for i in range(1, 8)],
         'SFX/Player Sounds/Weapon_Snipe_Fire': ['SnipeFire', 'SnipeFire2'], 'SFX/Player Sounds/Weapon_Snipe_Charge': ['SnipeCharge'], 'SFX/Player Sounds/FocusReady': ['FocusReady']}
for ev, ms in ALIAS.items():
    ok = [x for x in L if any(x[6] == m or (m[-1] == '*' and re.fullmatch(re.escape(m[:-1]) + r'[A-Z]?\d*', x[6])) for m in ms)]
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
