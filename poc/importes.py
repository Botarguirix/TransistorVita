"""Texto de los guiones de un mapa de TU copia siguiendo sus Import (como guiones.py): lo usan fx.py y sonidos.py para saber que pide cada mapa."""
import os, re
def archivos(C, mapa):
    base = C + '/Scripts'; fich = {f.lower(): f for f in os.listdir(base)}; vistos = []
    def lee(n):
        k = n.lower()
        if k in vistos or k not in fich: return
        vistos.append(k)
        for m in re.finditer(r'^\s*Import\s+(\S+)', open(os.path.join(base, fich[k]), encoding='utf-8-sig', errors='replace').read(), re.M): lee(m.group(1))
    lee(re.sub(r'\d+$', '', mapa) + '.world_scripts'); lee(mapa + '.scripts')
    return [fich[k] for k in vistos]
def texto(C, mapa):
    t = '\n'.join(open(C + '/Scripts/' + f, encoding='utf-8-sig', errors='replace').read() for f in archivos(C, mapa))
    return re.sub(r'^\s*--[^\n]*', '', t, flags=re.M)
if __name__ == '__main__':
    import sys
    print(' '.join(archivos(sys.argv[1], sys.argv[2])))
