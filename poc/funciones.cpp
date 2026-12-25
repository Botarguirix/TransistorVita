// Las demas funciones de Red: Ping, Get, Purge, Switch, Tap, Load, Flood, Cull, Void y Help. Codigo propio.
// Va despues de poderes.cpp (usa PoderDatos, leePoder, golpe, iaArmas, iaProys, iaEfectos). Los numeros salen de los datos convertidos de la
// copia del jugador (IA.txt, lineas X, P y E); lo que no esta en ellos se marca APROXIMADO.
//
// Todas siguen el mismo camino: cargar (ChargeTime), soltar y quedarse quieta (DisableOwnerForDuration). Lo que cambia es lo que sale:
//   Ping   bala rapida que busca al fijado            Purge  bala lenta que acelera; deja veneno y frena
//   Get    gancho que trae al enemigo hasta Red       Switch bala que pone al enemigo del lado de Red un rato
//   Tap    onda alrededor de Red que ademas la cura   Load   deja una bomba que estalla si se la golpea
//   Flood  bola lenta que dana a su alrededor         Cull   golpe corto que lanza muy arriba
//   Void   zona que estalla al segundo: debilita      Help   llama a un companero que ataca por su cuenta
enum { FN_PING, FN_GET, FN_PURGE, FN_SWITCH, FN_TAP, FN_LOAD, FN_FLOOD, FN_CULL, FN_VOID, FN_HELP, FN_N };
static const int FN_ARMA0 = 7;          // su numero de accion en Turn(): 7 + FN_* (turn.cpp, ARMA_T)
struct Funcion { const char* arma; const char* nom; PoderDatos d; float carga = 0, cargaEj = 0, arcoPlan = 60, acel = 0, espera = 0, mecha = 0, oz = 70, esc = 1, sube = 0, roba = 0, pausa = 0, enf = 0; std::string sCarga, fxCarga, fxSale; int veces = 0; int aCar = -1, aFue = -1; };      // aCar, aFue: sus animaciones al cargar y al soltar
static Funcion funs[FN_N] = {{"Sidearm", "Ping()"}, {"Hook", "Get()"}, {"Tracker", "Purge()"}, {"Charm", "Switch()"}, {"Heal", "Tap()"}, {"Bomb", "Load()"}, {"Orb", "Flood()"}, {"Uppercut", "Cull()"}, {"Might", "Void()"}, {"Summon", "Help()"}};
struct FunProy { int f; V2 p, d; float vel, falta, espera, mecha, t = 0, tic = 0; int obj; bool vivo = true; float dano = -1; std::string arma; };      // dano y arma: los disparos de los lados (mejoras.cpp)
static std::vector<FunProy> funProys;
struct FunBomba { V2 p; float z, vz, mecha; bool vivo = true; }; static std::vector<FunBomba> funBombas;
static struct { bool vivo = false, anda = false; V2 p{0, 0}; float ang = 0, espera = 0, ataca = 0; } mascota;
static struct { int f = -1; float falta = 0, ang = 0; int obj = -1; } funAct;      // la que se esta cargando
static float bombaDano = 250, bombaRadio = 300, bombaRadioY = .75f, bombaMecha = .5f, charmDura = 6;
static int bombasTope = 5;
static const float MASCOTA_DANO = 25, MASCOTA_CADA = .8f, MASCOTA_VISTA = 700;      // APROXIMADO: el arma del companero no trae dano propio

