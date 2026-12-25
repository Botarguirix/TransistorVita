#include <set>
// Guiones del juego conectados al port (se incluye en juego.cpp). Lee port1/<mapa>.lub (guiones.py, desde la copia del usuario).
// Disparadores como en el juego: condiciones de banderas, distancia de Red con flanco, usar con X, OnFlagTrue.
// Funciones del motor: unas cuantas de verdad; el resto vacias, contando cuantas veces se piden (para saber que falta).
#include <deque>
#include "videoui.h"
extern "C" {
#include "lua51/lua.h"
#include "lua51/lauxlib.h"
#include "lua51/lualib.h"
#include "utf8lua.h"
}
#include <map>
#include <functional>

// lo que los guiones pueden cambiar del juego (juego.cpp lo lee cada fotograma)
struct EstadoJuego {
    V2* red = nullptr; float vel = 335, redOpac = 1, redTinte[3] = {1, 1, 1}; bool conEje = false; float eje = 0;      // eje: LockMovement, Red solo anda en esa direccion (y su contraria)
    bool sinMando = false;                 // DisableInput
    bool camFija = false, camDin = false; V2 cam{0, 0};    // LockCamera
    std::string grafIdle, grafMove;       // aspecto de Red en reposo y al andar si no es el normal (Flashback01: sin chaqueta)
    std::vector<int> camObj; float camDur = 0, camVel = 0, camAcel = 0; double camT = 0; int camOrden = 0; float camOY = 0;      // objetivos (-1 = Red; varios: su punto medio) y viaje: en Duration s o a Speed por segundo
    float zoom = 1, zoomDe = 1, zoomA = 1, zoomT = 0, zoomDur = 0;
    bool usar = false;                     // X pulsado este fotograma
    bool planea = false;                   // fase de planear de Turn() (lo usable con UseableInPlanning = false no se usa)
    bool entrada = false;                  // el jugador ha tocado el mando (OnPlayerInput)
    bool movido = false;                   // Red se ha movido este fotograma (OnPlayerMoved)
    std::string animPedida; bool animParar = false;   // PlayAnimation / StopAnimation sobre Red
    float mirar = -1;                      // AngleTowardTarget: angulo pedido (radianes), -1 = nada
    bool redVa = false; V2 redMeta{0, 0}; float redVaVel = 335;   // Move sobre Red: andar sola hasta un punto
} G;

static lua_State* L; static double relojG = 0; static int erroresG = 0, disparadosG = 0; static std::string diarioG;
static std::map<std::string, bool> banderas; static std::map<std::string, int> contadores; static std::map<std::string, int> pedidas;   // funciones vacias pedidas
static std::unordered_map<uint32_t, int> porId; static std::unordered_map<std::string, std::vector<int>> porNombre;
static void apunta(const char* f, ...) { char b[300]; va_list a; va_start(a, f); vsnprintf(b, sizeof b, f, a); va_end(a); if (diarioG.size() < 60000) diarioG += b; }

struct Disparo {
    std::string tipo, nombre, cab; std::vector<int> ids; std::vector<std::string> nombres, req, reqNo;
    std::string comp; float valor = 0; int ref = LUA_NOREF; bool ultimo = false, quitado = false; std::vector<int> cosasDe; float fraccion = -1; std::vector<std::string> armas;
};
static std::vector<Disparo> disp;
static std::vector<std::pair<double, std::function<void()>>> tareas;          // lo que lleva Delay
struct Fundido { int obj; float a0, a1; double t0, dur; int canal = 0; };        // obj -1 = Red; canal 0 opacidad, 1-3 rojo, verde, azul
static std::vector<Fundido> fundidos;

static bool esConjunto(const std::string& s) {        // conjuntos de banderas y contadores
    static const char* c[] = {"MAPS_COMPLETE", "MAPS_UNLOCKED", "MAPS_VIEWED", "MAPS_SAVED", "THINGS_DEAD", "CONVERSATIONS_COMPLETE", "SCRIPTS_FIRED", "SCRIPT_FLAGS", "LOCAL_SCRIPTS",
        "GLOBAL_SCRIPTS", "WEAPONS_UNLOCKED", "WEAPONS_VIEWED", "WEAPONS_FIRED", "ACTIVES_USED", "PASSIVES_USED", "UPGRADES_USED", "COMBOS_USED", "LIMITERS_USED", "GENERAL",
        "RESTART_EXEMPT", "SCRIPTS", "UPGRADE_RANKS", "MAP_LOADS", "MAP_STARTS", "STORE_WEAPONS", "STORE_UPGRADES", "STRUCTURE_RANKS", "UNIT_DEATHS",
        "PROJECTILE_KILL_DISTANCES_SQRD", "ONSLAUGHT_SCORES", "HARDCORE_SCORES", NULL};
    for (int i = 0; c[i]; i++) if (s == c[i]) return true;
    return false;
}
static bool esComp(const std::string& s) { return s == "<" || s == ">" || s == "==" || s == "!=" || s == "<=" || s == ">="; }
static bool cumple(float a, const std::string& c, float b) { return c == "==" ? a == b : c == ">" ? a > b : c == "<" ? a < b : c == ">=" ? a >= b : c == "<=" ? a <= b : c == "!=" ? a != b : false; }
static bool numero(const std::string& s, double& v) { char* e; v = strtod(s.c_str(), &e); return !s.empty() && *e == 0; }

// cabecera de un disparador: "OnTipo fuentes ; Opcion = valor ; ..."
static void leeCabecera(Disparo& d) {
    std::string c = d.cab; size_t a = c.find(" @"); if (a != std::string::npos) c.resize(a);
    std::vector<std::string> w; std::string t;
    for (char ch : c) { if (ch == ' ' || ch == '\t' || ch == ';' || ch == '=') { if (!t.empty()) w.push_back(t); t.clear(); if (ch == ';' || ch == '=') w.push_back(std::string(1, ch)); } else t += ch; }
    if (!t.empty()) w.push_back(t);
    if (w.empty()) return; d.tipo = w[0]; size_t i = 1; bool trasComp = false;
    for (; i < w.size() && w[i] != ";"; i++) {
        double v; const std::string& s = w[i];
        if (esConjunto(s)) continue;
        if (esComp(s)) { d.comp = s; trasComp = true; }
        else if (trasComp) { if (numero(s, v)) d.valor = v; trasComp = false; }
        else if (numero(s, v)) { if (s.find('.') == std::string::npos) d.ids.push_back((int)v); else d.valor = v; }
        else d.nombres.push_back(s);
    }
    std::string k;
    for (; i < w.size(); i++) {
        if (w[i] == ";" || w[i] == "=") continue;
        if (k.empty()) { k = w[i]; continue; }
        std::string v = w[i]; if (esConjunto(v) && i + 1 < w.size()) v = w[++i];
        if (k == "RequiredFlag") d.req.push_back(v); else if (k == "RequiredFalseFlag") d.reqNo.push_back(v); else if (k == "Name") d.nombre = v; else if (k == "Fraction") d.fraccion = (float)atof(v.c_str()); else if (k == "RequiredWeapon") d.armas.push_back(v);
        k.clear();
    }
}
// RequiredWeapon: con que funcion se ha hecho el dano ('' = ninguna de Red)
static bool armaVale(const Disparo& d, const std::string& a) { if (d.armas.empty()) return true; for (auto& x : d.armas) if (x == a || (x == "AnyPlayerWeapon" && !a.empty() && a != "BombExplode" && a != "HauntExplode")) return true; return false; }
static bool puede(const Disparo& d) {
    if (d.quitado || d.ref == LUA_NOREF) return false;
    for (auto& f : d.req) if (!banderas[f]) return false;
    for (auto& f : d.reqNo) if (banderas[f]) return false;
    return true;
}
static const uint64_t LIMITE_G = 1000000;      // solo para bucles sin fin: con 50 ms, la consola cortaba guiones buenos
static uint64_t limiteG; static Disparo* actualD = nullptr;    // el que se esta ejecutando (RemoveTrigger sin nombre lo quita)
static void cortaG(lua_State* l, lua_Debug*) { if (us() > limiteG) { limiteG = us() + 1000000; luaL_error(l, "demasiado largo"); } }
static int idxJugador = 1;        // de quien es el evento que se lanza: 1 Red, 2 Royce (royce.cpp)
static int royceTurno = 0; static bool royceMando = true, royceFoco = true, roycePide = false; static int esRoyce = -1;      // Turn() de Royce: 0 nada, 1 planea, 2 ejecuta; lo que los guiones le dejan hacer; que cosa es
static float argDano = 0;         // DamageAmount de OnDamaged
static int argAtaques = 0;        // NumAttacks de OnFocusExecute: cuantos ataques lleva el plan de Turn()
static bool argBase = false;      // OnCardDiscarded: la funcion de la ranura, no una de mejora
static void lanzaD(Disparo& d, int porQuien = 0, const char* nombre = nullptr) {
    if (!puede(d)) return;
    // triggerArgs propio de cada disparo; PlayerIndex = 1 (un solo jugador: el original lo pone en los eventos de Turn() y CombatAudioScripts lo mira)
    lua_newtable(L); if (argBase) { lua_pushboolean(L, 1); lua_setfield(L, -2, "IsBaseCard"); } if (porQuien) { lua_pushnumber(L, porQuien); lua_setfield(L, -2, "triggeredById"); } lua_pushnumber(L, idxJugador); lua_setfield(L, -2, "PlayerIndex"); lua_pushnumber(L, argAtaques); lua_setfield(L, -2, "NumAttacks"); lua_pushnumber(L, argDano); lua_setfield(L, -2, "DamageAmount"); if (nombre) { lua_pushstring(L, nombre); lua_setfield(L, -2, "name"); } lua_setglobal(L, "global_triggerArgs");
    limiteG = us() + LIMITE_G; disparadosG++;
    lua_rawgeti(L, LUA_REGISTRYINDEX, d.ref); Disparo* antes = actualD; actualD = &d;
    if (lua_pcall(L, 0, 0, 0)) { erroresG++; apunta("  ! %.50s: %.150s\n", d.cab.c_str(), lua_tostring(L, -1)); lua_pop(L, 1); }
    actualD = antes;
}
static void disparaTipo(const char* t) { for (auto& d : disp) if (d.tipo == t) lanzaD(d); }
// eventos cuya cabecera nombra armas, cartas o controles (OnWeaponFired Slam Snipe, OnCardPlayed Blink, OnControlPressed Focus): solo los de ese nombre; sin nombres, cualquiera
static void disparaArg(const char* t, const std::string& n) { for (auto& d : disp) if (d.tipo == t && (d.nombres.empty() || std::find(d.nombres.begin(), d.nombres.end(), n) != d.nombres.end())) lanzaD(d, 0, n.c_str()); }
// OnSpawn: la cosa (unidad) aparece en el mundo, al activarse o al nacer de un huevo
static void disparaSpawn(int c) { for (auto& d : disp) if (d.tipo == "OnSpawn" && std::find(d.cosasDe.begin(), d.cosasDe.end(), c) != d.cosasDe.end()) lanzaD(d, cosas[c].id); }

