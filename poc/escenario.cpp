// Lo que los mapas despues de Welcome01 piden al motor (se incluye en juego.cpp despues de mundo.cpp). Codigo propio, a partir de como lo usan los guiones:
// - Decorado en movimiento: WrapThing (da la vuelta), Attach (sigue a otra cosa), Shake, SetScale, Stop/Halt.
// - Camara: SetCameraClamp (limites). Pantalla: AdjustBrightness y AdjustRed/Green/Blue.
// - Disparadores OnEnter (Red entra en una zona) y OnControlPressed/OnControlReleased de todos los controles.
// - Vehiculos (moto, barca, planeador): la unidad del jugador del mapa no es _PlayerUnit.

// ---- cosas que se mueven solas ----
struct Vuelta { V2 base; float vel, tope, s = 0; bool vertical; }; static std::map<int, Vuelta> vueltas; static std::vector<int> dieronVuelta;      // para OnWrapAround
struct Pegada { int a; V2 d; }; static std::map<int, Pegada> pegadas;
struct Deriva { V2 v; }; static std::map<int, Deriva> derivas;              // Move con Angle y Speed: sin fin, hasta Stop
struct Temblor { float vel, dist, queda, t = 0; V2 puesto{0, 0}; }; static std::map<int, Temblor> temblores; static V2 redTemblor{0, 0};
struct Escala { float de, a, dur; double t0; }; static std::map<int, Escala> escalas; static std::map<int, float> escalaDe;
static void ponDibujo(int d, float k) {          // SetScale: la malla se agranda respecto a su cosa
    float antes = escalaDe.count(d) ? escalaDe[d] : 1, f = k / std::max(antes, .001f); escalaDe[d] = std::max(k, .001f);
    for (const Malla* m : {&entera[d], &opaca[d]}) if (m->nx) for (int i = 0; i < (m->nx + 1) * (m->ny + 1); i++) { ve[m->ini + i].dx *= f; ve[m->ini + i].dy *= f; }
    Rect& r = lim[d]; float x = obs[d].x, y = obs[d].y, x0 = x + (r.x - x) * f, y0 = y + (r.y - y) * f; r = {(int)x0 - 1, (int)y0 - 1, (int)(r.w * f) + 2, (int)(r.h * f) + 2};
    limOrig[d] = {r, {x, y}}; sueltaCelda(d);
}
static int fWrapThing(lua_State* l) {
    std::vector<int> r; junta(l, r, "Id", "Ids", "Name", "Names"); lua_getfield(l, 1, "Vertical"); bool v = lua_toboolean(l, -1); lua_pop(l, 1);
    float vel = (float)campo(l, "Speed", 0), tope = (float)campo(l, v ? "OffsetY" : "OffsetX", 0); traza(42, "WrapThing %d cosas a %.0f, tope %.0f", (int)r.size(), vel, tope);
    conRetraso(l, [r, vel, tope, v] { for (int c : r) if (c >= 0) { auto it = vueltas.find(c); if (it != vueltas.end()) { it->second.vel = vel; it->second.tope = tope; } else vueltas[c] = Vuelta{lugar(c), vel, tope, 0, v}; } }); return 0;
}
static int fKillWrapping(lua_State* l) { std::vector<int> r; junta(l, r, "Id", "Ids", "Name", "Names"); conRetraso(l, [r] { for (int c : r) if (c >= 0) { vueltas.erase(c); if (cosas[c].dib >= 0) repite.erase(cosas[c].dib); } }); return 0; }
static int fAttach(lua_State* l) {
    std::vector<int> r, d; junta(l, r, "Id", "Ids", "Name", "Names"); junta(l, d, "DestinationId", "DestinationIds", "DestinationName", "DestinationNames"); if (d.empty()) return 0;
    V2 o{(float)campo(l, "OffsetX", 0), (float)campo(l, "OffsetY", 0)}; int a = esVehiculo(d[0]) ? -1 : d[0]; conRetraso(l, [r, a, o] { for (int c : r) if (c >= 0) pegadas[c] = {a, o}; }); return 0;
}
static int fUnattach(lua_State* l) { std::vector<int> r; junta(l, r, "Id", "Ids", "Name", "Names"); conRetraso(l, [r] { for (int c : r) pegadas.erase(c); }); return 0; }
static int fShake(lua_State* l) {
    std::vector<int> r; junta(l, r, "Id", "Ids", "Name", "Names"); float v = (float)campo(l, "Speed", 0), d = (float)campo(l, "Distance", 0), q = (float)campo(l, "Duration", 0);
    conRetraso(l, [r, v, d, q] { for (int c : r) { V2 p = temblores.count(c) ? temblores[c].puesto : V2{0, 0}; temblores[c] = Temblor{v, d, q, 0, p}; } }); return 0;
}
static int fSetScale(lua_State* l) {
    std::vector<int> r; junta(l, r, "Id", "Ids", "Name", "Names"); float f = (float)campo(l, "Fraction", 1), d = (float)campo(l, "Duration", 0);
    conRetraso(l, [r, f, d] { for (int c : r) if (c >= 0 && sueltas.count(c)) sueltas[c].esc.va(f, d); else if (c >= 0 && cosas[c].dib >= 0) { int k = cosas[c].dib; escalas[k] = Escala{escalaDe.count(k) ? escalaDe[k] : 1, f, d, relojG}; } }); return 0;
}
static int fStop(lua_State* l) {
    std::vector<int> r; junta(l, r, "Id", "Ids", "Name", "Names"); junta(l, r, "DestinationId", "DestinationIds", "DestinationName", "DestinationNames");
    conRetraso(l, [r] { for (int c : r) { derivas.erase(c); if (colas.count(c)) colas[c].vz = 0; if (c < 0) { G.redVa = false; continue; } for (auto& m : movs) if (m.c == c) m.dur = -1; } }); return 0;
}
// Move sin destino pero con Angle y Speed: a la deriva; lo demas, el de guiones.cpp
static int fMove2(lua_State* l) {
    std::vector<int> d; junta(l, d, "DestinationId", "DestinationIds", "DestinationName", "DestinationNames"); float a = (float)campo(l, "Angle", -1e9), v = (float)campo(l, "Speed", 0), s = (float)campo(l, "Distance", 0);
    std::vector<int> r; junta(l, r, "Id", "Ids", "Name", "Names");
    if (d.empty() && a > -1e8 && v > 0 && s <= 0) { a *= 3.14159265f / 180; V2 q{cosf(a) * v, -sinf(a) * v}; conRetraso(l, [r, q] { for (int c : r) derivas[c] = {q}; }); return 0; }      // Red incluida: la lleva el suelo (ascensor) y ella sigue andando
    if (d.empty() && a > -1e8 && v == 0 && s <= 0) { conRetraso(l, [r] { for (int c : r) derivas.erase(c); }); return 0; }
    if (d.empty() && a > -1e8 && s > 0) { a *= 3.14159265f / 180; lua_pushnumber(l, campo(l, "OffsetX", 0) + cosf(a) * s); lua_setfield(l, 1, "OffsetX"); lua_pushnumber(l, campo(l, "OffsetY", 0) - sinf(a) * s); lua_setfield(l, 1, "OffsetY"); }
    conRetraso(l, [r] { for (int c : r) derivas.erase(c); }); return fMove(l);
}
// ---- camara ----
static struct { bool on = false; float x0, y0, x1, y1, k = 1, vel = 0; } tope;      // k: 0-1, entrada suave (LerpTime)
static int fSetCameraClamp(lua_State* l) {
    std::vector<int> r; junta(l, r, "Id", "Ids", "Name", "Names"); float t = (float)campo(l, "LerpTime", 0); if (r.empty()) { pedidas["SetCameraClamp(sin puntos)"]++; return 0; }      // un solo punto (los guiones repiten Id y Lua se queda con el ultimo): la camara se queda en el
    conRetraso(l, [r, t] { tope.x0 = tope.y0 = 1e9f; tope.x1 = tope.y1 = -1e9f; for (int c : r) { V2 p = lugar(c); tope.x0 = std::min(tope.x0, p.x); tope.x1 = std::max(tope.x1, p.x); tope.y0 = std::min(tope.y0, p.y); tope.y1 = std::max(tope.y1, p.y); }
        tope.on = true; tope.k = t > 0 ? 0 : 1; tope.vel = t > 0 ? 1 / t : 0; traza(43, "SetCameraClamp (%.0f, %.0f)-(%.0f, %.0f)", tope.x0, tope.y0, tope.x1, tope.y1); }); return 0;
}
static int fClearCameraClamp(lua_State* l) { conRetraso(l, [] { tope.on = false; }); return 0; }
static V2 camaraTope(V2 c, float dt) {           // la vista entera queda dentro de los limites; si no cabe, centrada
    if (!tope.on) return c; tope.k = std::min(1.f, tope.k + tope.vel * dt);
    auto eje = [](float v, float a, float b, float m) { return b - a <= 2 * m ? (a + b) / 2 : std::max(a + m, std::min(b - m, v)); };
    V2 q{eje(c.x, tope.x0, tope.x1, VW / 2), eje(c.y, tope.y0, tope.y1, VH / 2)}; return {c.x + (q.x - c.x) * tope.k, c.y + (q.y - c.y) * tope.k};
}
// ---- brillo y color de la pantalla ---- (0,5 es lo normal: la opcion de brillo del juego a la mitad)
struct Canal { float v, de, a, dur; double t0; }; static Canal pantalla[6] = {{.5f, .5f, .5f, 0, 0}, {1, 1, 1, 0, 0}, {1, 1, 1, 0, 0}, {1, 1, 1, 0, 0}, {0, 0, 0, 0, 0}, {0, 0, 0, 0, 0}};      // 4 y 5: desenfoque radial, fuerza y distancia
static int fPantalla(lua_State* l) { int k = (int)lua_tointeger(l, lua_upvalueindex(1)); float f = (float)campo(l, "Fraction", k ? 1 : .5), d = (float)campo(l, "Duration", 0);
    conRetraso(l, [k, f, d] { pantalla[k] = {pantalla[k].v, pantalla[k].v, f, d, relojG}; }); return 0; }
