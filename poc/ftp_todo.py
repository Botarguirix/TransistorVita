# Copia todos los datos del port por el FTP de VitaShell (varias conexiones; salta lo que ya esta con su tamano). python ftp_todo.py <ip> <raiz de datos> [conexiones] [solo comprobar]
# DESDE='2026-12-23 07:00' copia tambien lo cambiado en el PC desde entonces aunque pese lo mismo
import sys, os, time, threading, queue, ftplib
ip, raiz, nc = sys.argv[1], sys.argv[2], int(sys.argv[3]) if len(sys.argv) > 3 else 3
D = '/ux0:/data/transistor_poc'; NO = ('port3/fx/Fx_Welcome01k.bin', 'port3/hud/IA.txt', 'port3/hud/IA2.txt', 'port3/son/Paquete11.pak')
L = {}
for s in ('port1', 'port2', 'port3', 'mapas'):
    for p, _, f in os.walk(os.path.join(raiz, s), followlinks=True):
        for x in f:
            r = os.path.relpath(os.path.join(p, x), raiz).replace('\\', '/')
            if not r.endswith('.log') and r not in NO: L[r] = os.path.getsize(os.path.join(p, x))
def abre():
    f = ftplib.FTP(); f.connect(ip, 1337, timeout=60); f.login(); f.voidcmd('TYPE I'); return f
def tamanos(f, d):
    o = []
    try: f.cwd(D + ('/' + d if d else '')); f.retrlines('LIST', o.append)
    except ftplib.error_perm: return None
    return {l.split(None, 8)[8]: int(l.split(None, 8)[4]) for l in o if l and l[0] != 'd'}
DESDE = os.environ.get('DESDE'); NUEVO = {r for r in L if DESDE and os.path.getmtime(os.path.join(raiz, r)) > time.mktime(time.strptime(DESDE, '%Y-%m-%d %H:%M'))}
f = abre(); dirs = sorted({'/'.join(r.split('/')[:k]) for r in L for k in range(1, r.count('/') + 1)}); hay = {}
def mira():
    hay.clear()
    for d in dirs:
        t = tamanos(f, d)
        for k, z in (t or {}).items(): hay[d + '/' + k] = z
    return [r for r in L if hay.get(r) != L[r]]
for d in dirs:
    if tamanos(f, d) is None: f.mkd(D + '/' + d)
falta = mira(); falta += sorted(NUEVO - set(falta)); total = sum(L[r] for r in falta); print(len(L), 'archivos; faltan', len(falta), total // 1048576, 'MB', flush=True)
if len(sys.argv) > 4: print(falta[:20]); sys.exit()
q = queue.Queue(); [q.put(r) for r in sorted(falta, key=lambda r: ('Farewell01' not in r, r))]; hecho = [0, 0]; lk = threading.Lock(); t0 = time.time()
def obrero():
    c = abre()
    while True:
        try: r = q.get_nowait()
        except queue.Empty: break
        for i in range(4):
            try:
                with open(os.path.join(raiz, r), 'rb') as h: c.storbinary('STOR ' + D + '/' + r, h, 65536)
                break
            except Exception as e:
                print('fallo', r, repr(e)[:120], flush=True); time.sleep(2)
                try: c = abre()
                except Exception: pass
        with lk:
            hecho[0] += 1; hecho[1] += L[r]
            if hecho[0] % 250 == 0: print(hecho[0], 'archivos,', hecho[1] // 1048576, 'MB,', round(time.time() - t0), 's', flush=True)
T = [threading.Thread(target=obrero) for _ in range(nc)]; [t.start() for t in T]; [t.join() for t in T]
print('copiado en', round(time.time() - t0), 's'); f = abre(); falta = mira(); print('comprobado: faltan o difieren', len(falta), falta[:10])