// ---- argumentos ----
static double campo(lua_State* l, const char* k, double def) { if (!lua_istable(l, 1)) return def; lua_getfield(l, 1, k); double v = lua_isnumber(l, -1) ? lua_tonumber(l, -1) : def; lua_pop(l, 1); return v; }
static std::string texto(lua_State* l, const char* k) { if (!lua_istable(l, 1)) return ""; lua_getfield(l, 1, k); std::string v = lua_isstring(l, -1) ? lua_tostring(l, -1) : ""; lua_pop(l, 1); return v; }
// cosas nombradas por los campos dados (Id, Ids, Name, Names...); -1 = Red
static void junta(lua_State* l, std::vector<int>& r, const char* id, const char* ids, const char* nom, const char* noms) {
    auto pon = [&](int x) { if (x == 1 || (idVehiculo && x == idVehiculo)) { r.push_back(-1); return; } auto it = porId.find(x); if (it != porId.end()) r.push_back(it->second); };
    auto ponN = [&](const std::string& n) { if (n == "Player" || n == "NormalPlayer" || n == "PlanningPlayer" || n == "TransistorEye") { r.push_back(-1); return; } auto it = porNombre.find(n); if (it != porNombre.end()) r.insert(r.end(), it->second.begin(), it->second.end()); };
    if (!lua_istable(l, 1)) return;
    // si guiones.py dejo la lista (clave repetida en el original), la suelta sobra: es su ultimo valor
    auto hay = [&](const char* k) { if (!k) return false; lua_getfield(l, 1, k); bool t = lua_istable(l, -1); lua_pop(l, 1); return t; };
    if (id && !hay(ids)) { lua_getfield(l, 1, id); if (lua_isnumber(l, -1)) pon((int)lua_tonumber(l, -1)); lua_pop(l, 1); }
    if (nom && !hay(noms)) { lua_getfield(l, 1, nom); if (lua_isstring(l, -1) && !lua_isnumber(l, -1)) ponN(lua_tostring(l, -1)); lua_pop(l, 1); }
    for (const char* k : {ids, noms}) if (k) {
        lua_getfield(l, 1, k);
        if (lua_istable(l, -1)) { lua_pushnil(l); while (lua_next(l, -2)) { if (lua_isnumber(l, -1)) pon((int)lua_tonumber(l, -1)); else if (lua_isstring(l, -1)) ponN(lua_tostring(l, -1)); lua_pop(l, 1); } }
        lua_pop(l, 1);
    }
}
static void objetivos(lua_State* l, std::vector<int>& r) { junta(l, r, "Id", "Ids", "Name", "Names"); junta(l, r, "DestinationId", "DestinationIds", "DestinationName", "DestinationNames"); }
static V2 lugar(int c) { return c < 0 ? *G.red : V2{cosas[c].x, cosas[c].y}; }
static void conRetraso(lua_State* l, std::function<void()> f) { double d = campo(l, "Delay", 0); if (d > 0) tareas.push_back({relojG + d, f}); else f(); }
static int apuntadas[64];
static void traza(int k, const char* f, ...) { if (apuntadas[k]++ >= 3) return; char b[200]; va_list a; va_start(a, f); vsnprintf(b, sizeof b, f, a); va_end(a); apunta("  > %s\n", b); }

// ---- funciones del motor de verdad ----
static void ponFlag(const std::string& n, bool v) {
    bool antes = banderas[n]; banderas[n] = v;
    if (v != antes) for (auto& d : disp) if (d.tipo == (v ? "OnFlagTrue" : "OnFlagFalse") && std::find(d.nombres.begin(), d.nombres.end(), n) != d.nombres.end()) lanzaD(d);
}
static int fSetFlagTrue(lua_State* l) { std::string n = texto(l, "Name"); traza(0, "SetFlagTrue %s", n.c_str()); conRetraso(l, [n] { ponFlag(n, true); }); return 0; }
static int fSetFlagFalse(lua_State* l) { std::string n = texto(l, "Name"); conRetraso(l, [n] { ponFlag(n, false); }); return 0; }
static int fHasFlag(lua_State* l) { lua_pushboolean(l, banderas[texto(l, "Name")]); return 1; }
// acciones sobre varias cosas: con Interval, una cosa tras otra; con Angle, ordenadas en esa direccion
static std::vector<std::pair<int, double>> escalona(lua_State* l, const std::vector<int>& r) {
    double iv = campo(l, "MinInterval", campo(l, "Interval", 0)), ang = campo(l, "Angle", 0) * 3.14159265 / 180;
    std::vector<int> o = r;
    if (ang > 0) std::stable_sort(o.begin(), o.end(), [ang](int a, int b) { V2 p = lugar(a), q = lugar(b); return p.x * cos(ang) - p.y * sin(ang) < q.x * cos(ang) - q.y * sin(ang); });
    std::vector<std::pair<int, double>> v; double t = iv > 0 ? iv : 0; for (int c : o) { v.push_back({c, t}); if (iv > 0) t += iv; }
    return v;
}
static bool esEspina(int c) { return c < (int)vivas.size() && vivas[c].tipo >= 0 && uniTipos[vivas[c].tipo].nom.compare(0, 7, "Monster") == 0; }      // la cola y la cabeza de la espina (espina.cpp)
static float valorCanal(int c, int canal) { if (c < 0) return canal ? G.redTinte[canal - 1] : G.redOpac; int d = cosas[c].dib; if (d < 0) return 1; return canal ? tinte[d][canal - 1] : opac[d]; }
static void ponCanal(lua_State* l, const std::vector<int>& r, int canal, float a, float dur) {
    auto v = escalona(l, r);
    conRetraso(l, [v, canal, a, dur] { for (auto& e : v) { int c = e.first; if (c >= 0 && canal == 0 && esEspina(c)) { tareas.push_back({relojG + e.second + dur, [c, a] { vivas[c].opac = a; }}); continue; } if (c >= 0 && canal == 0 && sueltas.count(c)) { tareas.push_back({relojG + e.second, [c, a, dur] { sueltas[c].opac.va(a, dur); }}); continue; } if (c >= 0 && cosas[c].dib < 0) continue;
        Fundido f{c < 0 ? -1 : cosas[c].dib, 0, a, relojG + e.second, dur}; f.canal = canal; f.a0 = -1; fundidos.push_back(f); } });   // a0 se toma al empezar
}
static int fSetOpacity(lua_State* l) {
    std::vector<int> r; junta(l, r, "Id", "Ids", "Name", "Names"); float a = campo(l, "Fraction", 1), dur = campo(l, "Duration", 0);
    traza(1, "SetOpacity %d cosas -> %.2f en %.2f s", (int)r.size(), a, dur);
    ponCanal(l, r, 0, a, dur); return 0;
}
static int fSetRGB(lua_State* l) {         // SetRed / SetGreen / SetBlue: canal en el upvalue
    std::vector<int> r; junta(l, r, "Id", "Ids", "Name", "Names"); int canal = (int)lua_tointeger(l, lua_upvalueindex(1));
    ponCanal(l, r, canal, campo(l, "Fraction", 1), campo(l, "Duration", 0)); return 0;
}
// Color = {r, g, b, a} (0-1 o 0-255) o R, G, B, A sueltos
static bool leeColor(lua_State* l, float o[4]) {
    o[0] = o[1] = o[2] = 0; o[3] = 1; bool hay = false;
    if (lua_istable(l, 1)) { lua_getfield(l, 1, "Color"); if (lua_istable(l, -1)) { hay = true; for (int k = 0; k < 4; k++) { lua_rawgeti(l, -1, k + 1); if (lua_isnumber(l, -1)) o[k] = lua_tonumber(l, -1); lua_pop(l, 1); } } lua_pop(l, 1); }
    if (!hay) { o[0] = campo(l, "R", 0); o[1] = campo(l, "G", 0); o[2] = campo(l, "B", 0); o[3] = campo(l, "A", 1); }
    if (o[0] > 1 || o[1] > 1 || o[2] > 1 || o[3] > 1) for (int k = 0; k < (o[3] > 1 ? 4 : 3); k++) o[k] /= 255;      // {25, 25, 25, 1}: el alfa ya va de 0 a 1
    return hay;
}
static int fSetColor(lua_State* l) {
    std::vector<int> r; junta(l, r, "Id", "Ids", "Name", "Names"); float c[4]; leeColor(l, c); float dur = campo(l, "Duration", 0);
    for (int k = 0; k < 3; k++) ponCanal(l, r, k + 1, c[k], dur);
    std::vector<int> o; for (int x : r) if (x >= 0) o.push_back(x);
    if (o.size()) ponCanal(l, o, 0, c[3], dur); return 0;      // el alfa del color es su opacidad: el puente a Fairview se esconde y aparece asi
}
// FadeOut / FadeIn: un velo de color sobre toda la pantalla
static double veloT0, veloDur; static float veloDe, veloA;
static int fFadeOut(lua_State* l) {
    float c[4]; leeColor(l, c); float dur = campo(l, "Duration", 0); traza(15, "FadeOut a (%.2f %.2f %.2f) en %.2f s", c[0], c[1], c[2], dur);
    conRetraso(l, [c0 = c[0], c1 = c[1], c2 = c[2], dur] { velo[0] = c0; velo[1] = c1; velo[2] = c2; veloDe = velo[3]; veloA = 1; veloT0 = relojG; veloDur = dur; }); return 0;
}
static int fFadeIn(lua_State* l) {
    float dur = campo(l, "Duration", 0.1); traza(16, "FadeIn en %.2f s", dur);
    conRetraso(l, [dur] { veloDe = velo[3]; veloA = 0; veloT0 = relojG; veloDur = dur; }); return 0;
}
// poligonos de choque de cada cosa (mapas.py, <mapa>_choques_ids.bin): Delete/Destroy los quitan y Activate los devuelve
static std::unordered_map<int, std::vector<int>> polisDe;
static void cargaChoquesIds(const char* ruta) {
    FILE* f = fopen(ruta, "rb"); if (!f) { apunta("choques: no esta %s (las paredes que borran los guiones siguen)\n", ruta); return; }
    char m[4]; uint32_t n = 0; fread(m, 1, 4, f); fread(&n, 4, 1, f); int con = 0, apagados = 0; polMuerto.assign(n, 0);
    for (uint32_t i = 0; i < n; i++) { uint32_t id; if (fread(&id, 4, 1, f) != 1) break;
        if (id & 0x80000000u) { polMuerto[i] = 1; apagados++; id &= 0x7fffffffu; }      // de una cosa inactiva al cargar: no choca hasta que la activen
        auto it = porId.find((int)id); if (it != porId.end()) { polisDe[it->second].push_back((int)i); con++; } }
    fclose(f); apunta("choques: %u poligonos, %d con su cosa, %d apagados al empezar\n", n, con, apagados);
}
static void (*trasActivar)(int) = nullptr;      // combate.cpp: huevos puestos en el mapa
static void activa(const std::vector<int>& r, bool si) { for (int c : r) if (c >= 0) { bool antes = cosas[c].activa; cosas[c].activa = si; if (cosas[c].dib >= 0) oculto[cosas[c].dib] = !si; if (si && !antes && cosas[c].tipo == 1) disparaSpawn(c); if (si && !antes && trasActivar) trasActivar(c);
    auto it = polisDe.find(c); if (it != polisDe.end()) for (int k : it->second) if (k < (int)polMuerto.size()) polMuerto[k] = !si; } }
