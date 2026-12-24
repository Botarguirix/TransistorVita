# Sube todos los datos del port a la Vita con una sola conexion del agente (se puede cortar y repetir: sigue donde iba; no sobrescribe).
# WSL: VITA_AGENT_CONFIG_DIR=... ~/va-venv/bin/python sube_todo.py <carpeta del cliente> <raiz de datos> <lista de hechos> [segundos]
import sys, os, time, contextlib
cli, raiz, hechos, tope = sys.argv[1], sys.argv[2], sys.argv[3], float(sys.argv[4]) if len(sys.argv) > 4 else 1e9
sys.path.insert(0, cli); os.chdir(os.path.dirname(cli))
import vita_agent as va
from pathlib import Path
from upload import upload
from vita_client import VitaClient, private_json
D = 'ux0:data/transistor_poc'
a = va.parser().parse_args(['fs', 'list', D]); va.load_config(a)
if a.device_dir: a.credentials = a.credentials or a.device_dir / 'pc/credentials.json'; a.state = a.state or a.device_dir / 'pc/state.json'
c = VitaClient(private_json(a.credentials), a.state, timeout=20, screen_off_when_done=False, **va.connection_options(a))
NO = ('port3/fx/Fx_Welcome01k.bin', 'port3/hud/IA.txt', 'port3/hud/IA2.txt', 'port3/son/Paquete11.pak')
L = []
for s in ('port1', 'port2', 'port3', 'mapas'):
    for p, _, f in os.walk(os.path.join(raiz, s), followlinks=True):
        for x in f:
            r = os.path.relpath(os.path.join(p, x), raiz).replace('\\', '/')
            if not r.endswith('.log') and r not in NO: L.append((r, os.path.getsize(os.path.join(p, x))))
L.sort(key=lambda x: (not x[0].startswith(('port1', 'port2')), x[0]))
ya = set(open(hechos).read().split('\n')) if os.path.exists(hechos) else set()
dirs = set(); t0 = time.time(); n = b = fallos = 0; F = open(hechos, 'a')
def mk(d):
    if d in dirs or d == D and d in ya: return
    if d not in ya:
        import uuid
        r = c.call('fs.mkdir', {'operation_id': uuid.uuid4().hex, 'path': d, 'yes': True}) if hasattr(c, 'call') else None
        print('mkdir', d, str(r)[:160], flush=True); F.write(d + '\n'); F.flush()
    dirs.add(d)
total = sum(z for r, z in L if r not in ya); print(len(L), 'archivos; faltan', sum(r not in ya for r, _ in L), 'y', total // 1048576, 'MB', flush=True)
mk(D)
for r, z in L:
    if r in ya: continue
    if time.time() - t0 > tope: break
    q = D
    for k in r.split('/')[:-1]: q += '/' + k; mk(q)
    dst = D + '/' + r; src = Path(raiz) / r
    for intento in range(3):
        try: upload(c, src, dst, va.transfer_state(a, src, dst), False, '', True); F.write(r + '\n'); F.flush(); n += 1; b += z; break
        except Exception as e: print('fallo', r, type(e).__name__, str(e)[:200], flush=True); time.sleep(2)
    else:
        fallos += 1
        if fallos > 5: print('demasiados fallos'); break
    if n % 100 == 0: print(n, 'archivos', b // 1048576, 'de', total // 1048576, 'MB,', round(time.time() - t0), 's', flush=True)
print('fin', n, 'archivos', round(b / 1048576, 1), 'MB en', round(time.time() - t0), 's; fallos', fallos)
with contextlib.suppress(Exception): c.close()
