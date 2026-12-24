"""Convertidor (PC): imagenes de la interfaz de combate (InGameUI.xml: HealthUI y WeaponUI) de TU copia, para hud.cpp.
Uso: python hud.py <Content> <salida Hud.bin>
Formato 'HUD1': n paginas (w, h, bytes DXT5) y n imagenes: nombre[64], u0 v0 u1 v1 (en su pagina), pagina, x0 y0 x1 y1
(respecto al centro de la imagen original, en coordenadas de 1920x1080). Alfa premultiplicada, como fx.py."""
import io, struct, sys
from PIL import Image, ImageChops
from paquetes import manifiestos, carga_atlas, limpia

C, SAL = sys.argv[1:3]
IMGS = ['GUI\\Widgets\\FocusBarBG\\FocusBarBG0001',
        'GUI\\Widgets\\focus_bar_walk_fill', 'GUI\\Widgets\\focus_bar_walk_cap_left', 'GUI\\Widgets\\focus_bar_walk_cap_right', 'GUI\\Widgets\\focus_bar_walk_icon',
        'GUI\\Widgets\\focus_bar_power_fill', 'GUI\\Widgets\\focus_bar_power_cap_left', 'GUI\\Widgets\\focus_bar_power_cap_right',
        'GUI\\Widgets\\focus_bar_unused_fill_tile', 'GUI\\Widgets\\focus_bar_unused_cap_left', 'GUI\\Widgets\\focus_bar_unused_cap_right',
        'GUI\\HUD\\HP_Bar_Fill_Hit', 'GUI\\HUD\\HP_Bar_Fill', 'GUI\\HUD\\HP_Bar_Front', 'GUI\\HUD\\HP_Bar_End_Glow',
        'GUI\\HUD\\HUD_Back', 'GUI\\HUD\\HUD_Active_Slot',
        'GUI\\HUD\\HUD_Slot_Icon_Front_Cross', 'GUI\\HUD\\HUD_Slot_Icon_Front_Square', 'GUI\\HUD\\HUD_Slot_Icon_Front_Triangle', 'GUI\\HUD\\HUD_Slot_Icon_Front_Circle',
        'GUI\\Icons\\Powers\\power_slam01', 'GUI\\Icons\\Powers\\power_snipe01', 'GUI\\Icons\\Powers\\power_clusterbomb01', 'GUI\\Icons\\Powers\\power_blink_01',
        'GUI\\HUD\\Subtitle_shadow']
REC, DONDE = manifiestos(C)
# iconos de las funciones de Red (PlayerWeapons.xml, Icon de GUI\Icons\Powers) para la pantalla de mejora (mejora.cpp);
# Cartas.txt (junto a la salida): "carta icono" de cada una, con el icono en minusculas como lo busca hud.cpp
import os, re
_pw = open(os.path.join(C, 'Game', 'Weapons', 'PlayerWeapons.xml'), encoding='utf-8-sig').read()
CARTAS = []
for m in re.finditer(r'<Weapon\s([^>]*)>', _pw):
    n, ic = re.search(r'\bName="([^"]+)"', m.group(1)), re.search(r'\bIcon="(GUI\\\\Icons\\\\Powers[^"]+)"', m.group(1))
    if n and ic: CARTAS.append((n.group(1), ic.group(1).replace('\\\\', '\\')))
if not any(n == 'Summon' for n, _ in CARTAS): CARTAS.append(('Summon', 'GUI\\Icons\\Powers\\power_summon'))
# limitadores: cada uno, con el icono dorado de su enemigo
CARTAS += [(n, 'GUI\\Icons\\Limiters\\limiter_icon_%s_gold' % e) for n, e in (('Egg_Shield', 'speeder'), ('Egg_HatchTime', 'priest'), ('Egg_HatchExplosion', 'demolisher'), ('Egg_MultiSpawn', 'popper'), ('Egg_FakeSpawn', 'zoner'),
    ('Limiter_DeathPenalty', 'suppressor'), ('Limiter_SupplyPenalty', 'shielder'), ('Limiter_NoRecycles', 'flusher'), ('Limiter_NoAutoFocus', 'lobber'), ('Limiter_EscalatingFights', 'haunter'))]
for _, ic in CARTAS:
    if ic not in IMGS: IMGS.append(ic)
with open(os.path.join(os.path.dirname(SAL) or '.', 'Cartas.txt'), 'w', newline='\n') as _f:
    for n, ic in CARTAS: _f.write('%s %s\n' % (n, ic.split('\\')[-1].lower()))
nombres = [limpia(n) for n in IMGS]
faltan = [n for n in nombres if n not in REC]
if faltan: print('faltan', faltan); sys.exit(1)
IM = carga_atlas(C, DONDE, {REC[n][10] for n in nombres})
lista = []
for n in nombres:
    g = REC[n]; im = IM[g[10]].crop((g[0], g[1], g[0] + g[2], g[1] + g[3]))
    r_, g_, b_, a_ = im.split(); im = Image.merge('RGBA', [ImageChops.multiply(c, a_) for c in (r_, g_, b_)] + [a_])
    lista.append((n, im))
TAM = 2048; pagina = Image.new('RGBA', (TAM, TAM)); px = py = fila = 0; pos = {}
for n, im in sorted(lista, key=lambda t: -t[1].height):
    w, h = (im.width + 7) & ~3, (im.height + 7) & ~3
    if px + w > TAM: px = 0; py += fila; fila = 0
    fila = max(fila, h); pagina.paste(im, (px + 2, py + 2)); pos[n] = (px + 2, py + 2, im.width, im.height); px += w
alto = 1
while alto < py + fila: alto *= 2
pagina = pagina.crop((0, 0, TAM, alto))
with open(SAL, 'wb') as o:
    b = io.BytesIO(); pagina.save(b, 'DDS', pixel_format='DXT5'); d = b.getvalue()[128:]
    o.write(struct.pack('<4s2I', b'HUD1', 1, len(nombres)) + struct.pack('<3I', TAM, alto, len(d)) + d)
    for n in nombres:
        g = REC[n]; X, Y, w, h = pos[n]; ex, ey = g[8] or 1, g[9] or 1
        x0 = g[4] * ex - g[6] / 2; y0 = g[5] * ey - g[7] / 2
        nom = n.split('\\')[-1].encode()[:63]
        o.write(struct.pack('<64s4fI4f', nom, X / TAM, Y / alto, (X + w) / TAM, (Y + h) / alto, 0, x0, y0, x0 + g[2] * ex, y0 + g[3] * ey))
print('Hud.bin: %d imagenes, pagina %dx%d (%.0f KB)' % (len(nombres), TAM, alto, len(d) / 1024))
