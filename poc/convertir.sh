# Convertidor del port (hito 8): lee TU copia de Transistor y deja en work/para_la_vita/transistor_poc/ todo lo que la Vita
# necesita, con los nombres que pide el port. Lo lanza CONVERTIR.bat (doble clic) o, en Git Bash / MSYS2: bash poc/convertir.sh [Content]
# No descarga nada, no instala nada y no envia nada fuera del equipo. Se puede repetir: lo que ya esta hecho se salta.
# Registro completo en work/convertir.log.
set -u
P=$(cd "$(dirname "$0")" && pwd)                       # poc/
R=$(dirname "$P")                                      # raiz del repositorio
W=$R/work; S=$W/datos; F=$W/para_la_vita/transistor_poc
mkdir -p "$W" "$S"; LOG=$W/convertir.log; : > "$LOG"
export PATH="/c/msys64/ucrt64/bin:$PATH"

paso() { echo; echo "== $*"; echo "== $*" >> "$LOG"; }
mal() { echo; echo "ERROR: $*"; echo "Mira $LOG para el detalle."; echo "ERROR: $*" >> "$LOG"; exit 1; }
corre() { echo "\$ $*" >> "$LOG"; "$@" >> "$LOG" 2>&1 || mal "fallo: $*"; }
hecho() { [ -s "$1" ] && echo "   ya estaba: ${1#$W/}"; }

# ---- 1. Herramientas ----
paso "1/7 Herramientas"
PY=""; for c in python3 python py; do if command -v $c >/dev/null 2>&1 && $c -c "import PIL" >/dev/null 2>&1; then PY=$c; break; fi; done
[ -n "$PY" ] || mal "hace falta Python 3 con Pillow (pip install pillow). Python de Windows o de MSYS2, cualquiera vale."
command -v gcc >/dev/null 2>&1 || mal "hace falta gcc de MSYS2 UCRT64 (pacman -S mingw-w64-ucrt-x86_64-gcc). Ver INSTRUCCIONES.md."
echo "   Python: $($PY --version 2>&1); gcc: $(gcc -dumpversion)"
mkdir -p "$W/bin"
if [ ! -x "$W/bin/fsb2ogg.exe" ]; then corre gcc -O2 "$P/fsb2ogg.c" -o "$W/bin/fsb2ogg.exe" -static -lvorbisfile -lvorbisenc -lvorbis -logg; fi
if [ ! -x "$W/bin/bik2vta.exe" ]; then corre gcc -O2 "$P/bik2vta.c" -o "$W/bin/bik2vta.exe"; fi

# ---- 2. Copia del juego ----
paso "2/7 Copia del juego"
C=${1:-}
if [ -z "$C" ]; then for d in "/c/Program Files (x86)/Steam/steamapps/common/Transistor/Content" "/c/Program Files/Steam/steamapps/common/Transistor/Content" "/d/SteamLibrary/steamapps/common/Transistor/Content" "/e/SteamLibrary/steamapps/common/Transistor/Content"; do [ -d "$d" ] && { C=$d; break; }; done; fi
[ -n "$C" ] && [ -d "$C/Scripts" ] || mal "no encuentro la copia. Pasa la carpeta Content: CONVERTIR.bat \"D:\\...\\Transistor\\Content\""
echo "   $C"
# la version probada: dos archivos que la identifican (si no coinciden, puede funcionar, pero no esta probado)
H1=$(sha256sum "$C/Scripts/Welcome01.scripts" | cut -c1-64); H2=$(sha256sum "$C/Game/Animations/MuseAnimations.xml" | cut -c1-64)
if [ "$H1" = 489ae4c9349fef05c87b697b2c187b9c19da8b3adaa21e0f759afe21195a827d ] && [ "$H2" = 96fb55da41e48995d2ec7ffe4f1ab8278ed871332bf89b0b34eb8ce4b0c79fe0 ]; then echo "   version probada (Steam)"
else echo "   AVISO: no es la version probada (Steam, 2026). Sigo, pero puede fallar."; echo "aviso: hash $H1 $H2" >> "$LOG"; fi
DLL="$(dirname "$C")/x64/binkw.dll"; [ -f "$DLL" ] || mal "no esta x64/binkw.dll junto a Content (hace falta para los videos)"
WC=$(cygpath -w "$C" 2>/dev/null || echo "$C")

