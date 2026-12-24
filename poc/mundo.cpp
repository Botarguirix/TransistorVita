// Lo que los guiones hacen con el mundo ademas de pelear (hito 7; se incluye en juego.cpp despues de mejora.cpp). Codigo propio:
// - Voces: una cola de frases. Al acabar una se lanzan sus OnSoundComplete y se despierta a los hilos que la esperan (notify): asi se encadena el dialogo.
// - Curas de guion (FireWeapon InvisibleHeal...), OnDamaged/OnHealed por fraccion de vida, disparos a los que se anaden cosas (AddTriggerThings).
// - Textos en el mundo o fijos a la pantalla (DisplayWorldText), con un numero que sube solo (resumen al acabar una pelea).
// - Paredes de la zona de pelea (CreateAreaWalls) con las zonas del mapa (Arenas.txt, arenas.py).
// - Temblor de camara (ShakeScreen) y marco de color (AdjustFrame); aviso de que algo se puede usar.

// ---- voces ----
static int vozGrupo = -1, vozGrupoR = -1; static std::deque<std::string> vozCola; static int vocesG = 0, vocesFuera = 0, completasG = 0;
static std::string conBarra(const std::string& n) { return n.empty() || n[0] == '/' ? n : "/" + n; }
static void despierta(const std::string& n) {          // notify(n) de Main.lua: siguen los hilos que esperan con waitUntil(n)
    lua_getglobal(L, "notify"); if (!lua_isfunction(L, -1)) { lua_pop(L, 1); return; }
    lua_pushstring(L, n.c_str()); limiteG = us() + LIMITE_G; if (lua_pcall(L, 1, 0, 0)) { erroresG++; apunta("  ! notify %s: %.150s\n", n.c_str(), lua_tostring(L, -1)); lua_pop(L, 1); }
}
static void vozCompleta(const std::string& n) {
    completasG++; std::string a = conBarra(n), b = a.substr(1);
    for (size_t i = 0; i < disp.size(); i++) if (disp[i].tipo == "OnSoundComplete" && std::any_of(disp[i].nombres.begin(), disp[i].nombres.end(), [&](const std::string& x) { return x == a || x == b; })) lanzaD(disp[i], 0, n.c_str());
    despierta(n); despierta(n == a ? b : a);
}
static bool vozEmpieza(const std::string& n) {
    if (!sonidoToca(n, C_VOZ, false)) { vocesFuera++; return false; }
    bool royce = esDeRoyce(n); if (royce) { vozRoyce = n; vozGrupoR = sUltGrupo[sLimpia(n)]; vocesG++; subBRoyce = true; subtituloPon(n); return true; }
    if (!n.compare(n.find_last_of('/') + 1, 3, "Red") || !n.compare(n.find_last_of('/') + 1, 5, "Sybil")) subBRoyce = false;
    vozActual = n; vozGrupo = sUltGrupo[sLimpia(n)]; vocesG++; subtituloPon(n); return true;
}
static void vozCorta() { if (vozActual.empty()) return; std::string v = vozActual; sonidoGrupoQuita(vozGrupo, .1f); vozActual.clear(); despierta(v); }      // APROXIMADO: cortada, despierta a quien la espera pero no lanza OnSoundComplete
// Queue: "Interrupt" corta la frase en curso; "Always" espera su turno; sin nada (NeverQueue), si alguien habla la frase se pierde
static bool vozPide(const std::string& n, const std::string& cola) {
    if (n.empty()) return false;
    if (esDeRoyce(n)) {      // otro hablante: no lo calla la voz del Transistor, solo su propia frase
        if (!vozRoyce.empty()) { if (cola == "Always") { vozCola.push_back(n); return true; } if (cola != "Interrupt") { vocesFuera++; apunta("  voz: se pierde %s (habla %s)\n", n.c_str(), vozRoyce.c_str()); return false; }
            std::string v = vozRoyce; sonidoGrupoQuita(vozGrupoR, .1f); vozRoyce.clear(); despierta(v); }
        return vozEmpieza(n);
    }
    if (!vozActual.empty()) {
        if (cola == "Interrupt") { vozCola.clear(); vozCorta(); }
        else if (cola == "Always") { vozCola.push_back(n); return true; }
        else { vocesFuera++; apunta("  voz: se pierde %s (habla %s)\n", n.c_str(), vozActual.c_str()); return false; }
    }
    return vozEmpieza(n);
}
static void vozPaso() {
    if (!vozRoyce.empty() && !sPausaVoz && !sonidoGrupo(vozGrupoR)) { std::string n = vozRoyce; vozRoyce.clear(); vozCompleta(n); }
    if (!vozActual.empty() && !sPausaVoz && !sonidoGrupo(vozGrupo)) { std::string n = vozActual; vozActual.clear(); vozCompleta(n); }
    while (!vozCola.empty() && (esDeRoyce(vozCola.front()) ? vozRoyce : vozActual).empty()) { std::string n = vozCola.front(); vozCola.pop_front(); if (vozEmpieza(n)) break; despierta(n); }
}
static std::string nombreVoz(lua_State* l) { std::string n = texto(l, "Name"); return n.empty() ? texto(l, "Name1") : n; }
static int fPlaySpeech(lua_State* l) { std::string n = nombreVoz(l), q = texto(l, "Queue"); traza(19, "PlaySpeech %s", n.c_str()); conRetraso(l, [n, q] { vozPide(n, q); }); return 0; }
static int fPlaySpeechNow(lua_State* l) {
    std::string n = nombreVoz(l), q = texto(l, "Queue"); traza(19, "PlaySpeechNow %s", n.c_str());
    if (campo(l, "Delay", 0) > 0) { conRetraso(l, [n, q] { vozPide(n, q); }); lua_pushboolean(l, 1); } else lua_pushboolean(l, vozPide(n, q)); return 1;
}
static int fStopSpeech(lua_State* l) { conRetraso(l, [] { vozCola.clear(); vozCorta(); if (!vozRoyce.empty()) { std::string v = vozRoyce; sonidoGrupoQuita(vozGrupoR, .1f); vozRoyce.clear(); despierta(v); } }); return 0; }
static int fIsSpeechPlaying2(lua_State* l) { lua_pushboolean(l, !vozActual.empty() || !vozRoyce.empty()); return 1; }
static int fPauseSpeech(lua_State*) { sPausaVoz = true; return 0; }
static int fResumeSpeech(lua_State*) { sPausaVoz = false; return 0; }
static int fSwapSound(lua_State* l) { std::string a = sLimpia(texto(l, "Name")), b = sLimpia(texto(l, "DestinationName")); if (a != b && !a.empty() && !b.empty()) conRetraso(l, [a, b] { if (eventosSon.count(a)) sCambia[b] = a; }); return 0; }
static int fStopSound(lua_State* l) {
    std::string n = texto(l, "Name"); float d = (float)campo(l, "Duration", .2); if (n.empty()) return 0;
    conRetraso(l, [n, d] { auto it = sUltGrupo.find(sLimpia(n)); if (it != sUltGrupo.end()) sonidoGrupoQuita(it->second, d); }); return 0;
}
// PauseSound / ResumeSound: el grupo se calla en el sitio y vuelve a su volumen (solo por nombre: los guiones lo usan con FocusRecovery)
static std::map<int, std::vector<float>> sCallados;
static int fPauseSound(lua_State* l) {
    bool sigue = lua_toboolean(l, lua_upvalueindex(1)); std::string n = sLimpia(texto(l, "Name")); if (n.empty()) return 0;
    conRetraso(l, [n, sigue] { auto it = sUltGrupo.find(n); if (it == sUltGrupo.end() || !voces) return; int g = it->second; const float p = 48000 * .1f / SGR;
        if (!sigue && !sCallados.count(g)) { auto& v0 = sCallados[g]; for (int k = 0; k < SNV; k++) { Voz& v = voces[k]; bool es = v.grupo == g && v.estado == S_SUENA && !v.quitar; v0.push_back(es ? v.volA : -1); if (es) { v.volA = 0; v.volPaso = -std::max(v.vol, .01f) / p; } } }
        else if (sigue && sCallados.count(g)) { auto& v0 = sCallados[g]; for (int k = 0; k < SNV; k++) { Voz& v = voces[k]; if (v0[k] >= 0 && v.grupo == g && v.estado == S_SUENA && !v.quitar) { v.volA = v0[k]; v.volPaso = std::max(v0[k], .01f) / p; } } sCallados.erase(g); } }); return 0;
}
static int fSetHelpTextId(lua_State* l) { std::vector<int> r; junta(l, r, "Id", "Ids", "Name", "Names"); std::string t = texto(l, "Text"); conRetraso(l, [r, t] { for (int c : r) if (c >= 0) rotulos[c] = t; }); return 0; }
// capas de la musica por su nombre, y Pause (terminal abierta): la musica baja
static int fSetSoundCueValue(lua_State* l) {
    auto n = nombresDe(l); float v = (float)campo(l, "Value", 0), d = (float)campo(l, "Duration", 0);
    conRetraso(l, [n, v, d] { for (auto& s : n) { int k = sCapaNombre(s); if (k >= 0) sonidoCapa(k, std::max(0.f, std::min(1.f, v)), d); else if (s == "Pause") sMusVol = v > 0 ? .4f : 1; else pedidas["SetSoundCueValue " + s]++; } }); return 0;
}
static int fGetSoundCueValue(lua_State* l) { int k = sCapaNombre(texto(l, "Name")); lua_pushnumber(l, k >= 0 ? capaMeta[k] : 0); return 1; }
static int fGetMixingId(lua_State* l) { lua_pushnumber(l, 1); return 1; }

