// Piloto de pruebas por recorrido: juega un mapa solo, siguiendo recorridos/<mapa>.txt. No hace trampas: solo pulsa botones.
// PC: RECORRIDO=1. Vita y Vita3K: hace falta prueba.txt y el archivo del recorrido en DIR/recorridos/.
struct PasoRec { std::string que, a; };
static uint32_t recMantiene = 0;      // botones que el piloto deja pulsados
static std::vector<PasoRec> rec; static size_t recI = 0; static float recT = 0; static bool recOn = false; static int recCaidas = 0;
static void recCarga() {
#ifdef __vita__
    { FILE* f = fopen(DIR "prueba.txt", "r"); if (!f) return; fclose(f); }
#else
    if (!getenv("RECORRIDO")) return;
#endif
    // un mapa por el que se pasa dos veces tiene otro recorrido segun de donde se venga: Doors01_Sandbox01.txt
    lua_getglobal(L, "pvPreviousMap"); std::string de = lua_isstring(L, -1) ? lua_tostring(L, -1) : ""; lua_pop(L, 1); std::string base = std::string(DIR "recorridos/") + mapaActual;
    const char* otro = getenv("RECORRIDO"); FILE* f = otro && strlen(otro) > 1 ? fopen((std::string(DIR "recorridos/") + otro + ".txt").c_str(), "r") : de.empty() ? nullptr : fopen((base + "_" + de + ".txt").c_str(), "r"); if (!f) f = fopen((base + ".txt").c_str(), "r"); if (!f) { nota("recorrido: no hay para %s\n", mapaActual.c_str()); return; }
    char l[200], a[64], b[64]; while (fgets(l, sizeof l, f)) if (l[0] != '#' && sscanf(l, "%63s %63s", a, b) == 2) rec.push_back({a, b});
    fclose(f); recOn = !rec.empty(); nota("recorrido: %d pasos\n", (int)rec.size());
}
// camino por todo el mapa (A* por celdas de 32 que se miran segun hacen falta); llega cuando queda a menos de 'cerca'. Vacio si no hay; 'lejos' = lo mas cerca que se puede llegar
static std::vector<V2> recCamino(V2 de, V2 a, float cerca, V2* lejos) {
    const float C = 32; struct N { float g; int x, y, px, py; bool ok, fin; }; static std::unordered_map<long long, N> m; m.clear(); m.reserve(60000);
    auto K = [](int x, int y) { return ((long long)x << 32) ^ (unsigned)y; }; auto P = [&](int x, int y) { return V2{de.x + x * C, de.y + y * C}; };
    auto H = [&](int x, int y) { V2 p = P(x, y); return hypotf(p.x - a.x, p.y - a.y); };
    auto nodo = [&](int x, int y) -> N& { auto it = m.find(K(x, y)); if (it != m.end()) return it->second; V2 e = empuje(P(x, y)); return m.emplace(K(x, y), N{1e18f, x, y, 0, 0, (x == 0 && y == 0) || e.x * e.x + e.y * e.y <= 4, false}).first->second; };
    typedef std::pair<float, long long> Q; std::priority_queue<Q, std::vector<Q>, std::greater<Q>> q; nodo(0, 0).g = 0; q.push({H(0, 0), K(0, 0)}); float mejor = 1e18f; long long kb = K(0, 0); bool hay = false;
    static const int dx[8] = {1, -1, 0, 0, 1, 1, -1, -1}, dy[8] = {0, 0, 1, -1, 1, -1, 1, -1};
    for (int n = 0; !q.empty() && n < 60000; ) { long long k = q.top().second; q.pop(); N c = m[k]; if (c.fin) continue; m[k].fin = true; n++; float h = H(c.x, c.y); if (h < mejor) { mejor = h; kb = k; } if (h <= cerca) { hay = true; break; }
        for (int i = 0; i < 8; i++) { int nx = c.x + dx[i], ny = c.y + dy[i]; if (!nodo(nx, ny).ok) continue; if (i > 3 && (!nodo(nx, c.y).ok || !nodo(c.x, ny).ok)) continue;
            N& v = nodo(nx, ny); float g = c.g + (i > 3 ? 45.25f : 32); if (!v.fin && g < v.g) { v.g = g; v.px = c.x; v.py = c.y; q.push({g + H(nx, ny), K(nx, ny)}); } } }
    N c = m[kb]; if (lejos) *lejos = P(c.x, c.y); if (!hay) return {};
    std::vector<V2> r; while (c.x || c.y) { r.push_back(P(c.x, c.y)); c = m[K(c.px, c.py)]; } std::reverse(r.begin(), r.end()); if (r.empty()) r.push_back(de); return r;
}
// lanzaderas (tabla jumpPoints de los guiones): la primera que hay que tomar desde 'p' para acabar pudiendo andar hasta 'a'; -1 si ninguna
static int recLanzadera(V2 p, V2 a, float cerca) {
    struct S { int c; V2 fin; }; std::vector<S> l; lua_getglobal(L, "jumpPoints");
    if (lua_istable(L, -1)) { lua_pushnil(L); while (lua_next(L, -2)) { if (lua_istable(L, -1) && lua_isnumber(L, -2)) { lua_getfield(L, -1, "JumpDestination"); auto i = porId.find((int)lua_tointeger(L, -3)), f = porId.find((int)lua_tointeger(L, -1)); lua_pop(L, 1);
        if (i != porId.end() && f != porId.end() && cosas[i->second].activa) l.push_back({i->second, lugar(f->second)}); } lua_pop(L, 1); } }
    lua_pop(L, 1); static std::map<std::pair<int, int>, bool> une;      // desde donde deja una hasta la otra
    std::vector<int> prim(l.size(), -1); std::vector<int> cola;
    for (int i = 0; i < (int)l.size(); i++) if (!recCamino(p, lugar(l[i].c), 110, nullptr).empty()) { prim[i] = l[i].c; cola.push_back(i); }
    for (size_t n = 0; n < cola.size(); n++) { int i = cola[n]; if (!recCamino(l[i].fin, a, cerca, nullptr).empty()) return prim[i];
        for (int j = 0; j < (int)l.size(); j++) if (prim[j] < 0) { auto k = std::make_pair(l[i].c, l[j].c); auto u = une.find(k); if (u == une.end()) u = une.emplace(k, !recCamino(l[i].fin, lugar(l[j].c), 110, nullptr).empty()).first; if (u->second) { prim[j] = prim[i]; cola.push_back(j); } } }
    return -1;
}
static void recorridoPaso(V2 p, float dt, bool bloq, uint32_t& nuevo, float& sx, float& sy) {
    static bool cargado = false; if (!cargado) { cargado = true; recCarga(); } if (!recOn) return;
    static float tX = 0, tCam = 0, tDiag = 0, tR = 0, tAt = 0, tGiro = 0, giro = 0; static V2 pAnt{0, 0}, meta{0, 0}; static std::vector<V2> cam; static int atascos = 0, golpes = 0; static bool sinCamino = false; static int lanza = -1; static float tL = 0; static V2 tope{0, 0};
    { static bool vm = false, vv = false; if (vm != G.sinMando || vv != G.redVa) { vm = G.sinMando; vv = G.redVa; nota("recorrido: [%.2f] sinMando %d, redVa %d a (%.0f, %.0f); Red (%.0f, %.0f), fase %s\n", relojG, (int)vm, (int)vv, G.redMeta.x, G.redMeta.y, p.x, p.y, NOM_FASE[fase]); } }
    { static size_t np = 0; if (np != paredZona.size()) { np = paredZona.size(); auto g = [](const char* n) { lua_getglobal(L, n); std::string s = lua_isboolean(L, -1) ? (lua_toboolean(L, -1) ? "si" : "no") : lua_isnil(L, -1) ? "nil" : lua_tostring(L, -1) ? lua_tostring(L, -1) : "?"; lua_pop(L, 1); return s; };
        int z = 0; for (auto& q : zonas) if (enZona(q.p, p)) z = q.id; nota("recorrido: paredes %d; Red (%.0f, %.0f) en zona %d; focusBegin %s, focusExecute %s, combatMode %s, fixingFight %s\n", (int)np, p.x, p.y, z, g("focusBegin").c_str(), g("focusExecute").c_str(), g("combatMode").c_str(), g("fixingFight").c_str()); } }
    recT += dt; tX += dt; tDiag += dt; tR += dt; tCam -= dt; sx = sy = 0;
    auto pulsa = [&](uint32_t b, float cada) { if (tX < cada) return false; tX = 0; nuevo |= b; return true; };
    if (termAbierta) { int q = termPide(); if (q) pulsa(q == 2 ? SCE_CTRL_CIRCLE : SCE_CTRL_CROSS, 1.5f); return; }
    if (menuMejora == 3) { static float tF = 0; if ((tF += dt) > 8) pulsa(SCE_CTRL_CROSS, 4); return; }      // pantalla de fin: Recursion y confirmar
    { static int n = -1; bool paso = recI < rec.size() && rec[recI].que == "equipa";      // elegir funciones: cuando lo pide la ruta o si el guion deja la mano vacia (Showdown01)
      if (menuMejora == 2 && (paso || n >= 0 || (cartas.empty() && !guardadas.empty()))) {
        static const char* Q[4] = {"Slam", "ClusterbombGP", "Jumper", "Blink"}; if (n < 0) n = 0; if (tX < .3f) return;
        if (n >= 8) { n = -1; nota("recorrido: equipa: hecho\n"); if (paso) { recI++; recT = 0; } pulsa(SCE_CTRL_CIRCLE, 0); return; }
        if (n & 1) { pulsa(SCE_CTRL_RIGHT, 0); n++; return; }
        bool hay = std::count(guardadas.begin(), guardadas.end(), Q[n / 2]) > 0;
        if (guardadas.empty() || !hay || guardadas[std::min<size_t>(manoG, guardadas.size() - 1)] == Q[n / 2]) { if (!guardadas.empty()) pulsa(SCE_CTRL_CROSS, 0); n++; } else pulsa(SCE_CTRL_DOWN, 0);
        return; } }
    if (menuMejora) { pulsa(menuMejora == 1 ? SCE_CTRL_CROSS : SCE_CTRL_CIRCLE, 1.5f); return; }
    if (recI >= rec.size()) return; PasoRec& s = rec[recI]; float limite = mapaActual == "Showdown01" ? 1500 : mapaActual == "Farewell01" ? 600 : s.que == "pelea" || s.que == "pulsa" || s.que == "ir" ? (s.que == "pelea" && (mapaActual == "Monster01" || mapaActual == "Fairview01" || mapaActual == "Elevators01") ? 480 : 240) : 180;
    auto sigue = [&](const char* como) { nota("recorrido: %s %s: %s en %.1f s; Red %.0f en (%.0f, %.0f)\n", s.que.c_str(), s.a.c_str(), como, recT, redVida, p.x, p.y); recI++; recT = 0; cam.clear(); tCam = 0; atascos = 0; sinCamino = false; if (recI >= rec.size()) nota("recorrido: acabado\n"); };
    if (recT > limite) { nota("recorrido: PARADO en %s %s (%.0f s)\n", s.que.c_str(), s.a.c_str(), limite); recOn = false; return; }
    auto va = [&](V2 q, float cerca) { float d = hypotf(q.x - p.x, q.y - p.y);
        if (hypotf(q.x - meta.x, q.y - meta.y) > 60 || tCam <= 0) { V2 l{0, 0}; meta = q; tCam = 1.5f; cam = recCamino(p, q, cerca, &l); bool sin = cam.empty(); if (sin) { tope = l; bool col = false; PARA_VIVOS(int, k) if (obsViva(k) && hypotf(cosas[k].x - l.x, cosas[k].y - l.y) < 190) col = true; if (col && hypotf(l.x - p.x, l.y - p.y) > 100) cam = recCamino(p, l, 40, nullptr); } if (sin && !sinCamino) nota("recorrido: sin camino a (%.0f, %.0f); lo mas cerca, (%.0f, %.0f)\n", q.x, q.y, l.x, l.y); sinCamino = sin; tL -= 1.5f; if (!sin) lanza = -1; else if (tL <= 0) { tL = 4; lanza = recLanzadera(p, q, cerca); if (lanza >= 0) nota("recorrido: a (%.0f, %.0f) por la lanzadera %d\n", q.x, q.y, cosas[lanza].id); } }
        if (sinCamino && lanza >= 0 && fase == F_NADA) { V2 o = lugar(lanza); if (usableCerca(p, false) == lanza) { if (pulsa(SCE_CTRL_CROSS, .6f)) { tL = 0; tCam = 1.5f; } return d; }
            cam = recCamino(p, o, 60, nullptr); V2 h = o; if (!lineaLibre(p, o)) for (size_t k = std::min<size_t>(cam.size(), 200); k-- > 0;) if (hypotf(cam[k].x - p.x, cam[k].y - p.y) < 500 && lineaLibre(p, cam[k])) { h = cam[k]; break; }
            float a = atan2f(-(h.y - p.y), h.x - p.x); sx = cosf(a); sy = sinf(a); return d; }
        // encerrada por columnas que se rompen (vuelven a salir): primero al sitio alcanzable mas cercano y, alli, Crash() a la mas cercana, como un jugador
        if (sinCamino && (cam.empty() || atascos > 3 || hypotf(tope.x - p.x, tope.y - p.y) < 100) && fase == F_NADA && tX > .9f && puedeCrash()) { int o = -1; float mo = 190; PARA_VIVOS(int, k) if (obsViva(k)) { float x = hypotf(cosas[k].x - p.x, cosas[k].y - p.y) + .15f * hypotf(cosas[k].x - q.x, cosas[k].y - q.y) - .15f * d; if (x < mo) { mo = x; o = k; } }
            if (o >= 0) { tX = 0; nuevo |= botonDe("Slam"); float a = atan2f(-(cosas[o].y - p.y), cosas[o].x - p.x); sx = cosf(a) * .01f; sy = sinf(a) * .01f; return d; } }
        V2 h = q; if (sinCamino && !cam.empty()) h = tope; if (!lineaLibre(p, h)) for (size_t k = std::min<size_t>(cam.size(), 200); k-- > 0;) if (hypotf(cam[k].x - p.x, cam[k].y - p.y) < 500 && lineaLibre(p, cam[k])) { h = cam[k]; break; }
        float a = atan2f(-(h.y - p.y), h.x - p.x) + (tGiro > 0 ? giro : 0); tGiro -= dt; sx = cosf(a); sy = sinf(a);
        if ((tAt += dt) >= .5f) { if (hypotf(p.x - pAnt.x, p.y - pAnt.y) < G.vel * .1f && !(fase == F_PLANEA && barra <= 1)) { atascos++; giro = (atascos & 1 ? 1 : -1) * (.8f + .4f * (atascos / 2 % 3)); tGiro = .6f; } tAt = 0; pAnt = p; }
        return d; };
    if (tDiag > 5) { std::string v; PARA_VIVOS(int, k) if (cosas[k].activa && uniViva(k) && hypotf(cosas[k].x - p.x, cosas[k].y - p.y) < 1200) { auto it = escudo.find(k); char b[110]; snprintf(b, sizeof b, " %s(%.0f,%.0f)%.0f%s", cosas[k].nombre.c_str(), cosas[k].x, cosas[k].y, vivas[k].vida, it != escudo.end() && it->second > 0 ? "P" : ""); v += b; }
        if (!v.empty()) nota("recorrido: cerca:%s\n", v.substr(0, 400).c_str()); }
    if (tDiag > 5) { std::map<std::string, int> m; for (auto& x : fxVivas) { V2 q = x.fijo ? V2{x.fx, x.fy} : x.cosa >= 0 ? lugar(x.cosa) : V2{1e9f, 0}; if (hypotf(q.x - p.x, q.y - p.y) < 900) m[fxAnims[x.a].nom]++; }
          std::string f; for (auto& x : m) f += " " + x.first + (x.second > 1 ? "x" + std::to_string(x.second) : ""); nota("recorrido: efectos:%s\n", f.substr(0, 400).c_str()); }      // P: protegida por un Shielder
    if (tDiag > 5) { tDiag = 0; int n = 0; std::string v; for (int k : porNombre[s.a]) if (sigueViva(k) && n++ < 5) { char b[90]; snprintf(b, sizeof b, " %s(%.0f,%.0f)%.0f", cosas[k].nombre.c_str(), cosas[k].x, cosas[k].y, vivas[k].vida); v += b; }
        nota("recorrido: %s %s, %.0f s: Red (%.0f, %.0f) vida %.0f, fase %s, barra %.0f, bloq %d; %d:%s\n", s.que.c_str(), s.a.c_str(), recT, p.x, p.y, redVida, NOM_FASE[fase], barra, (int)bloq, n, v.c_str()); }
    if (s.que == "pulsa") { static float tP = 0; if (banderas[s.a]) { sigue("puesta"); return; } if ((tP += dt) > 1.5f) { tP = 0; nuevo |= SCE_CTRL_CROSS; } return; }      // un boton cualquiera hasta que el guion ponga la bandera
    if (s.que == "equipa") { if (recT > 15) sigue("no se abrio"); return; }
    if (s.que == "cierra") { static float tC = 0; if (!mejoraPausa()) { if (recT > 3) sigue("cerrada"); return; } recT = 0; if ((tC += dt) > 1) { tC = 0; nuevo |= SCE_CTRL_CIRCLE; } return; }      // la pantalla de funciones
    if (s.que == "canta") { if (!banderas["CheckForSongExit"] && !recMantiene) { if (recT > 1) recT = 1; return; }      // como un jugador: hasta que sale el aviso no se pulsa
        if (recT > 2) recMantiene = SCE_CTRL_LTRIGGER; if (recT > 2 + atof(s.a.c_str())) { recMantiene = 0; sigue("cantado"); } return; }
    if (s.que == "ir" && bloq && porId.count(atoi(s.a.c_str()))) { V2 q = lugar(porId[atoi(s.a.c_str())]); if (hypotf(q.x - p.x, q.y - p.y) < 400) sigue("el guion la recoge"); }
    if (s.que == "salta") { auto q = porId.find(atoi(s.a.c_str())); if (q != porId.end()) *G.red = lugar(q->second); sigue("saltado"); return; }      // solo para pruebas de un trozo del mapa
    if (s.que == "espera") { if (recT > atof(s.a.c_str())) sigue("esperado"); return; }
    if (bloq && fase != F_PLANEA) return;
    auto protegida = [&](int k) { auto it = escudo.find(k); return it != escudo.end() && it->second > 0; };      // el rayo de un Shielder: mejor otro objetivo
    // con algo vivo y despierto cerca se pelea, sea cual sea el paso
    int e = -1, h = -1; float me = 1e18f, mh = 1200; bool grupo = s.que == "pelea", queda = false; if (grupo) for (int k : porNombre[s.a]) queda |= sigueViva(k);
    PARA_VIVOS(int, k) { if (!cosas[k].activa) continue; bool del = grupo && (cosas[k].nombre == s.a || std::find(cosas[k].grupos.begin(), cosas[k].grupos.end(), s.a) != cosas[k].grupos.end()); float d = hypotf(cosas[k].x - p.x, cosas[k].y - p.y);
        if (vivas[k].huevo >= 0) { if (!vivas[k].aire && d < mh) { mh = d; h = k; } } else if (blanco(k) && (del || (d < 700 && vivas[k].iaAtaca && !aliada(k))) && (d *= vivas[k].tipo >= 0 && uniTipos[vivas[k].tipo].nom == "HaunterHealer" ? .3f : 1) + (protegida(k) ? 5000 : 0) < me) { me = d + (protegida(k) ? 5000 : 0); e = k; }      // primero el que cura a los demas
        }
    if (e >= 0) me = hypotf(cosas[e].x - p.x, cosas[e].y - p.y);
    static bool visto = false; static size_t vistoI = 0; if (vistoI != recI) { vistoI = recI; visto = false; } visto |= queda; if (grupo && !queda && !visto && recT < 20) return;      // aun no ha salido
    if (grupo && !queda && recT > 1) { sigue("acabada"); return; }
    auto apuntaA = [&](int k) { float a = atan2f(-(cosas[k].y - p.y), cosas[k].x - p.x); sx = cosf(a) * .01f; sy = sinf(a) * .01f; };
    if (fase == F_PLANEA) {
        if (e < 0 || golpes >= 4 || tR > 5 || (sinCamino && lanza >= 0)) { if (tR > .5f) { tR = 0; golpes = 0; nuevo |= SCE_CTRL_RTRIGGER; } return; }
        float d = hypotf(cosas[e].x - p.x, cosas[e].y - p.y);
        if (d > 150 && d < 600 && cosas[e].nombre == "Shielder" && cartas.count("Snipe") && botonDe("Snipe") && lineaLibre(p, {cosas[e].x, cosas[e].y})) {      // huye de cerca: Breach() desde lejos
            if (barra < BREACH_COSTE) { tR = 9; return; } if (pulsa(botonDe("Snipe"), .3f)) { golpes++; float a = atan2f(-(cosas[e].y - p.y), cosas[e].x - p.x); sx = cosf(a) * .01f; sy = sinf(a) * .01f; } return; }
        if (d > 150 || (d > 90 && !lineaLibre(p, {cosas[e].x, cosas[e].y}))) va({cosas[e].x, cosas[e].y}, 85); else if (barra >= COSTE_CRASH) { if (pulsa(botonDe("Slam"), .3f)) { golpes++; apuntaA(e); } } else tR = 9; return; }
    if (fase != F_NADA) { golpes = 0; tR = 0; return; }
    if (h >= 0 && (me > 250 || mh < me || recT > 60)) {      // un huevo sin recoger vuelve a nacer
        va(lugar(h), 5); return; }
    if (e >= 0) { V2 q{cosas[e].x, cosas[e].y}; if (puedeTurn() && me < 450 && tR > 1 && !(sinCamino && lanza >= 0)) { tR = 0; golpes = 0; nuevo |= SCE_CTRL_RTRIGGER; return; }
        bool tiro = lineaLibre(p, q); if (me < 450 && me > 200 && tiro && pulsa(botonDe(cosas[e].nombre == "Shielder" ? "Snipe" : "ClusterbombGP"), 1.f)) { apuntaA(e); return; }
        if (me > 160 || (me > 90 && !tiro)) va(q, 85); else if (pulsa(botonDe("Slam"), .9f)) apuntaA(e); return; }
    if (grupo) return;
    auto it = porId.find(atoi(s.a.c_str())); if (it == porId.end()) { sigue("NO EXISTE"); return; } V2 q = lugar(it->second);
    if (s.que == "ir") { if (va(q, 120) < 130) sigue("ha llegado"); return; }
    int u = usableCerca(p, false); if (u == it->second) { if (pulsa(SCE_CTRL_CROSS, .6f)) sigue("usado"); } else { va(q, 100);
        if (recT > 20 && tDiag == 0) nota("recorrido: %s: activa %d, apagada %d\n", s.a.c_str(), (int)cosas[it->second].activa, (int)noUsables.count(it->second)); }
}
