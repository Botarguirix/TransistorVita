# Convertidor (PC): tablas de tiempo de las animaciones especiales de Red, de MuseAnimations.xml de TU copia.
# Uso: python anims.py <Content> <salida.txt> nombre...
# Linea por animacion: nombre video bucle bloquea cadena n f0 d0 f1 d1 ...  (d en 1/60 s)
import sys, xml.etree.ElementTree as ET
C, sal, nombres = sys.argv[1], sys.argv[2], sys.argv[3:]
r = ET.fromstring(open(C + '/Game/Animations/MuseAnimations.xml', encoding='utf-8-sig').read())
A = {a.get('Name'): a for a in r.iter('Animation')}
def at(a, k, d=None):                       # con InheritFrom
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
out = []
for n in nombres:
    aguanta = n.endswith('='); n = n.rstrip('=')      # 'Nombre=': al acabar se queda en la ultima imagen (HoldLastFrame)
    a = A[n]; s = slides(a); bucle = at(a, 'Loop', 'false') == 'true'
    if s:
        fr = [(i, int(x.get('DurationFrames', 0))) for i, x in enumerate(s) if int(x.get('DurationFrames', 0)) > 0]
        # NumDirectionSets + PlayBackwards en los extremos = ida y vuelta (MuseSwordPullReadyLoop)
        if any(x.get('PlayBackwards') == 'true' for x in s): fr = fr + fr[-2:0:-1]
    else:                                   # BOOK: una imagen por fotograma, o repartidas en Duration/DurationFrames
        nf = int(at(a, 'NumFrames')); dur = float(at(a, 'Duration', 0)) * 60 or float(at(a, 'DurationFrames', 0)) or nf
        if at(a, 'StartFrame') and at(a, 'EndFrame'):      # solo un trozo del video, a PlaySpeed imagenes por segundo
            fr = [(i - 1, max(1, round(60 / float(at(a, 'PlaySpeed', 60))))) for i in range(int(at(a, 'StartFrame')), int(at(a, 'EndFrame')) + 1)]
        else: fr = [(i, max(1, round(dur / nf))) for i in range(nf)]
    cad = n + 'Fin' if aguanta else at(a, 'ChainTo', 'null')
    bloq = at(a, 'DisableOwnerInput', 'false') == 'true'   # si no, moverse la corta
    out.append(' '.join([n, at(a, 'VideoTexture'), '1' if bucle else '0', '1' if bloq else '0', cad if cad else 'null', str(len(fr))] + ['%d %d' % f for f in fr]))
    if aguanta: out.append(' '.join([n + 'Fin', at(a, 'VideoTexture'), '1', '1' if bloq else '0', 'null', '1', str(fr[-1][0]), '60']))
    print(n, at(a, 'VideoTexture'), 'bucle' if bucle else '', '->', cad, len(fr), 'imagenes,', sum(d for _, d in fr) / 60, 's')
open(sal, 'w', newline='\n').write('\n'.join(out) + '\n')