// ---- dano y curas por fraccion de vida; disparos con cosas anadidas ----
static bool nombraRed(const Disparo& d) {
    for (int id : d.ids) if (id == 1) return true;
    for (auto& n : d.nombres) if (n == "Player" || n == "NormalPlayer") return true;
    return std::find(d.cosasDe.begin(), d.cosasDe.end(), -1) != d.cosasDe.end();
}
static bool afecta(const Disparo& d, int c) { return c < 0 ? nombraRed(d) : std::find(d.cosasDe.begin(), d.cosasDe.end(), c) != d.cosasDe.end(); }
// tras un golpe: OnDamaged (con la vida en 'Fraction' o menos) y, si es Red, sus OnHit
static void trasDano(int c, float fr, const std::string& arma) {
    int id = c < 0 ? 1 : (int)cosas[c].id;
    for (size_t i = 0; i < disp.size(); i++) { Disparo& d = disp[i];
        bool si = d.tipo == "OnDamaged" ? (d.fraccion < 0 || fr <= d.fraccion) : (c < 0 && d.tipo == "OnHit" && armaVale(d, arma));
        if (si && afecta(d, c)) lanzaD(d, id); }
}
static void trasCura(int c, float antes, float fr) {
    for (size_t i = 0; i < disp.size(); i++) { Disparo& d = disp[i]; if (d.tipo == "OnHealed" && antes < d.fraccion && fr >= d.fraccion && afecta(d, c)) lanzaD(d, c < 0 ? 1 : (int)cosas[c].id); }
}
static void cambiaCosasDisparo(lua_State* l, bool mete) {
    std::string n = texto(l, "Name"); std::vector<int> r; junta(l, r, "DestinationId", "DestinationIds", "DestinationName", "DestinationNames");
    for (auto& d : disp) if (d.nombre == n) for (int c : r) {
        if (c < 0 && d.tipo != "OnHit" && d.tipo != "OnDamaged" && d.tipo != "OnHealed") continue;      // Red (-1) solo donde se la espera
        d.cosasDe.erase(std::remove(d.cosasDe.begin(), d.cosasDe.end(), c), d.cosasDe.end()); if (mete) d.cosasDe.push_back(c); }
}
static int fAddTriggerThings(lua_State* l) { cambiaCosasDisparo(l, true); return 0; }
static int fRemoveTriggerThings(lua_State* l) { cambiaCosasDisparo(l, false); return 0; }
struct Cura { float ritmo, queda; bool deBarra; }; static std::vector<Cura> curas; static int curasG = 0;
static int fFireWeapon(lua_State* l) {          // solo las armas de guion que curan a Red (Weapons.xml: InvisibleHeal*, InvisibleStaminaRecover)
    std::string n = texto(l, "Name"); Cura c{0, 0, false};
    if (n == "InvisibleHeal" || n == "InvisibleHealNoVfx") c = {100, 2, false};
    else if (n == "InvisibleHealSmooth") c = {300, 1, false};        // 5 % de la vida en cada paso de 1/60 s
    else if (n == "InvisibleStaminaRecover") c = {100, .5f, true};
    else if (n == "MonsterSurpriseAttack") { std::vector<int> d; junta(l, d, "DestinationId", "DestinationIds", "DestinationName", "DestinationNames"); conRetraso(l, [d] { for (int k : d) sorpresa(lugar(k)); }); return 0; }      // la espina sale de la pared (espina.cpp)
    else if (n == "InvisibleInstantHeal") { conRetraso(l, [] { redVida = RED_VIDA; }); return 0; }
    else if (n == "InvisibleDestealth") { conRetraso(l, [] { haunterVisto = 10; }); return 0; }      // haunter.cpp
    else { pedidas["FireWeapon " + n]++; return 0; }
    conRetraso(l, [c, n] { curas.push_back(c); curasG++; apunta("  combate: %s (vida %.0f, barra %.0f)\n", n.c_str(), redVida, barra); }); return 0;
}
static void curasPaso(float dt) {
    for (size_t i = 0; i < curas.size();) {
        Cura& c = curas[i]; float d = std::min(dt, c.queda); c.queda -= dt;
        if (c.deBarra) { if (fase == F_RECUPERA || fase == F_NADA) barra = std::min(BARRA_MAX, barra + c.ritmo * d); }
        else if (redVida > 0) { float a = redVida / RED_VIDA; redVida = std::min(RED_VIDA, redVida + c.ritmo * d); trasCura(-1, a, redVida / RED_VIDA); }
        if (curas[i].queda <= 0) curas.erase(curas.begin() + i); else i++;
    }
}
static int fSetInvulnerable(lua_State* l) { if (aRed(l)) conRetraso(l, [] { redIntocable = true; }); else { std::vector<int> r; objetivos(l, r); conRetraso(l, [r] { for (int c : r) if (c >= 0) intocables.insert(c); }); } return 0; }
static int fSetVulnerable(lua_State* l) { if (aRed(l)) conRetraso(l, [] { redIntocable = false; }); else { std::vector<int> r; objetivos(l, r); conRetraso(l, [r] { for (int c : r) intocables.erase(c); }); } return 0; }
static int fGetHealthFraction2(lua_State* l) {
    std::vector<int> r; objetivos(l, r); int c = r.empty() ? -1 : r[0]; float v = 0;
    if (c < 0) v = redVida / RED_VIDA;
    else if (c < (int)vivas.size()) { const Viva& w = vivas[c]; float m = w.tipo >= 0 ? uniTipos[w.tipo].hp : w.obs >= 0 ? obsTipos[w.obs].hp : 0; v = m > 0 ? std::max(0.f, w.vida) / m : 0; }
    lua_pushnumber(l, v); return 1;
}
static int fGetIds(lua_State* l) {
    std::vector<int> r; junta(l, r, "Id", "Ids", "Name", "Names"); lua_newtable(l); int n = 0;
    for (int c : r) if (c < 0 || cosas[c].activa) { lua_pushnumber(l, c < 0 ? 1 : cosas[c].id); lua_rawseti(l, -2, ++n); }
    return 1;
}
static int fGetActiveWeaponName(lua_State* l) { int s = (int)campo(l, "Slot", 0); if (s >= 0 && s < 4 && cartas.count(mano[s])) lua_pushstring(l, mano[s].c_str()); else lua_pushnil(l); return 1; }
static int fGetCurrentTargetId(lua_State* l) {      // el fijado por el guion; si no, la unidad viva mas cercana a menos de 600 (alcance con el que se fija Breach())
    int k = fijado >= 0 && blanco(fijado) ? fijado : -1; float m = 600 * 600; V2 p = *G.red;
    if (k < 0) PARA_VIVOS(size_t, c) if (blanco((int)c)) { V2 z = dondeDa((int)c); float dx = z.x - p.x, dy = z.y - p.y; if (dx * dx + dy * dy < m) { m = dx * dx + dy * dy; k = (int)c; } }
    lua_pushnumber(l, k >= 0 ? cosas[k].id : 0); return 1;
}
static int fGetWeaponDataValue(lua_State* l) {
    auto it = iaArmas.find(texto(l, "WeaponName")); std::string p = texto(l, "Property"); double v = 0;
    if (it != iaArmas.end()) { std::string s = txt(it->second, p.c_str()); v = s == "true" || s == "True" ? 1 : num(it->second, p.c_str(), 0); }
    lua_pushnumber(l, v); return 1;
}
static int fGetUnitDataValue(lua_State* l) { std::string p = texto(l, "Property"); if (p == "MaxStamina") lua_pushnumber(l, BARRA_MAX); else { pedidas["GetUnitDataValue " + p]++; lua_pushnumber(l, 0); } return 1; }
static int fIsHatchedFromEgg(lua_State* l) { lua_pushboolean(l, deHuevo.count((uint32_t)campo(l, "Id", 0)) > 0); return 1; }