static void pantallaPaso() {
    for (auto& c : pantalla) { float k = c.dur > 0 ? std::min(1.0, (relojG - c.t0) / c.dur) : 1; c.v = c.de + (c.a - c.de) * k; }
    radial = std::max(0.f, pantalla[4].v * pantalla[5].v);
    for (int i = 0; i < 3; i++) brillo[i] = std::max(0.f, pantalla[0].v * 2 * pantalla[i + 1].v);
}
// ---- opciones y pequenas consultas ----
static int fOpcion(lua_State* l) { lua_pushstring(l, "False"); return 1; }          // mando (ni raton ni tactil), sin modo demostracion
static int fIsAlive(lua_State* l) { std::vector<int> r; objetivos(l, r); bool v = false; for (int c : r) v |= c < 0 ? redVida > 0 : sigueViva(c); lua_pushboolean(l, v); return 1; }
static int fIsUnit(lua_State* l) { std::vector<int> r; objetivos(l, r); bool v = false; for (int c : r) v |= c < 0 || (c < (int)vivas.size() && vivas[c].tipo >= 0); lua_pushboolean(l, v); return 1; }      // un huevo no lo es: los refuerzos de Recursion salen al recogerlo
static int fIsMoving(lua_State* l) { std::vector<int> r; objetivos(l, r); bool v = false; for (int c : r) v |= c < 0 ? redParada < .1f : c < (int)vivas.size() && vivas[c].anda; lua_pushboolean(l, v); return 1; }
static bool esMia(const std::string& c);      // mejoras.cpp
static int fHasCard(lua_State* l) { lua_pushboolean(l, esMia(texto(l, "Name"))); return 1; }
static int fGetName(lua_State* l) { std::vector<int> r; junta(l, r, "Id", "Ids", nullptr, nullptr); if (r.empty() || r[0] < 0) lua_pushstring(l, r.empty() ? "" : "Player"); else lua_pushstring(l, cosas[r[0]].nombre.c_str()); return 1; }
static int fGetAngle(lua_State* l) { std::vector<int> r; objetivos(l, r); float a = r.empty() || r[0] < 0 || r[0] >= (int)vivas.size() ? redAng : vivas[r[0]].ang; lua_pushnumber(l, a * 180 / 3.14159265); return 1; }
static int fSetGoalAngle(lua_State* l) { std::vector<int> r; objetivos(l, r); float a = (float)campo(l, "Angle", 0) * 3.14159265f / 180; conRetraso(l, [r, a] { for (int c : r) if (c < 0) G.mirar = angulo(a); else if (esEspina(c)) cabezas[c].meta = a; else if (c < (int)vivas.size()) vivas[c].ang = a; }); return 0; }
static int fIncrementCounter(lua_State* l) { std::string n = nombreContador(l); int v = (int)campo(l, "Amount", 1); conRetraso(l, [n, v] { ponContador(n, contadores[n] + v); }); return 0; }
static int fSetObstacleProperty(lua_State* l) {
    std::string n = texto(l, "Name"); std::vector<int> r; junta(l, r, "DestinationId", "DestinationIds", "DestinationName", "DestinationNames");
    lua_getfield(l, 1, "Value"); bool v = lua_isboolean(l, -1) ? lua_toboolean(l, -1) : lua_tonumber(l, -1) != 0; lua_pop(l, 1);
    if (n != "StopsUnits") { pedidas["SetObstacleProperty " + n]++; return 0; }
    conRetraso(l, [r, v] { for (int c : r) { auto it = polisDe.find(c); if (it != polisDe.end()) for (int k : it->second) if (k < (int)polMuerto.size()) polMuerto[k] = !v; } }); return 0;
}
static int fIsInvulnerable(lua_State* l) { lua_pushboolean(l, aRed(l) && redIntocable); return 1; }
static int fPauseMusic(lua_State* l) { conRetraso(l, [] { sMusVol = 0; }); return 0; }
static int fResumeMusic(lua_State* l) { conRetraso(l, [] { sMusVol = 1; }); return 0; }
static int fSpawnUnit(lua_State* l) {
    std::string n = texto(l, "Name"), g = texto(l, "Group"); std::vector<int> d; junta(l, d, "DestinationId", "DestinationIds", "DestinationName", "DestinationNames");
    if (uniTipoDe(n) < 0) { std::string m = delMapa(n); if (!m.empty()) n = m; }      // los refuerzos de la Recursion
    int t = uniTipoDe(n); if (t < 0) { pedidas["SpawnUnit " + n]++; lua_pushnumber(l, 0); return 1; }
    V2 p = d.empty() ? *G.red : lugar(d[rand() % d.size()]); p.x += campo(l, "OffsetX", 0); p.y += campo(l, "OffsetY", 0); { V2 e = empuje(p); p.x += e.x; p.y += e.y; }
    std::vector<std::string> gr; if (!g.empty()) gr.push_back(g); int c = nuevaCosa(n, gr, p.x, p.y, 1); if (c < 0) { lua_pushnumber(l, 0); return 1; }
    ponUnidad(c, t); Viva& w = vivas[c]; w.iaMira = w.iaAnda = w.iaAtaca = true; if (!uniTipos[t].nace.empty()) fxPon(uniTipos[t].nace, c, uniTipos[t].esc, uniTipos[t].oz);
    apunta("  combate: SpawnUnit %s (%u)\n", n.c_str(), cosas[c].id); lua_pushnumber(l, cosas[c].id); disparaSpawn(c); return 1;
}
static void vuelveUni(int c) {
    int t = vivas[c].tipo; if (t < 0 || uniViva(c)) return; vivas[c] = Viva(); iaEst.erase(c); estados.erase(c); ponUnidad(c, t); cosas[c].activa = true; Viva& w = vivas[c]; w.iaMira = w.iaAnda = w.iaAtaca = true; if (!uniTipos[t].nace.empty()) fxPon(uniTipos[t].nace, c, uniTipos[t].esc, uniTipos[t].oz); apunta("  combate: vuelve %s (%u)\n", cosas[c].nombre.c_str(), cosas[c].id); disparaSpawn(c);
}
// funciones puestas en una ranura (0-3: los cuatro botones con sus mejoras; 4-7: las pasivas)
static int fGetCardsInSlot(lua_State* l) { int s = (int)campo(l, "Slot", -1); lua_newtable(l); int n = 0; auto pon = [&](const std::string& c) { if (!c.empty()) { lua_pushstring(l, c.c_str()); lua_rawseti(l, -2, ++n); } };
    if (s >= 0 && s < 4 && cartas.count(mano[s])) { pon(mano[s]); pon(mej[s][0]); pon(mej[s][1]); } else if (s >= 4 && s < 8) pon(pasivas[s - 4]); return 1; }