static int fActivate(lua_State* l) { std::vector<int> r; objetivos(l, r); traza(2, "Activate %d cosas", (int)r.size()); conRetraso(l, [r] { activa(r, true); for (int c : r) if (c >= 0 && cosas[c].nombre == "Auden_CutLogoAnimated_01") fxPon("LogoAnimation", c); }); return 0; }      // el logo es un video
// RunLua({ Name = "codigo", Delay }): ejecuta ese Lua cuando toca, en su propio hilo (zSceneChanger: zSceneChangerScriptedCamera() -> la pelea final)
static int fRunLua(lua_State* l) { std::string c = texto(l, "Name"); traza(31, "RunLua %s", c.c_str()); if (c.empty()) return 0;
    conRetraso(l, [c] { std::string cod = "thread(function() " + c + " end)"; if (luaL_dostring(L, cod.c_str())) { erroresG++; apunta("  RunLua %s: %s\n", c.c_str(), lua_tostring(L, -1)); lua_pop(L, 1); } }); return 0; }
// LoadMapInternal({ Name }): el fin de este mapa (MapLoader -> LoadMap de Main.lua, que ya hace su espera, -> LoadMapInternal).
// El siguiente (Cycle01) aun no esta: se anota y la pantalla se queda en el fundido
static std::string mapaSiguiente; static float mapaEspera = 0;      // Delay de LoadMap: lo que tarda en irse
static int fLoadMap(lua_State* l) { std::string n = texto(l, "Name"); mapaSiguiente = n.empty() ? "?" : n; mapaEspera = campo(l, "Delay", 0); apunta("  > LoadMap %s: fin de %s\n", mapaSiguiente.c_str(), mapaActual.c_str()); return 0; }
static void eventosMuerte(int c);       // en combate.cpp
// Destroy: la cosa muere (sus OnDestroy se disparan: ContraptionComplete -> OnDestroy 50831 -> UseableOn 50776); Delete: solo desaparece
static int fDestroy(lua_State* l) { std::vector<int> r; objetivos(l, r); traza(3, "Destroy %d cosas", (int)r.size());
    conRetraso(l, [r] { std::vector<int> vivasR; for (int c : r) if (c >= 0 && cosas[c].activa) vivasR.push_back(c); activa(r, false); for (int c : vivasR) eventosMuerte(c); }); return 0; }
