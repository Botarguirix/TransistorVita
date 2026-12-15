"""Convertidor (PC): zonas de pelea de un mapa (MAP_AREA de Maps/<mapa>.thing_text de TU copia), para las paredes que encierran a Red.
Uso: python arenas.py <Content> <mapa> <salida.txt>
Cada linea: Id grupo[,grupo...] n x1 y1 ... xn yn (coordenadas del mundo)."""
import json, sys
C, mapa, sal = sys.argv[1:4]
T = json.load(open('%s/Maps/%s.thing_text' % (C, mapa), encoding='utf-8-sig')); n = 0
with open(sal, 'w', newline='\n') as o:
    for t in T:
        if t.get('DataType') != 'MAP_AREA' or not t.get('Active') or not t.get('Points'): continue
        g = [x for x in (t.get('GroupNames') or []) if x] or ['-']; L = t['Location']
        o.write('%d %s %d %s\n' % (t['Id'], ','.join(x.replace(' ', '_') for x in g), len(t['Points']), ' '.join('%.1f %.1f' % (L['X'] + p['X'], L['Y'] + p['Y']) for p in t['Points']))); n += 1
print(n, 'zonas')
