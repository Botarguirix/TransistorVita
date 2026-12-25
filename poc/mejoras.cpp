// Ranuras de mejora y pasivas (se incluye en juego.cpp despues de limites.cpp): cada funcion puede ir puesta como activa (combate, poderes y funciones),
// como mejora de otra activa (dos por boton; la segunda se abre al subir de nivel) o como pasiva (hasta cuatro, tambien al subir de nivel).
// Los numeros son los que ensena la ficha de cada funcion en el juego (HelpText) y los Upgrade de PlayerWeapons.xml y PlayerUnits.xml. Codigo propio.
struct FichaMejora { const char* arma; const char* mejora; const char* pasiva; };
static const FichaMejora FICHAS[] = {
    {"Slam", "Aturde al objetivo", "Menos daño recibido (25 %) y nada te frena"},
    {"Snipe", "Doble alcance y velocidad", "Turn() da para un 20 % más"},
    {"ClusterbombGP", "Tres disparos a la mitad de daño", "Al recibir un golpe deja una copia que distrae"},
    {"Blink", "Se puede usar mientras Turn() se recarga", "Turn() se recarga un 25 % antes"},
    {"Orb", "Deja un rastro que daña 3 s", "Recupera vida con Turn() cargado, hasta la mitad"},
    {"Bomb", "Un poco más de daño y estalla alrededor", "Suelta un paquete explosivo cada 10 s"},
    {"Sidearm", "Más barata en Turn() y más rápida", "Andas el doble en Turn()"},
    {"Tracker", "Frena y daña durante 2 s", "Devuelve los golpes solo"},
    {"Jumper", "Salta a cinco objetivos cercanos", "Un escudo para un golpe cada 5 s"},
    {"Uppercut", "Un 25 % más de daño y lanza hacia arriba", "En Turn(), tocar a un enemigo le daña"},
    {"Hook", "Atrae al objetivo; más daño de lejos", "Atrae las células desde lejos"},
    {"Charm", "Pone al objetivo de tu parte 5 s", "Al recoger una célula sale un aliado"},
    {"Hide", "Más daño por la espalda", "Al eliminar a alguien te ocultas 2 s"},
    {"Might", "Un 50 % más de daño", "Todas las funciones dañan un 25 % más"},
    {"Heal", "Recupera vida con cada golpe", "Un 50 % más de vida"},
    {"Summon", "La mitad de las veces no queda célula", "A veces, en Turn(), un golpe de 500"}};
