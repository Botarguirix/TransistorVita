# Icono y LiveArea del port (hito 8): arte propio, sin nada del juego. Dibuja el simbolo electronico de un transistor
# (un circulo con base, colector y emisor) sobre un fondo oscuro, en los colores de la interfaz del port.
# Salida: recursos/sce_sys/icon0.png (128x128), livearea/contents/bg.png (840x500), startup.png (280x158) y template.xml.
# La Vita pide PNG de 8 bits con paleta. Uso: python livearea.py
import os
from PIL import Image, ImageDraw, ImageFont

AQUI = os.path.dirname(os.path.abspath(__file__))
SAL = os.path.join(AQUI, 'recursos', 'sce_sys')
FONDO, VERDE, CLARO, GRIS = (16, 20, 22), (102, 255, 229), (176, 255, 235), (90, 110, 110)

def simbolo(d, cx, cy, r, ancho):
    """Simbolo de un transistor NPN centrado en (cx, cy) con radio r."""
    d.ellipse((cx - r, cy - r, cx + r, cy + r), outline=VERDE, width=ancho)
    bx = cx - r * .25                                                     # barra de la base
    d.line((bx, cy - r * .5, bx, cy + r * .5), fill=CLARO, width=ancho * 2)
    d.line((cx - r * 1.35, cy, bx, cy), fill=VERDE, width=ancho)          # base
    d.line((bx, cy - r * .22, cx + r * .45, cy - r * .62), fill=VERDE, width=ancho)   # colector
    d.line((cx + r * .45, cy - r * .62, cx + r * .45, cy - r * 1.35), fill=VERDE, width=ancho)
    ex, ey = cx + r * .45, cy + r * .62                                   # emisor con su flecha
    d.line((bx, cy + r * .22, ex, ey), fill=VERDE, width=ancho)
    d.line((ex, ey, ex, cy + r * 1.35), fill=VERDE, width=ancho)
    import math
    a = math.atan2(ey - (cy + r * .22), ex - bx); L = r * .28
    for s in (-.45, .45):
        d.line((ex, ey, ex - L * math.cos(a + s), ey - L * math.sin(a + s)), fill=CLARO, width=ancho)

def rejilla(d, w, h, paso):
    for x in range(0, w, paso): d.line((x, 0, x, h), fill=(24, 32, 34), width=1)
    for y in range(0, h, paso): d.line((0, y, w, y), fill=(24, 32, 34), width=1)

def fuente(t):
    for n in ('segoeuib.ttf', 'arialbd.ttf', 'DejaVuSans-Bold.ttf'):
        try: return ImageFont.truetype(n, t)
        except OSError: pass
    return ImageFont.load_default()

def guarda(im, ruta):
    os.makedirs(os.path.dirname(ruta), exist_ok=True)
    # la Vita solo instala PNG de 8 bits: la paleta se rellena hasta 256 colores (con pocos colores, Pillow los guardaria de 1, 2 o 4 bits)
    q = im.convert('RGB').quantize(colors=255, method=Image.Quantize.MEDIANCUT)
    pal = q.getpalette()[:768]; q.putpalette(pal + [0] * (768 - len(pal)))
    q.save(ruta, bits=8)
    print(ruta, im.size)

def icono():
    im = Image.new('RGB', (128, 128), FONDO); d = ImageDraw.Draw(im); rejilla(d, 128, 128, 16)
    simbolo(d, 66, 64, 36, 4); guarda(im, os.path.join(SAL, 'icon0.png'))

def fondo():
    im = Image.new('RGB', (840, 500), FONDO); d = ImageDraw.Draw(im); rejilla(d, 840, 500, 28)
    simbolo(d, 705, 235, 105, 7)      # el boton Iniciar tapa el centro: x 275-565, y 134-302
    d.text((50, 360), 'Port para PS Vita', font=fuente(44), fill=CLARO)
    d.text((50, 420), 'Juega con tu propia copia', font=fuente(28), fill=GRIS)
    guarda(im, os.path.join(SAL, 'livearea', 'contents', 'bg.png'))

def inicio():
    im = Image.new('RGB', (280, 158), FONDO); d = ImageDraw.Draw(im); rejilla(d, 280, 158, 14)
    simbolo(d, 140, 62, 36, 4); guarda(im, os.path.join(SAL, 'livearea', 'contents', 'startup.png'))

PLANTILLA = '''<?xml version="1.0" encoding="utf-8"?>
<livearea style="a1" format-ver="01.00" content-rev="3">
  <livearea-background>
    <image>bg.png</image>
  </livearea-background>
  <gate>
    <startup-image>startup.png</startup-image>
  </gate>
</livearea>
'''

if __name__ == '__main__':
    icono(); fondo(); inicio()
    with open(os.path.join(SAL, 'livearea', 'contents', 'template.xml'), 'w', encoding='utf-8', newline='\n') as f: f.write(PLANTILLA)
    print('template.xml')
