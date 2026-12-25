cmake_minimum_required(VERSION 3.16)
project(trpoc C CXX)
include("$ENV{VITASDK}/share/vita.cmake" REQUIRED)
set(VITA_MKSFOEX_FLAGS "-d ATTRIBUTE2=12")
add_executable(trpoc main.c)
target_compile_options(trpoc PRIVATE -O2 -Wall)
target_link_libraries(trpoc PRIVATE vitaGL vitashark SceShaccCgExt mathneon taihen_stub SceShaccCg_stub
    SceKernelDmacMgr_stub SceCommonDialog_stub SceGxm_stub SceDisplay_stub SceSysmodule_stub SceAppMgr_stub
    SceCtrl_stub SceTouch_stub ScePower_stub SceLibKernel_stub stdc++ pthread m c)
vita_create_self(eboot.bin trpoc UNSAFE)
vita_create_vpk(trpoc.vpk TRSPOC001 eboot.bin VERSION "01.00" NAME "Transistor prueba")

# Prueba 3: video con alfa (mismo Title ID: sustituye a la prueba 2 en la consola)
add_executable(trvideo video.c)
target_compile_options(trvideo PRIVATE -O3 -Wall)
get_target_property(LIBS trpoc LINK_LIBRARIES)
target_link_libraries(trvideo PRIVATE ${LIBS})
vita_create_self(video.bin trvideo UNSAFE)
vita_create_vpk(trvideo.vpk TRSPOC001 video.bin VERSION "01.00" NAME "Transistor prueba")

# Prueba 4: audio sin FMOD
add_executable(traudio audio.c)
target_compile_options(traudio PRIVATE -O3 -Wall -ffast-math -mfpu=neon)
target_link_libraries(traudio PRIVATE vorbisfile vorbis ogg SceAudio_stub ScePower_stub m)
vita_create_self(audio.bin traudio UNSAFE)
vita_create_vpk(traudio.vpk TRSPOC001 audio.bin VERSION "01.00" NAME "Transistor prueba")

# Prueba 5a: guiones Lua (lua51/ es Lua 5.1.5, sin el interprete de consola)
file(GLOB LUA51 lua51/*.c)
add_executable(trguion guion.c ${LUA51})
target_compile_options(trguion PRIVATE -O2 -w)
target_link_libraries(trguion PRIVATE ScePower_stub m)
vita_create_self(guion.bin trguion UNSAFE)
vita_create_vpk(trguion.vpk TRSPOC001 guion.bin VERSION "01.00" NAME "Transistor prueba")


# Prueba 6: escena real con todo a la vez
add_executable(trescena escena.cpp video.c audio.c guion.c ${LUA51})
target_compile_definitions(trescena PRIVATE ESCENA)
target_compile_options(trescena PRIVATE -O2 -w -mfpu=neon)
target_link_libraries(trescena PRIVATE vorbisfile vorbis ogg SceAudio_stub ${LIBS})
vita_create_self(escena.bin trescena UNSAFE)
vita_create_vpk(trescena.vpk TRSPOC001 escena.bin VERSION "01.00" NAME "Transistor prueba")

# Hito 1 del port: Red se mueve por Welcome01
add_executable(trjuego juego.cpp relleno.c ${LUA51})
set(RELLENO 16384)      # ver relleno.c
set_source_files_properties(relleno.c PROPERTIES COMPILE_DEFINITIONS RELLENO=${RELLENO})
target_compile_options(trjuego PRIVATE -O2 -w -mfpu=neon -ffunction-sections -fdata-sections)
target_link_options(trjuego PRIVATE -Wl,--gc-sections -Wl,-u,relleno_velf)      # quita codigo muerto; ademas, con ciertos tamanos vita-elf-create se caia (0xC0000374)
target_link_libraries(trjuego PRIVATE vorbisfile vorbis ogg SceAudio_stub ScePvf_stub ${LIBS})
vita_create_self(juego.bin trjuego UNSAFE)
# Hito 8: icono y LiveArea propios (livearea.py) y las 15 fuentes libres del menu MODS (SIL OFL 1.1, con sus licencias)
set(R ${CMAKE_CURRENT_SOURCE_DIR}/recursos)
# arte del usuario (livearea_arte.py) si esta; si no, el dibujo propio de livearea.py
set(ARTE ${R}/sce_sys)
if(EXISTS ${R}/sce_sys_arte/icon0.png)
  set(ARTE ${R}/sce_sys_arte)
endif()
set(VPK_FICH FILE ${ARTE}/icon0.png sce_sys/icon0.png FILE ${ARTE}/livearea/contents/bg.png sce_sys/livearea/contents/bg.png
    FILE ${ARTE}/livearea/contents/startup.png sce_sys/livearea/contents/startup.png FILE ${ARTE}/livearea/contents/template.xml sce_sys/livearea/contents/template.xml
    FILE ${R}/fuentes/LICENCIAS.md fuentes/LICENCIAS.md)
if(EXISTS ${ARTE}/pic0.png)
  list(APPEND VPK_FICH FILE ${ARTE}/pic0.png sce_sys/pic0.png)
endif()
file(GLOB TTFS ${R}/fuentes/*.ttf)
foreach(t ${TTFS})
  get_filename_component(n ${t} NAME)
  list(APPEND VPK_FICH FILE ${t} fuentes/${n})
endforeach()
file(GLOB OFLS ${R}/fuentes/licencias/*.txt)
foreach(t ${OFLS})
  get_filename_component(n ${t} NAME)
  list(APPEND VPK_FICH FILE ${t} fuentes/licencias/${n})
endforeach()
# el mismo ejecutable en dos VPK: el de pruebas (TRSPOC001) y el de la v0.1-alpha (TRSV00001). Los dos leen ux0:data/transistor_poc/
vita_create_vpk(trjuego.vpk TRSPOC001 juego.bin VERSION "01.00" NAME "Transistor (pruebas)" ${VPK_FICH})
# la macro de VitaSDK acumula las opciones del VPK anterior (repite los archivos y falla): se vacian
set(VITA_PACK_VPK_FLAGS "")
set(VITA_MKSFOEX_FLAGS "-d ATTRIBUTE2=12")
vita_create_vpk(TransistorVita-v0.2.3-alpha.vpk TRSV00001 juego.bin VERSION "00.23" NAME "Transistor (port)" ${VPK_FICH})
