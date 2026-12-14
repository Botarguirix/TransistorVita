// Prueba 5a: coste en CPU de los guiones Lua reales del juego, con el motor simulado.
// Lee <mapa>.lub (hecho con guiones.py). Usa Lua 5.1 (el juego usa 5.2; se anade table.unpack).
// Las funciones del motor leen sus argumentos y devuelven 0: NO se mide el trabajo del motor.
#include "lua51/lua.h"
#include "lua51/lauxlib.h"
#include "lua51/lualib.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <stdint.h>
#ifdef __vita__
#include <psp2/power.h>
#include <psp2/kernel/processmgr.h>
#ifndef ESCENA
int _newlib_heap_size_user = 96 * 1024 * 1024;
#endif
#define DIR "ux0:data/transistor_poc/"
#define T() sceKernelGetProcessTimeWide()
#else
#include <windows.h>
#define DIR "datos/lua/"
static uint64_t T(void) { LARGE_INTEGER a, f; QueryPerformanceCounter(&a); QueryPerformanceFrequency(&f); return a.QuadPart * 1000000 / f.QuadPart; }
#endif
static void anota(const char* f, ...) {
    FILE* o = fopen(DIR "resultado_guion.txt", "a"); va_list a;
    if (o) { va_start(a, f); vfprintf(o, f, a); va_end(a); fclose(o); }
    va_start(a, f); vprintf(f, a); va_end(a);
}
static size_t mem, memMax; static uint32_t reservas;
static void* res(void* u, void* p, size_t v, size_t n) {
    mem += n - v; if (mem > memMax) memMax = mem;
    if (!n) { free(p); return NULL; }
    reservas++; return realloc(p, n);
}
static uint32_t llamadas; static int errores, vistos;
static int motor(lua_State* L) {       // como el enlace de verdad: recorre la tabla de argumentos
    llamadas++;
    if (lua_istable(L, 1)) { lua_pushnil(L); while (lua_next(L, 1)) { if (lua_type(L, -1) == LUA_TSTRING) lua_tostring(L, -1); lua_pop(L, 1); } }
    if (lua_toboolean(L, lua_upvalueindex(1))) lua_newtable(L); else lua_pushnumber(L, 0);
    return 1;
}
static int errorGuion(lua_State* L) { errores++; if (vistos++ < 12) anota("  ! %.150s\n", lua_tostring(L, 1)); return 0; }
static int nada(lua_State* L) { return 0; }
static uint64_t limite; static int cortados;   // los bucles que esperan algo del motor no acaban nunca
static void corta(lua_State* L, lua_Debug* d) { if (T() < limite) return; cortados++; limite = T() + 1000000; luaL_error(L, "demasiado largo"); }
typedef struct { char* cab; char* cod; uint32_t n; int ref; } Bl;
static Bl* bl; static int nbl; static char* motorl;
static char* cad(FILE* f, uint32_t* n) { if (fread(n, 4, 1, f) != 1) return NULL; char* s = malloc(*n + 1); if (fread(s, 1, *n, f) != *n) return NULL; s[*n] = 0; return s; }
static void error1(const char* q, lua_State* L) { errores++; if (vistos++ < 25) anota("  ! %.60s: %.160s\n", q, lua_tostring(L, -1)); lua_pop(L, 1); }
static void lanza(lua_State* L, Bl* b) {   // como el motor: cada bloque en su corrutina
    if (b->ref == LUA_NOREF) return;
    limite = T() + 400000;
    lua_getglobal(L, "dispatch"); lua_rawgeti(L, LUA_REGISTRYINDEX, b->ref);
    if (lua_pcall(L, 1, 0, 0)) error1(b->cab, L);
}
static int es(Bl* b, const char* t) { size_t n = strlen(t); return !strncmp(b->cab, t, n) && !((b->cab[n] >= 'A' && b->cab[n] <= 'Z') || (b->cab[n] >= 'a' && b->cab[n] <= 'z')); }
static int hilos(lua_State* L) { lua_getglobal(L, "_threads"); int n = lua_istable(L, -1) ? lua_objlen(L, -1) : -1; lua_pop(L, 1); return n; }