// ---- temblor de camara y marco de color ----
static struct { float vel = 0, dist = 0, ang = 0, queda = 0, t = 0; bool fijoA = false; } sacude;
static int fShakeScreen(lua_State* l) {
    float v = (float)campo(l, "Speed", 0), d = (float)campo(l, "Distance", 0), dur = (float)campo(l, "Duration", 0), a = (float)campo(l, "Angle", -1);
    conRetraso(l, [v, d, dur, a] { sacude.vel = v; sacude.dist = d; sacude.queda = std::max(.01f, dur); sacude.t = 0; sacude.fijoA = a >= 0; sacude.ang = a >= 0 ? a * 3.14159265f / 180 : azarEntre(0, 6.28f); }); return 0;
}
// APROXIMADO: vaiven de 'dist' a 'vel' por segundo, en una direccion que cambia en cada vuelta; se apaga en la ultima decima
static V2 sacudePaso(float dt) {
    if (sacude.queda <= 0) return {0, 0};
    sacude.queda -= dt; if (sacude.dist <= 0 || sacude.vel <= 0) return {0, 0};
    float per = 4 * sacude.dist / sacude.vel; sacude.t += dt; if (sacude.t >= per) { sacude.t = fmodf(sacude.t, per); if (!sacude.fijoA) sacude.ang = azarEntre(0, 6.28f); }
    float s = sinf(6.2831853f * sacude.t / per) * sacude.dist * std::max(0.f, std::min(1.f, sacude.queda / .1f)); return {cosf(sacude.ang) * s, -sinf(sacude.ang) * s};
}
static struct { float f = 0, fA = 0, c[4] = {0, 0, 0, 0}, cA[4] = {0, 0, 0, 0}, dur = 0; } marco;
static int fAdjustFrame(lua_State* l) {
    float f = (float)campo(l, "Fraction", 0), d = (float)campo(l, "Duration", 0), c[4]; leeColor(l, c);
    std::array<float, 4> k{c[0], c[1], c[2], c[3]}; conRetraso(l, [f, d, k] { marco.fA = f; marco.dur = d; if (f > 0) for (int i = 0; i < 4; i++) marco.cA[i] = k[i]; }); return 0;
}
static void marcoDibuja(float dt) {          // APROXIMADO: cuatro bordes del color pedido que se apagan hacia dentro
    float k = marco.dur > dt ? dt / marco.dur : 1; marco.dur = std::max(0.f, marco.dur - dt); marco.f += (marco.fA - marco.f) * k; for (int i = 0; i < 4; i++) marco.c[i] += (marco.cA[i] - marco.c[i]) * k;
    float a = std::min(1.f, marco.c[3] * 2) * std::min(1.f, marco.f * 2); if (a < .01f) return;
    uint32_t c = premult(0xff000000 | (uint32_t)(std::min(1.f, marco.c[2]) * 255) << 16 | (uint32_t)(std::min(1.f, marco.c[1]) * 255) << 8 | (uint32_t)(std::min(1.f, marco.c[0]) * 255), a);
    float w = 110 + 60 * std::min(1.5f, marco.f), h = w * .7f;
    if (lotesUI.empty() || lotesUI.back().first != texBlanca) lotesUI.push_back({texBlanca, 0});
    auto q = [&](V2 a, V2 b, V2 d, V2 e) { VUI v[6] = {{a.x, a.y, .5f, .5f, c}, {b.x, b.y, .5f, .5f, c}, {d.x, d.y, .5f, .5f, 0}, {b.x, b.y, .5f, .5f, c}, {e.x, e.y, .5f, .5f, 0}, {d.x, d.y, .5f, .5f, 0}}; vui.insert(vui.end(), v, v + 6); lotesUI.back().second += 6; };
    q({0, 0}, {960, 0}, {w, h}, {960 - w, h}); q({0, 544}, {960, 544}, {w, 544 - h}, {960 - w, 544 - h}); q({0, 0}, {0, 544}, {w, h}, {w, 544 - h}); q({960, 0}, {960, 544}, {960 - w, h}, {960 - w, 544 - h});
}