# ---- 3. Datos del mapa ----
paso "3/7 Interfaz, textos, animaciones y datos comunes"
mkdir -p "$S/escena" "$S/mapas2" "$S/port1" "$S/fuentes" "$S/hud" "$S/son" "$S/video" "$S/term"
cd "$P"
hecho "$S/escena/Welcome01.bin" || corre $PY escena.py "$C" Welcome01 "$S/escena/Welcome01.bin" 0.75
hecho "$S/mapas2/Welcome01.bin" || corre $PY mapas.py "$C" "$S/mapas2"
hecho "$S/port1/Welcome01.lub" || corre $PY guiones.py "$C/Scripts" Welcome01 "$S/port1/Welcome01.lub"
hecho "$S/port1/Fx_Welcome01l.bin" || corre $PY fx.py "$C" Welcome01 "$S/port1/Fx_Welcome01l.bin"
hecho "$S/port1/FxGolpes.bin" || corre $PY fx.py "$C" Golpes "$S/port1/FxGolpes.bin"
hecho "$S/fuentes/RalewaySemiBold32.fnt" || corre $PY fuentes.py "$C" "$S/fuentes" RalewaySemiBold22 RalewaySemiBold32
hecho "$S/fuentes/Textos.es.txt" || corre $PY textos.py "$C" es "$S/fuentes/Textos.es.txt"
hecho "$S/hud/Subtitulos.es.txt" || corre $PY subtitulos.py "$C" es "$S/hud/Subtitulos.es.txt"
hecho "$S/hud/Hud.bin" || corre $PY hud.py "$C" "$S/hud/Hud.bin"
hecho "$S/hud/Usables.txt" || corre $PY usables.py "$C" "$S/hud/Usables.txt"
hecho "$S/hud/Arenas.txt" || corre $PY arenas.py "$C" Welcome01 "$S/hud/Arenas.txt"
hecho "$S/hud/IA.txt" || TRANSISTOR="$WC" corre $PY ia.py "$S/hud/IA.txt"
hecho "$S/port1/Bloom.txt" || corre $PY bloom.py "$C" "$S/port1/Bloom.txt"
hecho "$S/port1/AnimsRed.txt" || corre $PY anims.py "$C" "$S/port1/AnimsRed.txt" MuseSwordPullHoldStatic MuseSwordPullHold MuseSwordPullReady MuseSwordPullReadyLoop MuseSwordPullYank MuseSwordPullIdle MuseSwordTakingIdle MuseSwordTakingGetup MuseGetUp MusePhaseIn
hecho "$S/port1/AnimsAtaque.txt" || corre $PY anims.py "$C" "$S/port1/AnimsAtaque.txt" MuseCharge MuseFire MuseReturnToIdle
hecho "$S/port1/AnimsPoderes.txt" || corre $PY anims.py "$C" "$S/port1/AnimsPoderes.txt" MuseQuickCastCharge MuseQuickCast MuseInstantCast MuseBlinkFireFast MuseBlinkReturnToIdle
hecho "$S/port1/AnimsCanto.txt" || corre $PY anims.py "$C" "$S/port1/AnimsCanto.txt" MuseSingingStart MuseSingingLoop MuseSingingStop MuseSingingStopSlow
hecho "$S/port1/AnimsEspina.txt" || corre $PY anims.py "$C" "$S/port1/AnimsEspina.txt" MuseUppercutComplete
hecho "$S/port1/AnimsCuna.txt" || corre $PY anims.py "$C" "$S/port1/AnimsCuna.txt" MuseCradle=
hecho "$S/port1/AnimsDuelo.txt" || corre $PY anims.py "$C" "$S/port1/AnimsDuelo.txt" MusePassedOut
hecho "$S/port1/AnimsFinal.txt" || corre $PY anims.py "$C" "$S/port1/AnimsFinal.txt" MuseFinalActIntro MuseFinalActStart MuseFinalActLoop MuseFinalActEnd=
hecho "$S/port1/AnimsSinChaqueta.txt" || corre $PY anims.py "$C" "$S/port1/AnimsSinChaqueta.txt" MuseIdleNoJacket MuseWalkNoJacket MusePhaseIn
hecho "$S/port1/AnimsFunciones.txt" || corre $PY anims.py "$C" "$S/port1/AnimsFunciones.txt" MuseQuickAttack MuseSustainedFireFocusCharge MuseSustainedFireFast MuseSustainedReturnToIdleFast MuseQuickAttackLongerCharge MuseQuickAttackLongerFire MuseFloatingCharge MuseFloatingAttack MuseSummonCharge MuseSummonFire MuseUppercutCharge MuseUppercutFire MusePostAttackDisable MusePowerLost
hecho "$S/port1/AnimsGuion.txt" || corre $PY anims.py "$C" "$S/port1/AnimsGuion.txt" MuseCombatOverIntro MuseCombatOverOutro MuseCombatOverIdle MuseObserve MuseExamine MuseSelfBuff MuseFidgetEye MuseFullWipe MuseFullWipeFading MuseInteract MuseWeaponHigh MuseWeaponLow MuseReloadPowerMenu MuseSocket MuseSocketReturn MuseCombatOverLevelUpEnter MuseFlourishStop MuseFlourishJumpPadStop MuseFlourishJumpPad MuseFlourishJumpStart MuseFlourishJumpEnd MuseFlourish MuseReloadIdle