// ---- disparadores ----
static bool dentroZona(const Zona& z, V2 p) {     // con dos puntos, un rectangulo
    if (z.p.size() == 2) return p.x >= std::min(z.p[0].x, z.p[1].x) && p.x <= std::max(z.p[0].x, z.p[1].x) && p.y >= std::min(z.p[0].y, z.p[1].y) && p.y <= std::max(z.p[0].y, z.p[1].y);
    return z.p.size() > 2 && enZona(z.p, p);
}
static void entraPaso() {
    static std::vector<uint8_t> dentro; if (dentro.size() != zonas.size()) dentro.assign(zonas.size(), 0);
    for (size_t i = 0; i < zonas.size(); i++) { bool d = dentroZona(zonas[i], *G.red); bool entra = d && !dentro[i]; dentro[i] = d; if (!entra) continue;
        for (size_t k = 0; k < disp.size(); k++) if (disp[k].tipo == "OnEnter" && (std::find(disp[k].ids.begin(), disp[k].ids.end(), zonas[i].id) != disp[k].ids.end()
            || std::any_of(zonas[i].grupos.begin(), zonas[i].grupos.end(), [&](const std::string& g) { return std::find(disp[k].nombres.begin(), disp[k].nombres.end(), g) != disp[k].nombres.end(); }))) { traza(44, "OnEnter %d", zonas[i].id); lanzaD(disp[k], zonas[i].id); } }
}
struct Control { const char* n; uint32_t b; };
static const Control CONTROLES[] = {{"Attack3", SCE_CTRL_TRIANGLE}, {"Attack4", SCE_CTRL_CIRCLE}, {"Select", SCE_CTRL_CROSS}, {"Use", SCE_CTRL_CROSS}, {"Move", 0}};      // Focus, Undo, Attack1 y Attack2 los lanza juego.cpp
static const Control SUELTA[] = {{"Attack1", SCE_CTRL_CROSS}, {"Attack2", SCE_CTRL_SQUARE}, {"Attack3", SCE_CTRL_TRIANGLE}, {"Attack4", SCE_CTRL_CIRCLE}, {"Focus", SCE_CTRL_RTRIGGER}, {"Undo", SCE_CTRL_LTRIGGER}, {"Select", SCE_CTRL_CROSS}, {"Use", SCE_CTRL_CROSS}, {"Move", 0}};
static void controlesPaso(uint32_t nuevo, uint32_t botones, bool mueve) {
    static uint32_t antes = 0; static bool movia = false; static std::set<std::string> dados; uint32_t suelta = antes & ~botones; antes = botones;
    if (!G.sinMando) for (auto& c : CONTROLES) if (c.b ? (nuevo & c.b) != 0 : mueve && !movia) { dados.insert(c.n); disparaArg("OnControlPressed", c.n); }
    if (!G.sinMando) for (auto& c : SUELTA) if (c.b && (nuevo & c.b)) dados.insert(c.n);          // solo se avisa de soltar lo que se aviso al pulsar
    for (auto& c : SUELTA) if (c.b ? (suelta & c.b) != 0 : movia && !mueve) if (dados.erase(c.n)) disparaArg("OnControlReleased", c.n);
    movia = mueve;
    // CycleLeft (cantar) avisa tambien con el mando quitado: los guiones lo miran ellos (IsInputAllowed). En Turn() la L es Deshacer
    static bool canta = false; if ((nuevo & SCE_CTRL_LTRIGGER) && !canta && fase == F_NADA) { canta = true; disparaArg("OnControlPressed", "CycleLeft"); }
    if (canta && !(botones & SCE_CTRL_LTRIGGER)) { canta = false; disparaArg("OnControlReleased", "CycleLeft"); }
}
// ---- vehiculos ---- (la moto acelera hacia la derecha mientras se pulsa algo; APROXIMADO: la inercia)
static float vehVel = 0;
static V2 vehiculoPaso(V2 p, float dt, bool pulsa) {
    if (G.redVa) return p; float meta = pulsa && !G.sinMando ? G.vel : 0; vehVel += (meta - vehVel) * std::min(1.f, dt * (pulsa ? 2.f : 1.2f)); p.x += vehVel * dt;
    if (tope.on && tope.x1 > tope.x0) p.x = std::max(tope.x0 + 60, std::min(tope.x1 - 60, p.x)); return p;
}
#ifndef __vita__
// PELEA=Zoner,Lobber: a los 4 s pone esas unidades alrededor de Red con la IA encendida (pruebas en PC)
static void peleaPrueba() {
    static bool hecha = getenv("PELEA") == nullptr; if (hecha || relojG < 4) return; hecha = true; std::string s = getenv("PELEA"), n; s += ','; int i = 0;
    for (char ch : s) { if (ch != ',') { n += ch; continue; } int t = uniTipoDe(n); if (t < 0) nota("pelea: %s no esta en este mapa\n", n.c_str());
        else { static float rp = getenv("PELEARADIO") ? atof(getenv("PELEARADIO")) : 260; float a = i++ * 1.3f, r = rp; V2 p{G.red->x + cosf(a) * r, G.red->y + sinf(a) * r * .6f}, e = empuje(p); int c = nuevaCosa(n, {"PeleaPrueba"}, p.x + e.x, p.y + e.y, 1); if (c >= 0) { ponUnidad(c, t); Viva& w = vivas[c]; if (getenv("PELEAVIDA")) w.vida *= atof(getenv("PELEAVIDA")); w.iaMira = w.iaAnda = w.iaAtaca = true; nota("pelea: %s\n", n.c_str()); } }
        n.clear(); }
}
#endif
static void escenarioPaso(float dt) {
#ifndef __vita__
    peleaPrueba();
#endif
    for (auto& e : vueltas) { Vuelta& v = e.second; if (v.vel == 0) continue; v.s += v.vel * dt; if (v.tope > 0 && fabsf(v.s) >= v.tope) { v.s = fmodf(v.s, v.tope); dieronVuelta.push_back(e.first); } if (v.tope > 0 && cosas[e.first].dib >= 0) { int d = cosas[e.first].dib; float r = v.vel > 0 ? -v.tope : v.tope; repite[d] = v.vertical ? V2{0, r} : V2{r, 0}; sueltaCelda(d); }
        ponLugar(e.first, v.vertical ? V2{v.base.x, v.base.y + v.s} : V2{v.base.x + v.s, v.base.y}); }
    if (!dieronVuelta.empty()) { std::vector<int> q; q.swap(dieronVuelta); for (auto& d : disp) if (d.tipo == "OnWrapAround") for (int c : q) if (std::find(d.cosasDe.begin(), d.cosasDe.end(), c) != d.cosasDe.end()) { lanzaD(d, cosas[c].id); break; } }
    for (auto& e : derivas) { if (e.first < 0) { G.red->x += e.second.v.x * dt; G.red->y += e.second.v.y * dt; if (G.redVa) { G.redMeta.x += e.second.v.x * dt; G.redMeta.y += e.second.v.y * dt; } continue; } V2 p = lugar(e.first); ponLugar(e.first, {p.x + e.second.v.x * dt, p.y + e.second.v.y * dt}); }
    for (auto& e : pegadas) { V2 p = lugar(e.second.a); ponLugar(e.first, {p.x + e.second.d.x, p.y + e.second.d.y}); }
    for (auto it = escalas.begin(); it != escalas.end();) { Escala& s = it->second; float k = s.dur > 0 ? std::min(1.0, (relojG - s.t0) / s.dur) : 1; ponDibujo(it->first, s.de + (s.a - s.de) * k); if (k >= 1) it = escalas.erase(it); else ++it; }
    for (auto it = temblores.begin(); it != temblores.end();) { Temblor& t = it->second; t.queda -= dt; t.t += dt; bool fin = t.queda <= 0 || t.dist <= 0 || t.vel <= 0;
        float per = fin ? 1 : std::max(.02f, 4 * t.dist / t.vel); V2 s = fin ? V2{0, 0} : V2{sinf(6.2831853f * t.t / per) * t.dist, cosf(6.2831853f * t.t / per * .73f) * t.dist * .6f};
        if (it->first < 0) redTemblor = s; else { int d = cosas[it->first].dib; if (d >= 0) { obs[d].x += s.x - t.puesto.x; obs[d].y += s.y - t.puesto.y; } } t.puesto = s;
        if (fin) it = temblores.erase(it); else ++it; }
    for (size_t i = 0; i < bombas.size(); i++) if ((bombas[i].falta -= dt) <= 0) { V2 o = bombas[i].p; bombas.erase(bombas.begin() + i); i--; bombasG++; fxPonEn("LoadBombDetonate", o.x, o.y); suenaEn("SFX/Player Sounds/Weapon_Bomb_Detonate", o.x, o.y); int n = 0;
        PARA_VIVOS(int, c) { if (!blanco(c) && !obsViva(c)) continue; V2 z = dondeDa(c); float dx = z.x - o.x, dy = (z.y - o.y) / BOMBA_RADIOY; if (dx * dx + dy * dy > BOMBA_RADIO * BOMBA_RADIO) continue; n++; golpe(c, BOMBA_DANO * (obsViva(c) ? BOMBA_OBS : 1), false, "BombExplode"); }
        apunta("  combate: estalla una bomba: %d alcanzados\n", n); }
    pantallaPaso(); entraPaso();
}
static int fGetClosestUnitOfType(lua_State* l) {         // Id de la unidad viva mas cercana a Red de los tipos dados, dentro de Distance; 0 si no hay
    std::vector<int> r; junta(l, r, "DestinationId", "DestinationIds", "DestinationName", "DestinationNames"); float md = (float)campo(l, "Distance", 1e9); int m = 0;
    for (int c : r) if (uniViva(c)) { float d = hypotf(cosas[c].x - G.red->x, cosas[c].y - G.red->y); if (d <= md) { md = d; m = cosas[c].id; } }
    lua_pushnumber(l, m); return 1;
}
// ---- cantar con L (CycleLeft) ---- redAnim: la animacion de Red en este fotograma (la pone juego.cpp)
static std::string redAnim = "MuseIdle";
static int fIsIdle(lua_State* l) { lua_pushboolean(l, redAnim == "MuseIdle"); return 1; }
static int fCanAttack(lua_State* l) { lua_pushboolean(l, fase == F_NADA && redVida > 0); return 1; }
static int fGetAnimationName(lua_State* l) { lua_pushstring(l, redAnim.c_str()); return 1; }
static int fGetAmbientLightColor(lua_State* l) { lua_newtable(l); const char* n[] = {"R", "G", "B"}; for (int i = 0; i < 3; i++) { lua_pushnumber(l, amb[i] * 255); lua_setfield(l, -2, n[i]); } lua_pushnumber(l, 255); lua_setfield(l, -2, "A"); return 1; }
static int fGetMusicName(lua_State* l) { lua_pushstring(l, musNombre.empty() ? "InvalidCue" : musNombre.c_str()); return 1; }
static int nadaR(lua_State*) { return 0; }
// SetAmbientLightColor, SetLightColor, SetLightRadius: la luz de cada esquina esta calculada de antemano; al cambiar, se rehace a trozos (escena.cpp, reilumina)
static int fSetAmbientLightColor(lua_State* l) {
    float c[4]; leeColor(l, c); lua_getfield(l, 1, "Color"); if (lua_istable(l, -1)) { const char* n[] = {"R", "G", "B"}; for (int i = 0; i < 3; i++) { lua_getfield(l, -1, n[i]); if (lua_isnumber(l, -1)) c[i] = (float)lua_tonumber(l, -1) / 255; lua_pop(l, 1); } } lua_pop(l, 1);
    float k = (float)campo(l, "Intensity", 1); std::array<float, 3> a{c[0] * k, c[1] * k, c[2] * k}; conRetraso(l, [a] { bool otra = false; for (int i = 0; i < 3; i++) { otra |= fabsf(amb[i] - a[i]) > .004f; amb[i] = a[i]; } if (otra) reiluminaPide(); }); return 0;
}
static int fSetLight(lua_State* l) {
    bool radio = lua_toboolean(l, lua_upvalueindex(1)); std::vector<int> r; objetivos(l, r); float c[4]; bool hay = leeColor(l, c); float k = (float)campo(l, "Intensity", 1), R = (float)campo(l, "Radius", 0);
    conRetraso(l, [=] { for (int q : r) if (q >= 0) for (auto& u : luces) if (fabsf(u.x - cosas[q].x) < 2 && fabsf(u.y - cosas[q].y * 2) < 4) { if (radio) u.r = std::max(1.f, R); else for (int i = 0; i < 3; i++) u.c[i] = (hay ? c[i] : 1) * k; reiluminaPide(); } }); return 0;
}
// SetDrawLayer: cambia de capa sin moverse de sitio
static int fSetDrawLayer(lua_State* l) {
    static const char* N[] = {"BACKGROUND", "BACKGROUND_HIGH", "SUBTERRAIN", "TERRAIN", "DECAL", "DECAL_HIGH", "GROUND", "FLYING", "OVERLAY", "SUBTITLES", "CUSTOM"}; std::string n = texto(l, "Layer"); int k = -1; for (int i = 0; i < 11; i++) if (n == N[i]) k = i;
    std::vector<int> r; objetivos(l, r); if (k < 0) return 0; conRetraso(l, [r, k] { for (int c : r) { if (c < 0) redCapa = k; else if (cosas[c].dib >= 0) cambiaCapa(cosas[c].dib, k); } }); return 0;
}
// ---- altura, blancos y vida de un jefe; andar en una sola direccion; carril de la camara; velocidad del mundo ---- (Monster01)
static int fGetZ(lua_State* l) { std::vector<int> r; objetivos(l, r); float z = 0; for (int c : r) if (c >= 0 && c < (int)vivas.size()) z = vivas[c].z; lua_pushnumber(l, z); return 1; }
static int fAdjustZ(lua_State* l) { std::vector<int> r; objetivos(l, r); float d = (float)campo(l, "Distance", 0), q = (float)campo(l, "Duration", 0); conRetraso(l, [r, d, q] { for (int c : r) if (c >= 0 && sueltas.count(c)) { auto& z = sueltas[c].z; z.va(z.a + d, q); } else if (c >= 0 && c < (int)vivas.size()) vivas[c].z += d; }); return 0; }
static int fGravedad(lua_State* l) { bool si = lua_toboolean(l, lua_upvalueindex(1)); std::vector<int> r; objetivos(l, r); conRetraso(l, [r, si] { for (int c : r) if (c >= 0 && esEspina(c)) colas[c].grav = si; }); return 0; }
static int fSetUntargetable(lua_State* l) { std::vector<int> r; objetivos(l, r); conRetraso(l, [r] { for (int c : r) if (c >= 0) sinBlanco.insert(c); }); return 0; }
static int fSetLifeProperty(lua_State* l) {
    std::string n = texto(l, "Name"); float v = (float)campo(l, "Value", 0); std::vector<int> r; junta(l, r, "DestinationId", "DestinationIds", "DestinationName", "DestinationNames");
    bool red = std::find_if(r.begin(), r.end(), [](int c) { return c < 0; }) != r.end();
    if (red && n == "Health" && v > 0) { conRetraso(l, [v] { RED_VIDA = v; redVida = std::min(redVida, v); }); return 0; }      // 1000 en el duelo con Royce
    if (red && n == "LastStandHealth") { conRetraso(l, [v] { redAliento = v; }); return 0; }
    if (n == "Health" && v > 0) { conRetraso(l, [r, v] { for (int c : r) if (c >= 0 && uniViva(c)) { vivas[c].vida = v; ryPonVida(c, v); } }); return 0; }
    if (n == "RespawnTimeMin" || n == "RespawnTimeMax") { bool mx = n == "RespawnTimeMax"; conRetraso(l, [r, v, mx] { for (int c : r) if (c >= 0) (mx ? vuelven[c].second : vuelven[c].first) = v; }); return 0; }
    if (n != "LastStandHealth") { pedidas["SetLifeProperty " + n]++; return 0; } conRetraso(l, [r, v] { for (int c : r) if (c >= 0 && esEspina(c)) cabezas[c].alto = v; }); return 0;
}
static int fRemoveRespawns(lua_State* l) { std::vector<int> r; objetivos(l, r); conRetraso(l, [r] { for (int c : r) vuelven.erase(c); for (int c : r) if (c >= 0 && c < (int)vivas.size()) vivas[c].renace = -1; }); return 0; }
static int fLockMovement(lua_State* l) { std::vector<int> r; objetivos(l, r); float a = (float)campo(l, "Angle", 0) * 3.14159265f / 180; conRetraso(l, [r, a] { for (int c : r) if (c < 0) { G.conEje = true; G.eje = a; } }); return 0; }
static int fUnlockMovement(lua_State* l) { std::vector<int> r; objetivos(l, r); conRetraso(l, [r] { for (int c : r) if (c < 0) G.conEje = false; }); return 0; }
// SetCameraRail: la camara va por el segmento entre dos puntos, a la altura de Red. Solo se usa con LockMovement (vista de lado de Monster01): en los demas mapas
// la vista es mas cercana que la del original y Red podria quedar fuera
static struct { bool on = false; V2 a{0, 0}, b{0, 0}; } carril;
static int fSetCameraRail(lua_State* l) { std::vector<int> r; objetivos(l, r); if (r.size() < 2) return 0; conRetraso(l, [r] { carril = {true, lugar(r[0]), lugar(r[1])}; if (G.conEje) { G.camFija = false; G.camDur = G.camVel = 0; G.camOrden++; } }); return 0; }      // manda sobre el LockCamera anterior
static int fClearCameraRail(lua_State* l) { conRetraso(l, [] { carril.on = false; }); return 0; }
static V2 camaraCarril(V2 c) {
    if (!carril.on || !G.conEje || G.camFija) return c; float dx = carril.b.x - carril.a.x, dy = carril.b.y - carril.a.y, L = dx * dx + dy * dy; if (L < 1) return c;
    float k = std::max(0.f, std::min(1.f, ((c.x - carril.a.x) * dx + (c.y - carril.a.y) * dy) / L)); return {carril.a.x + dx * k, carril.a.y + dy * k};
}
// AdjustSimulationSpeed: todo el juego mas lento (la muerte de la espina); el cambio se mide en tiempo real
static float simVel = 1, simDe = 1, simA = 1, simT = 0, simDur = 0;
static int fSimulacion(lua_State* l) { float f = (float)campo(l, "Fraction", 1), d = (float)campo(l, "LerpTime", 0); conRetraso(l, [f, d] { simDe = simVel; simA = std::max(.05f, f); simT = 0; simDur = d; if (d <= 0) simVel = simA; }); return 0; }
static float simulacion(float dt) { if (simDur > 0) { simT += dt; float k = std::min(1.f, simT / simDur); simVel = simDe + (simA - simDe) * k; if (k >= 1) simDur = 0; } return dt * simVel; }
static void registraEscenario(lua_State* l) {
    static const luaL_Reg f[] = {{"WrapThing", fWrapThing}, {"KillWrapping", fKillWrapping}, {"Attach", fAttach}, {"Unattach", fUnattach}, {"Shake", fShake}, {"SetScale", fSetScale}, {"Stop", fStop}, {"Halt", fStop}, {"Move", fMove2},
        {"SetCameraClamp", fSetCameraClamp}, {"ClearCameraClamp", fClearCameraClamp}, {"GetConfigOptionValue", fOpcion}, {"IsAlive", fIsAlive}, {"IsUnit", fIsUnit}, {"IsMoving", fIsMoving}, {"HasCard", fHasCard}, {"GetCardsInSlot", fGetCardsInSlot}, {"GetName", fGetName}, {"GetAngle", fGetAngle},
        {"SetGoalAngle", fSetGoalAngle}, {"IncrementCounter", fIncrementCounter}, {"SetObstacleProperty", fSetObstacleProperty}, {"IsInvulnerable", fIsInvulnerable}, {"PauseMusic", fPauseMusic}, {"ResumeMusic", fResumeMusic}, {"SpawnUnit", fSpawnUnit},
        {"GetClosestUnitOfType", fGetClosestUnitOfType}, {"IsIdle", fIsIdle}, {"CanAttack", fCanAttack}, {"GetAnimationName", fGetAnimationName}, {"GetMusicName", fGetMusicName}, {"GetAmbientLightColor", fGetAmbientLightColor}, {"GetZLocation", fGetZ}, {"AdjustZLocation", fAdjustZ}, {"SetUntargetable", fSetUntargetable}, {"SetLifeProperty", fSetLifeProperty}, {"RemoveRespawns", fRemoveRespawns}, {"LockMovement", fLockMovement}, {"UnlockMovement", fUnlockMovement},
        {"SetCameraRail", fSetCameraRail}, {"ClearCameraRail", fClearCameraRail}, {"AdjustSimulationSpeed", fSimulacion}, {"HideConnectedPaths", nadaR}, {"SetAmbientLightColor", fSetAmbientLightColor}, {"SetDrawLayer", fSetDrawLayer}, {"SetConfigOption", nadaR}, {"SetSwordMaskObstacle", nadaR}, {"SetAudioEffectState", nadaR}, {"ClearUpgrades", nadaR}, {"ApplyPersonalUpgrades", nadaR}, {"DiscardHand", nadaR}, {"ShowConnectedPaths", nadaR}, {"UnlockAchievement", nadaR}, {"CreateMeteringEntry", nadaR}, {"LoadPackages", nadaR}, {"UnloadPackages", nadaR}, {"PreloadMap", nadaR}, {nullptr, nullptr}};
    for (auto* r = f; r->name; r++) lua_register(l, r->name, r->func);
    for (int k = 0; k < 2; k++) { lua_pushboolean(l, k); lua_pushcclosure(l, fGravedad, 1); lua_setglobal(l, k ? "ObeyGravity" : "IgnoreGravity"); }
    for (int k = 0; k < 2; k++) { lua_pushboolean(l, k); lua_pushcclosure(l, fSetLight, 1); lua_setglobal(l, k ? "SetLightRadius" : "SetLightColor"); }
    const char* n[6] = {"AdjustBrightness", "AdjustRed", "AdjustGreen", "AdjustBlue", "AdjustRadialBlurStrength", "AdjustRadialBlurDistance"}; for (int k = 0; k < 6; k++) { lua_pushinteger(l, k); lua_pushcclosure(l, fPantalla, 1); lua_setglobal(l, n[k]); }
}