static int fDelete(lua_State* l) { std::vector<int> r; objetivos(l, r); traza(3, "Delete %d cosas", (int)r.size()); conRetraso(l, [r] { activa(r, false); }); return 0; }
static void ponLugar(int c, V2 p);
static int fTeleport(lua_State* l) {
    std::vector<int> q, a; junta(l, q, "Id", "Ids", "Name", "Names"); junta(l, a, "DestinationId", "DestinationIds", "DestinationName", "DestinationNames");
    if (a.empty()) {                       // sin destino: OffsetX/OffsetY, para lo que va fijo a la pantalla
        float ox = campo(l, "OffsetX", -1e9), oy = campo(l, "OffsetY", 0); if (ox < -1e8) return 0;
        traza(10, "Teleport %d cosas a la pantalla (%.0f, %.0f)", (int)q.size(), ox, oy);
        conRetraso(l, [q, ox, oy] { for (int c : q) if (c >= 0) { if (cosas[c].dib >= 0) fijoPos[cosas[c].dib] = {ox, oy}; else fijoCosa[c] = {ox, oy}; } });
        return 0;
    }
    V2 p = lugar(a[0]); traza(4, "Teleport %d cosas a (%.0f, %.0f)", (int)q.size(), p.x, p.y);
    lua_getfield(l, 1, "KeepRelativeOffsets"); bool juntas = lua_toboolean(l, -1); lua_pop(l, 1);
    if (juntas && !q.empty()) {            // el grupo entero, con su centro en el destino (ascensores de Elevators01)
        conRetraso(l, [q, p] { V2 m{0, 0}; for (int c : q) { V2 u = lugar(c); m.x += u.x / q.size(); m.y += u.y / q.size(); }
            for (int c : q) { V2 u = lugar(c); u.x += p.x - m.x; u.y += p.y - m.y; if (c < 0) { *G.red = u; G.redVa = false; } else ponLugar(c, u); } });
        return 0;
    }
    conRetraso(l, [q, p] { for (int c : q) if (c < 0) { *G.red = p; G.redVa = false; } else ponLugar(c, p); });      // el dibujo va con la cosa (el cuerpo de la plaza, 40157)      // Red: el Move que llevaba se acaba (zzFloorChanger)
    return 0;
}
static int fLockCamera(lua_State* l) {
    std::vector<int> r; junta(l, r, "Id", "Ids", "Name", "Names"); float dur = campo(l, "Duration", 0), vel = campo(l, "Speed", 0), ace = campo(l, "Acceleration", 0), oy = campo(l, "OffsetY", 0);
    traza(5, "LockCamera %d cosas, %.1f s, %.0f/s", (int)r.size(), dur, vel);
    lua_getfield(l, 1, "DynamicZoom"); bool din = lua_toboolean(l, -1); lua_pop(l, 1);
    conRetraso(l, [r, dur, vel, ace, oy, din] {      // la camara se queda ahi hasta el siguiente LockCamera: los guiones la devuelven a Red ellos mismos
        G.camObj = r; G.camFija = false; for (int c : r) if (c >= 0) G.camFija = true;
        G.camDur = dur; G.camVel = vel; G.camAcel = ace; G.camOY = oy; G.camT = relojG; G.camOrden++; G.camDin = din;
    });
    return 0;
}
static int fAdjustZoom(lua_State* l) {
    float fr = campo(l, "Fraction", 1), lt = campo(l, "LerpTime", 0), dur = campo(l, "Duration", 0); traza(6, "AdjustZoom %.2f en %.2f s", fr, lt);
    conRetraso(l, [fr, lt, dur] {
        G.zoomDe = G.zoom; G.zoomA = fr; G.zoomT = relojG; G.zoomDur = lt;
        if (dur > 0 && dur < 9000) tareas.push_back({relojG + dur, [lt] { G.zoomDe = G.zoom; G.zoomA = 1; G.zoomT = relojG; G.zoomDur = lt; }});
    });
    return 0;
}
static bool esDos(lua_State* l) { return campo(l, "PlayerIndex", 1) == 2; }      // el segundo jugador del duelo: Royce
static int fDisableInput(lua_State* l) { traza(7, "DisableInput"); if (esDos(l)) { conRetraso(l, [] { royceMando = false; }); return 0; } conRetraso(l, [] { G.sinMando = true; }); return 0; }
static int fEnableInput(lua_State* l) { traza(8, "EnableInput"); if (esDos(l)) { conRetraso(l, [] { royceMando = true; }); return 0; } conRetraso(l, [] { G.sinMando = false; }); return 0; }
static int fIsInputAllowed(lua_State* l) { lua_pushboolean(l, !G.sinMando); return 1; }
static std::unordered_map<int, bool> ganchoDe;      // FacedByTargetWeapon = DemolisherHook puesto o quitado por el guion (jefe.cpp)
static float guiaMeta = 0; static bool guiaGira = false;      // hacia donde mira el robot de Royce (combate.cpp lo va girando)
static int fSetUnitProperty(lua_State* l) {
    std::string n = texto(l, "Name"); double v = campo(l, "Value", 0); std::vector<int> r; junta(l, r, "DestinationId", "DestinationIds", "DestinationName", "DestinationNames");
    bool red = false; for (int c : r) red |= c < 0;
    if (red && n == "Speed") { traza(9, "SetUnitProperty Speed %.0f", v); conRetraso(l, [v] { G.vel = v; }); }
    if (n == "FacedByTargetWeapon") { bool si = texto(l, "Value") == "DemolisherHook"; conRetraso(l, [r, si] { for (int c : r) if (c >= 0) ganchoDe[c] = si; }); }
    if (red && n == "MoveGraphic") { std::string g = texto(l, "Value"); conRetraso(l, [g] { G.grafMove = g; }); }
    return 0;
}
static int fSetIdleAnimation(lua_State* l) {
    std::string g = texto(l, "Animation"); std::vector<int> r; junta(l, r, "DestinationId", "DestinationIds", "Name", "DestinationName"); bool red = false; for (int c : r) red |= c < 0;
    if (red) conRetraso(l, [g] { G.grafIdle = g; });
    return 0;
}
static int fDrawScreenRelative(lua_State* l) {
    std::vector<int> r; junta(l, r, "Id", "Ids", "Name", "Names"); traza(11, "DrawScreenRelative %d cosas", (int)r.size());
    conRetraso(l, [r] { for (int c : r) if (c >= 0 && cosas[c].dib >= 0) fijo[cosas[c].dib] = 1; });
    return 0;
}
// fija el valor; dispara OnCounter si se cumple la comparacion
static void ponContador(const std::string& n, int v) {
    contadores[n] = v;
    for (auto& d : disp) if (d.tipo == "OnCounter" && !d.nombres.empty() && d.nombres.back() == n && cumple(v, d.comp, d.valor)) lanzaD(d);
}
// lo que se puede comprar al subir de nivel va aparte: el mismo nombre (Egg_Shield) en UPGRADE_RANKS quiere decir que el limitador esta puesto
static std::string nombreContador(lua_State* l) { std::string n = texto(l, "Name"), s = texto(l, "Set"); return s == "UPGRADES_PURCHASABLE" || s == "META_UPGRADES_PURCHASABLE" ? "TIENDA:" + n : n; }
static int fSetCounter(lua_State* l) { std::string n = nombreContador(l); int v = (int)campo(l, "Amount", 0); traza(12, "SetCounter %s = %d", n.c_str(), v); conRetraso(l, [n, v] { ponContador(n, v); }); return 0; }
static int fGetCounterValue(lua_State* l) { auto it = contadores.find(nombreContador(l)); lua_pushnumber(l, it == contadores.end() ? 0 : it->second); return 1; }
static std::set<std::string> persistentes;       // variables de los guiones que pasan al mapa siguiente (partida.cpp)
static int fPersistVariable(lua_State* l) { std::string n = texto(l, "Name"); bool ok = !n.empty(); for (char c : n) if (!isalnum((unsigned char)c) && c != '_') ok = false; if (ok) persistentes.insert(n); return 0; }
// Temporizadores por nombre (ScriptManager.Timer): SetTimer fija el valor (Ids[0]), StartTimer/StartTimerReverse los ponen en marcha, StopTimer los para.
// OnTimer se dispara en cada fotograma en que se cumple la comparacion; -999 = no existe
struct Tempo { float t = 0; bool va = false, atras = false; };
static std::map<std::string, Tempo> tempos;
static std::vector<std::string> nombresDe(lua_State* l) {
    std::vector<std::string> r; if (!lua_istable(l, 1)) return r;
    lua_getfield(l, 1, "Name"); if (lua_isstring(l, -1)) r.push_back(lua_tostring(l, -1)); lua_pop(l, 1);
    lua_getfield(l, 1, "Names"); if (lua_istable(l, -1)) { lua_pushnil(l); while (lua_next(l, -2)) { if (lua_isstring(l, -1)) r.push_back(lua_tostring(l, -1)); lua_pop(l, 1); } } lua_pop(l, 1);
    return r;
}
static int fSetTimer(lua_State* l) {
    auto n = nombresDe(l); float v = 0; if (lua_istable(l, 1)) { lua_getfield(l, 1, "Id"); if (lua_isnumber(l, -1)) v = lua_tonumber(l, -1); lua_pop(l, 1); lua_getfield(l, 1, "Ids"); if (lua_istable(l, -1)) { lua_rawgeti(l, -1, 1); if (lua_isnumber(l, -1)) v = lua_tonumber(l, -1); lua_pop(l, 1); } lua_pop(l, 1); }
    traza(26, "SetTimer %s = %.1f", n.empty() ? "?" : n[0].c_str(), v); conRetraso(l, [n, v] { for (auto& s : n) tempos[s].t = v; }); return 0;
}
static int fStartTimer(lua_State* l) { auto n = nombresDe(l); traza(27, "StartTimer %s", n.empty() ? "?" : n[0].c_str()); conRetraso(l, [n] { for (auto& s : n) tempos[s].va = true; }); return 0; }      // sigue en el sentido que llevara: los retos paran la cuenta atras durante Turn() y la reanudan con StartTimer
static int fStartTimerReverse(lua_State* l) { auto n = nombresDe(l); conRetraso(l, [n] { for (auto& s : n) { tempos[s].va = true; tempos[s].atras = true; } }); return 0; }
static int fStopTimer(lua_State* l) { auto n = nombresDe(l); conRetraso(l, [n] { for (auto& s : n) { auto it = tempos.find(s); if (it != tempos.end()) it->second.va = false; } }); return 0; }
static int fGetTimerValue(lua_State* l) { auto n = nombresDe(l); auto it = n.empty() ? tempos.end() : tempos.find(n[0]); lua_pushnumber(l, it == tempos.end() ? -999 : it->second.t); return 1; }      // sin partidas guardadas todavia
// PlayAnimation / StopAnimation: de momento solo las de Red; las demas se cuentan como pendientes
static bool aRed(lua_State* l) { std::vector<int> r; objetivos(l, r); for (int c : r) if (c < 0) return true; return false; }
static void cuerpoMuerto(const std::string& n, int c);      // espina.cpp
static int fPlayAnimation(lua_State* l) {
    std::string n = texto(l, "Name");
    if (n == "BoxerOnHit") return 0;      // un temblor de 0,3 s del mismo dibujo del cadaver: puesto encima como efecto salia enorme y negro
    if (!aRed(l)) {      // en otras cosas: efecto de fx.cpp encima de la cosa (aproximado: no sustituye su imagen)
        std::vector<int> d; junta(l, d, "DestinationId", "DestinationIds", "DestinationName", "DestinationNames");
        if (!fxTiene(n) || d.empty()) { pedidas["PlayAnimation(otro)"]++; return 0; }
        traza(24, "PlayAnimation %s en %d cosas", n.c_str(), (int)d.size()); conRetraso(l, [n, d] {
            if (n == "CradleGateOpen" || n == "CradleGateClose") for (int c : d) if (c >= 0) { Fundido f{cosas[c].dib, 0, 0, relojG, n == "CradleGateOpen" ? 1.f : .1f}; f.canal = 0; f.a0 = -1; fundidos.push_back(f); }      // la puerta pintada en el mapa cede el sitio a su animacion
            if (n != "RoyceIdleTemp" || esRoyce < 0) for (int c : d) if (c >= 0 && c == esRoyce && n.compare(0, 5, "Royce") == 0) { fxQuitaCuerpo(c, "Royce"); fxPon(n, c); } else if (c >= 0 && esEspina(c) && !cosas[c].activa) cuerpoMuerto(n, c); else if (c >= 0 && cosas[c].nombre == "Guide" && vivas[c].tipo >= 0) { fxQuitaCuerpo(c, "Guide01"); fxPon(n, c, uniTipos[vivas[c].tipo].esc, uniTipos[vivas[c].tipo].oz); } else fxPon(n, c); }); return 0;      // el robot de Royce cambia de cuerpo
    }
    traza(13, "PlayAnimation %s en Red", n.c_str()); conRetraso(l, [n] { G.animPedida = n; }); return 0;
}
// un efecto puesto sobre Red se quita como los demas
static int fStopAnimation(lua_State* l) {
    if (aRed(l) && !fxTiene(texto(l, "Name"))) { conRetraso(l, [] { G.animParar = true; }); return 0; }
    std::string n = texto(l, "Name"); std::vector<int> d; junta(l, d, "DestinationId", "DestinationIds", "DestinationName", "DestinationNames");
    conRetraso(l, [n, d] { for (int c : d) if (!(n == "CardCube" && sueltas.count(c))) fxQuita(n, c); }); return 0;      // CardCube (APROXIMADO): el guion la para en cuanto el cubo echa a volar, pero se ve entrar en la espada; la apaga su SetOpacity a 0
}
// SetPlayerProperty: Speed (0 para a Red en las escenas); RotationSpeed y CosmeticRotationSpeed no cambian nada aun
static int fSetPlayerProperty(lua_State* l) {
    std::string n = texto(l, "Name"); if (!lua_istable(l, 1)) return 0; lua_getfield(l, 1, "Value"); bool hay = lua_isnumber(l, -1); float v = hay ? lua_tonumber(l, -1) : 0; lua_pop(l, 1);
    if (n == "Speed" && hay) { traza(30, "SetPlayerProperty Speed %.0f", v); conRetraso(l, [v] { G.vel = v; }); }
    return 0;
}
// UseableOff/UseableOn: la cosa deja de (o vuelve a) responder a OnUsed
static std::set<int> noUsables; static std::map<int, std::string> rotulos;      // rotulos: SetHelpTextId, el nombre que se lee al acercarse
static int fUseableOff(lua_State* l) { std::vector<int> r; junta(l, r, "Id", "Ids", "Name", "Names"); conRetraso(l, [r] { for (int c : r) if (c >= 0) noUsables.insert(c); }); return 0; }
static int fUseableOn(lua_State* l) { std::vector<int> r; junta(l, r, "Id", "Ids", "Name", "Names"); conRetraso(l, [r] { for (int c : r) noUsables.erase(c); }); return 0; }
// alcance de uso de cada tipo de obstaculo (su <Interact>: Distance y UseableInPlanning; usables.py). Sin datos: 200, como antes
struct Alcance { float dist; bool enPlan; };
static std::unordered_map<std::string, Alcance> alcances; static std::vector<int> conOnUsed;     // conOnUsed: cosas que algun OnUsed nombra
static void cargaUsables() {
    FILE* f = fopen(DIR "port3/hud/Usables.txt", "r"); if (!f) { nota("no esta Usables.txt: alcance de uso fijo\n"); return; }
    char n[96]; float d, a; int p; while (fscanf(f, "%95s %f %f %d", n, &d, &a, &p) == 4) alcances[n] = {d, p != 0}; fclose(f);
}
// el usable mas cercano a Red dentro de su alcance; -1 si no hay
static int usableCerca(V2 r, bool planea) {
    if (conOnUsed.empty()) { std::set<int> s; for (auto& d : disp) if (d.tipo == "OnUsed") s.insert(d.cosasDe.begin(), d.cosasDe.end()); conOnUsed.assign(s.begin(), s.end()); if (conOnUsed.empty()) conOnUsed.push_back(-1); }
    int mejor = -1; float md = 1e30f;
    for (int c : conOnUsed) {
        if (c < 0 || !cosas[c].activa || noUsables.count(c)) continue;
        auto it = alcances.find(cosas[c].nombre); float al = it != alcances.end() ? it->second.dist + 40 : 200;     // +40: el borde de Red y algo mas (APROXIMADO: con +24 el candado 40162, metido en la pared, quedaba a 148 de 144)
        if (planea && it != alcances.end() && !it->second.enPlan) continue;
        V2 p = lugar(c); float d2 = (r.x - p.x) * (r.x - p.x) + (r.y - p.y) * (r.y - p.y);
        if (d2 < al * al && d2 < md) { md = d2; mejor = c; }
    }
    return mejor;
}
static void usa(int c) { if (c < 0) return; traza(30, "OnUsed %u %s", cosas[c].id, cosas[c].nombre.c_str()); for (auto& d : disp) if (d.tipo == "OnUsed" && std::find(d.cosasDe.begin(), d.cosasDe.end(), c) != d.cosasDe.end()) lanzaD(d, cosas[c].id); }
// Use: lo usa Red aunque este UseableOff (VirusLockDestroy: el iman de la puerta)
static int fUse(lua_State* l) { std::vector<int> r; junta(l, r, "Id", "Ids", "Name", "Names"); conRetraso(l, [r] { for (int c : r) usa(c); }); return 0; }
// FadeUIComponent: de la interfaz solo existe la ficha (InfoPanel/InfoText); el resto, cuando haya interfaz de combate
static void hudFunde(const std::vector<std::string>& n, float fr, float vel);     // en hud.cpp
static void subtituloPon(const std::string& ev);
static float infoUI = 1, infoUIa = 1, infoUIv = 4;
static int fFadeUIComponent(lua_State* l) {
    auto n = nombresDe(l); float fr = (float)campo(l, "Fraction", 1), v = (float)campo(l, "Speed", 4);
    for (auto& s : n) if (s == "InfoPanel" || s == "InfoText") { conRetraso(l, [fr, v] { infoUIa = fr; infoUIv = v; }); break; }
    conRetraso(l, [n, fr, v] { hudFunde(n, fr, v); });      // vida, ranuras y barra de Turn() (UIScripts)
    return 0;
}
// GetClosestToPlayer (ScriptCondition): Id de la cosa activa mas cercana a Red de los grupos dados, dentro de Distance; 0 si ninguna
static int fGetClosestToPlayer(lua_State* l) {
    std::vector<int> r; junta(l, r, "Id", "Ids", "Name", "Names"); double dm = campo(l, "Distance", 0); float lim = dm > 0 ? dm * dm : 1e30f; int mejor = 0; V2 q = *G.red;
    for (int c : r) if (c >= 0 && cosas[c].activa) { V2 p = lugar(c); float d2 = (p.x - q.x) * (p.x - q.x) + (p.y - q.y) * (p.y - q.y); if (d2 <= lim) { lim = d2; mejor = cosas[c].id; } }
    lua_pushnumber(l, mejor); return 1;
}
static int fRumble(lua_State*) { return 0; }      // la Vita portatil no vibra
static int fStartFlyers(lua_State* l) {
    auto n = nombresDe(l); if (n.empty() || !flyTiene(n[0])) { pedidas["StartFlyers " + (n.empty() ? std::string("?") : n[0])]++; return 0; }
    traza(29, "StartFlyers %s", n[0].c_str()); conRetraso(l, [n] { for (auto& s : n) flyStart(s); }); return 0;
}
static int fStopFlyers(lua_State* l) { auto n = nombresDe(l); conRetraso(l, [n] { for (auto& s : n) flyStop(s); }); return 0; }
static int fStopSpawningFlyers(lua_State* l) { auto n = nombresDe(l); conRetraso(l, [n] { for (auto& s : n) flyCorta(s); }); return 0; }
static int fFadeOutFlyers(lua_State* l) { auto n = nombresDe(l); float d = (float)campo(l, "Duration", 0); conRetraso(l, [n, d] { for (auto& s : n) flyFade(s, d); }); return 0; }
static int fPlayOverheadAnimation(lua_State* l) {      // efecto encima de la cosa (tambien de Red)
    std::string n = texto(l, "Name"); std::vector<int> d; junta(l, d, "DestinationId", "DestinationIds", "DestinationName", "DestinationNames");
    if ((n == "CombatOverEnter" || n == "CombatOverExit") && !d.empty()) {      // fondo del resumen de la pelea: un video (VidUI.bin) en su punto de la pantalla
        float cx = (float)campo(l, "OffsetX", 0), cy = (float)campo(l, "OffsetY", 0); bool entra = n == "CombatOverEnter";
        conRetraso(l, [d, cx, cy, entra] { auto f = fijoCosa.find(d[0]); V2 o = f != fijoCosa.end() ? f->second : V2{960, 410}; vidPon(1, entra ? "CombatOverIn" : "CombatOverOut", entra ? .6f : .37f, o.x + cx, o.y + cy, entra); }); return 0; }
    if (!fxTiene(n) || d.empty()) { pedidas["PlayOverheadAnimation " + n]++; return 0; }
    float ox = (float)campo(l, "OffsetX", 0), oy = (float)campo(l, "OffsetY", 0);
    traza(25, "PlayOverheadAnimation %s en %d cosas", n.c_str(), (int)d.size()); conRetraso(l, [n, d, ox, oy] { fxDesp = {ox, oy}; for (int c : d) fxPon(n, c); fxDesp = {0, 0}; }); return 0;
}
static int fAngleTowardTarget(lua_State* l) {
    std::vector<int> d; junta(l, d, "DestinationId", "DestinationIds", "DestinationName", "DestinationNames"); if (d.empty()) return 0;
    std::vector<int> q; junta(l, q, "Id", "Ids", "Name", "Names"); if (q.size() && q[0] >= 0 && cosas[q[0]].nombre == "Guide") { int c = q[0], h = d[0]; conRetraso(l, [c, h] { V2 p = lugar(h), r = lugar(c); guiaMeta = atan2f(-(p.y - r.y), p.x - r.x); guiaGira = true; }); return 0; }
    if (!aRed(l)) return 0;
    V2 p = lugar(d[0]), r = *G.red; float a = atan2f(-(p.y - r.y), p.x - r.x); conRetraso(l, [a] { G.mirar = angulo(a); }); return 0;
}
// FireTrigger: lanza los OnTriggerFired con ese nombre
static int fFireTrigger(lua_State* l) {
    std::string n = texto(l, "Name"); traza(14, "FireTrigger %s", n.c_str());
    conRetraso(l, [n] { for (auto& d : disp) if (d.tipo == "OnTriggerFired" && std::find(d.nombres.begin(), d.nombres.end(), n) != d.nombres.end()) lanzaD(d); }); return 0;
}
// ---- sonido (AudioManager): musica y ambiente en bucle, voz encima; FadeMusicOut/FadeAmbienceOut ----
static std::string musNombre;      // la ultima musica pedida (GetMusicName)
static int fPlayMusic(lua_State* l) { std::string n = texto(l, "Name"); musNombre = n; traza(17, "PlayMusic %s", n.c_str()); conRetraso(l, [n] { sonidoOlvida(C_MUSICA); sonidoFunde(C_MUSICA, .5f); if (n.find("EndTheme") != std::string::npos) sonidoCapa(K_VOCES, 1, .02f); sonidoToca(n, C_MUSICA, true); }); return 0; }
static int fPlayAmbience(lua_State* l) { std::string n = texto(l, "Name"); traza(18, "PlayAmbience %s", n.c_str()); conRetraso(l, [n] { sonidoOlvida(C_AMBIENTE); sonidoFunde(C_AMBIENTE, 1); sonidoToca(n, C_AMBIENTE, true, 1, 1); }); return 0; }
static int fFadeMusicOut(lua_State* l) { float d = campo(l, "Duration", 1); conRetraso(l, [d] { sonidoFunde(C_MUSICA, d); }); return 0; }
static int fFadeAmbienceOut(lua_State* l) { float d = campo(l, "Duration", 1); conRetraso(l, [d] { sonidoFunde(C_AMBIENTE, d); }); return 0; }
static int fPlaySound(lua_State* l) { std::string n = texto(l, "Name"); traza(20, "PlaySound %s", n.c_str()); conRetraso(l, [n] { sonidoToca(n, C_EFECTO, false); }); return 0; }
static int fIsSpeechPlaying(lua_State* l) { lua_pushboolean(l, sonidoSuena(C_VOZ)); return 1; }
// Move: de donde esta a destino (Offset) en Duration, o a Speed; sin ninguno, de golpe (Red, a su velocidad)
struct Mov { int c; V2 de, a; double t0, dur; };
struct LimOrig { Rect r; V2 o; };
static std::vector<Mov> movs; static std::unordered_map<int, LimOrig> limOrig;   // limite y posicion de carga de lo que se ha movido
static void ponLugar(int c, V2 p) {
    Cosa& k = cosas[c]; float ox = k.x, oy = k.y; k.x = p.x; k.y = p.y;
    { auto it = polisDe.find(c); if (it != polisDe.end() && (p.x != ox || p.y != oy)) for (int q : it->second) if (q < (int)mapa->polis.size()) mapa->mueveP(q, p.x - ox, p.y - oy); }      // sus choques van con ella
    int d = k.dib; if (d < 0) return;
    Ob& o = obs[d]; if (!limOrig.count(d)) { limOrig[d] = {lim[d], {o.x, o.y}}; sueltaCelda(d); }
    o.x += p.x - ox; o.y += p.y - oy;           // el objeto de dibujo sigue a la cosa (pueden no coincidir: z, pies)
    reordena(d, p.y - oy);
    const LimOrig& b = limOrig[d]; lim[d] = b.r; lim[d].x += (int)(o.x - b.o.x); lim[d].y += (int)(o.y - b.o.y);
}
static int fMove(lua_State* l) {
    std::vector<int> r, d; junta(l, r, "Id", "Ids", "Name", "Names"); junta(l, d, "DestinationId", "DestinationIds", "DestinationName", "DestinationNames");
    if (r.empty()) return 0;
    V2 m{0, 0}; for (int c : d) { V2 p = lugar(c); m.x += p.x; m.y += p.y; } if (d.size()) { m.x /= d.size(); m.y /= d.size(); }
    float ox = campo(l, "OffsetX", 0), oy = campo(l, "OffsetY", 0), dur = campo(l, "Duration", 0), vel = campo(l, "Speed", 0); bool sinDestino = d.empty();
    traza(21, "Move %d cosas a (%.0f, %.0f), %.1f s, velocidad %.0f", (int)r.size(), m.x + ox, m.y + oy, dur, vel);
    // el centro de lo que se mueve se toma al ejecutarse (con Delay puede haberse movido antes: zzFloorChanger teletransporta a Red entre medias)
    conRetraso(l, [r, m, ox, oy, sinDestino, dur, vel]() mutable {
        V2 cen{0, 0}; for (int c : r) { V2 p = lugar(c); cen.x += p.x; cen.y += p.y; } cen.x /= r.size(); cen.y /= r.size();
        if (sinDestino) m = cen;
        m.x += ox; m.y += oy;
        for (int c : r) {
            V2 p = lugar(c), a{m.x + p.x - cen.x, m.y + p.y - cen.y};
            if (c < 0) { G.redVa = true; G.redMeta = a; G.redVaVel = vel; continue; }
            float dist = sqrtf((a.x - p.x) * (a.x - p.x) + (a.y - p.y) * (a.y - p.y)), t = dur > 0 ? dur : vel > 0 ? dist / vel : 0;
            if (t <= 0 && cosas[c].nombre == "Guide") { t = dist / 425; if (dist > 20) { guiaMeta = atan2f(-(a.y - p.y), a.x - p.x); guiaGira = true; } }      // Royce va volando a su Speed (GuideGo repite el Move hasta que llega)
            for (auto& v : movs) if (v.c == c) v.dur = -1;      // un Move nuevo sustituye al anterior
            if (t <= 0) ponLugar(c, a); else movs.push_back({c, p, a, relojG, t});
        }
    });
    return 0;
}
// SpawnObstacle: de momento una cosa sin dibujo en el destino (en la intro son marcadores invisibles para efectos); devuelve su Id
static uint32_t sigId = 900000000;
static int fSpawnObstacle(lua_State* l) {
    std::vector<int> d; junta(l, d, "DestinationId", "DestinationIds", "DestinationName", "DestinationNames");
    std::string n = texto(l, "Name"); V2 p = d.empty() ? *G.red : lugar(d[0]); p.x += campo(l, "OffsetX", 0); p.y += campo(l, "OffsetY", 0);
    if (n != "InvisibleTarget") pedidas["SpawnObstacle(visible)"]++;
    Cosa k; k.id = sigId++; k.x = p.x; k.y = p.y; k.z = 0; k.dib = -1; k.activa = 1; k.tipo = 0; k.nombre = n;
    porId[k.id] = cosas.size(); sueltas[(int)cosas.size()]; cosas.push_back(k); lua_pushnumber(l, k.id); return 1;
}
// AdjustFullscreenBloom: pasa al ajuste con nombre (Bloom.txt, de BloomSettings.xml) en Duration
static std::map<std::string, std::array<float, 5>> ajustesBloom; static std::array<float, 5> bloomDe, bloomA; static double bloomT0 = -1, bloomDur;
static void cargaBloom() {
    FILE* f = fopen(DIR "port3/Bloom.txt", "r"); if (!f) { nota("no esta port3/Bloom.txt\n"); return; }
    char n[64]; std::array<float, 5> v; while (fscanf(f, "%63s %f %f %f %f %f", n, &v[0], &v[1], &v[2], &v[3], &v[4]) == 6) ajustesBloom[n] = v;
    fclose(f);
}
static std::string bloomNombre;      // GetBloomSettingName: los guiones lo guardan para volver a el
static void ponBloom(const std::string& n, float dur) {
    auto it = ajustesBloom.find(n); if (it == ajustesBloom.end()) { pedidas["Bloom sin datos: " + n]++; return; }
    for (int k = 0; k < 5; k++) bloomDe[k] = bloomAj[k]; bloomA = it->second; bloomT0 = relojG; bloomDur = dur; { static int k = 0; if (k++ < 60) apunta("  brillo [%.1f]: %s -> %s en %.2f s\n", relojG, bloomNombre.c_str(), n.c_str(), dur); } bloomNombre = n;
}
static int fGetBloomSettingName(lua_State* l) {
    if (bloomNombre.empty()) for (auto& a : ajustesBloom) { bool igual = true; for (int k = 0; k < 5; k++) igual = igual && fabsf(a.second[k] - bloomAj[k]) < .001f; if (igual) { bloomNombre = a.first; break; } }      // aun nadie lo ha cambiado: el que tenga los valores de partida
    lua_pushstring(l, bloomNombre.empty() ? "Default" : bloomNombre.c_str()); return 1;
}
static int fAdjustFullscreenBloom(lua_State* l) {
    std::string n; if (lua_istable(l, 1)) { lua_getfield(l, 1, "Name"); if (lua_isstring(l, -1)) n = lua_tostring(l, -1); lua_pop(l, 1); }
    float d = campo(l, "Duration", 0); traza(22, "AdjustFullscreenBloom %s en %.2f s", n.c_str(), d); conRetraso(l, [n, d] { ponBloom(n, d); }); return 0;
}
// AddCustomInfo / RemoveCustomInfo: lineas de la ficha que sale junto a la cosa; Count -999 = sin numero
static std::map<int, std::vector<std::pair<std::string, int>>> infoCosas;
static int fAddCustomInfo(lua_State* l) {
    std::vector<int> r; junta(l, r, "Id", "Ids", "Name", "Names"); std::string t = texto(l, "Text"); int n = (int)campo(l, "Count", -999);
    traza(23, "AddCustomInfo %s (%d) en %d cosas", t.c_str(), n, (int)r.size());
    conRetraso(l, [r, t, n] { for (int c : r) { auto& v = infoCosas[c]; bool hay = false; for (auto& e : v) if (e.first == t) { e.second = n; hay = true; } if (!hay) v.push_back({t, n}); } }); return 0;
}
static int fRemoveCustomInfo(lua_State* l) {
    std::vector<int> r; junta(l, r, "Id", "Ids", "Name", "Names"); std::string t = texto(l, "Text");
    conRetraso(l, [r, t] { for (int c : r) { auto& v = infoCosas[c]; if (t.empty()) v.clear(); for (size_t i = 0; i < v.size(); i++) if (v[i].first == t) { v.erase(v.begin() + i); break; } } }); return 0;
}
static int fRemoveTrigger(lua_State* l) { std::string n = texto(l, "Name"); if (n.empty()) { if (actualD) actualD->quitado = true; } else for (auto& d : disp) if (d.nombre == n) d.quitado = true; return 0; }
static int fGetPlayerUnitId(lua_State* l) { lua_pushnumber(l, texto(l, "Name") == std::string("PlayerArchonPartner") ? 0 : 1); return 1; }      // el companero solo existe en la pelea final a dos: sin el, no sale su aviso de Kill()
static int fGetMapName(lua_State* l) { lua_pushstring(l, mapaActual.c_str()); return 1; }
static int fGetWorldName(lua_State* l) { std::string w = mapaActual; while (!w.empty() && isdigit((unsigned char)w.back())) w.pop_back(); lua_pushstring(l, w.c_str()); return 1; }
static int fGetCameraZoom(lua_State* l) { lua_pushnumber(l, G.zoom); return 1; }
static int fIsCameraTrackingPlayer(lua_State* l) { lua_pushboolean(l, !G.camFija); return 1; }
static int fGetLanguage(lua_State* l) { lua_pushstring(l, "en"); return 1; }