static int numDir(float a, int dirs);      // juego.cpp
static int funDe(const std::string& arma) { for (int i = 0; i < FN_N; i++) if (arma == funs[i].arma) return i; return -1; }
static bool esFuncion(const char* nom) { if (nom) for (auto& f : funs) if (!strcmp(nom, f.nom)) return true; return false; }
static const char* armaDeFuncion(const char* nom) { for (auto& f : funs) if (!strcmp(nom, f.nom)) return f.arma; return nom; }
static void preparaFunciones() {
    int ok = 0;
    for (auto& f : funs) { f.d = leePoder(f.arma); if (!f.d.ok) continue; ok++;
        const Attrs& w = iaArmas[f.arma]; const Attrs& p = iaProys[txt(w, "Projectile")];
        f.carga = num(w, "ChargeTime", 0); f.cargaEj = num(w, "ExecuteChargeTime", f.carga); f.arcoPlan = num(w, "AutoLockArcDistanceInPlanning", f.d.arcoFijar);
        f.aCar = buscaAnimG(txt(w, "ChargeGraphic")); f.aFue = buscaAnimG(txt(w, "Graphic"));
        f.sCarga = sinBarra(txt(w, "ChargeSound")); f.fxCarga = txt(w, "ChargeFx"); f.fxSale = txt(p, "StartFx");
        f.acel = num(p, "Acceleration", 0); f.espera = num(p, "StartDelay", 0); f.mecha = num(p, "Fuse", 0); f.oz = num(p, "Thing.OffsetZ", 70); f.esc = num(p, "Thing.Scale", 1);
        f.sube = num(p, "ImpactUpwardVelocity", 0); f.roba = num(p, "LifeSteal", 0); f.pausa = num(p, "ImpactPauseFrames", 0) / 60;
        for (std::string* s : {&f.sCarga, &f.fxCarga, &f.fxSale}) if (*s == "null") s->clear(); }
    { auto it = iaProys.find("BombExplode"); if (it != iaProys.end()) { const Attrs& q = it->second; bombaDano = num(q, "DamageHigh", bombaDano); bombaRadio = num(q, "DamageRadius", bombaRadio); bombaRadioY = num(q, "DamageRadiusScaleY", bombaRadioY); bombaMecha = num(q, "Fuse", bombaMecha); } }
    { auto it = iaProys.find("Bomb"); if (it != iaProys.end()) bombasTope = (int)num(it->second, "SpawnCap", 5); }
    { auto it = iaProys.find("Charm"); if (it != iaProys.end()) charmDura = num(it->second, "CharmDuration", 6); }
    { auto it = iaProys.find("LightstrikeBlast"); if (it != iaProys.end()) { Funcion& f = funs[FN_VOID]; const Attrs& q = it->second; f.mecha = num(q, "Fuse", 1); f.d.radio = num(q, "DamageRadius", 225); f.d.radioY = num(q, "DamageRadiusScaleY", .75f);
        f.d.grProy = txt(q, "Graphic"); f.d.grEstalla = txt(q, "DetonateGraphic"); f.d.sEstalla = sinBarra(txt(q, "DetonateSound")); f.sube = num(q, "ImpactUpwardVelocity", 0); } }
    for (auto& e : iaEfectos["Tracker"]) if (sino(e, "Active", true)) { if (txt(e, "Type") == "DAMAGE_OVER_TIME") { venenoDano = num(e, "Amount", 2); venenoCada = std::max(.01f, num(e, "Cooldown", .05f)); venenoDura = num(e, "Duration", 3); } else if (txt(e, "Type") == "SPEED") venenoLento = num(e, "Modifier", .3f); }
    for (auto& e : iaEfectos["LightstrikeBlast"]) if (sino(e, "Active", true)) { if (txt(e, "Type") == "DAMAGE_TAKEN") { voidMas = num(e, "Modifier", .75f); voidDura = num(e, "Duration", 4.25f); voidTope = (int)num(e, "MaxStacks", 2); } else if (txt(e, "Type") == "DAMAGE_OUTPUT") voidMenos = num(e, "Modifier", .75f); }
    nota("funciones: %d de %d con datos; bomba %.0f en %.0f; Purge() %.0f cada %.2f s durante %.1f s, x%.2f de paso; Void() +%.0f%% hasta %d veces, %.2f s; Switch() %.1f s\n", ok, (int)FN_N, bombaDano, bombaRadio, venenoDano, venenoCada, venenoDura, venenoLento, voidMas * 100, voidTope, voidDura, charmDura);
}
static bool funLibre(int f) { return funAct.f < 0 && funs[f].d.ok && funs[f].enf <= 0 && !(f == FN_HELP && mascota.vivo); }

