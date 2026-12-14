"""Prueba 4: extrae sonidos de los bancos de TU copia. Uso: sacar_audio.py <Content/Audio/AudenFMOD/Build/Desktop> <fsb2ogg> <salida> [todo]"""
import os, struct, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
from fsb import fsb
base, exe, sal = sys.argv[1:4]
QUIERO = {'AudenFMOD_Music.bank': ['LoungeDrums', 'LoungeKeys', 'LoungeGuitars', 'LoungeVocals', 'LoungeHUMMING', 'FairviewMUSIC'],
          'AudenFMOD_Ambience.bank': ['Ambience1'], 'VO.fsb': ['Asher_10b']}
os.makedirs(sal, exist_ok=True)
for f in ['AudenFMOD_Music.bank', 'AudenFMOD_Ambience.bank', 'AudenFMOD_Sounds.bank', 'VO.fsb']:
    p = os.path.join(base, f); d = open(p, 'rb').read(); q = d.find(b'FSB5')
    _, _, hs, nt, _, _ = struct.unpack('<6I', d[q + 4:q + 28]); ini = q + 60 + hs + nt; del d
    todo = len(sys.argv) > 4
    L = [x for x in fsb(p) if todo or x[6] in QUIERO.get(f, [])]
    def uno(x):
        r = subprocess.run([exe, p, str(ini + x[4]), str(x[7]), str(x[1]), str(x[2]), str(x[3]), '-' if todo else os.path.join(sal, x[6] + '.ogg')], capture_output=True, text=True)
        return x[6], r.returncode, r.stdout.strip()
    with ThreadPoolExecutor(8) as e: R = list(e.map(uno, L))
    mal = [r for r in R if r[1] or 'RARO' in r[2]]
    print(f, len(R), 'probados,', len(mal), 'con problemas', mal[:5])
    if not todo:
        for r in R: print('  ', *r)