static const char* textoFicha(const std::string& c, int fila) { for (auto& f : FICHAS) if (c == f.arma) return fila == 0 ? nullptr : fila == 3 ? f.pasiva : f.mejora; return nullptr; }
static std::string mej[4][2], pasivas[4]; static int mejGolpes = 0, mejPuestas = 0;
static const FichaMejora* fichaDe(const std::string& c) { for (auto& f : FICHAS) if (c == f.arma) return &f; return nullptr; }
static int ranuraAct(const std::string& arma) { for (int i = 0; i < 4; i++) if (mano[i] == arma && cartas.count(arma)) return i; return -1; }
static bool mejDe(const std::string& arma, const char* m) { int r = ranuraAct(arma); return r >= 0 && (mej[r][0] == m || mej[r][1] == m); }
static bool mejTiene(const char* arma) { int r = ranuraAct(arma); return r >= 0 && (!mej[r][0].empty() || !mej[r][1].empty()); }
static bool pasDe(const char* m) { for (auto& p : pasivas) if (p == m) return true; return false; }
static bool abiertaMej(int r, int k) { static const char* B[4] = {"BONUS_UPGRADE_SLOT_A", "BONUS_UPGRADE_SLOT_X", "BONUS_UPGRADE_SLOT_Y", "BONUS_UPGRADE_SLOT_B"}; return k == 0 || banderas[B[r]]; }
static bool abiertaPas(int i) { auto it = contadores.find("MAX_PASSIVE_SIZE"); return it != contadores.end() && i < it->second; }
static int memoriaExtra() { int u = 0; for (auto& r : mej) for (auto& c : r) if (!c.empty()) u += costeDe(c); for (auto& c : pasivas) if (!c.empty()) u += costeDe(c); return u; }
static int memoriaRanura(int r) { return costeDe(mano[r]) + (mej[r][0].empty() ? 0 : costeDe(mej[r][0])) + (mej[r][1].empty() ? 0 : costeDe(mej[r][1])); }
// la compra de un segundo hueco abre el siguiente boton
static void mejoraComprada(const std::string& c) { if (c.compare(0, 16, "Meta_UpgradeSlot")) return; for (int r : {0, 3, 1, 2}) if (!abiertaMej(r, 1)) { banderas[r == 0 ? "BONUS_UPGRADE_SLOT_A" : r == 1 ? "BONUS_UPGRADE_SLOT_X" : r == 2 ? "BONUS_UPGRADE_SLOT_Y" : "BONUS_UPGRADE_SLOT_B"] = true; apunta("  > mejora: segundo hueco abierto en el boton %d\n", r + 1); return; } }
// los numeros de las armas con sus mejoras; siempre desde los de serie
static void aplicaMejoras() {
    static bool hay = false; static PoderDatos s0, b0, j0, h0, f0[FN_N]; static float vida0 = 0;
    if (!hay) { hay = true; s0 = pSpark; b0 = pBlink; j0 = pBounce; h0 = pMask; for (int i = 0; i < FN_N; i++) f0[i] = funs[i].d; }
    auto con = [](const PoderDatos& b, const char* arma) { PoderDatos d = b; if (mejDe(arma, "Snipe")) { d.vel *= 2; d.alcance *= 2; d.alcanceFijar *= 2; } if (mejDe(arma, "Sidearm")) { d.coste *= .75f; d.enfria /= 1.2f; d.quieta /= 1.2f; } return d; };
    pSpark = con(s0, "ClusterbombGP"); pBlink = con(b0, "Blink"); pBounce = con(j0, "Jumper"); pMask = con(h0, "Hide"); for (int i = 0; i < FN_N; i++) funs[i].d = con(f0[i], funs[i].arma);
    CRASH_VEL = mejDe("Slam", "Snipe") ? 2000 : 1000; CRASH_ALCANCE = mejDe("Slam", "Snipe") ? 360 : 180; COSTE_CRASH = mejDe("Slam", "Sidearm") ? 15 : 20;
    BREACH_VEL = mejDe("Snipe", "Snipe") ? 8000 : 4000; BREACH_ALCANCE = mejDe("Snipe", "Snipe") ? 1600 : 800; BREACH_COSTE = BREACH_COSTE0 * (mejDe("Snipe", "Sidearm") ? .75f : 1);
    float barra0 = BARRA_MAX; BARRA_MAX = pasDe("Snipe") ? 120 : 100; if (fase == F_NADA && barra >= barra0) barra = BARRA_MAX; REGEN = pasDe("Blink") ? 37.5f : 30; COSTE_PIXEL = COSTE_PIXEL0 * (pasDe("Sidearm") ? .5f : 1);
    float v = pasDe("Heal") ? 50 : 0; if (v != vida0) { RED_VIDA += v - vida0; redVida = v > vida0 ? redVida + v - vida0 : std::min(redVida, RED_VIDA); vida0 = v; }
}
// quita lo que haya en un hueco; lo devuelve a las guardadas
static void sacaDe(std::string& h) { if (h.empty()) return; if (limPuesto("Limiter_NoRecycles")) rotas[h] = 2; else guardadas.push_back(h); h.clear(); }
static bool meteEn(std::string& h, const std::string& c) {
    int queda = memoriaUsada() - (h.empty() ? 0 : costeDe(h)) + costeDe(c); if (queda > memoriaTotal()) { sonidoToca("SFX/Player Sounds/CannotFocus", C_EFECTO, false); return false; }
    auto it = std::find(guardadas.begin(), guardadas.end(), c); if (it == guardadas.end()) return false; std::string nueva = c; guardadas.erase(it); sacaDe(h); h = nueva; mejPuestas++; manoG = 0;
    aplicaMejoras(); sonidoToca("SFX/Menu Sounds/ImprintBIG", C_EFECTO, false); return true;
}
// fila 0: activa (equipa), 1 y 2: mejoras, 3: pasiva
static std::string* huecoDe(int fila, int col) { return fila == 1 || fila == 2 ? &mej[col][fila - 1] : fila == 3 ? &pasivas[col] : nullptr; }
static bool huecoAbierto(int fila, int col) { return fila == 0 || (fila == 3 ? abiertaPas(col) : abiertaMej(col, fila - 1)); }
static bool pulsaHueco(int fila, int col, const std::string& c) {
    if (!huecoAbierto(fila, col)) { sonidoToca("SFX/Player Sounds/CannotFocus", C_EFECTO, false); return true; }
    std::string* h = huecoDe(fila, col); if (!h) return false; std::string n = c;
    if (meteEn(*h, n)) { cambiosMano++; apunta("  > mano: %s como %s %d (memoria %d de %d)\n", n.c_str(), fila == 3 ? "pasiva" : "mejora del boton", col + 1, memoriaUsada(), memoriaTotal()); disparaArg("OnCardPlayed", n); } return true;
}
static void vaciaHueco(int fila, int col) { std::string* h = huecoDe(fila, col); if (h && !h->empty()) { apunta("  > mano: fuera %s\n", h->c_str()); sacaDe(*h); aplicaMejoras(); sonidoToca("SFX/Menu Sounds/ImprintBIG", C_EFECTO, false); } }
// ---- en combate ----
// enCadena (combate.cpp): lo que provoca una mejora no vuelve a provocar mejoras
static bool superU = false; static std::set<int> tocadosTurn;
struct Campo { V2 p; float t, tic; int de; }; static std::vector<Campo> campos;
static float cEscudo = 0, cReplica = 0, cCopia = 0, cPaquete = 0;
static float mejDano(int c, const std::string& arma, float dano, bool espalda) {
    if (pasDe("Might")) dano *= 1.25f; if (superU && fase == F_EJECUTA) { superU = false; dano = std::max(dano, 500.f); apunta("  mejora: golpe de superusuario\n"); }
    if (enCadena) return dano;
    if (mejDe(arma, "Might")) dano *= 1.5f; if (mejDe(arma, "Uppercut")) dano *= 1.25f; if (mejDe(arma, "Bomb")) dano *= 1.1f; if (mejDe(arma, "ClusterbombGP")) dano *= .5f; if (espalda && mejDe(arma, "Hide")) dano *= 1.25f;
    if (mejDe(arma, "Hook") && G.red) dano *= 1 + .5f * std::min(1.f, hypotf(cosas[c].x - G.red->x, cosas[c].y - G.red->y) / 600);      // cuanto mas de lejos: APROXIMADO
    return dano;
}
static bool mejAturde(const std::string& arma) { return !enCadena && mejDe(arma, "Slam"); }
static void mejTras(int c, const std::string& armaR, float dano) {
    if (enCadena || vivas[c].tipo < 0) return; const std::string arma = armaR; int r = ranuraAct(arma); if (r < 0 || (mej[r][0].empty() && mej[r][1].empty())) return; enCadena = true; mejGolpes++;
    { static std::set<std::string> vistas; if (vistas.insert(arma).second) apunta("  mejora: %s da con %s %s\n", arma.c_str(), mej[r][0].c_str(), mej[r][1].c_str()); }
    V2 o{cosas[c].x, cosas[c].y}, dir = dirGolpe; const char* nom = "mejora";
    if (mejDe(arma, "Heal") && redVida > 0) { float a = redVida; redVida = std::min(RED_VIDA, redVida + dano * .02f); if (redVida > a) trasCura(-1, a / RED_VIDA, redVida / RED_VIDA); }
    if (mejDe(arma, "Orb")) campos.push_back({o, 3, 0, c});
    if (mejDe(arma, "Bomb")) { fxPonEn("LoadBombDetonate", o.x, o.y, .7f, 70); PARA_VIVOS(int, k) if (k != c && blanco(k) && !aliada(k) && hypotf(cosas[k].x - o.x, (cosas[k].y - o.y) / .75f) < 250) golpe(k, dano, false, nom); }
    if (mejDe(arma, "Jumper")) { std::set<int> ya{c}; V2 de = o; float d = dano; for (int n = 0; n < 5; n++) { int e = -1; float m = 350; PARA_VIVOS(int, k) if (!ya.count(k) && blanco(k) && !aliada(k)) { float q = hypotf(cosas[k].x - de.x, cosas[k].y - de.y); if (q < m) { m = q; e = k; } }
        if (e < 0) break; ya.insert(e); d *= .5f; V2 a{cosas[e].x, cosas[e].y}; dirGolpe = {(a.x - de.x) / std::max(1.f, m), (a.y - de.y) / std::max(1.f, m)}; golpe(e, d, false, nom); de = a; } }
    dirGolpe = dir;
    if (uniViva(c)) {
        if (mejDe(arma, "Tracker")) { EstadoUni& e = estados[c]; e.veneno = 2; e.vTic = 0; e.vDano = 1; }      // 40 en 2 s
        if (mejDe(arma, "Charm")) ponAliado(c, 5);
        if (mejDe(arma, "Uppercut")) lanza(c, 0, 900);
        if (mejDe(arma, "Hook") && G.red) { float dx = G.red->x - o.x, dy = G.red->y - o.y, L = std::max(1.f, hypotf(dx, dy)); if (L > 120) { dirGolpe = {dx / L, dy / L}; lanza(c, std::min(1600.f, L * 3), 0); dirGolpe = dir; } } }
    enCadena = false;
}
static bool sinCelula() { return !armaUlt.empty() && mejDe(armaUlt, "Summon") && rand() % 2; }
// tres disparos: los dos de los lados salen como los de Ping(), con el dano de su arma
static void abanico(const std::string& arma, V2 p, float ang, float dano, float alcance) {
    if (!mejDe(arma, "ClusterbombGP")) return;
    for (int s : {-1, 1}) { float a = ang + s * .4363f; FunProy q{FN_PING, p, {cosf(a), -sinf(a)}, 1600, std::max(250.f, alcance), 0, 0}; q.obj = -1; q.dano = dano; q.arma = arma; funProys.push_back(q); }      // 25 grados
}
// Red recibe un golpe: lo que queda de el
static float pasDanoRed(float d) {
    if (pasDe("Jumper") && cEscudo <= 0 && d > 1) { cEscudo = 5; suenaEn("SFX/Enemy Sounds/EnergyShieldOnHit", G.red ? G.red->x : 0, G.red ? G.red->y : 0); apunta("  mejora: el escudo para el golpe\n"); return 0; }
    if (pasDe("Slam")) d *= .75f;
    if (pasDe("ClusterbombGP") && cCopia <= 0 && !hayCebo && G.red) { cCopia = 1.5f; hayCebo = true; cebo = *G.red; ceboT = -2.5f; }      // los enemigos van a por la copia unos segundos (duracion: APROXIMADO)
    if (pasDe("Tracker") && cReplica <= 0 && G.red) { cReplica = .25f; int e = -1; float m = 650; PARA_VIVOS(int, k) if (blanco(k) && !aliada(k)) { float q = hypotf(cosas[k].x - G.red->x, cosas[k].y - G.red->y); if (q < m) { m = q; e = k; } } if (e >= 0) danaCallado(e, 10, "Tracker"); }
    return d;
}
static void pasMuere() { if (pasDe("Hide") && fase != F_EJECUTA && redOculta < 2 && G.red) redOculta = 2; }
static void pasCelula(V2 p) { if (!pasDe("Charm")) return; int t = uniTipoDe("Speeder"); if (t < 0) return; int c = nuevaCosa("Speeder", {}, p.x, p.y, 1); if (c < 0) return; ponUnidad(c, t); Viva& w = vivas[c]; w.vida = 10; w.iaMira = w.iaAnda = w.iaAtaca = true; ponAliado(c, 1e9f); }      // solo si el mapa trae al Speeder (recorte del port)
static float pasVel() { return pasDe("Hide") && redOculta > 0 ? 1.25f : 1; }
static void pasTurn() { tocadosTurn.clear(); superU = pasDe("Summon") && rand() % 4 == 0; if (superU) { panelTxt = "SUPERUSUARIO"; panelT = 1.5f; apunta("  mejora: superusuario en este Turn()\n"); } }
static void mejorasPaso(float dt, V2 red) {
    for (float* c : {&cEscudo, &cReplica, &cCopia}) if (*c > 0) *c -= dt;
    if (pasDe("Slam") && redLento > 0) redLento = std::max(redLento, 1.f);
    if (pasDe("Orb") && fase == F_NADA && barra >= BARRA_MAX && redVida > 0 && redVida < RED_VIDA * .5f) redVida = std::min(RED_VIDA * .5f, redVida + 5 * dt);
    if (pasDe("Hook")) PARA_VIVOS(size_t, c) if (vivas[c].huevo >= 0 && !vivas[c].aire && cosas[c].activa && !falsos.count((int)c) && huevoTipos[vivas[c].huevo].dist >= 0) { float dx = red.x - cosas[c].x, dy = red.y - cosas[c].y, L = hypotf(dx, dy); if (L < 450 && L > 20) { cosas[c].x += dx / L * 320 * dt; cosas[c].y += dy / L * 320 * dt; } }      // fuerza: APROXIMADO
    if (pasDe("Bomb")) { bool cerca = false; PARA_VIVOS_SI(size_t, c, !cerca) cerca = blanco((int)c) && vivas[c].iaMira && hypotf(cosas[c].x - red.x, cosas[c].y - red.y) < 1000; if (cerca && (cPaquete -= dt) <= 0) { cPaquete = 10; float a = azarEntre(0, 6.28f); funBombas.push_back({mueve(red, {cosf(a) * 160, sinf(a) * 160}), 60, 0, -1}); } }
    if (pasDe("Uppercut") && fase == F_EJECUTA) PARA_VIVOS(int, c) if (blanco(c) && !aliada(c) && !tocadosTurn.count(c) && hypotf(cosas[c].x - red.x, cosas[c].y - red.y) < radioDe(c) + 40) { tocadosTurn.insert(c); enCadena = true; golpe(c, 150, false, "Check()"); enCadena = false; }
    for (size_t i = 0; i < campos.size(); i++) { Campo q = campos[i]; q.t -= dt; if ((q.tic += dt) >= .1f) { q.tic -= .1f; PARA_VIVOS(int, k) if (blanco(k) && !aliada(k) && hypotf(cosas[k].x - q.p.x, (cosas[k].y - q.p.y) / .75f) < 90) danaCallado(k, 3, "Orb"); if (rand() % 3 == 0) fxPonEn("ArcPoison", q.p.x + azarEntre(-50, 50), q.p.y + azarEntre(-35, 35)); } campos[i] = q; }
    campos.erase(std::remove_if(campos.begin(), campos.end(), [](const Campo& q) { return q.t <= 0; }), campos.end());
}
static void mejorasGuarda(FILE* a) { for (int r = 0; r < 4; r++) { for (int k = 0; k < 2; k++) if (!mej[r][k].empty()) fprintf(a, "mejora=%d%d=%s\n", r, k, mej[r][k].c_str()); if (!pasivas[r].empty()) fprintf(a, "pasiva=%d=%s\n", r, pasivas[r].c_str()); } }
static void mejorasLee(const std::string& k, const std::string& v) {
    if (k == "mejora" && v.size() > 3 && v[2] == '=' && v[0] >= '0' && v[0] < '4' && (v[1] == '0' || v[1] == '1')) mej[v[0] - '0'][v[1] - '0'] = v.substr(3);
    else if (k == "pasiva" && v.size() > 2 && v[1] == '=' && v[0] >= '0' && v[0] < '4') pasivas[v[0] - '0'] = v.substr(2);
}
static std::string mejorasInforme() {
    std::string s = "  ranuras:"; for (int r = 0; r < 4; r++) { s += " " + mano[r] + "(" + (mej[r][0].empty() ? "-" : mej[r][0]) + "," + (mej[r][1].empty() ? "-" : mej[r][1]) + ")"; } s += "; pasivas:"; for (auto& p : pasivas) s += " " + (p.empty() ? std::string("-") : p);
    char b[80]; snprintf(b, sizeof b, "; %d golpes con mejoras, %d puestas\n", mejGolpes, mejPuestas); return s + b;
}
// ---- las ranuras desde los guiones (retos del Sandbox, duelo, equipo guardado) ----
static bool esMia(const std::string& c) { if (cartas.count(c) || rotas.count(c) || pasDe(c.c_str())) return true; for (auto& g : guardadas) if (g == c) return true; for (auto& r : mej) for (auto& m : r) if (m == c) return true; return false; }
static void quitaDeGuardadas(const std::string& c) { auto it = std::find(guardadas.begin(), guardadas.end(), c); if (it != guardadas.end()) guardadas.erase(it); }
// ranura 0-3: la primera es la activa y las siguientes sus mejoras; 4-7: pasivas; -1: el primer boton libre
static void juegaCarta(const std::string& n, int s) {
    if (n.empty() || cartas.count(n)) return; rotas.erase(n); quitaDeGuardadas(n); const char* como = "activa";
    if (s >= 4 && s < 8) { if (!pasivas[s - 4].empty() && pasivas[s - 4] != n) guardadas.push_back(pasivas[s - 4]); pasivas[s - 4] = n; como = "pasiva"; }
    else if (s >= 0 && s < 4 && cartas.count(mano[s])) { std::string& h = mej[s][0].empty() ? mej[s][0] : mej[s][1]; if (!h.empty()) guardadas.push_back(h); h = n; como = "mejora"; }
    else { int r = s; if (r < 0 || r > 3) { r = -1; for (int i = 0; i < 4; i++) if (mano[i] == n) r = i; for (int i = 0; i < 4 && r < 0; i++) if (!cartas.count(mano[i]) && !rotas.count(mano[i])) r = i; }
        if (r >= 0) { for (int i = 0; i < 4; i++) if (i != r && mano[i] == n) mano[i].clear(); mano[r] = n; cartas.insert(n); } else { guardadas.push_back(n); como = "guardada"; } }      // sin botones libres: se queda sin poner
    aplicaMejoras(); apunta("  > PlayCard %s, %s, ranura %d (%d activas)\n", n.c_str(), como, s, (int)cartas.size()); disparaArg("OnCardPlayed", n);
}
static void vaciaRanura(int s) {
    if (s >= 4 && s < 8) { if (!pasivas[s - 4].empty()) guardadas.push_back(pasivas[s - 4]); pasivas[s - 4].clear(); }
    else if (s >= 0 && s < 4) { for (auto& h : mej[s]) { if (!h.empty()) guardadas.push_back(h); h.clear(); } if (cartas.erase(mano[s])) guardadas.push_back(mano[s]); }
    aplicaMejoras();
}
static int fDestroyCard(lua_State* l) { std::string n = texto(l, "Name"); if (n.empty()) return 0; cartas.erase(n); rotas.erase(n); quitaDeGuardadas(n); for (auto& r : mej) for (auto& m : r) if (m == n) m.clear(); for (auto& p : pasivas) if (p == n) p.clear(); aplicaMejoras(); return 0; }
static int fGetCardCost(lua_State* l) { lua_pushnumber(l, costeDe(texto(l, "Name"))); return 1; }
static int fHealAllCards(lua_State*) { for (auto& c : rotas) { bool p = false; for (auto& m : mano) p |= m == c.first; if (p) cartas.insert(c.first); else guardadas.push_back(c.first); } rotas.clear(); aplicaMejoras(); return 0; }
// ---- el reloj de los retos ----
static std::string relojVisto;
static int fDisplayTimer(lua_State* l) { auto n = nombresDe(l); if (!n.empty()) relojVisto = n[0]; return 0; }
static int fHideTimer(lua_State* l) { conRetraso(l, [] { relojVisto.clear(); }); return 0; }
static void relojDibuja() {
    if (relojVisto.empty()) return; auto it = tempos.find(relojVisto); if (it == tempos.end() || it->second.t < 0) return; float t = it->second.t; char b[24]; snprintf(b, sizeof b, "%d:%04.1f", (int)t / 60, fmodf(t, 60)); const float e = .8f;
    float w = anchoTexto(fuenteGrande, b, e); escribe(fuenteGrande, b, 480 - w / 2, 58, t < 10 ? 0xff5050ff : 0xffebffb0, e, 1);
}
static void registraMejoras(lua_State* l) { static const luaL_Reg f[] = {{"DestroyCard", fDestroyCard}, {"GetCardCost", fGetCardCost}, {"HealAllCards", fHealAllCards}, {"DisplayTimer", fDisplayTimer}, {"HideTimer", fHideTimer}}; for (auto& q : f) { lua_pushcfunction(l, q.func); lua_setglobal(l, q.name); } }