# ---- 4. Sonido ----
paso "4/7 Sonido (puede tardar unos minutos)"
hecho "$S/son/Sonidos.txt" || corre $PY sonidos.py "$C" "$(cygpath -w "$W/bin/fsb2ogg.exe" 2>/dev/null || echo "$W/bin/fsb2ogg.exe")" "$S/son" Welcome01
# en una instalacion desde cero todos los sonidos van sueltos: el paquete queda vacio (el port lo admite)
if ! hecho "$S/son/Paquete11.pak"; then (cd "$S/son" && ls *.ogg) > "$S/son_sueltos.txt"; corre $PY paquete_son.py "$S/son" "$S/son/Paquete11.pak" "$S/son_sueltos.txt"; fi

# ---- 5. Videos ----
paso "5/7 Videos (Red al 67 %, interfaz al 50 %)"
for v in MuseIdle MuseRun MuseStop MuseFidget MuseAttack MuseBlink MuseSinging MuseIdleNoJacket MuseWalkNoJacket MuseSwordPullIntro MuseSwordPull MuseSwordPullIdle MuseSwordTaking MuseGetUp MuseStartScreen MuseUppercut MuseCradle MuseFinalAct MuseFinalActIntro MuseQuickAttack MusePowerLost MuseDeath MuseSustainedAttack MusePostAttackDisable MuseSummon MuseExamine MuseSelfBuff MuseSocket MuseScreenLevelUp MuseScreenIdle MuseScreenIdleIntro MuseFlourish MuseFidgetEye MuseReload; do
  hecho "$S/video/${v}_67.vta" || corre "$W/bin/bik2vta.exe" "$DLL" "$C/Movies/$v.bik" "$S/video/${v}_67.vta" 67
