// Guardado al salir del mapa (hito 8; se incluye en juego.cpp despues de mods.cpp). Cuando los guiones piden el mapa siguiente
// (LoadMap), se escribe save/partida.txt con lo que el resto del juego necesitaria: el mapa al que se va, las banderas encendidas,
// los contadores, la mano, las funciones guardadas y las conocidas. Formato propio, de texto, una cosa por linea.
// La v0.1 solo tiene Welcome01: tras guardar se muestra una pantalla de fin y la partida no se puede continuar todavia.
static bool partidaGuardada = false; static float finA = 0;

static void guardaPartida(const std::string& mapa) {
#ifdef __vita__
    sceIoMkdir(DIR "save", 0777);
#else
    mkdir(DIR "save");
#endif
    // primero a un temporal y luego se cambia el nombre: si se corta a medias, la partida anterior sigue entera
    FILE* a = fopen(DIR "save/partida.tmp", "w"); if (!a) { nota("partida: no se pudo escribir save/partida.tmp\n"); return; }
    fprintf(a, "version=1\nmapa=%s\nviene_de=Welcome01\n", mapa.c_str());
    int nb = 0, nc = 0;
    for (auto& b : banderas) if (b.second) { fprintf(a, "bandera=%s\n", b.first.c_str()); nb++; }
    for (auto& c : contadores) { fprintf(a, "contador=%s=%d\n", c.first.c_str(), c.second); nc++; }
    for (int i = 0; i < 4; i++) fprintf(a, "mano%d=%s\n", i + 1, mano[i].c_str());
    for (auto& g : guardadas) fprintf(a, "guardada=%s\n", g.c_str());
    for (auto& c : cartas) fprintf(a, "conocida=%s\n", c.c_str());
    fprintf(a, "fin=1\n");
    bool ok = fflush(a) == 0; fclose(a);
    if (!ok) { nota("partida: fallo al escribir\n"); return; }
#ifdef __vita__
    sceIoRemove(DIR "save/partida.txt"); ok = sceIoRename(DIR "save/partida.tmp", DIR "save/partida.txt") >= 0;
#else
    remove(DIR "save/partida.txt"); ok = rename(DIR "save/partida.tmp", DIR "save/partida.txt") == 0;
#endif
    partidaGuardada = ok;
    nota("partida: %s save/partida.txt (mapa %s, %d banderas, %d contadores)\n", ok ? "guardada en" : "NO se pudo renombrar", mapa.c_str(), nb, nc);
}

// pantalla de fin de la v0.1: aparece 2 s despues de guardar, encima de todo menos del menu MODS
static void finDibuja(float dt) {
    if (!partidaGuardada) return; static float espera = 2; if ((espera -= dt) > 0) return;
    finA = std::min(1.f, finA + dt / 1.5f); float a = finA;
    rectUI(0, 0, 960, 544, 0xff000000, a);
    const char* l1 = "Fin de Welcome01"; const char* l2 = "Partida guardada. El resto del juego aún no está en este port.";
    const char* l3 = "START: menú (Salir del juego)";
    float w1 = anchoTexto(fuenteGrande, l1, .9f), w2 = anchoTexto(fuenteChica, l2, .7f), w3 = anchoTexto(fuenteChica, l3, .6f);
    escribe(fuenteGrande, l1, 480 - w1 / 2, 220, 0xffebffb0, .9f, a);
    escribe(fuenteChica, l2, 480 - w2 / 2, 280, 0xffd0d0d0, .7f, a);
    escribe(fuenteChica, l3, 480 - w3 / 2, 330, 0xffa0a0a0, .6f, a);
}
