"""Prueba 5: junta los guiones de un mapa de TU copia (siguiendo Import) en un paquete de bloques Lua.
Uso: guiones.py <Content/Scripts> <Mapa> <salida>. Formato: 'LUB1', n; por bloque: cabecera y codigo (u32 largo + bytes).
Al final, la lista de funciones que pone el motor (se simulan)."""
import os, re, struct, sys
base, mapa, sal = sys.argv[1:4]
fich = {f.lower(): f for f in os.listdir(base)}
vistos, bloques, sueltas = set(), [], set()

def limpia(t):      # quita los comentarios // fuera de cadenas
    out = []
    for l in t.splitlines():
        q = None; i = 0
        while i < len(l):
            c = l[i]
            if q:
                if c == chr(92): i += 1
                elif c == q: q = None
            elif c in '"\'': q = c
            elif l.startswith('--', i): break
            elif l.startswith('//', i): l = l[:i]; break
            i += 1
        out.append(l)
    return out

def lee(nombre):
    k = nombre.lower()
    if k in vistos: return
    vistos.add(k)
    if k not in fich: print('falta', nombre); return
    L = limpia(open(os.path.join(base, fich[k]), encoding='utf-8-sig', errors='replace').read())
    i = 0
    while i < len(L):
        l = L[i]; m = re.match(r'\s*Import\s+(\S+)', l)
        if m: lee(m.group(1))
        elif re.match(r'On[A-Z]', l):
            cab = l.strip(); j = i + 1
            while j < len(L) and L[j].rstrip() != '{': j += 1
            k2 = j + 1
            while k2 < len(L) and L[k2].rstrip() != '}': k2 += 1
            bloques.append((cab + ' @' + nombre, '\n'.join(L[j + 1:k2]))); i = k2
        elif l.strip() and not l.strip().startswith('--') and not re.match(r'\s*Using', l): sueltas.add(l.strip()[:60])
        i += 1

PLURAL = {'Id': 'Ids', 'Name': 'Names', 'DestinationId': 'DestinationIds', 'DestinationName': 'DestinationNames'}
def partes(t):      # separa por comas de primer nivel (fuera de cadenas, llaves y parentesis)
    r, n, q, i0 = [], 0, None, 0
    for i, c in enumerate(t):
        if q: q = None if c == q else q
        elif c in '"\'': q = c
        elif c in '({': n += 1
        elif c in ')}': n -= 1
        elif c == ',' and n == 0: r.append(t[i0:i]); i0 = i + 1
    r.append(t[i0:]); return r
nRep = 0
def repetidas(cod):
    """En Lua una clave repetida en una tabla se queda con el ultimo valor; el motor original las lee todas
    (ToggleControl({ Name = "Undo", Name = "UndoAlt" }), SetUnitProperty con DestinationName NormalPlayer y PlanningPlayer).
    Las de Id/Name/DestinationId/DestinationName repetidas pasan tambien a su lista (Names = {...}); la suelta se queda con la ultima, como antes."""
    def una(m):
        global nRep
        vals = {}
        for p in partes(m.group(1)):
            k = re.match(r'\s*([A-Za-z]\w*)\s*=(.*)$', p, re.S)
            if k: vals.setdefault(k.group(1), []).append(k.group(2).strip())
        extra = [PLURAL[k] + ' = {' + ', '.join(v) + '}' for k, v in vals.items() if len(v) > 1 and k in PLURAL and PLURAL[k] not in vals]
        nRep += len(extra)
        if not extra: return m.group(0)
        return '({' + m.group(1).rstrip() + ', ' + ', '.join(extra) + ' })'
    return re.sub(r'\(\s*\{([^{}\n]*)\}\s*\)', una, cod)

for x in ('.world_scripts', '.scripts'):
    n = (mapa if x == '.scripts' else re.sub(r'\d+$', '', mapa)) + x
    lee(n)
main = open(os.path.join(base, 'Main.lua'), encoding='utf-8-sig').read()
main = main.replace('local pauseWhilePlanning = info and', 'local wait = info and info.wait local pauseWhilePlanning = info and')
bloques = [(c, repetidas(b)) for c, b in bloques]
todo = '\n'.join(b[1] for b in bloques) + main
sin = re.sub(r'--\[\[.*?\]\]|--[^\n]*|"[^"\n]*"', '', todo, flags=re.S)
defin = set(re.findall(r'function\s+([A-Za-z_]\w*)\s*\(', sin)) | set(re.findall(r'([A-Za-z_]\w*)\s*=\s*function', sin))
llam = set(re.findall(r'(?<![.:\w])([A-Za-z_]\w*)\s*\(', sin)) - defin
lua = set('and or not if elseif while return function in until pairs ipairs type tostring tonumber print assert error pcall next load select setmetatable getmetatable rawset rawget unpack'.split())
motor = sorted(llam - lua)
with open(sal, 'wb') as f:
    t = [('MAIN', main)] + bloques + [('MOTOR', '\n'.join(motor))]
    f.write(b'LUB1' + struct.pack('<I', len(t)))
    for a, b in t:
        for s in (a, b):
            s = s.encode('utf-8'); f.write(struct.pack('<I', len(s)) + s)
print(mapa, len(vistos), 'archivos', len(bloques), 'bloques', sum(len(b[1]) for b in bloques) // 1024, 'KB', len(motor), 'funciones del motor', 'sueltas:', sorted(sueltas)[:8], 'claves repetidas pasadas a lista:', nRep)