done
hecho "$S/port1/VideosRed.txt" || corre $PY videosred.py "$C" "$S/video" "$S/port1/VideosRed.txt" "$S/port1/AnimsFunciones.txt" "$S/port1/AnimsGuion.txt"
for v in FlusherIdle FlusherRun FlusherAttack HaunterHealerIdle HaunterAttack HaunterWalk HaunterDash HaunterGlitch HaunterProjectile HaunterHeadCloaker HaunterHead HaunterHeadMover HaunterHeadShooter SybilIdle SybilAttack SybilCrawl BerserkerTransition MonsterAttackVertical MonsterAttackVerticalOut MonsterAttackWall MonsterTail MonsterHeadDeath RoyceBotIdle SwordPlug SwordPlugFx RoyceIdle RoyceRun RoyceAttack RoyceQuickAttack RoyceBlink RoycePowerLost RoyceDeath ImprintStatueA ImprintStatueB ImprintStatueCube Logo; do hecho "$S/video/${v}_50.vta" || corre "$W/bin/bik2vta.exe" "$DLL" "$C/Movies/$v.bik" "$S/video/${v}_50.vta" 50; done      # cuerpos de Sybil, de la espina y del robot de Royce
UI="TerminalScreenStartUp TerminalScreenContent TerminalScreenContentNewsA TerminalScreenContentNewsB TerminalScreenResults TerminalScreenShutDown CombatOverIn CombatOverOut"
for v in $UI; do hecho "$S/term/$v.vta" || corre "$W/bin/bik2vta.exe" "$DLL" "$C/Movies/$v.bik" "$S/term/$v.vta" 50; done
hecho "$S/term/GameEndBackground.vta" || corre "$W/bin/bik2vta.exe" "$DLL" "$C/Movies/GameEndBackground.bik" "$S/term/GameEndBackground.vta" 50
hecho "$S/term/VidFin.bin" || corre $PY videoui.py "$S/term" "$S/term/VidFin.bin" GameEndBackground
hecho "$S/term/VidUI.bin" || corre $PY videoui.py "$S/term" "$S/term/VidUI.bin" $UI

# ---- 6. Los mapas (escena, choques, guiones, efectos, zonas de pelea y sonidos de cada uno) ----
paso "6/7 Los mapas del juego (lo que mas tarda)"
CONTENT="$WC" PY="$PY" PROCESOS="${PROCESOS:-4}" bash "$P/todos.sh" 2>&1 | tee -a "$LOG" | tee "$W/mapas.txt"
grep -q ': 0 fallos' "$W/mapas.txt" || mal "no se convirtio ningun mapa"
grep -q ': [1-9][0-9]* fallos' "$W/mapas.txt" && mal "hay mapas con fallos: mira work/mapas/<mapa>/conv.log"

# ---- 7. Carpeta para la Vita ----
paso "7/7 Carpeta para la Vita"
rm -rf "$F"; ORIGEN="$S" DESTINO="$F" COPIA=1 corre bash "$P/datos_pc.sh"
rm -rf "$F/app0"                                       # las fuentes libres ya van dentro del VPK
for d in "$W"/mapas/*/; do m=$(basename "$d"); mkdir -p "$F/mapas/$m"
  for k in escena.bin choques.bin choques_ids.bin guiones.lub fx.bin arenas.txt sonidos.txt; do [ -f "$d$k" ] && cp "$d$k" "$F/mapas/$m/"; done
  [ -d "$W/son/$m" ] && cp -n "$W/son/$m/"*.ogg "$F/port3/son/" 2>/dev/null
done
cat > "$W/para_la_vita/LEEME.txt" <<'E'
Datos de Transistor para el port de PS Vita, sacados de TU copia del juego. Son solo para tu uso: no los compartas.

1. Instala el VPK del port (TransistorVita-v0.2-alpha.vpk) con VitaShell.
2. Copia la carpeta transistor_poc entera a ux0:data/ de la consola (por FTP o USB desde VitaShell),
   para que quede ux0:data/transistor_poc/port1, port2, port3, mapas.
3. Abre el juego. START abre el menu MODS (fuente, subtitulos, vista, salir).
E
N=$(find "$F" -type f | wc -l); T=$(du -sm "$F" | cut -f1)
echo; echo "Listo: $N archivos, $T MB en work/para_la_vita/transistor_poc. Lee work/para_la_vita/LEEME.txt."