// ---- textos en el mundo o en la pantalla ----
struct TextoM { std::string id, txt; int cosa = -1, just = 2; float ox = 0, oy = 0, esc = 1, val = 0, meta = 0, vel = 0, vuelta = 0, a = 0, entra = .1f, quita = -1, quitaD = 1, vida = 0; float c[4] = {1, 1, 1, 1}; bool num = false; };
static std::vector<TextoM> textosM; static int textosG = 0;
static bool leeTabla4(lua_State* l, const char* k, float o[4]) {
    bool si = false; lua_getfield(l, 1, k);
    if (lua_istable(l, -1)) { si = true; for (int i = 0; i < 4; i++) { lua_rawgeti(l, -1, i + 1); if (lua_isnumber(l, -1)) o[i] = (float)lua_tonumber(l, -1); lua_pop(l, 1); } }
    lua_pop(l, 1); return si;
}
static int fDisplayWorldText(lua_State* l) {
    if (!lua_istable(l, 1)) return 0;
    TextoM t; std::string n = texto(l, "Name"); t.id = texto(l, "Text"); std::vector<int> r; junta(l, r, "Id", "Ids", nullptr, nullptr); junta(l, r, "DestinationId", "DestinationIds", "DestinationName", "DestinationNames");
    if (t.id.empty()) t.id = n; else if (r.empty()) junta(l, r, nullptr, nullptr, "Name", nullptr);      // sin Text, Name es el texto; con Text, Name es donde va
    if (r.empty() || t.id.empty()) return 0;
    t.cosa = r[0]; t.txt = textoDe(t.id);
    t.ox = (float)campo(l, "OffsetX", 0); t.oy = (float)campo(l, "OffsetY", 0); std::string f = texto(l, "Font"), j = texto(l, "Justification"); int px = 32;
    for (size_t i = 0; i < f.size(); i++) if (isdigit((unsigned char)f[i])) { px = atoi(&f[i]); break; }
    t.esc = (float)campo(l, "Scale", 1) * px / 32; t.just = j == "Left" ? 0 : j == "Right" ? 1 : 2;
    if (leeTabla4(l, "Color", t.c) && (t.c[0] > 1 || t.c[1] > 1 || t.c[2] > 1)) for (float& k : t.c) k /= 255;
    t.num = campo(l, "ParamValue", -1e9) > -1e8; t.val = (float)campo(l, "ParamValue", 0); t.meta = (float)campo(l, "ParamTarget", t.val); t.vel = (float)campo(l, "ParamChangeSpeed", 0); t.vuelta = (float)campo(l, "ParamWrap", 0);
    t.entra = std::max(.1f, (float)campo(l, "LerpTime", .1)); t.vida = (float)campo(l, "Duration", 0);
    conRetraso(l, [t] { textosM.push_back(t); textosG++; traza(41, "texto: %.60s", t.txt.c_str()); }); return 0;
}
static int fUpdateWorldText(lua_State* l) {
    std::vector<int> r; junta(l, r, "DestinationId", "DestinationIds", nullptr, nullptr); junta(l, r, "Id", "Ids", nullptr, nullptr); std::string t = texto(l, "Text"); if (t.empty()) t = texto(l, "Name"); if (r.empty()) return 0;
    conRetraso(l, [r, t] { for (auto& x : textosM) if (x.quita < 0 && x.cosa == r[0]) { x.id = t; x.txt = textoDe(t); } }); return 0;
}
static int fRemoveWorldText(lua_State* l) {
    std::vector<int> r; objetivos(l, r); std::string t = texto(l, "Text"); float d = (float)campo(l, "Duration", 0);
    conRetraso(l, [r, t, d] { for (auto& x : textosM) if ((r.empty() || std::find(r.begin(), r.end(), x.cosa) != r.end()) && (t.empty() || x.id == t) && x.quita < 0) { x.quita = d; x.quitaD = std::max(.01f, d); } }); return 0;
}
// los fijos a la pantalla, con sus desplazamientos en 1920x1080; los del mundo, sobre su cosa. APROXIMADO: con RalewaySemiBold32 para todas las fuentes
template <class S> static void textosDibuja(S aPant, float escPant, float dt) {
    // los datos de Turn() salen 0,25 s despues de empezarlo y se quitan al ejecutar: con un Turn() mas corto que eso se quedaban puestos
    static float sinPlan = 0; sinPlan = fase == F_PLANEA ? 0 : sinPlan + dt;
    if (sinPlan > .5f) for (size_t i = 0; i < textosM.size(); i++) if (textosM[i].quita < 0 && textosM[i].id.compare(0, 11, "Focus_Info_") == 0) for (auto& x : textosM) if (x.cosa == textosM[i].cosa && x.quita < 0) x.quita = x.quitaD = .05f;
    for (size_t i = 0; i < textosM.size();) {
        TextoM& t = textosM[i]; t.a = std::min(1.f, t.a + dt / t.entra);
        if (t.vida > 0 && t.quita < 0 && (t.vida -= dt) <= 0) t.quita = t.quitaD = .25f;
        if (t.quita >= 0 && (t.quita -= dt) <= 0) { textosM.erase(textosM.begin() + i); continue; }
        if (t.vel > 0 && t.val < t.meta) t.val = std::min(t.meta, t.val + t.vel * dt);
        i++; if (t.cosa >= (int)cosas.size()) continue;
        std::string s = t.txt; if (t.num) { int v = (int)(t.vuelta > 0 && t.val > t.vuelta ? fmodf(t.val, t.vuelta) : t.val); size_t q = s.find("{0}"); if (q != std::string::npos) s.replace(q, 3, std::to_string(v)); }
        float x, y; auto fj = fijoCosa.find(t.cosa);
        if (t.cosa >= 0 && cosas[t.cosa].dib >= 0 && fijo[cosas[t.cosa].dib]) { V2 o = fijoPos[cosas[t.cosa].dib]; x = hX(o.x + t.ox); y = hY(o.y + t.oy); }
        else if (fj != fijoCosa.end()) { x = hX(fj->second.x + t.ox); y = hY(fj->second.y + t.oy); }
        else { V2 q = lugar(t.cosa); aPant(q.x, q.y, x, y); x += t.ox * escPant; y += t.oy * escPant; }
        float e = t.esc * .5f, a = t.a * t.c[3] * (t.quita >= 0 ? t.quita / t.quitaD : 1), w = anchoTexto(fuenteGrande, s, e);
        if (t.just == 1) x -= w; else if (t.just == 2) x -= w / 2; y -= fuenteGrande.inter * e / 2;
        if (x < 960 && x + w > 0 && w < 936) x = std::max(12.f, std::min(948 - w, x));      // si asoma, entero: la vista de la Vita es mas estrecha que la del original
        uint32_t c = 0xff000000 | (uint32_t)(t.c[2] * 255) << 16 | (uint32_t)(t.c[1] * 255) << 8 | (uint32_t)(t.c[0] * 255);
        escribe(fuenteGrande, s, x + 1, y + 1, 0xff000000, e, a * .6f); escribe(fuenteGrande, s, x, y, c, e, a);
    }
}