static void registraMundo(lua_State* l);      // mundo.cpp
static void registraEscenario(lua_State* l); static void restauraPartida();      // escenario.cpp, partida.cpp
static void registraCombate(lua_State* l); static void registraTurn(lua_State* l);     // combate.cpp
static void registraTerminal(lua_State* l); static int fSave(lua_State* l);     // terminal.cpp
static int vacia(lua_State* l) {            // como guion.c: devuelve 0, o una tabla vacia si el nombre acaba en Ids
    pedidas[lua_tostring(l, lua_upvalueindex(1))]++;
    if (lua_toboolean(l, lua_upvalueindex(2))) lua_newtable(l); else lua_pushnumber(l, 0);
    return 1;
}
// DebugMessage: Main.lua (resume) manda aqui el error de un hilo antes del assert; DebugPrint: trazas de los guiones (las primeras)
static int fDebugMessage(lua_State* l) { if (!mapaSiguiente.empty()) { apunta("  (al irse del mapa) %.160s\n", texto(l, "Text").c_str()); return 0; }      // el mapa ya se va: el hilo sigue sin lo suyo
    erroresG++; if (erroresG < 40) apunta("  ! hilo: %.200s\n", texto(l, "Text").c_str()); return 0; }
static int fDebugPrint(lua_State* l) { static int n = 0; if (n++ < 30) apunta("  > DebugPrint: %.150s\n", texto(l, "Text").c_str()); return 0; }
static int errorLua(lua_State* l) { erroresG++; if (erroresG < 40) apunta("  ! %.200s\n", lua_tostring(l, 1)); return 0; }
static int nadaLua(lua_State*) { return 0; }