// ---- lo que hacen al dar ----
static bool llevaSpark(const char* arma);      // Spark() como mejora: tres bombas en vez de una
static bool mejTiene(const char* arma);      // mejoras.cpp: la funcion esta en un boton y lleva alguna mejora
static void funDana(int c, int f, float dano, V2 dir) {
    if (dano <= 0) return; const Funcion& k = funs[f]; dirGolpe = dir; bool uni = uniViva(c);
    golpe(c, dano, false, k.nom);
    if (uni && uniViva(c) && (k.d.empuje > 0 || k.sube > 0)) lanza(c, k.d.empuje, k.sube);
    if (k.pausa > 0) pausaImpacto = std::max(pausaImpacto, k.pausa);
    if (k.roba > 0 && uni) { float antes = redVida; redVida = std::min(RED_VIDA, redVida + dano * k.roba); if (redVida > antes) trasCura(-1, antes / RED_VIDA, redVida / RED_VIDA); }
}
static void funToca(int c, FunProy& q) {
    if (q.dano >= 0) { q.vivo = false; dirGolpe = q.d; deAbanico = true; golpe(c, q.dano, false, q.arma.c_str()); deAbanico = false; return; }
    const Funcion& k = funs[q.f]; bool uni = uniViva(c); q.vivo = false;
    if (intocables.count(c)) { golpe(c, 0, false, k.nom); return; }
    if (uni && q.f == FN_PURGE) { EstadoUni& e = estados[c]; e.veneno = venenoDura; e.vTic = 0; e.vDano = 0; suenaEn("SFX/Player Sounds/Weapon_Sidearm_Fire", cosas[c].x, cosas[c].y); apunta("  combate: Purge() envenena a %s (%u)\n", cosas[c].nombre.c_str(), cosas[c].id); }
    if (uni && q.f == FN_SWITCH) { suenaEn("SFX/Player Sounds/Weapon_Charm_Impact", cosas[c].x, cosas[c].y); if (mejTiene(k.arma)) golpe(c, 0, false, k.nom); if (uniViva(c)) ponAliado(c, charmDura); return; }      // Switch() y Void() no quitan vida: el golpe de 0 es para sus mejoras
    if (uni && q.f == FN_GET) { suenaEn("SFX/Player Sounds/Weapon_Hook_Impact", cosas[c].x, cosas[c].y); fxPonEn("HookTrailEnd", cosas[c].x, cosas[c].y, 1, k.oz);
        V2 r = oidoRed; float dx = r.x - cosas[c].x, dy = r.y - cosas[c].y, L = std::max(1.f, hypotf(dx, dy)), falta = std::max(0.f, L - 90); dirGolpe = {dx / L, dy / L};
        const Attrs* u = datosUni(c); float grip = u ? num(*u, "Thing.Grip", 5) : 5; golpe(c, k.d.dano, false, k.nom); if (uniViva(c)) { lanza(c, falta * grip, 0); auto it = lanzadas.find(c); if (it != lanzadas.end()) it->second.aire = false; }      // APROXIMADO: el tiron, la velocidad justa para llegar hasta Red
        return; }
    funDana(c, q.f, k.d.dano, q.d);
}
static void funZona(V2 o, int f, float dano, bool callado) {
    const Funcion& k = funs[f]; float ry = std::max(k.d.radioY, .01f);
    PARA_VIVOS(size_t, c) { if (!blanco((int)c) && !obsViva((int)c)) continue; V2 z = dondeDa((int)c); float dx = z.x - o.x, dy = (z.y - o.y) / ry, r = k.d.radio + radioDe((int)c) * .5f; if (dx * dx + dy * dy > r * r) continue;
        if (f == FN_VOID) { if (!uniViva((int)c)) continue; EstadoUni& e = estados[c]; e.vacio = voidDura; e.nVacio = std::min(voidTope, e.nVacio + 1); apunta("  combate: Void() debilita a %s (%u), %d\n", cosas[c].nombre.c_str(), cosas[c].id, e.nVacio); lanza((int)c, 0, k.sube); if (mejTiene(k.arma)) golpe((int)c, 0, false, k.nom); continue; }
        if (callado) {      // Flood(): pellizcos; con mejoras, uno cada medio segundo va como golpe para que salten (APROXIMADO)
            static std::map<int, float> ultimo; float& u = ultimo[(int)c]; if (mejTiene(k.arma) && uniViva((int)c) && (relojG - u > .5f || relojG < u)) { u = relojG; golpe((int)c, dano, false, k.nom); } else danaCallado((int)c, mejDano((int)c, k.arma, dano, false), k.arma); }
        else { float L = std::max(1.f, hypotf(z.x - o.x, z.y - o.y)); funDana((int)c, f, dano, {(z.x - o.x) / L, (z.y - o.y) / L}); } }
}
// ---- soltarla ----
static void abanico(const std::string& arma, V2 p, float ang, float dano, float alcance);      // mejoras.cpp
static void funDispara(int f, V2 p, float ang, int obj) {
    Funcion& k = funs[f]; const PoderDatos& d = k.d; V2 u{cosf(ang), -sinf(ang)}, boca{p.x + u.x * d.canon, p.y + u.y * d.canon}; k.veces++; tirosRed++; quitaMascara(k.nom);
    if (!d.fxFuego.empty()) fxPonEn(d.fxFuego, boca.x, boca.y, 1, k.oz); if (!k.fxSale.empty()) fxPonEn(k.fxSale, boca.x, boca.y, 1, f == FN_CULL ? 0 : k.oz);
    if (!d.sFuego.empty()) sonidoToca(d.sFuego, C_EFECTO, false); if (!d.sFuego2.empty() && rand() % 10 < 4) sonidoToca(d.sFuego2, C_EFECTO, false, 1.33f);
    disparaArg("OnWeaponFired", k.arma); apunta("  combate: %s hacia %.0f grados%s\n", k.nom, ang * 57.2958f, obj >= 0 ? " (fijado)" : "");
    if (f == FN_HELP) { mascota.vivo = true; mascota.p = mueve(p, {u.x * d.canon, u.y * d.canon}); mascota.ang = ang; mascota.espera = .5f; mascota.ataca = 0; suenaEn("SFX/Enemy Sounds/EnemyPhaseIn", p.x, p.y); return; }
    if (f == FN_LOAD) { int n = 0; for (auto& b : funBombas) n += b.vivo; for (auto& b : funBombas) if (n >= bombasTope && b.vivo) { b.vivo = false; n--; } V2 q = mueve(p, {u.x * d.alcance, u.y * d.alcance}); funBombas.push_back({q, 60, 0, -1}); if (mejTiene(k.arma) && llevaSpark(k.arma)) for (float s : {-.4363f, .4363f}) funBombas.push_back({mueve(p, {cosf(ang + s) * d.alcance, -sinf(ang + s) * d.alcance}), 60, 0, -1}); return; }      // FizzleOldSpawns: la mas vieja se va
    FunProy q{f, boca, u, d.vel, d.alcance, k.espera, k.mecha}; q.obj = obj;
    if (f == FN_TAP) { q.p = p; q.mecha = 0; }
    if (f == FN_VOID) { q.p = obj >= 0 ? V2{cosas[obj].x, cosas[obj].y} : V2{p.x + u.x * d.alcance, p.y + u.y * d.alcance}; q.espera = 0; suenaEn("SFX/Player Sounds/Weapon_Might_Fuse", q.p.x, q.p.y); if (!d.grProy.empty()) fxPonEn(d.grProy, q.p.x, q.p.y, 1, 0, k.mecha); }
    funProys.push_back(q); if (f != FN_TAP && f != FN_VOID) abanico(k.arma, boca, ang, d.dano, d.alcance);
}
// empieza la carga; devuelve lo que Red va a estar quieta
static float funEmpieza(int f, float ang, int obj, bool enTurn) {
    Funcion& k = funs[f]; funAct.f = f; funAct.ang = ang; funAct.obj = obj; funAct.falta = enTurn ? k.cargaEj : k.carga;
    if (!k.sCarga.empty()) sonidoToca(k.sCarga, C_EFECTO, false); if (!k.fxCarga.empty() && G.red) fxPonEn(k.fxCarga, G.red->x, G.red->y, 1, 60, std::max(.1f, funAct.falta));
    return funAct.falta + k.d.quieta;
}
// true en el fotograma en que sale
static bool funCarga(float dt, V2 p) { if (funAct.f < 0) return false; if ((funAct.falta -= dt) > 0) return false; int f = funAct.f; funAct.f = -1; funDispara(f, p, funAct.ang, funAct.obj); funs[f].enf = funs[f].d.enfria; return true; }
static void funCorta() { funAct.f = -1; }
// una bomba suelta estalla si la toca algo de Red
static void bombaGolpeada(V2 o, float r) { for (auto& b : funBombas) if (b.vivo && b.mecha < 0) { float dx = b.p.x - o.x, dy = b.p.y - o.y, R = r + 45; if (dx * dx + dy * dy < R * R) { b.mecha = bombaMecha; suenaEn("SFX/Player Sounds/Weapon_Bomb_Fuse", b.p.x, b.p.y); fxPonEn("LoadBombTripped", b.p.x, b.p.y, 1, 70, bombaMecha); apunta("  combate: salta una bomba de Load()\n"); } } }