// ---- zona de pelea ----
struct Zona { int id; std::vector<std::string> grupos; std::vector<V2> p; };
static std::vector<Zona> zonas; static int zonaIdx = -1, zonasG = 0; static float zonaA = 0, zonaT = 0;
static void cargaArenas() {
    FILE* f = fopen(rutaMapa("arenas.txt", "port3/hud/Arenas.txt").c_str(), "r"); if (!f) { nota("no esta Arenas.txt: sin paredes de pelea\n"); return; }
    int id, n; char g[256];
    while (fscanf(f, "%d %255s %d", &id, g, &n) == 3) { Zona z; z.id = id; char* s = strtok(g, ","); while (s) { z.grupos.push_back(s); s = strtok(nullptr, ","); }
        for (int i = 0; i < n; i++) { V2 q; if (fscanf(f, "%f %f", &q.x, &q.y) != 2) break; z.p.push_back(q); } zonas.push_back(z); }
    fclose(f); nota("%d zonas de pelea\n", (int)zonas.size());
}
static bool enZona(const std::vector<V2>& v, V2 p) {
    bool d = false; for (size_t i = 0, j = v.size() - 1; i < v.size(); j = i++) if ((v[i].y > p.y) != (v[j].y > p.y) && p.x < (v[j].x - v[i].x) * (p.y - v[i].y) / (v[j].y - v[i].y) + v[i].x) d = !d; return d;
}
static int fGetEnclosingMapArea(lua_State* l) {
    std::string n = texto(l, "Name"); int r = 0; V2 p = *G.red;
    for (auto& z : zonas) if ((n.empty() || std::find(z.grupos.begin(), z.grupos.end(), n) != z.grupos.end()) && enZona(z.p, p)) { r = z.id; break; }
    traza(40, "GetEnclosingMapArea %s = %d", n.c_str(), r); lua_pushnumber(l, r); return 1;
}
static int fCreateAreaWalls(lua_State* l) {
    int id = (int)campo(l, "Id", 0);
    if (!id) { std::vector<int> d; junta(l, d, "DestinationId", nullptr, nullptr, nullptr); std::string n = texto(l, "Name");      // la zona del grupo que contiene el destino
        if (!d.empty()) { V2 p = lugar(d[0]); for (auto& z : zonas) if (std::find(z.grupos.begin(), z.grupos.end(), n) != z.grupos.end() && enZona(z.p, p)) { id = z.id; break; } } }
    conRetraso(l, [id] { for (size_t i = 0; i < zonas.size(); i++) if (zonas[i].id == id) { zonaIdx = (int)i; paredZona = zonas[i].p; zonaT = 0; zonasG++; apunta("  combate: paredes de la zona %d\n", id); } }); return 0;
}
static int fDestroyAreaWalls(lua_State* l) {      // con Name, solo si las que hay son de ese grupo: al acabar una pelea, los guiones quitan las de CombatArenas, y la del Sandbox es de otro
    std::string n = texto(l, "Name"); int id = (int)campo(l, "Id", 0);
    conRetraso(l, [n, id] { if (zonaIdx >= 0 && !paredZona.empty()) { const auto& z = zonas[zonaIdx]; if ((id && z.id != id) || (!n.empty() && std::find(z.grupos.begin(), z.grupos.end(), n) == z.grupos.end())) return; }
        if (!paredZona.empty()) apunta("  combate: se quitan las paredes\n"); paredZona.clear(); }); return 0; }
