# Arte del usuario para la burbuja y la LiveArea: lo adapta al formato de la Vita (PNG de 8 bits con paleta de 256).
# Uso: python livearea_arte.py <fondo> <arranque> <icono> <iniciar>  ->  recursos/sce_sys_arte/ (CMake lo usa si existe; si no, el dibujo de livearea.py)
import os, sys, shutil
from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageOps
AQUI = os.path.dirname(os.path.abspath(__file__)); SAL = os.path.join(AQUI, 'recursos', 'sce_sys_arte'); CON = os.path.join(SAL, 'livearea', 'contents')

def abre(r):
    im = Image.open(r).convert('RGBA'); f = Image.new('RGBA', im.size, (255, 255, 255, 255)); f.alpha_composite(im); return f.convert('RGB')

def guarda(im, ruta):
    q = im.quantize(colors=255, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.FLOYDSTEINBERG)
    pal = q.getpalette()[:768]; q.putpalette(pal + [0] * (768 - len(pal))); q.save(ruta, bits=8); print(ruta, im.size)

def cubre(im, w, h, dx=.5):      # llena w x h sin deformar; dx: que parte del sobrante se corta por la izquierda
    e = max(w / im.width, h / im.height); im = im.resize((round(im.width * e), round(im.height * e)), Image.LANCZOS)
    x, y = int((im.width - w) * dx), (im.height - h) // 2; return im.crop((x, y, x + w, y + h))

def titulo(im):      # los botones de arriba de la LiveArea (desde x = 273 del fondo) tapaban el final del titulo: se achica al 78 %
    x0, y0, x1, y1 = 4, 22, 372, 80; z = im.crop((x0, y0, x1, y1)); w, h = z.size
    p = im.crop((385, y0, 385 + w // 2, y1)); papel = Image.new('RGB', (w, h)); papel.paste(p, (0, 0)); papel.paste(ImageOps.mirror(p), (w - p.width, 0))      # papel limpio de al lado
    m = Image.new('L', (w, h), 0); ImageDraw.Draw(m).rectangle((5, 5, w - 6, h - 6), fill=255); m = m.filter(ImageFilter.GaussianBlur(3))
    letras = Image.new('RGB', (w, h), (255, 255, 255)); c = z.point(lambda v: min(255, int(v * 255 / 236))); c = c.resize((int(w * .78), int(h * .78)), Image.LANCZOS)
    letras.paste(c, (4, 6)); im = im.copy(); im.paste(Image.composite(ImageChops.multiply(papel, letras), z, m), (x0, y0)); return im

fondo, arranque, icono, iniciar = map(abre, sys.argv[1:5])
os.makedirs(CON, exist_ok=True)
guarda(cubre(icono, 128, 128), os.path.join(SAL, 'icon0.png'))
guarda(cubre(arranque, 960, 544), os.path.join(SAL, 'pic0.png'))
fondo = titulo(fondo)
guarda(cubre(fondo, 840, 500, .3), os.path.join(CON, 'bg.png'))
# la espada, entera, por encima del boton azul "Iniciar" (tapa de y 121 a 153)
esp = iniciar.crop((320, 35, 640, 525)); esp.thumbnail((280, 118), Image.LANCZOS)
gate = Image.new('RGB', (280, 158), (255, 255, 255)); gate.paste(esp, ((280 - esp.width) // 2, 2)); guarda(gate, os.path.join(CON, 'startup.png'))
shutil.copy(os.path.join(AQUI, 'recursos', 'sce_sys', 'livearea', 'contents', 'template.xml'), CON)
