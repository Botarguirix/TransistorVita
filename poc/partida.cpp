// Partida y cambio de mapa (se incluye en juego.cpp despues de mods.cpp). Cuando los guiones piden el mapa siguiente (LoadMap) se escribe
// save/partida.txt y el juego se relanza a si mismo: cada mapa empieza con la memoria limpia. Al arrancar, si hay partida, se sigue por su mapa.
// Se guarda: banderas, contadores, mano y funciones, y las variables que los guiones marcan con PersistVariable. Formato propio, de texto.
#ifdef __vita__
#include <psp2/appmgr.h>
#else
#include <process.h>
#endif
static bool partidaGuardada = false, sinMapa = false; static float finA = 0;

// una variable de los guiones como codigo Lua (numeros, cadenas, si/no y tablas de eso)
static void escribeLua(lua_State* l, int i, std::string& o, int hondo) {
    if (i < 0) i = lua_gettop(l) + i + 1; char b[64];
    switch (lua_type(l, i)) {
    case LUA_TNUMBER: snprintf(b, sizeof b, "%.10g", lua_tonumber(l, i)); o += b; break;
    case LUA_TBOOLEAN: o += lua_toboolean(l, i) ? "true" : "false"; break;
    case LUA_TSTRING: { o += '"'; size_t n; const char* s = lua_tolstring(l, i, &n); for (size_t k = 0; k < n; k++) { unsigned char c = s[k]; if (c == '"' || c == '\\' || c < 32) { snprintf(b, sizeof b, "\\%03d", c); o += b; } else o += (char)c; } o += '"'; break; }
    case LUA_TTABLE: if (hondo > 8) { o += "nil"; break; } o += '{';
        lua_checkstack(l, 8); lua_pushnil(l); while (lua_next(l, i)) { int tk = lua_type(l, -2), tv = lua_type(l, -1);
            if ((tk == LUA_TNUMBER || tk == LUA_TSTRING) && (tv == LUA_TNUMBER || tv == LUA_TBOOLEAN || tv == LUA_TSTRING || tv == LUA_TTABLE)) { o += '['; escribeLua(l, -2, o, hondo + 1); o += "]="; escribeLua(l, -1, o, hondo + 1); o += ','; }
            lua_pop(l, 1); }
        o += '}'; break;
    default: o += "nil";
    }
}
static void guardaPartida(const std::string& mapa) {
#ifdef __vita__
    sceIoMkdir(DIR "save", 0777);
#else
    mkdir(DIR "save");
#endif
    // primero a un temporal y luego se cambia el nombre: si se corta a medias, la partida anterior sigue entera
    FILE* a = fopen(DIR "save/partida.tmp", "w"); if (!a) { nota("partida: no se pudo escribir save/partida.tmp\n"); return; }
    fprintf(a, "version=2\nmapa=%s\nviene_de=%s\n", mapa.c_str(), mapaActual.c_str());
    int nb = 0, nc = 0, nv = 0;
    for (auto& b : banderas) if (b.second) { fprintf(a, "bandera=%s\n", b.first.c_str()); nb++; }
    for (auto& c : contadores) { fprintf(a, "contador=%s=%d\n", c.first.c_str(), c.second); nc++; }
    for (int i = 0; i < 4; i++) fprintf(a, "mano%d=%s\n", i + 1, mano[i].c_str());
    for (auto& g : guardadas) fprintf(a, "guardada=%s\n", g.c_str());
    mejorasGuarda(a);
    for (auto& c : rotas) fprintf(a, "rota=%s=%d\n", c.first.c_str(), c.second);
    for (auto& c : cartas) fprintf(a, "conocida=%s\n", c.c_str());
    for (auto& v : persistentes) { std::string o; lua_getglobal(L, v.c_str()); if (!lua_isnil(L, -1)) { escribeLua(L, -1, o, 0); fprintf(a, "lua=%s=%s\n", v.c_str(), o.c_str()); nv++; } lua_pop(L, 1); }
    fprintf(a, "fin=1\n");
    bool ok = fflush(a) == 0; fclose(a);
    if (!ok) { nota("partida: fallo al escribir\n"); return; }
#ifdef __vita__
    sceIoRemove(DIR "save/partida.txt"); ok = sceIoRename(DIR "save/partida.tmp", DIR "save/partida.txt") >= 0;
#else
    remove(DIR "save/partida.txt"); ok = rename(DIR "save/partida.tmp", DIR "save/partida.txt") == 0;
#endif
    partidaGuardada = ok;
    nota("partida: %s save/partida.txt (mapa %s, %d banderas, %d contadores, %d variables)\n", ok ? "guardada en" : "NO se pudo renombrar", mapa.c_str(), nb, nc, nv);
}
static bool hayMapa(const std::string& m) { FILE* f = fopen((DIR "mapas/" + m + "/guiones.lub").c_str(), "rb"); if (f) fclose(f); return f != nullptr || m == "Welcome01"; }
static bool nombreMapaVale(const std::string& m) { if (m.empty() || m.size() > 40) return false; for (char c : m) if (!isalnum((unsigned char)c)) return false; return true; }
// a que mapa se va: mapa.txt (pruebas) o la variable MAPA en el PC; si no, el de la partida; si no, el primero
static std::vector<std::string> partidaLineas;
static void eligeMapa() {
    std::string pide; nota("elige mapa\n");
#ifndef __vita__
    if (getenv("MAPA")) pide = getenv("MAPA");
#endif
    if (FILE* f = fopen(DIR "mapa.txt", "r")) { char b[64] = ""; if (fscanf(f, "%63s", b) == 1 && pide.empty()) pide = b; fclose(f); remove(DIR "mapa.txt"); }      // solo para este arranque: al cambiar de mapa manda la partida
    nota("mapa.txt: '%s'\n", pide.c_str()); std::string de, lin; bool entera = false;
    if (FILE* f = fopen(DIR "save/partida.txt", "r")) { int c; while ((c = fgetc(f)) != EOF) { if (c == '\r') continue; if (c != '\n') { lin += (char)c; continue; } if (lin.compare(0, 5, "mapa=") == 0) de = lin.substr(5); if (lin == "fin=1") entera = true; partidaLineas.push_back(lin); lin.clear(); } fclose(f); }
    if (!entera || !nombreMapaVale(de) || !hayMapa(de) || (!pide.empty() && pide != de)) partidaLineas.clear();
    mapaActual = nombreMapaVale(pide) && hayMapa(pide) ? pide : partidaLineas.size() ? de : "Welcome01";
    nota("mapa: %s%s\n", mapaActual.c_str(), partidaLineas.size() ? " (sigue la partida)" : "");
}
// despues de crear Lua y antes de los primeros guiones del mapa
static void restauraPartida() {
    struct Baja { ~Baja() { banderas.erase("ElevatorRideEnding"); } } baja;      // APROXIMADO: los tres mapas con ascensor usan la misma bandera y ninguno la baja; si viene puesta, el ascensor siguiente no para nunca
    if (partidaLineas.empty()) {
        if (mapaActual != "Welcome01") { banderas["PlayerArmed"] = true; for (auto& m : mano) cartas.insert(m); }      // mapa suelto, sin partida (pruebas): Red con sus cuatro primeras funciones
        return; }
    bool limpias = false; int nv = 0;
    for (auto& s : partidaLineas) {
        size_t i = s.find('='); if (i == std::string::npos) continue; std::string k = s.substr(0, i), v = s.substr(i + 1);
        if (k == "bandera") banderas[v] = true;
        else if (k == "contador") { size_t j = v.rfind('='); if (j != std::string::npos) contadores[v.substr(0, j)] = atoi(v.c_str() + j + 1); }
        else if (k.size() == 5 && k.compare(0, 4, "mano") == 0 && k[4] >= '1' && k[4] <= '4') mano[k[4] - '1'] = v;
        else if (k == "guardada") { if (!limpias) { guardadas.clear(); limpias = true; } guardadas.push_back(v); }
        else if (k == "conocida") cartas.insert(v);
        else if (k == "mejora" || k == "pasiva") mejorasLee(k, v);
        else if (k == "rota") { size_t j = v.rfind('='); if (j != std::string::npos) rotas[v.substr(0, j)] = atoi(v.c_str() + j + 1); }
        else if (k == "lua") { size_t j = v.find('='); if (j == std::string::npos) continue; persistentes.insert(v.substr(0, j)); lua_State* q = L;
            if (luaL_dostring(q, v.c_str())) { nota("partida: variable mal: %s\n", lua_tostring(q, -1)); lua_pop(q, 1); } else nv++; }
    }
    // activas son solo las de los cuatro botones: las partidas de la prealpha apuntaban tambien otras, que se quedaban sin sitio
    for (auto i = cartas.begin(); i != cartas.end();) { std::string c = *i; if (std::find(mano, mano + 4, c) != mano + 4) { ++i; continue; }
        i = cartas.erase(i); if (!esMia(c)) guardadas.push_back(c); nota("partida: %s no estaba en ningun boton: guardada\n", c.c_str()); }
    nota("partida: seguida en %s con %d funciones y %d variables\n", mapaActual.c_str(), (int)cartas.size(), nv);
}
static void relanza(const std::string& m) {
    nota("%s", diarioG.c_str()); diarioG.clear(); notaDiferida = false; nota("relanza en %s\n", m.c_str()); notaVuelca();
#ifdef __vita__
    int e = sceAppMgrLoadExec("app0:eboot.bin", nullptr, nullptr); nota("sceAppMgrLoadExec: %08x\n", (unsigned)e); sinMapa = true;
#else
    if (!m.empty()) _putenv(("MAPA=" + m).c_str()); else _putenv("MAPA="); char ruta[1024]; GetModuleFileNameA(nullptr, ruta, sizeof ruta);
    SDL_Quit(); const char* arg[] = {"trjuego_pc", nullptr}; int e = (int)_spawnv(_P_WAIT, ruta, arg); _exit(e);
#endif
}
static void borraPartida() {
#ifdef __vita__
    sceIoRemove(DIR "save/partida.txt");
#else
    remove(DIR "save/partida.txt");
#endif
}
// tras guardar: al siguiente mapa en cuanto se acaba el fundido; si no estan sus datos, pantalla de fin
static void partidaPaso(float dt) {
    limitesPaso(dt);
    if (!partidaGuardada || sinMapa) return; static float espera = std::max(1.f, mapaEspera); if ((espera -= dt) > 0) return;
#ifndef __vita__
    if (getenv("UNMAPA")) { pcSalir = true; return; }      // pruebas: un solo mapa
#endif
    if (hayMapa(mapaSiguiente)) relanza(mapaSiguiente); else { sinMapa = true; nota("partida: no estan los datos de %s\n", mapaSiguiente.c_str()); }
}
// el epilogo: queda guardado en su propio mapa, sin cambiar de mapa
static void guardaFin() { guardaPartida(mapaActual); partidaGuardada = false; }
static void finSal() { guardaFin(); apunta("  > fin: salir\n"); modsSalir = true; }
// Recursion (nueva partida Plus): la historia desde Welcome01 con las funciones, lo comprado y el nivel; se olvida lo que es de la historia (cual es cual: APROXIMADO)
static void empiezaRecursion() {
    static const std::set<std::string> SIGUE = {"newGamePlus", "currentLevel", "cardLevel", "currentXP", "previousXP", "baseCombatXp", "numCardChoicesMade", "upgradeSlotsUnlocked", "supplyBonusesUnlocked", "levelingInitated", "MusicSheetsUnlocked", "SandboxCurrentLevels", "MechanicsHints", "archonMechanicsTaught", "firstTimeFunctionsHint"};
    lua_pushboolean(L, 1); lua_setglobal(L, "newGamePlus"); persistentes.insert("newGamePlus");
    for (auto i = persistentes.begin(); i != persistentes.end();) if (SIGUE.count(*i)) ++i; else i = persistentes.erase(i);
    for (auto i = contadores.begin(); i != contadores.end();) if (hayMapa(i->first)) i = contadores.erase(i); else ++i;      // MAP_LOADS
    for (auto& b : banderas) if (b.first != "HIDE_CURSOR" && !iaArmas.count(b.first) && b.first.compare(0, 6, "STORE_")) b.second = false;
    mapaSiguiente = "Welcome01"; mapaEspera = 1; guardaPartida(mapaSiguiente); apunta("  > recursion: LoadMap Welcome01 con %d funciones\n", (int)(cartas.size() + guardadas.size()));
}
static void finDibuja(float dt) {
    if (!sinMapa) return;
    finA = std::min(1.f, finA + dt / 1.5f); float a = finA;
    rectUI(0, 0, 960, 544, 0xff000000, a);
    std::string s1 = "Fin de " + mapaActual; const char* l1 = s1.c_str(); const char* l2 = "Partida guardada. Faltan los datos del mapa siguiente.";
    const char* l3 = "START: menú (Salir del juego)";
    float w1 = anchoTexto(fuenteGrande, l1, .9f), w2 = anchoTexto(fuenteChica, l2, .7f), w3 = anchoTexto(fuenteChica, l3, .6f);
    escribe(fuenteGrande, l1, 480 - w1 / 2, 220, 0xffebffb0, .9f, a);
    escribe(fuenteChica, l2, 480 - w2 / 2, 280, 0xffd0d0d0, .7f, a);
    escribe(fuenteChica, l3, 480 - w3 / 2, 330, 0xffa0a0a0, .6f, a);
}

