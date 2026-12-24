// Sobrecarga de funciones, limitadores y sorteo de enemigos de la Recursion (se incluye en juego.cpp despues de combate.cpp).
// - Sobrecarga (textos del juego): al quedarse sin vida falla la funcion puesta que mas memoria gasta; se repara visitando accesos. Con la ultima, vuelta al ultimo guardado.
// - Limitadores: se compran al subir de nivel y se ponen o quitan en el acceso con R. Puesto = su contador a 1; los guiones suman la experiencia extra.
// - Recursion: los guiones sortean; cada mapa solo trae los graficos de los suyos, asi que lo sorteado pasa al del mapa de peso mas parecido (recorte del port).
static int perdidasG = 0, reparadasG = 0, sorteadosG = 0;
static bool globalSi(const char* n) { lua_getglobal(L, n); bool v = lua_toboolean(L, -1); lua_pop(L, 1); return v; }
static int memoriaRanura(int r);      // con sus mejoras (mejoras.cpp)
static bool pruebaPiloto = false;      // el piloto de Welcome01 solo responde en las pruebas (prueba.txt; en el PC, siempre)
static int pruebaSinPerder = 0;      // cuarto dato de prueba.txt: lo mismo que SINSOBRECARGA en el PC
static bool hayPerdida() {
    if (pruebaSinPerder) return false;
#ifndef __vita__
    static const bool no = getenv("SINSOBRECARGA") && atoi(getenv("SINSOBRECARGA")); if (no) return false;      // recorridos automaticos: el piloto no juega para sobrevivir
#endif
    return globalSi("deathPenalty");
}
static void pierdeFuncion() {
    std::string peor; int m = -1; for (auto& c : mano) if (cartas.count(c) && memoriaRanura((int)(&c - mano)) > m) { m = memoriaRanura((int)(&c - mano)); peor = c; }
    if (peor.empty()) return; cartas.erase(peor); rotas[peor] = 2; perdidasG++;
    apunta("  sobrecarga: falla %s (memoria %d); quedan %d funciones\n", peor.c_str(), m, (int)cartas.size()); argBase = true; disparaArg("OnCardDiscarded", peor); argBase = false;
}
// Red sin vida: true si sigue
static bool redCae() {
    bool pierde = hayPerdida(), ultima = pierde && cartas.size() <= 1; disparaArg("OnPlayerLifeLost", "");
    if (ultima && mapaActual.compare(0, 7, "Sandbox")) { redVida = 0; reinicia = 6; apunta("  sobrecarga: era la ultima funcion; vuelve al ultimo guardado\n"); return false; }      // 6 s: lo que tarda el guion en fundir a blanco
    if (ultima) { pierdeFuncion(); redVida = 0; reinicia = 1e9f; return false; }      // en un reto: el guion ve que no queda ninguna y lo reinicia
    if (pierde) { pierdeFuncion(); if (limPuesto("Limiter_DeathPenalty") && cartas.size() > 1) pierdeFuncion(); }      // dos a la vez: APROXIMADO
    else sobreT = 0;
    return true;
}
static void limitesPaso(float dt) { if (reinicia >= 0 && (reinicia -= dt) < 0) { reinicia = 1e9f; relanza(mapaActual); } }
// al abrir un acceso
static void reparaFunciones() {
    bool una = limPuesto("Limiter_DeathPenalty"); for (auto i = rotas.begin(); i != rotas.end();) {
        if (--i->second > 0) { if (una) break; ++i; continue; }
        const std::string c = i->first; i = rotas.erase(i); bool puesta = false; for (auto& m : mano) if (m == c) puesta = true;
        if (puesta) cartas.insert(c); else guardadas.push_back(c); reparadasG++; apunta("  sobrecarga: %s reparada\n", c.c_str()); if (una) break; }
}
// ---- limitadores ----
static const char* LIMITES[] = {"Egg_Shield", "Egg_HatchTime", "Egg_HatchExplosion", "Limiter_DeathPenalty", "Egg_MultiSpawn", "Egg_FakeSpawn", "Limiter_SupplyPenalty", "Limiter_NoRecycles", "Limiter_NoAutoFocus", "Limiter_EscalatingFights"};
static void limitesVida(float mas) { for (auto& u : uniTipos) if (!u.huevo.empty() && u.hp > 0) u.hp += mas; }      // cada uno da 50 de vida a los enemigos (Attackers.xml)
static void limitesCarga() { int n = 0; for (auto* k : LIMITES) n += limPuesto(k); if (n) { limitesVida(50.f * n); apunta("limitadores: %d puestos\n", n); } }
static std::vector<std::string> limitesMios() { std::vector<std::string> r; for (auto* k : LIMITES) { auto i = contadores.find(std::string("COMPRADO:") + k); if (i != contadores.end() && i->second > 0) r.push_back(k); } return r; }
static void limiteCambia(const std::string& n) {
    bool pon = !limPuesto(n.c_str()); ponContador(n, pon ? 1 : 0); limitesVida(pon ? 50 : -50);
    for (auto& w : vivas) if (w.tipo >= 0 && w.vida > 0 && !uniTipos[w.tipo].huevo.empty()) w.vida = std::max(1.f, w.vida + (pon ? 50 : -50));
    sonidoToca("SFX/Menu Sounds/ImprintBIG", C_EFECTO, false); apunta("  > limitador %s %s\n", n.c_str(), pon ? "puesto" : "quitado");
}
// ---- Recursion ----
static float pesoDe(const std::string& n) {
    lua_getglobal(L, "UnitValues"); float p = -1; if (lua_istable(L, -1)) { lua_getfield(L, -1, n.c_str()); if (lua_istable(L, -1)) { lua_getfield(L, -1, "Weight"); p = (float)lua_tonumber(L, -1); lua_pop(L, 1); } lua_pop(L, 1); } lua_pop(L, 1); return p;
}
static std::string delMapa(const std::string& n) {
    if (uniTipoDe(n) >= 0) return n; float p = pesoDe(n), mejor = 1e9f; if (p < 0) return ""; std::string r; int k = 0;
    for (auto& u : uniTipos) { float q = u.nom == "Summoner" ? -1 : pesoDe(u.nom); if (q < 0) continue; float d = fabsf(q - p); if (d < mejor) { mejor = d; r = u.nom; k = 1; } else if (d == mejor && rand() % ++k == 0) r = u.nom; }
    return r;
}
static int fGetInactiveThings(lua_State* l) {
    std::vector<int> r; objetivos(l, r); lua_newtable(l);
    for (int c : r) if (c >= 0 && c < (int)cosas.size() && cosas[c].tipo == 1 && !cosas[c].activa) { lua_pushnumber(l, cosas[c].id); lua_pushstring(l, cosas[c].nombre.c_str()); lua_settable(l, -3); }
    return 1;
}
// se llama antes de poner los graficos (OnPreThingCreation): basta con el nombre
static int fSwapName(lua_State* l) {
    std::string n = delMapa(texto(l, "Name")); int id = (int)campo(l, "DestinationId", 0); if (n.empty()) return 0;
    for (auto& c : cosas) if ((int)c.id == id && c.tipo == 1) { if (c.nombre != n) sorteadosG++; c.nombre = n; }
    return 0;
}
static std::string limitesInforme() {
    char b[260]; std::string r; for (auto& c : rotas) r += " " + c.first; std::string p; for (auto* k : LIMITES) if (limPuesto(k)) p += std::string(" ") + k;
    snprintf(b, sizeof b, "  sobrecargas: %d funciones perdidas, %d reparadas, rotas:%s; limitadores:%s; %d enemigos sorteados\n", perdidasG, reparadasG, r.empty() ? " ninguna" : r.c_str(), p.empty() ? " ninguno" : p.c_str(), sorteadosG); return b;
}