// APROXIMADO: el borde, una linea verde con brillo, y dos trazas que lo recorren a 800 por segundo
template <class S> static void zonaDibuja(S aPant, float dt) {
    zonaA = std::max(0.f, std::min(1.f, zonaA + (paredZona.empty() ? -dt : dt) / .75f)); if (zonaA <= 0 || zonaIdx < 0) return;
    zonaT += dt; const auto& v = zonas[zonaIdx].p;
    float total = 0; std::vector<float> ac{0}; for (size_t i = 0; i < v.size(); i++) { const V2 &a = v[i], &b = v[(i + 1) % v.size()]; total += hypotf(b.x - a.x, b.y - a.y); ac.push_back(total); }
    if (lotesUI.empty() || lotesUI.back().first != texBlanca) lotesUI.push_back({texBlanca, 0});
    auto tramo = [&](float x0, float y0, float x1, float y1, float g, uint32_t c) {
        float dx = x1 - x0, dy = y1 - y0, L = hypotf(dx, dy); if (L < .5f) return; float nx = -dy / L * g, ny = dx / L * g;
        for (int s = -1; s <= 1; s += 2) { VUI q[6] = {{x0, y0, .5f, .5f, c}, {x1, y1, .5f, .5f, c}, {x0 + nx * s, y0 + ny * s, .5f, .5f, 0}, {x1, y1, .5f, .5f, c}, {x1 + nx * s, y1 + ny * s, .5f, .5f, 0}, {x0 + nx * s, y0 + ny * s, .5f, .5f, 0}};
            vui.insert(vui.end(), q, q + 6); lotesUI.back().second += 6; } };
    auto verde = [&](float k) { k *= zonaA; return (uint32_t)(60 * k) | (uint32_t)(255 * k) << 8 | (uint32_t)(150 * k) << 16; };      // suma de luz (alfa 0)
    for (size_t i = 0; i < v.size(); i++) {
        float x0, y0, x1, y1; aPant(v[i].x, v[i].y, x0, y0); aPant(v[(i + 1) % v.size()].x, v[(i + 1) % v.size()].y, x1, y1);
        if (std::max(x0, x1) < -20 || std::min(x0, x1) > 980 || std::max(y0, y1) < -20 || std::min(y0, y1) > 564) continue;
        tramo(x0, y0, x1, y1, 12, verde(.35f)); tramo(x0, y0, x1, y1, 2, verde(.9f));
    }
    for (int k = 0; k < 2; k++) { float s = fmodf(zonaT * 800 + total * k / 2, std::max(1.f, total));
        for (size_t i = 0; i < v.size(); i++) if (s >= ac[i] && s < ac[i + 1]) {
            const V2 &a = v[i], &b = v[(i + 1) % v.size()]; float L = ac[i + 1] - ac[i], u0 = std::max(0.f, (s - ac[i] - 120) / L), u1 = (s - ac[i]) / L, x0, y0, x1, y1;
            aPant(a.x + (b.x - a.x) * u0, a.y + (b.y - a.y) * u0, x0, y0); aPant(a.x + (b.x - a.x) * u1, a.y + (b.y - a.y) * u1, x1, y1); tramo(x0, y0, x1, y1, 6, verde(1)); } }
}