// GetGroupName({ Id = ... }): el primer grupo de la cosa en el mapa (CombatScripts lo usa al morir una unidad para saber que pelea ha acabado)
static int fGetGroupName(lua_State* l) { auto it = porId.find((int)campo(l, "Id", 0)); if (it != porId.end() && !cosas[it->second].grupos.empty()) lua_pushstring(l, cosas[it->second].grupos[0].c_str()); else lua_pushnil(l); return 1; }
static bool guionesInicia(const char* mapa) {
    for (size_t i = 0; i < cosas.size(); i++) { porId[cosas[i].id] = i; porNombre[cosas[i].nombre].push_back(i); for (auto& g : cosas[i].grupos) porNombre[g].push_back(i); }
    cargaChoquesIds(rutaMapa("choques_ids.bin", "port3/Welcome01_choques_ids2.bin").c_str());
    std::string r = rutaMapa("guiones.lub", "port1/Welcome01_2.lub"); FILE* f = fopen(r.c_str(), "rb"); if (!f) { nota("no esta %s\n", r.c_str()); return false; }      // _2: claves repetidas pasadas a lista (hito 5)
    uint32_t c[2]; if (fread(c, 4, 2, f) != 2) return false;
    std::vector<std::pair<std::string, std::string>> b(c[1]);
    for (auto& x : b) for (std::string* s : {&x.first, &x.second}) { uint32_t n; if (fread(&n, 4, 1, f) != 1) return false; s->resize(n); if (n && fread(&(*s)[0], 1, n, f) != n) return false; }
    fclose(f);
    cargaBloom();
    L = luaL_newstate(); luaL_openlibs(L); lua_sethook(L, cortaG, LUA_MASKCOUNT, 20000); limiteG = us() + 5000000;
    // funciones del motor: primero todas vacias, luego las de verdad encima
    std::string mot = b.back().second; size_t p = 0;
    while (p < mot.size()) { size_t e = mot.find('\n', p); if (e == std::string::npos) e = mot.size(); std::string n = mot.substr(p, e - p); p = e + 1; if (n.empty()) continue;
        lua_pushstring(L, n.c_str()); lua_pushboolean(L, n.size() > 3 && n.compare(n.size() - 3, 3, "Ids") == 0); lua_pushcclosure(L, vacia, 2); lua_setglobal(L, n.c_str()); }
    static const luaL_Reg reales[] = {{"GetGroupName", fGetGroupName}, {"SetFlagTrue", fSetFlagTrue}, {"SetFlagFalse", fSetFlagFalse}, {"HasFlag", fHasFlag}, {"SetOpacity", fSetOpacity}, {"AdjustOpacity", fSetOpacity},
        {"Activate", fActivate}, {"Destroy", fDestroy}, {"Delete", fDelete}, {"RunLua", fRunLua}, {"LoadMapInternal", fLoadMap}, {"Teleport", fTeleport}, {"LockCamera", fLockCamera}, {"AdjustZoom", fAdjustZoom}, {"SetIdleAnimation", fSetIdleAnimation},
        {"DisableInput", fDisableInput}, {"StopSpawningFlyers", fStopSpawningFlyers}, {"EnableInput", fEnableInput}, {"IsInputAllowed", fIsInputAllowed}, {"SetUnitProperty", fSetUnitProperty}, {"RemoveTrigger", fRemoveTrigger}, {"PlayMusic", fPlayMusic}, {"AddCustomInfo", fAddCustomInfo}, {"RemoveCustomInfo", fRemoveCustomInfo}, {"AdjustFullscreenBloom", fAdjustFullscreenBloom}, {"GetBloomSettingName", fGetBloomSettingName}, {"Move", fMove}, {"SpawnObstacle", fSpawnObstacle}, {"PlaySound", fPlaySound}, {"PlayAmbience", fPlayAmbience}, {"FadeMusicOut", fFadeMusicOut}, {"StopMusic", fFadeMusicOut}, {"FadeAmbienceOut", fFadeAmbienceOut}, {"StopAmbience", fFadeAmbienceOut}, {"IsSpeechPlaying", fIsSpeechPlaying}, {"SetColor", fSetColor}, {"FadeOut", fFadeOut}, {"FadeIn", fFadeIn}, {"PlayAnimation", fPlayAnimation}, {"PlayOverheadAnimation", fPlayOverheadAnimation}, {"StartFlyers", fStartFlyers}, {"SetPlayerProperty", fSetPlayerProperty}, {"UseableOff", fUseableOff}, {"UseableOn", fUseableOn}, {"FadeUIComponent", fFadeUIComponent}, {"GetClosestToPlayer", fGetClosestToPlayer}, {"Use", fUse}, {"Rumble", fRumble}, {"StopFlyers", fStopFlyers}, {"FadeOutFlyers", fFadeOutFlyers}, {"StopAnimation", fStopAnimation}, {"AngleTowardTarget", fAngleTowardTarget}, {"FireTrigger", fFireTrigger}, {"SetCounter", fSetCounter}, {"GetCounterValue", fGetCounterValue}, {"PersistVariable", fPersistVariable}, {"SetTimer", fSetTimer}, {"StartTimer", fStartTimer}, {"StartTimerReverse", fStartTimerReverse}, {"StopTimer", fStopTimer}, {"GetTimerValue", fGetTimerValue}, {"DrawScreenRelative", fDrawScreenRelative},
        {"GetPlayerUnitId", fGetPlayerUnitId}, {"GetMapName", fGetMapName}, {"GetWorldName", fGetWorldName}, {"GetCameraZoom", fGetCameraZoom},
        {"IsCameraTrackingPlayer", fIsCameraTrackingPlayer}, {"GetLanguage", fGetLanguage}, {"errorGuion", errorLua}, {"DebugMessage", fDebugMessage}, {"DebugPrint", fDebugPrint}, {NULL, NULL}};
    for (const luaL_Reg* q = reales; q->name; q++) { lua_pushcfunction(L, q->func); lua_setglobal(L, q->name); }
    registraCombate(L); registraTurn(L); registraTerminal(L); registraMundo(L); registraEscenario(L);
    { const char* n[3] = {"SetRed", "SetGreen", "SetBlue"}; for (int k = 0; k < 3; k++) { lua_pushinteger(L, k + 1); lua_pushcclosure(L, fSetRGB, 1); lua_setglobal(L, n[k]); } }
    for (const char* n : {"debugprint", "DebugMessage", "DebugThreadStart_", "DebugThreadDone_", "DebugThreadSwap_", "DebugThreadIterateDone_", "DebugThreadIterateSwap_", "print"}) { lua_pushcfunction(L, nadaLua); lua_setglobal(L, n); }
    if (luaL_dostring(L, "table.unpack = unpack math.randomseed(1) luabins = { save = function() return true, '' end, load = function() return true, {} end }")) { nota("inicio: %s\n", lua_tostring(L, -1)); return false; }
    // utf8 del motor original (TerminalScripts): como string pero contando caracteres UTF-8; los patrones que usa son ASCII
    u8Registra(L);
    if (luaL_dostring(L,
        "utf8.match = string.match utf8.gmatch = string.gmatch utf8.find = string.find utf8.gsub = string.gsub utf8.format = string.format utf8.upper = string.upper utf8.lower = string.lower utf8.rep = string.rep\n"
        "utf8.charpattern = '[%z\\1-\\127\\194-\\244][\\128-\\191]*'\n")) { nota("utf8: %s\n", lua_tostring(L, -1)); lua_pop(L, 1); }
    // Main.lua: un guion que falla no debe tumbar el resto (como en guion.c)
    std::string& m = b[0].second; size_t q = m.find("assert( status, info )"); if (q != std::string::npos) m.replace(q, 22, "errorGuion(info)      ");
    q = m.find("local wait = info and info.wait"); if (q != std::string::npos) m.replace(q, 31, "if not status then info=nil end");
    if (luaL_loadbuffer(L, m.data(), m.size(), "Main") || lua_pcall(L, 0, 0, 0)) { nota("Main: %s\n", lua_tostring(L, -1)); return false; }
    if (luaL_dostring(L, "debug.sethook = function() end")) lua_pop(L, 1);
    int malos = 0;
    for (size_t i = 1; i + 1 < b.size(); i++) {       // ScriptManager: cada bloque se envuelve en dispatch( function() ... end )
        // CameraScripts (zSceneChanger): "if not nextCameraTransition == \"scripted\"" es siempre falso en Lua y nadie devuelve el mando tras el cambio de escena;
        // aqui se lee como "~=", que es lo que pretende (APROXIMADO: como lo devuelve el original no esta en los guiones)
        for (size_t q2; (q2 = b[i].second.find("if not nextCameraTransition == \"scripted\" then")) != std::string::npos;) b[i].second.replace(q2, 46, "if nextCameraTransition ~= \"scripted\" then");
        Disparo d; d.cab = b[i].first; leeCabecera(d);
        std::string cod = "local triggerArgs = global_triggerArgs or {}\nglobal_triggerArgs = nil\ndispatch( function()\n" + b[i].second + "\n return\nend )";
        if (luaL_loadbuffer(L, cod.data(), cod.size(), d.cab.c_str())) { malos++; if (malos < 6) apunta("  no compila %.60s: %.120s\n", d.cab.c_str(), lua_tostring(L, -1)); lua_pop(L, 1); }
        else d.ref = luaL_ref(L, LUA_REGISTRYINDEX);
        for (int id : d.ids) { auto it = porId.find(id); if (it != porId.end()) d.cosasDe.push_back(it->second); }
        for (auto& n : d.nombres) { auto it = porNombre.find(n); if (it != porNombre.end()) d.cosasDe.insert(d.cosasDe.end(), it->second.begin(), it->second.end()); }
        disp.push_back(d);
    }
    std::map<std::string, int> tipos; for (auto& d : disp) tipos[d.tipo]++;
    nota("guiones %s: %d bloques, %d no compilan; %d cosas con Id\n", mapa, (int)disp.size(), malos, (int)cosas.size());
    lua_pushcfunction(L, fSave); lua_setglobal(L, "Save");      // aqui y no antes: Main.lua trae el suyo
    restauraPartida(); contadores[mapaActual]++;      // MAP_LOADS: veces que se ha entrado en el mapa (la playa abre sus puertas segun los mapas vistos)
    if (mapaActual == "Farewell01" && luaL_dostring(L, "if farewellCredits then farewell01Intro = true end")) lua_pop(L, 1);      // con los creditos vistos, sin la entrada
    for (const char* t : {"OnPreThingCreation", "OnWorldLoad", "OnAnyLoad", "OnLoad"}) disparaTipo(t);
    if (mapaActual == "Farewell01") { lua_getglobal(L, "farewellCredits"); bool visto = lua_toboolean(L, -1); lua_pop(L, 1); if (visto) disparaTipo("OnSaveLoad"); }      // partida guardada en los creditos: directo a la pantalla de fin
#ifndef __vita__
    if (getenv("GUION") && luaL_dostring(L, getenv("GUION"))) { nota("  ! GUION: %s\n", lua_tostring(L, -1)); lua_pop(L, 1); }      // PC: Lua de prueba al arrancar
#endif
    // APROXIMADO: el guion de las torres enciende las armas al pedir la vuelta a Rooftops01 (OnUsed 10008/10009), pero cada mapa arranca con ellas apagadas; sin esto la pelea grande se juega desarmada
    if (mapaActual == "Rooftops01" && luaL_dostring(L, "if rooftopsComingFrom and WeaponsOn then WeaponsOn() end")) { nota("  ! WeaponsOn al volver a Rooftops01: %s\n", lua_tostring(L, -1)); lua_pop(L, 1); }
    nota("arranque: %d disparados, %d errores\n%s", disparadosG, erroresG, diarioG.c_str()); diarioG.clear();
    return true;
}