static void funcionesPaso(float dt, float dtMundo) {
    for (auto& f : funs) if (f.enf > 0) f.enf -= dt;
    for (size_t i = 0; i < funProys.size(); i++) { FunProy q = funProys[i]; const Funcion& k = funs[q.f]; q.t += dt;
        if (q.espera > 0) { q.espera -= dt; funProys[i] = q; continue; }
        if (q.f == FN_TAP) { if (!k.d.grEstalla.empty()) fxPonEn(k.d.grEstalla, q.p.x, q.p.y); if (!k.d.sEstalla.empty()) suenaEn(k.d.sEstalla.c_str(), q.p.x, q.p.y); q.vivo = false; funZona(q.p, q.f, k.d.dano, false); bombaGolpeada(q.p, k.d.radio); }
        else if (q.f == FN_VOID) { if ((q.mecha -= dtMundo) <= 0) { if (!k.d.grEstalla.empty()) fxPonEn(k.d.grEstalla, q.p.x, q.p.y); if (!k.d.sEstalla.empty()) suenaEn(k.d.sEstalla.c_str(), q.p.x, q.p.y); q.vivo = false; funZona(q.p, q.f, 0, false); } }
        else if (q.f == FN_FLOOD) { float st = q.vel * dt; q.p.x += q.d.x * st; q.p.y += q.d.y * st; q.falta -= st; for (q.tic += dt; q.tic >= std::max(.02f, k.mecha); q.tic -= std::max(.02f, k.mecha)) funZona(q.p, q.f, k.d.dano, true); if (q.falta <= 0) q.vivo = false; }
        else {
            if (q.obj >= 0 && q.f != FN_GET && q.f != FN_CULL && (uniViva(q.obj) || obsViva(q.obj))) { V2 z = dondeDa(q.obj); float dx = z.x - q.p.x, dy = z.y - q.p.y, L = std::max(1.f, hypotf(dx, dy)); q.d = {dx / L, dy / L}; }
            q.vel += k.acel * dt; float total = std::min(q.vel * dt, q.falta); q.falta -= total; int n = std::max(1, (int)ceilf(total / 25));      // a pasos cortos: a 4000/s se saltaria a los pequenos
            for (int s = 0; s < n && q.vivo; s++) { q.p.x += q.d.x * total / n; q.p.y += q.d.y * total / n; bombaGolpeada(q.p, 10);
                PARA_VIVOS_SI(size_t, c, q.vivo) { if (!blanco((int)c) && !(obsViva((int)c) && q.f != FN_GET && q.f != FN_SWITCH && q.f != FN_PURGE)) continue; if (q.f == FN_SWITCH && aliada((int)c)) continue;
                    V2 z = dondeDa((int)c); float dx = z.x - q.p.x, dy = z.y - q.p.y, r = radioDe((int)c) + (q.f == FN_CULL ? 50 : 8); if (dx * dx + dy * dy >= r * r) continue;
                    if (q.f == FN_CULL) { if (tocadosTanda[-1 - (int)i].end() == std::find(tocadosTanda[-1 - (int)i].begin(), tocadosTanda[-1 - (int)i].end(), (int)c)) { tocadosTanda[-1 - (int)i].push_back((int)c); funDana((int)c, q.f, k.d.dano, q.d); } }      // atraviesa: uno por uno
                    else funToca((int)c, q); }
                if (q.vivo && q.f != FN_PURGE) { V2 e = empuje(q.p); if (e.x * e.x + e.y * e.y > 4) q.vivo = false; } }
            if (q.falta <= 0) q.vivo = false;
            if (!q.vivo && q.f == FN_CULL) tocadosTanda.erase(-1 - (int)i);
        }
        funProys[i] = q; }
    { std::vector<FunProy> r; bool cull = false; for (auto& q : funProys) cull |= q.vivo && q.f == FN_CULL; if (!cull) { for (auto& q : funProys) if (q.vivo) r.push_back(q); funProys.swap(r); } }      // con un Cull() en marcha no se compacta: su lista de tocados va por posicion
    // lo que golpean Crash() y Breach() tambien hace saltar las bombas
    if (!funBombas.empty()) { if (bala.viva) { float s = std::min(bala.s, CRASH_ALCANCE) + CRASH_CANON; bombaGolpeada({bala.o.x + bala.d.x * s * .6f, bala.o.y + bala.d.y * s * .6f}, 70); }
        if (breach.viva) for (float s = 0; s < std::min(breach.s, BREACH_ALCANCE); s += 50) bombaGolpeada({breach.o.x + breach.d.x * (s + BREACH_CANON), breach.o.y + breach.d.y * (s + BREACH_CANON)}, 20);
        for (size_t i = 0; i < funBombas.size(); i++) { FunBomba b = funBombas[i]; if (!b.vivo) continue; b.z = std::max(0.f, b.z + (b.vz -= VUELO_G * dt) * dt);
            if (b.mecha >= 0 && (b.mecha -= dtMundo) < 0) { b.vivo = false; funBombas[i] = b; fxPonEn("LoadBombDetonate", b.p.x, b.p.y, 1, 70); suenaEn("SFX/Player Sounds/Weapon_Bomb_Detonate", b.p.x, b.p.y); danaEnArea(b.p, bombaRadio, bombaRadioY, bombaDano, 0, funs[FN_LOAD].nom); bombaGolpeada(b.p, bombaRadio * .8f); }
            else { b.mecha = funBombas[i].mecha >= 0 ? b.mecha : -1; funBombas[i] = b; } }
        funBombas.erase(std::remove_if(funBombas.begin(), funBombas.end(), [](const FunBomba& b) { return !b.vivo; }), funBombas.end()); }
    // el companero: va al enemigo mas cercano y le da; sin enemigos, detras de Red
    if (mascota.vivo && G.red) { V2 meta = *G.red; int e = -1; float mejor = MASCOTA_VISTA; PARA_VIVOS(size_t, c) if (blanco((int)c) && !aliada((int)c)) { float d = hypotf(cosas[c].x - mascota.p.x, cosas[c].y - mascota.p.y); if (d < mejor) { mejor = d; e = (int)c; meta = {cosas[c].x, cosas[c].y}; } }
        float dx = meta.x - mascota.p.x, dy = meta.y - mascota.p.y, d = std::max(1.f, hypotf(dx, dy)), cerca = e >= 0 ? radioDe(e) + 30 : 110; mascota.anda = false; if (mascota.ataca > 0) mascota.ataca -= dtMundo;
        if ((mascota.espera -= dtMundo) <= 0) { if (d > cerca) { float st = std::min(d - cerca, 335 * dtMundo); mascota.p = mueve(mascota.p, {dx / d * st, dy / d * st}); mascota.anda = st > .1f; } else if (e >= 0) { mascota.espera = MASCOTA_CADA; mascota.ataca = .4f; dirGolpe = {dx / d, dy / d}; suenaEn("SFX/Enemy Sounds/Flusher/FlusherFire", mascota.p.x, mascota.p.y); golpe(e, MASCOTA_DANO, false, mejTiene("Summon") ? "Help()" : "Luna"); } }
        if (d > 1) mascota.ang = atan2f(-dy, dx); if (hypotf(G.red->x - mascota.p.x, G.red->y - mascota.p.y) > 1800) mascota.p = *G.red; }
}
template <class S> static void funcionesDibuja(S aPant, float escPant) {
    auto pon = [&](const std::string& n, V2 p, float oz, float esc, float ang, bool gira, uint32_t col, float t) { auto ip = fxPorNombre.find(n); if (ip == fxPorNombre.end() || fxAnims[ip->second].imgs.empty()) return;
        const auto& a = fxAnims[ip->second]; const auto& im = a.imgs[(int)(t * 30) % a.imgs.size()]; float x, y; aPant(p.x, p.y, x, y); cuadroGiro(fxPags[im.pag], x, y - oz * .866f * escPant, im, esc * escPant, gira ? ang : 0, false, false, col); };
    for (auto& q : funProys) if (q.vivo && q.espera <= 0 && q.f != FN_VOID && q.f != FN_TAP) pon(funs[q.f].d.grProy, q.p, funs[q.f].oz, funs[q.f].esc, atan2f(-q.d.y, q.d.x), q.f != FN_FLOOD, 0x00ffffff, q.t);
    for (auto& b : funBombas) if (b.mecha < 0) pon("LoadBomb", b.p, 70 + b.z, 1, 0, false, 0xffffffff, relojG);
    if (mascota.vivo) { auto ip = fxPorNombre.find(mascota.ataca > 0 ? "FlusherAttack" : mascota.anda ? "FlusherRun" : "FlusherIdle"); if (ip != fxPorNombre.end() && fxAnims[ip->second].vid >= 0) {
        const auto& a = fxAnims[ip->second]; const Anim& A = fxVideos[a.vid].an; int nf = std::max(1, fxNf(a)), im = mascota.ataca > 0 ? std::min(nf - 1, (int)((.4f - mascota.ataca) / .4f * nf)) : (int)(relojG * 30) % nf; float x, y; aPant(mascota.p.x, mascota.p.y, x, y);
        GLuint t = fxVideoTex(a.vid, (a.angulos > 1 ? numDir(angulo(mascota.ang), a.angulos) : 0) * nf + im); float es = .575f * a.esc * escPant, mx = A.w / escVid(A) / 2 * es, my = A.h / escVid(A) / 2 * es; y += (a.oy - a.vz) * .575f * escPant;
        if (t) { sinPremult.insert(t); cuadroUI(t, x - mx, y - my, x + mx, y + my, 0, 0, 1, 1, 0xffffffff); } } }
    if (mascota.vivo) { const std::string n = mascota.ataca > 0 ? "FlusherAttack" : mascota.anda ? "FlusherRun" : "FlusherIdle"; auto ip = fxPorNombre.find(n); if (ip != fxPorNombre.end() && !fxAnims[ip->second].imgs.empty()) { const auto& a = fxAnims[ip->second];
        int dirs = std::max(1, a.angulos), por = std::max(1, (int)a.imgs.size() / dirs), i = (dirs > 1 ? numDir(angulo(mascota.ang), dirs) * por : 0) + (int)(relojG * 30) % por; const auto& im = a.imgs[i % a.imgs.size()]; float x, y; aPant(mascota.p.x, mascota.p.y, x, y);
        cuadroGiro(fxPags[im.pag], x, y - 40 * escPant, im, .575f * escPant, 0, false, false, 0xffffffff); } }
}
static void funcionesFin() { funProys.clear(); funBombas.clear(); mascota.vivo = false; funAct.f = -1; estados.clear(); }
static void funcionesInforme() { std::string s; char b[48]; for (auto& f : funs) if (f.veces) { snprintf(b, sizeof b, " %s %d", f.nom, f.veces); s += b; } nota("  funciones:%s; %d venenos y %d aliados activos\n", s.empty() ? " ninguna" : s.c_str(), (int)std::count_if(estados.begin(), estados.end(), [](const std::pair<const int, EstadoUni>& e) { return e.second.veneno > 0; }), (int)std::count_if(estados.begin(), estados.end(), [](const std::pair<const int, EstadoUni>& e) { return e.second.aliado > 0; })); }
