"""Convertidor (PC): subtitulos de las voces (Content/Subtitles/<idioma>/*.csv de TU copia) a 'ID<TAB>linea' por renglon.
Uso: python subtitulos.py <Content> <idioma: es|en|...> <salida.txt>
Como Subtitles.load: columnas ID y Line; se salta N/A y lo vacio; los saltos de linea del texto pasan a espacios."""
import csv, glob, os, sys
C, lang, sal = sys.argv[1:4]
L = {}
for p in sorted(glob.glob(os.path.join(C, 'Subtitles', lang, '*.csv'))):
    with open(p, encoding='utf-8-sig', newline='') as f:
        for r in csv.DictReader(f):
            i, t = (r.get('ID') or '').strip(), r.get('Line')
            if not i or i == 'N/A' or not t: continue
            L[i] = ' '.join(t.split())
with open(sal, 'w', encoding='utf-8', newline='\n') as o:
    for i, t in L.items(): o.write(i + '\t' + t + '\n')
print('%d lineas' % len(L))