static void guionesPaso(float dt) {
    relojG += dt; limiteG = us() + LIMITE_G;
    for (size_t i = 0; i < tareas.size();) if (tareas[i].first <= relojG) { auto f = tareas[i].second; tareas.erase(tareas.begin() + i); f(); } else i++;
    for (size_t i = 0; i < fundidos.size();) {
        auto& u = fundidos[i]; if (relojG < u.t0) { i++; continue; }
        if (u.a0 < 0) u.a0 = u.obj < 0 ? (u.canal ? G.redTinte[u.canal - 1] : G.redOpac) : u.canal ? tinte[u.obj][u.canal - 1] : opac[u.obj];
        float k = u.dur > 0 ? std::min(1.0, (relojG - u.t0) / u.dur) : 1, a = u.a0 + (u.a1 - u.a0) * k;
        if (u.obj < 0) { if (!u.canal) G.redOpac = a; else G.redTinte[u.canal - 1] = a; } else if (u.canal) tinte[u.obj][u.canal - 1] = a; else opac[u.obj] = a;
        if (k >= 1) fundidos.erase(fundidos.begin() + i); else i++;
    }
    for (size_t i = 0; i < movs.size();) {
        Mov& v = movs[i]; if (v.dur < 0) { movs.erase(movs.begin() + i); continue; }
        float k = std::min(1.0, (relojG - v.t0) / v.dur); ponLugar(v.c, {v.de.x + (v.a.x - v.de.x) * k, v.de.y + (v.a.y - v.de.y) * k});
        if (k >= 1) movs.erase(movs.begin() + i); else i++;
    }
    if (bloomT0 >= 0) { float k = bloomDur > 0 ? std::min(1.0, (relojG - bloomT0) / bloomDur) : 1; for (int j = 0; j < 5; j++) bloomAj[j] = bloomDe[j] + (bloomA[j] - bloomDe[j]) * k; if (k >= 1) bloomT0 = -1; }
    { float k = veloDur > 0 ? std::min(1.0, (relojG - veloT0) / veloDur) : 1; velo[3] = veloDe + (veloA - veloDe) * k; }
    if (G.zoomDur > 0) { float k = std::min(1.f, (float)((relojG - G.zoomT) / G.zoomDur)); k = k * k * (3 - 2 * k); G.zoom = G.zoomDe + (G.zoomA - G.zoomDe) * k; } else G.zoom = G.zoomA;
    if (!mapaSiguiente.empty() && (mapaEspera -= dt) <= 0) return;      // el mapa ya se ha ido: los hilos no siguen tras LoadMap
    lua_getglobal(L, "update"); for (int k = 0; k < 3; k++) lua_pushnumber(L, relojG);
    if (lua_pcall(L, 3, 0, 0)) { erroresG++; apunta("  ! update: %.150s\n", lua_tostring(L, -1)); lua_pop(L, 1); }
    infoUI += std::max(-infoUIv * dt, std::min(infoUIv * dt, infoUIa - infoUI));
    for (auto& t : tempos) if (t.second.va) t.second.t += t.second.atras ? -dt : dt;
    for (size_t i = 0; i < disp.size(); i++) {
        Disparo& d = disp[i]; if (d.tipo != "OnTimer" || d.quitado) continue;
        float lim = d.valor != 0 ? d.valor : (d.ids.size() ? d.ids[0] : 0);
        for (auto& n : d.nombres) { auto it = tempos.find(n); if (it != tempos.end() && cumple(it->second.t, d.comp, lim)) { traza(28, "OnTimer %s (%.1f %s %.0f)", n.c_str(), it->second.t, d.comp.c_str(), lim); lanzaD(d); break; } }
    }
    // OnPlayerDistance (*): se dispara al pasar de falso a cierto
    V2 r = *G.red;
    for (auto& d : disp) {
        bool any = d.tipo == "OnPlayerDistanceAny", all = d.tipo == "OnPlayerDistanceAll";
        if ((d.tipo != "OnPlayerDistance" && !any && !all) || d.cosasDe.empty() || d.quitado) continue;
        float lim = d.valor != 0 ? d.valor : (d.ids.size() ? d.ids[0] : 0); lim *= lim; bool ok; int quien = 0;
        if (any || all) { ok = all; for (int c : d.cosasDe) { V2 p = lugar(c); bool s = cumple((r.x - p.x) * (r.x - p.x) + (r.y - p.y) * (r.y - p.y), d.comp, lim); if (s && !quien) quien = cosas[c].id; ok = all ? ok && s : ok || s; } }
        else { V2 m{0, 0}; for (int c : d.cosasDe) { V2 p = lugar(c); m.x += p.x; m.y += p.y; } m.x /= d.cosasDe.size(); m.y /= d.cosasDe.size(); ok = cumple((r.x - m.x) * (r.x - m.x) + (r.y - m.y) * (r.y - m.y), d.comp, lim); quien = cosas[d.cosasDe[0]].id; }
        if (ok && !d.ultimo) lanzaD(d, quien);
        d.ultimo = ok;
    }
    if (G.entrada) for (auto& d : disp) if (d.tipo == "OnPlayerInput") lanzaD(d);
    if (G.movido) for (auto& d : disp) if (d.tipo == "OnPlayerMoved") lanzaD(d);
    // OnUsed: X usa lo usable mas cercano, con el alcance de su tipo 
    if (G.usar && !G.planea) usa(usableCerca(r, false));      // al planear, X lo apunta en el plan (turn.cpp)
}
static void guionesInforme() {
    std::vector<std::pair<int, std::string>> v; for (auto& p : pedidas) v.push_back({-p.second, p.first}); std::sort(v.begin(), v.end());
    std::string s; for (size_t i = 0; i < v.size() && i < 70; i++) { char t[64]; snprintf(t, sizeof t, " %s %d", v[i].second.c_str(), -v[i].first); s += t; }
    nota("guiones: %d disparados, %d errores; vacias mas pedidas:%s\n%s%s%s%s", disparadosG, erroresG, s.c_str(), diarioG.c_str(), avisosSon.c_str(), sonidoInforme().c_str(), flyInforme().c_str()); diarioG.clear(); avisosSon.clear();
}