// ---- aviso de que algo se puede usar (UseInstructions; al planear, UsePlanned si ya esta en el plan) ----
template <class S> static void usoDibuja(S aPant, float escPant, float dt, bool puede) {
    static float a = 0; static int c = -1; int k = puede ? usableCerca(*G.red, fase == F_PLANEA) : -1;
    if (k >= 0) { if (k != c && a > .05f) k = -1; else c = k; }
    a = std::max(0.f, std::min(1.f, a + (k >= 0 ? dt : -dt) * 5)); if (a <= 0 || c < 0) return;
    bool cola = false; if (fase == F_PLANEA) for (auto& s : plan) if (s.arma == 6 && s.cosa == c) cola = true;
    std::string t = textoDe(cola ? "UsePlanned" : "UseInstructions"); V2 q = lugar(c); float x, y, e = .8f; aPant(q.x, q.y, x, y); y -= 120 * escPant;
    float w = anchoTexto(fuenteChica, t, e), h = fuenteChica.inter * e; x = std::max(10.f, std::min(950 - w, x - w / 2)); y = std::max(40.f, std::min(470.f, y));
    rectUI(x - 8, y - 4, x + w + 8, y + h + 4, 0xc0000000, a); rectUI(x - 8, y - 4, x - 6, y + h + 4, 0xffe5ff66, a); escribe(fuenteChica, t, x, y, 0xffffffff, e, a);
}
// AddToGroup / RemoveFromGroup tambien sobre zonas del mapa (la emboscada pasa 40301 a CombatArenas); lo demas, como antes (turn.cpp)
static void zonaGrupo(lua_State* l, bool mete) {
    std::string g = texto(l, "Name"); std::vector<int> ids; double i = campo(l, "Id", 0); if (i) ids.push_back((int)i);
    lua_getfield(l, 1, "Ids"); if (lua_istable(l, -1)) for (int k = 1;; k++) { lua_rawgeti(l, -1, k); if (!lua_isnumber(l, -1)) { lua_pop(l, 1); break; } ids.push_back((int)lua_tonumber(l, -1)); lua_pop(l, 1); } lua_pop(l, 1);
    for (auto& z : zonas) if (std::find(ids.begin(), ids.end(), z.id) != ids.end()) { auto it = std::find(z.grupos.begin(), z.grupos.end(), g); if (mete && it == z.grupos.end()) z.grupos.push_back(g); else if (!mete && it != z.grupos.end()) z.grupos.erase(it); }
}
static int fAddToGroup2(lua_State* l) { zonaGrupo(l, true); return fAddToGroup(l); }
static int fRemoveFromGroup2(lua_State* l) { zonaGrupo(l, false); return fRemoveFromGroup(l); }
static std::string mundoInforme() {
    char b[300]; snprintf(b, sizeof b, "  mundo: %d frases (%d perdidas, %d completas, %d en cola), %d curas, %d textos, %d zonas cerradas%s, %d videos, Red %s\n", vocesG, vocesFuera, completasG, (int)vozCola.size(), curasG, textosG, zonasG,
                       paredZona.empty() ? "" : " (una ahora)", vidG, redIntocable ? "intocable" : "normal"); return b;
}
static void mundoPaso(float dt) { sonidoPaso(); vozPaso(); curasPaso(dt); sFiltro = fase == F_PLANEA; }
static void registraMundo(lua_State* l) {
    trasDanoF = trasDano; trasActivar = huevoDelMapa; cargaArenas(); cargaVidUI(); if (mapaActual == "Farewell01") cargaVidUI(DIR "port3/hud/VidFin.bin");
    rotulos.clear(); sCallados.clear(); for (int k = 0; k < 2; k++) { lua_pushboolean(l, k); lua_pushcclosure(l, fPauseSound, 1); lua_setglobal(l, k ? "ResumeSound" : "PauseSound"); }
    static const luaL_Reg f[] = {{"PlaySpeech", fPlaySpeech}, {"PlaySpeechNow", fPlaySpeechNow}, {"StopSpeech", fStopSpeech}, {"IsSpeechPlaying", fIsSpeechPlaying2}, {"PauseSpeech", fPauseSpeech}, {"ResumeSpeech", fResumeSpeech},
        {"StopSound", fStopSound}, {"SwapSound", fSwapSound}, {"SetHelpTextId", fSetHelpTextId}, {"SetSoundCueValue", fSetSoundCueValue}, {"GetSoundCueValue", fGetSoundCueValue}, {"GetMixingId", fGetMixingId}, {"AddTriggerThings", fAddTriggerThings}, {"RemoveTriggerThings", fRemoveTriggerThings},
        {"FireWeapon", fFireWeapon}, {"SetInvulnerable", fSetInvulnerable}, {"SetVulnerable", fSetVulnerable}, {"GetHealthFraction", fGetHealthFraction2}, {"GetIds", fGetIds}, {"GetActiveWeaponName", fGetActiveWeaponName},
        {"GetCurrentTargetId", fGetCurrentTargetId}, {"GetWeaponDataValue", fGetWeaponDataValue}, {"GetUnitDataValue", fGetUnitDataValue}, {"IsHatchedFromEgg", fIsHatchedFromEgg}, {"ShakeScreen", fShakeScreen}, {"AdjustFrame", fAdjustFrame},
        {"DisplayWorldText", fDisplayWorldText}, {"RemoveWorldText", fRemoveWorldText}, {"UpdateWorldText", fUpdateWorldText}, {"GetEnclosingMapArea", fGetEnclosingMapArea}, {"CreateAreaWalls", fCreateAreaWalls}, {"DestroyAreaWalls", fDestroyAreaWalls}, {"AddToGroup", fAddToGroup2}, {"RemoveFromGroup", fRemoveFromGroup2}, {nullptr, nullptr}};
    for (auto* r = f; r->name; r++) lua_register(l, r->name, r->func);
}