// ---- pruebas sin manos en Vita3K o en la consola: prueba.txt = "<segundos> <piloto 0|1> <captura cada s; -N: 24 seguidas desde cada uno de los N primeros golpes> [1: sin perder funciones]" ----
// Las capturas van a capturas/pNNN.raw (960x544 RGBA, de abajo arriba); al acabar, el juego sale. En el PC lo hacen las variables de entorno.
static float pruebaCada = 0; static double pruebaT0 = 0;
static void pruebaPaso(SceCtrlData& c) {
#ifndef __vita__
    pruebaPiloto = true;
#endif
#ifdef __vita__
    static int estado = 0; static float dura = 0; static int pil = 0; double t = sceKernelGetProcessTimeWide() / 1e6;
    if (!estado) { estado = 1; pruebaT0 = t; if (FILE* f = fopen(DIR "prueba.txt", "r")) { if (fscanf(f, "%f %d %f %d", &dura, &pil, &pruebaCada, &pruebaSinPerder) >= 1) estado = 2; fclose(f); sceIoMkdir(DIR "capturas", 0777); nota("prueba: %.0f s, piloto %d, captura cada %.0f s, %s sobrecarga\n", dura, pil, pruebaCada, pruebaSinPerder ? "sin" : "con"); if (pruebaCada < 0) { rafagasPrueba = (int)-pruebaCada; pruebaCada = 0; } } }
    if (estado == 2 && pil) pruebaPiloto = true;
    static double tic = 0; if ((estado == 2 || G.sinMando) && t - tic > 5) { tic = t; sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DEFAULT); }      // sin botones de verdad (escenas, piloto) la consola se suspenderia
    if (estado == 2) { if (pil && t - pruebaT0 > 2) { pil = 0; c.buttons |= SCE_CTRL_TRIANGLE; } if (t - pruebaT0 > dura) { nota("prueba: fin\n"); modsSalir = true; } }
#endif
}
static void pruebaCaptura() {
#ifdef __vita__
    static double sig = 0; static int n = 0; if (rafagaPrueba > 0) rafagaPrueba--; else { if (pruebaCada <= 0) return; double t = sceKernelGetProcessTimeWide() / 1e6 - pruebaT0; if (t < sig) return; sig = t + pruebaCada; }
    static uint8_t* px = nullptr; if (!px) px = (uint8_t*)malloc(960 * 544 * 4); if (!px) return; glReadPixels(0, 0, 960, 544, GL_RGBA, GL_UNSIGNED_BYTE, px);
    char r[96]; snprintf(r, sizeof r, DIR "capturas/%s_%03d.raw", mapaActual.c_str(), n++); if (FILE* f = fopen(r, "wb")) { fwrite(px, 1, 960 * 544 * 4, f); fclose(f); }
#endif
}