static double ahora = 1;
static void corre(lua_State* L, const char* que, int fot, int cadaDisparo) {
    uint64_t suma = 0, peor = 0, sDis = 0, peorDis = 0; int dis = 0, i0 = 0; uint32_t l0 = llamadas, r0 = reservas; int maxh = 0;
    for (int f = 0; f < fot; f++) {
        ahora += 1 / 60.0; uint64_t t = T(); limite = t + 400000;
        lua_getglobal(L, "update"); for (int k = 0; k < 3; k++) lua_pushnumber(L, ahora);
        if (lua_pcall(L, 3, 0, 0)) error1("update", L);
        if (cadaDisparo && f % cadaDisparo == 0 && i0 < nbl) {
            while (i0 < nbl && (es(&bl[i0], "OnPreThingCreation") || es(&bl[i0], "OnLoad") || es(&bl[i0], "OnAnyLoad") || es(&bl[i0], "OnKeyPressed") || es(&bl[i0], "OnWorldLoad"))) i0++;
            if (i0 < nbl) { uint64_t u = T(); lanza(L, &bl[i0++]); u = T() - u; sDis += u; if (u > peorDis) peorDis = u; dis++; }
        }
        t = T() - t; suma += t; if (t > peor) peor = t;
        int h = hilos(L); if (h > maxh) maxh = h;
    }
    anota("  %s: %.3f ms por fotograma, peor %.2f | %d disparos, media %.3f, peor %.2f ms | hasta %d hilos en espera | %.1f llamadas al motor y %.0f reservas por fotograma | %.1f MB\n", que, suma / 1000.0 / fot, peor / 1000.0, dis, dis ? sDis / 1000.0 / dis : 0, peorDis / 1000.0, maxh, (llamadas - l0) / (double)fot, (reservas - r0) / (double)fot, mem / 1048576.0);
}
static lua_State* LG;
static void mapa(const char* nom, int gancho) {
    char r[128]; snprintf(r, sizeof r, DIR "%s.lub", nom); FILE* f = fopen(r, "rb"); if (!f) { anota("no esta %s\n", r); return; }
    uint32_t c[2], n; if (fread(c, 4, 2, f) != 2) return;
    Bl* t = calloc(c[1], sizeof *t); for (uint32_t i = 0; i < c[1]; i++) { t[i].cab = cad(f, &n); t[i].cod = cad(f, &t[i].n); } fclose(f);
    mem = memMax = 0; errores = vistos = 0; ahora = 1;
    lua_State* L = lua_newstate(res, NULL); luaL_openlibs(L); lua_sethook(L, corta, LUA_MASKCOUNT, 20000); limite = T() + 5000000; cortados = 0;
    motorl = t[c[1] - 1].cod; for (char* p = strtok(motorl, "\n"); p; p = strtok(NULL, "\n")) { size_t z = strlen(p); lua_pushboolean(L, z > 3 && !strcmp(p + z - 3, "Ids")); lua_pushcclosure(L, motor, 1); lua_setglobal(L, p); }
    static const char* vacias[] = {"debugprint", "DebugMessage", "DebugThreadStart_", "DebugThreadDone_", "DebugThreadSwap_", "DebugThreadIterateDone_", "DebugThreadIterateSwap_", "print", NULL};
    for (int i = 0; vacias[i]; i++) { lua_pushcfunction(L, nada); lua_setglobal(L, vacias[i]); }
    if (luaL_dostring(L, "table.unpack = unpack math.randomseed(1) luabins = { save = function() return true, '' end, load = function() return true, {} end } "
        "triggerArgs = setmetatable({}, { __index = function(t, k) return 0 end })")) error1("inicio", L);
    lua_pushcfunction(L, errorGuion); lua_setglobal(L, "errorGuion");
    // si un guion falla por el motor simulado, se descarta (si no, update deja hilos duplicados)
    char* as = strstr(t[0].cod, "assert( status, info )"); if (as) memcpy(as, "errorGuion(info)      ", 22);
    as = strstr(t[0].cod, "local wait = info and info.wait"); if (as) memcpy(as, "if not status then info=nil end", 31);
    if (luaL_loadbuffer(L, t[0].cod, t[0].n, "Main") || lua_pcall(L, 0, 0, 0)) error1("Main", L);
    if (gancho <= 0 && luaL_dostring(L, "debug.sethook = function() end")) error1("gancho", L);
    bl = t + 1; nbl = c[1] - 2; uint64_t u = T(); int malos = 0;
    for (int i = 0; i < nbl; i++) if (luaL_loadbuffer(L, bl[i].cod, bl[i].n, bl[i].cab)) { malos++; error1(bl[i].cab, L); bl[i].ref = LUA_NOREF; } else bl[i].ref = luaL_ref(L, LUA_REGISTRYINDEX);
    double tc = (T() - u) / 1000.0;
    u = T(); for (int i = 0; i < nbl; i++) if (es(&bl[i], "OnPreThingCreation")) lanza(L, &bl[i]); double tp = (T() - u) / 1000.0;
    u = T(); for (int i = 0; i < nbl; i++) if (es(&bl[i], "OnWorldLoad") || es(&bl[i], "OnAnyLoad") || es(&bl[i], "OnLoad")) lanza(L, &bl[i]); double tl = (T() - u) / 1000.0;
    anota("%s%s: %d bloques, %d no compilan; compilar %.1f ms, definiciones %.1f ms, arranque del mapa %.1f ms; %.1f MB\n", nom, gancho > 0 ? " (con el gancho de depuracion original)" : "", nbl, malos, tc, tp, tl, mem / 1048576.0);
    if (gancho < 0) { LG = L; return; }
    corre(L, "en reposo (30 s)", 1800, 0);
    corre(L, "un evento por fotograma (hasta agotarlos)", 900, 1);
    corre(L, "despues (30 s)", 1800, 0);
    if (luaL_dostring(L, "for i=1,100 do thread(function() while true do wait(0.05) local e = GetClosest({ Id = i, DestinationName = 'Player', Distance = 150 }) if e > 0 then break end end end) end")) error1("extra", L);
    corre(L, "y 100 hilos mas consultando cada 0,05 s (10 s)", 600, 0);
    u = T(); lua_gc(L, LUA_GCCOLLECT, 0); anota("  recoleccion completa de memoria: %.1f ms; maximo %.1f MB; %d errores al ejecutar, %d bloques cortados por no acabar\n", (T() - u) / 1000.0, memMax / 1048576.0, errores - malos, cortados);
    lua_close(L);
    for (uint32_t i = 0; i < c[1]; i++) { free(t[i].cab); free(t[i].cod); } free(t);
}
#ifdef ESCENA
int guion_inicia(const char* m) {
    mapa(m, -1); if (!LG) return 0;
    if (luaL_dostring(LG, "for i=1,30 do thread(function() wait(i/40) while true do wait(0.1) local e = GetClosest({ Id = i, DestinationName = 'Player', Distance = 150 }) if e > 0 then break end end end) end")) error1("extra", LG);
    vistos = 1000; return 1;   // ya no se escriben errores en la tarjeta
}
void guion_paso(int evento) {
    static int i0; if (!LG) return;
    ahora += 1 / 60.0; limite = T() + 400000; lua_getglobal(LG, "update"); for (int k = 0; k < 3; k++) lua_pushnumber(LG, ahora);
    if (lua_pcall(LG, 3, 0, 0)) error1("update", LG);
    if (!evento) return;
    for (int n = 0; n < nbl; n++) {
        i0 = (i0 + 1) % nbl; Bl* b = &bl[i0];
        if (b->ref != LUA_NOREF && !es(b, "OnPreThingCreation") && !es(b, "OnLoad") && !es(b, "OnAnyLoad") && !es(b, "OnKeyPressed") && !es(b, "OnWorldLoad")) { lanza(LG, b); break; }
    }
}
int guion_errores(void) { return errores; }
#else
int main(void) {
    anota("--- prueba nueva ---\n"); 
#ifdef __vita__
    scePowerSetArmClockFrequency(444); scePowerSetBusClockFrequency(222); anota("CPU %d MHz\n", scePowerGetArmClockFrequency());
#endif
    mapa("Fairview01", 0); mapa("Welcome01", 0); mapa("Sandbox01", 0); mapa("Welcome01", 1);
    anota("fin\n");
#ifdef __vita__
    sceKernelExitProcess(0);
#endif
    return 0;
}
#endif
