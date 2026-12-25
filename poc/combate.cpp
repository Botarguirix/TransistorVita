// Combate (hito 4), en tiempo real y con los datos del juego (fx.py: UNI2, HUE1, OBS1):
// - Crash() de Red (PlayerWeapons.xml, arma y proyectil "Slam"): golpea unidades y obstaculos que se rompen.
// - Unidades: IA (TargetAI/MoveAI/AttackAI: mirar, acercarse hasta SuccessDistance, cargar, disparar el cargador, recargar), aturdido, muerte y su huevo (OnDeathWeapon).
// - Huevos: caen, se recogen al pasar por encima; si no, nace de ellos su unidad (HatchSystem).
// - Obstaculos con vida (cubos del virus): se rompen, se regeneran y reaparecen (RespawnTime).
// - Vida de Red: dano de los proyectiles; a 0, sobrecarga (vuelve con toda la vida; el original ademas apaga una funcion).
// - Eventos de guion OnHit, OnDestroy (de grupo: cuando no queda ninguno vivo) y OnDestroyAny.
// Va despues de guiones.cpp: usa disp, lanzaD, activa, objetivos, noUsables y lo de fx.cpp (uniTipos, vivas...).

// datos de Slam (de PlayerWeapons.xml; si cambian alli, cambiar aqui)
static float CRASH_VEL = 1000, CRASH_ALCANCE = 180;      // cambian con las mejoras (mejoras.cpp)
static const float CRASH_DANO = 50, CRASH_CANON = 30, CRASH_RETRASO = .175f, CRASH_ATURDE = 2.1f, CRASH_OBSTACULOS = 1;
static const float CRASH_FIJA = 250, CRASH_ARCO = 120;              // AutoLockRange y AutoLockArcDistance
// Breach() (arma "Snipe" y su proyectil, PlayerWeapons.xml): carga 1,1 s, coste 42 en Turn(), 100 de dano, 800 de alcance a 4000/s, lo atraviesa todo, forma 192 x 24, sin aturdir
static const float BREACH_COSTE0 = 42; static float BREACH_VEL = 4000, BREACH_ALCANCE = 800, BREACH_COSTE = BREACH_COSTE0;
static const float BREACH_DANO = 100, BREACH_CANON = 68, BREACH_RETRASO = .2f, BREACH_CARGA = 1.1f, BREACH_X = 96, BREACH_Y = 12;
static const float BALA_X0 = -123 * .45f, BALA_X1 = 221 * .45f, BALA_Y = 55 * .45f;   // su forma (Thing Scale 0,45)
static float RED_VIDA = 100; static const float RED_RADIO = 24;                   // PlayerUnits.xml (_PlayerUnit: Life Health 100; su forma, unos 24 de radio)
static const float ARCO_DISPARO = 15 * 3.14159265f / 180;           // Suppressor: FiringArc 15
enum { QUIETA, CARGA, FUEGO, RECARGA };
struct Bala { V2 o, d; float s = 0; bool viva = false; std::vector<int> tocados; };
static Bala bala; static int golpesG, muertesG, huevosCogidos, nacidos, sobrecargas; static float redVida = RED_VIDA, redGolpe = 0, danoRecibido = 0;
static uint32_t sigIdCosa = 900000;
// sonidos de combate (eventos de los XML; sonidos.py los saca, algunos por equivalencia aproximada): mas flojos cuanto mas lejos de Red
static V2 oidoRed;
static void suenaEn(const char* n, float x, float y) {
    float dx = x - oidoRed.x, dy = y - oidoRed.y, v = 1 - sqrtf(dx * dx + dy * dy) / 1600; if (v <= .05f) return;
    static std::unordered_map<const char*, double> ultimo; auto it = ultimo.find(n);      // un Crash que da a 5 cosas: un solo golpe (prueba 41: pico 3,3)
    if (it != ultimo.end() && relojG - it->second < .06) return; ultimo[n] = relojG; sonidoToca(n, C_EFECTO, false, v);
}
static std::set<uint32_t> deHuevo;      // unidades nacidas de un huevo (IsHatchedFromEgg)
static std::string armaUlt;             // la funcion del golpe que se esta repartiendo, con su nombre en los datos (RequiredWeapon)
static std::set<int> intocables;       // SetInvulnerable sobre una unidad (la que acaba de invocar el Summoner)
static bool redIntocable = false;       // SetInvulnerable sobre Red
static void trasCura(int c, float antes, float fr);      // OnHealed (mundo.cpp)
static void (*trasDanoF)(int c, float fr, const std::string& arma) = nullptr;      // OnDamaged (mundo.cpp)
static bool esSuppressor(int t) { return t >= 0 && uniTipos[t].nom.compare(0, 10, "Suppressor") == 0; }

// lo que dejan sobre una unidad las funciones de Red (funciones.cpp): veneno (Purge), debilidad (Void) y cambio de bando (Switch, SwitchAllegiance)
struct EstadoUni { float vDano = 0, veneno = 0, vTic = 0, vChispa = 0, vacio = 0, aliado = 0; int nVacio = 0; };
static std::unordered_map<int, EstadoUni> estados;
static bool aliada(int c) { auto e = estados.find(c); return e != estados.end() && e->second.aliado > 0; }
static int victima = -2;                // >= 0: lo que ahora iria contra Red va contra esa unidad (actua una aliada)
static float flojera = 1;               // por cuanto sale el dano de la unidad que actua (Void)
static bool esFuncion(const char* nom); static int funDe(const std::string& arma); static const char* armaDeFuncion(const char* nom);      // funciones.cpp
static bool uniViva(int c) { return c >= 0 && c < (int)vivas.size() && vivas[c].tipo >= 0 && cosas[c].activa && vivas[c].vida > 0 && vivas[c].fin < 0; }
static std::set<int> sinBlanco;         // vivas a las que no se apunta ni se da (la cola de la espina)
static bool blanco(int c) { return uniViva(c) && !sinBlanco.count(c); }
static V2 dondeDa(int c);               // el punto de la cosa mas cercano a Red (espina.cpp): su centro, menos en la cabeza de la espina, que es enorme
static void cabezaGolpeada(int c, float antes); static void cabezaMuere(int c);
static std::set<int> conEscudo;         // celulas con escudo (Egg_Shield): hay que golpearlas antes de recogerlas
static bool obsViva(int c) { if (!conEscudo.empty() && conEscudo.count(c) && cosas[c].activa && vivas[c].huevo >= 0) return true; return c >= 0 && c < (int)vivas.size() && vivas[c].obs >= 0 && cosas[c].activa && vivas[c].vida > 0; }
// para OnDestroy de grupo: sigue "viva" (isAliveOrWaitingToDie) una unidad o un huevo activo; un obstaculo con vida, si no esta roto; el resto, si esta activo
static bool sigueViva(int k) {
    if (k < 0 || k >= (int)vivas.size() || !cosas[k].activa) return false;
    if (k == esRoyce) { lua_getglobal(L, "royceDefeated"); bool v = lua_toboolean(L, -1); lua_pop(L, 1); return !v; }      // entre vida y vida sigue en pie
    const Viva& w = vivas[k]; if (w.tipo >= 0) return w.vida > 0 && w.fin < 0; if (w.obs >= 0) return w.vida > 0; return true;
}
static float radioDe(int c) { const Viva& w = vivas[c]; if (w.tipo >= 0) return 60 * uniTipos[w.tipo].esc; if (w.obs >= 0) return obsTipos[w.obs].radio; return 36; }
static float azarEntre(float a, float b) { return a + (b - a) * (rand() / (float)RAND_MAX); }

// una cosa nueva (huevo o unidad nacida): con sus grupos, en porId/porNombre y en los disparos de guion que la nombran
static int nuevaCosa(const std::string& nombre, const std::vector<std::string>& grupos, float x, float y, uint8_t tipo) {
    if (cosas.size() >= cosas.capacity()) { apunta("  combate: sin sitio para %s\n", nombre.c_str()); return -1; }
    Cosa k; k.id = sigIdCosa++; k.x = x; k.y = y; k.z = 0; k.dib = -1; k.activa = 1; k.tipo = tipo; k.nombre = nombre; k.grupos = grupos;
    cosas.push_back(k); int c = (int)cosas.size() - 1; vivas.resize(cosas.size());
    porId[k.id] = c; porNombre[nombre].push_back(c); for (auto& g : grupos) porNombre[g].push_back(c);
    for (auto& d : disp) for (auto& n : d.nombres) if (n == nombre || std::find(grupos.begin(), grupos.end(), n) != grupos.end()) { d.cosasDe.push_back(c); break; }
    return c;
}

// X sirve para usar y para Crash(): si hay algo usable cerca, gana usar (como el OnUsed de guiones.cpp)
static bool hayUsable(V2 r) {
    if (usableCerca(r, G.planea) >= 0) return true;
    return false;
}
// AutoLockRange/ArcDistance: si hay un enemigo vivo (o un cubo que se rompe) delante y cerca, Red se gira hacia el
static int fijado = -1;        // LockAttackTarget del guion: si sigue vivo, el objetivo es ese
static int apuntado = -1;      // el ultimo blanco elegido (Turn() lo resalta)
static bool apuntaArma(V2 p, float& ang, float alcance, float arco) {
    float dx0 = cosf(ang), dy0 = -sinf(ang), mejor = 1e9f; int k = -1;
    if (fijado >= 0 && blanco(fijado)) { V2 q = dondeDa(fijado); ang = angulo(atan2f(-(q.y - p.y), q.x - p.x)); apuntado = fijado; return true; }
    PARA_VIVOS(size_t, c) if (blanco((int)c) || obsViva((int)c)) {
        V2 q = dondeDa((int)c); float dx = q.x - p.x, dy = q.y - p.y, d = sqrtf(dx * dx + dy * dy), lado = fabsf(dx * dy0 - dy * dx0), frente = dx * dx0 + dy * dy0;
        if (vivas[c].obs >= 0) d += 100;       // los enemigos primero
        if (d < alcance && (frente > 0 || d < 80) && lado < arco && d < mejor) { mejor = d; k = (int)c; }
    }
    if (k < 0) return false;
    apuntado = k; { V2 q = dondeDa(k); ang = angulo(atan2f(-(q.y - p.y), q.x - p.x)); } return true;
}
static bool apuntaCrash(V2 p, float& ang) { return apuntaArma(p, ang, CRASH_FIJA, CRASH_ARCO); }
static bool apuntaBreach(V2 p, float& ang, bool planeando = false) { return apuntaArma(p, ang, 600, planeando ? 220 : 100); }      // AutoLockRange 600, ArcDistance 100 (220 en Turn())
// destellos de disparo y de impacto (APROXIMADO, por como se ve el original): posicion en el mundo, cuando empezo, tamano y color
struct Destello { float x, y, t, tam; bool frio; }; static std::vector<Destello> destellos;
static int tirosRed = 0;      // cuantas veces ha disparado Red (los jefes lo miran para esquivar)
static void abanico(const std::string& arma, V2 p, float ang, float dano, float alcance);      // mejoras.cpp: los disparos de los lados
static void disparaCrash(V2 p, float ang) { tirosRed++; bala.o = p; bala.d = {cosf(ang), -sinf(ang)}; bala.s = 0; bala.viva = true; bala.tocados.clear(); destellos.push_back({p.x, p.y, relojG, 1.0f, false}); disparaArg("OnWeaponFired", "Slam"); abanico("Slam", p, ang, CRASH_DANO, CRASH_ALCANCE); }
static Bala breach; static int breachesG = 0;
static void disparaBreach(V2 p, float ang) { tirosRed++; breach.o = p; breach.d = {cosf(ang), -sinf(ang)}; breach.s = 0; breach.viva = true; breach.tocados.clear(); breachesG++; abanico("Snipe", p, ang, BREACH_DANO, BREACH_ALCANCE); fxPonEn("SnipeImpact", p.x + breach.d.x * BREACH_CANON, p.y + breach.d.y * BREACH_CANON); disparaArg("OnWeaponFired", "Snipe");
    sonidoToca("SFX/Player Sounds/Weapon_Snipe_Fire", C_EFECTO, false); }

// OnDestroyAny si es la fuente; OnDestroy con Ids si es la fuente; con nombres o grupos, si no queda ninguno vivo
static void eventosMuerte(int c) {
    for (auto& d : disp) {
        if (d.tipo != "OnDestroy" && d.tipo != "OnDestroyAny") continue;
        if (std::find(d.cosasDe.begin(), d.cosasDe.end(), c) == d.cosasDe.end()) continue;
        if (d.tipo == "OnDestroy" && !d.nombres.empty()) { bool queda = false; for (int k : d.cosasDe) if (k != c && sigueViva(k)) queda = true; if (queda) continue; }
        if (!armaVale(d, armaUlt)) continue;
        lanzaD(d, cosas[c].id);
    }
}
static float mejDano(int c, const std::string& arma, float dano, bool espalda); static bool mejAturde(const std::string& arma); static void mejTras(int c, const std::string& arma, float dano); static bool sinCelula(); static float pasDanoRed(float d); static void pasMuere(); static void pasCelula(V2 p); static bool enCadena;      // mejoras.cpp
static bool limPuesto(const char* n) { auto i = contadores.find(n); return i != contadores.end() && i->second > 0; }      // limitador puesto
static std::set<int> falsos;            // celulas corruptas (Egg_FakeSpawn): no nace nada y hacen dano al tocarlas
static void unHuevo(int c, int h, bool falso, float dx) {
    int e = nuevaCosa(huevoTipos[h].nom, cosas[c].grupos, cosas[c].x + dx, cosas[c].y, 2); if (e < 0) return;
    anotaVivo(e); Viva& w = vivas[e]; w.huevo = h; w.nace = huevoTipos[h].tNace; bool normal = huevoTipos[h].dist >= 0; w.aire = normal; w.z = 0; w.vz = normal ? 1400 : 0;      // la cabeza sale muy alto (APROXIMADO, visto en el original); el de un jefe no salta ni se recoge
    if (normal && limPuesto("Egg_HatchTime")) w.nace -= 5; if (normal && limPuesto("Egg_Shield") && !falso) { w.nace += 2.5f; conEscudo.insert(e); fxPon("EggShield", e); }      // numeros de Eggs.xml
    w.nace = std::max(.5f, w.nace); if (falso) { w.nace = 7; falsos.insert(e); fxPon("EggLegsCorrupt", e); }
    else if (!huevoTipos[h].grSale.empty()) fxPon(huevoTipos[h].grSale, e); else fxPon(huevoTipos[h].gr, e);
    apunta("  combate: %s deja %s%s%s (nace en %.2f s si no se recoge)\n", cosas[c].nombre.c_str(), huevoTipos[h].nom.c_str(), falso ? " corrupta" : "", conEscudo.count(e) ? " con escudo" : "", w.nace);
}
static void ponHuevo(int c) {           // OnDeathWeapon: el huevo sale hacia arriba y cae (SpawnUpwardVelocity)
    const UniTipo& u = uniTipos[vivas[c].tipo]; if (u.huevo.empty() || sinCelula()) return;
    int h = -1; for (size_t i = 0; i < huevoTipos.size(); i++) if (huevoTipos[i].nom == u.huevo) h = (int)i; if (h < 0) return;
    unHuevo(c, h, false, 0); if (huevoTipos[h].dist >= 0) { if (limPuesto("Egg_MultiSpawn") && rand() % 3 == 0) unHuevo(c, h, false, 70); if (limPuesto("Egg_FakeSpawn")) unHuevo(c, h, true, -70); }      // cada cuanto salen gemelas: APROXIMADO
    suenaEn("SFX/Enemy Sounds/EggPhaseIn", cosas[c].x, cosas[c].y);
}
// un huevo del mapa que el guion saca con Activate: esta en el suelo y nace a su tiempo (0: al momento)
static void huevoDelMapa(int c) {
    if (c < 0 || c >= (int)vivas.size() || vivas[c].huevo >= 0) return;
    for (size_t h = 0; h < huevoTipos.size(); h++) if (huevoTipos[h].nom == cosas[c].nombre && !huevoTipos[h].nace.empty()) {
        anotaVivo((int)c); Viva& w = vivas[c]; w.huevo = (int)h; w.nace = huevoTipos[h].tNace; w.aire = false; w.z = w.vz = 0; if (cosas[c].dib >= 0) oculto[cosas[c].dib] = 1; fxPon(huevoTipos[h].gr, c);
        suenaEn("SFX/Enemy Sounds/EggPhaseIn", cosas[c].x, cosas[c].y); apunta("  combate: aparece %s (%u), nace en %.2f s\n", cosas[c].nombre.c_str(), cosas[c].id, w.nace); return; }
}
static void iaMuere(int c);           // iadatos.cpp
static void hauntMuere(int c);        // haunter.cpp
// BombUnit: al romperse estalla medio segundo despues (Fuse) y dana a las demas unidades y a las coberturas, no a Red (AffectsEnemies false). Numeros de BombExplode (Weapons y Projectiles)
struct Bomba { V2 p; float falta; }; static std::vector<Bomba> bombas; static int bombasG = 0;
static const float BOMBA_MECHA = .5f, BOMBA_RADIO = 300, BOMBA_RADIOY = .75f, BOMBA_DANO = 250, BOMBA_OBS = .7f;
static void royceCae(int c); static float royceDano(int c, float d); static void ryCarta(const std::string& n); static void ryDescarta();      // royce.cpp
static std::map<int, std::pair<float, float>> vuelven; static void vuelveUni(int c);      // unidades que vuelven a salir (SetLifeProperty RespawnTimeMin/Max; SandboxDemolition01)
static void muere(int c) {
    { auto r = vuelven.find(c); if (r != vuelven.end() && r->second.second > 0) tareas.push_back({relojG + azarEntre(r->second.first, std::max(r->second.first, r->second.second)), [c] { if (vuelven.count(c)) vuelveUni(c); }}); }
    Viva& w = vivas[c]; w.vida = 0; w.fin = 0; w.fase = QUIETA; w.anda = false; muertesG++;      // se desvanece en fxPaso y despues deja de estar activa
    const UniTipo& u = uniTipos[w.tipo]; if (esEspina(c)) cabezaMuere(c); else if (!u.muerte.empty()) fxAng = w.ang, fxPonEn(u.muerte, cosas[c].x, cosas[c].y, u.esc, u.oz, UNI_DESVANECE + .2f);      // si el DeathGraphic es un bucle (Speeder: SpeederAttack), dura lo que la unidad en desvanecerse
    fxAng = 99;
    if (c != esRoyce && !esEspina(c) && u.nom != "Haunt") { fxPonEn("EnemyDeathSplatter", cosas[c].x, cosas[c].y, u.esc); fxPonEn("EnemyDeathFlare", cosas[c].x, cosas[c].y, u.esc, u.oz + 60); }      // se rompe en piezas y abre el suelo (VisualFx del DeathGraphic)
    if (esSuppressor(w.tipo)) suenaEn("SFX/Enemy Sounds/Suppressor/SuppressorDeath", cosas[c].x, cosas[c].y);
    if (u.nom == "Summoner") { fxPonEn("SummonerDeath", cosas[c].x, cosas[c].y, u.esc, u.oz, 1); suenaEn("SFX/Enemy Sounds/Summoner/SummonerOnDeath", cosas[c].x, cosas[c].y); }
    apunta("  combate: muere %s (%u)\n", cosas[c].nombre.c_str(), cosas[c].id); iaMuere(c); if (u.nom == "Haunt") hauntMuere(c); if (cosas[c].nombre == "BombUnit") { bombas.push_back({{cosas[c].x, cosas[c].y}, BOMBA_MECHA}); suenaEn("SFX/Player Sounds/Weapon_Bomb_Fuse", cosas[c].x, cosas[c].y); fxPonEn("LoadBombTripped", cosas[c].x, cosas[c].y, u.esc, u.oz, BOMBA_MECHA); }
    ponHuevo(c); eventosMuerte(c);      // el huevo antes: cuenta como vivo del grupo (si no, OnDestroy del grupo saltaria ya)
}
static void rompe(int c) {             // obstaculo con vida: se rompe y, si tiene RespawnTime, vuelve
    Viva& w = vivas[c]; const ObsT& o = obsTipos[w.obs]; w.vida = 0; muertesG++;
    if (!o.muerte.empty()) fxPonEn(o.muerte, cosas[c].x, cosas[c].y);
    suenaEn("SFX/Enemy Sounds/VirusColumnDestroy", cosas[c].x, cosas[c].y);
    std::vector<int> r{c}; activa(r, false);
    w.renace = o.r1 < 9000 ? azarEntre(o.r0, o.r1) : -1;
    apunta("  combate: se rompe %s (%u)%s\n", cosas[c].nombre.c_str(), cosas[c].id, w.renace > 0 ? "; volvera" : "");
    eventosMuerte(c);
}
// Mask() (poderes.cpp): mientras redOculta > 0 los enemigos no ven a Red (STEALTH); critRed: el siguiente golpe de Red es critico (GuaranteeNextProjectileCrit)
static float redOculta = 0; static bool critRed = false; static int criticosG = 0;
static const float CRIT_MULT = 2;      // APROXIMADO: el multiplicador del critico no esta en los datos (la mejora Hide sobre Hide le suma 1,0)
// lo que hace un golpe de Red ademas de quitar vida (abajo): por la espalda (ArmorCoverage, Vulnerability), empuje y salto (ImpactVelocity, ImpactUpwardVelocity) y parada (ImpactPauseFrames)
static bool porEspalda(int c, float& mult); static void lanza(int c, float vel, float sube); static void fxGolpe(int c, bool critico);
static int rafagasPrueba = 0, rafagaPrueba = 0;      // pruebas en Vita3K: capturas seguidas desde un golpe (partida.cpp)
static float pausaImpacto = 0; static int espaldasG = 0, combosG = 0, lanzadasG = 0;
static const float COMBO_MULT = 1.5f;          // Tag Combo de los proyectiles de Red: mas dano a lo que Crash() tiene aturdido (Crash() no: ClearTags)
static const float CRASH_EMPUJE = 600, CRASH_SUBE = 5250, CRASH_PAUSA = 3 / 60.f, BREACH_EMPUJE = 1300, BREACH_SUBE = 5000;      // PlayerWeapons.xml
static std::unordered_map<int, float> escudo;       // segundos que le quedan de escudo a cada unidad (rayo del Shielder)
// HitGraphic: el cuerpo descompuesto (*Glitch) va con la unidad y en lugar de su grafico; los demas son un efecto aparte
static void ponFallo(int c) { const UniTipo& u = uniTipos[vivas[c].tipo]; if (u.golpe.empty()) return; if (u.golpe.find("Glitch") == std::string::npos) { fxPonEn(u.golpe, cosas[c].x, cosas[c].y, u.esc, u.oz); return; }
    FxInst* p = fxPon(u.golpe, c, u.esc, u.oz); if (p) vivas[c].fallo = fxLargo(fxAnims[p->a]); }
static float debilidad(const EstadoUni& e);
// dano seguido (veneno, Flood, una unidad del lado de Red): sin sonido, destello ni registro por cada pellizco
static void danaCallado(int c, float dano, const char* arma) {
    if (c < 0 || intocables.count(c) || !(uniViva(c) || obsViva(c))) return; { auto e = escudo.find(c); if (e != escudo.end() && e->second > 0) return; }
    { auto e = estados.find(c); if (e != estados.end() && e->second.vacio > 0) dano *= debilidad(e->second); }
    if (c == esRoyce) dano = royceDano(c, dano); Viva& w = vivas[c]; float antes = w.vida; w.vida -= dano; w.rojo = .3f; armaUlt = arma ? arma : "";
    argDano = dano; if (trasDanoF) { float m = w.obs >= 0 ? obsTipos[w.obs].hp : w.tipo >= 0 ? uniTipos[w.tipo].hp : 0; if (m > 0) trasDanoF(c, std::max(0.f, w.vida) / m, armaUlt); }
    if (w.vida <= 0) { if (w.obs >= 0) rompe(c); else if (c == esRoyce) royceCae(c); else muere(c); } else if (esEspina(c)) cabezaGolpeada(c, antes);
    armaUlt.clear();
}
static bool deAbanico = false;      // un disparo lateral de Spark() como mejora: cuenta como golpe de Red
static void golpe(int c, float dano, bool aturde = true, const char* arma = nullptr) {
    armaUlt = !arma ? (aturde ? "Slam" : "Snipe") : !strcmp(arma, "Spark()") ? "ClusterbombGP" : !strcmp(arma, "Bounce()") ? "Jumper" : esFuncion(arma) ? armaDeFuncion(arma) : arma; struct Quita { ~Quita() { armaUlt.clear(); } } quitaArma;
    if (vivas[c].huevo >= 0) { if (conEscudo.erase(c)) { fxQuita("EggShield", c); suenaEn("SFX/Enemy Sounds/EnergyShieldOnHit", cosas[c].x, cosas[c].y); apunta("  combate: una celula pierde el escudo\n"); } return; }
    // intocable: no hay dano, pero el guion se entera (los de EnemyA de Goldwalk01 despiertan con el primer golpe)
    if (intocables.count(c)) { apunta("  combate: %s es intocable\n", cosas[c].nombre.c_str());
        for (auto& d : disp) if (d.tipo == "OnHit" && armaVale(d, armaUlt) && std::find(d.cosasDe.begin(), d.cosasDe.end(), c) != d.cosasDe.end()) lanzaD(d, cosas[c].id); return; }
    { auto e = escudo.find(c); if (e != escudo.end() && e->second > 0) { suenaEn("SFX/Enemy Sounds/EnergyShieldOnHit", cosas[c].x, cosas[c].y); apunta("  combate: %s esta protegido\n", cosas[c].nombre.c_str()); return; } }
    if (critRed) { critRed = false; dano *= CRIT_MULT; criticosG++; sonidoToca("SFX/Player Sounds/Weapon_Hide_BackStab", C_EFECTO, false); apunta("  combate: critico (Mask()) sobre %s: %.0f\n", cosas[c].nombre.c_str(), dano); }
    const bool deRed = deAbanico || !arma || !strcmp(arma, "Spark()") || !strcmp(arma, "Bounce()") || esFuncion(arma), unidad = vivas[c].obs < 0 && vivas[c].tipo >= 0; bool critico = false, espalda = false;
    if (c == esRoyce) dano = royceDano(c, dano);
    else if (deRed && unidad) { float m = 1;
        if ((!arma || strcmp(arma, "Spark()")) && porEspalda(c, m)) { dano *= m; critico = espalda = true; espaldasG++; apunta("  combate: por la espalda (x%.2f)\n", m); }       // Spark() no gana por la espalda (HelpText)
        if (!(aturde && !arma) && vivas[c].aturde > 0) { dano *= COMBO_MULT; critico = true; combosG++; apunta("  combate: aturdida por Crash() (x%.1f)\n", COMBO_MULT); } }
    { auto e = estados.find(c); if (e != estados.end() && e->second.vacio > 0) dano *= debilidad(e->second); }
    if (deRed || enCadena) dano = mejDano(c, armaUlt, dano, espalda); const bool aturdeMej = deRed && unidad && mejAturde(armaUlt);
    if (deRed && unidad && rafagasPrueba > 0 && !rafagaPrueba) { rafagasPrueba--; rafagaPrueba = 24; }
#ifndef __vita__
    if (deRed && unidad && !pcRafaga && getenv("RAFAGA")) pcRafaga = atoi(getenv("RAFAGA"));
#endif
    if (deRed && unidad) { fxGolpe(c, critico); if (!arma) { destellos.push_back({cosas[c].x, cosas[c].y, relojG, 1.5f, !aturde}); lanza(c, aturde ? CRASH_EMPUJE : BREACH_EMPUJE, aturde ? CRASH_SUBE : BREACH_SUBE); if (aturde) pausaImpacto = CRASH_PAUSA; } }
    Viva& w = vivas[c]; float antesV = w.vida; w.vida -= dano; w.golpe = .15f; w.rojo = .3f; golpesG++;
    suenaEn("SFX/Player Sounds/SlamHit", cosas[c].x, cosas[c].y);
    apunta("  combate: %s golpea a %s (%u): vida %.0f\n", arma ? arma : aturde ? "Crash()" : "Breach()", cosas[c].nombre.c_str(), cosas[c].id, std::max(0.f, w.vida));
    for (auto& d : disp) if (d.tipo == "OnHit" && armaVale(d, armaUlt) && std::find(d.cosasDe.begin(), d.cosasDe.end(), c) != d.cosasDe.end()) lanzaD(d, cosas[c].id);
    argDano = dano; if (trasDanoF) { float m = w.obs >= 0 ? obsTipos[w.obs].hp : w.tipo >= 0 ? uniTipos[w.tipo].hp : 0; if (m > 0) trasDanoF(c, std::max(0.f, w.vida) / m, armaUlt); }
    if (w.obs >= 0) { const ObsT& o = obsTipos[w.obs]; if (!o.golpe.empty()) fxPonEn(o.golpe, cosas[c].x, cosas[c].y); if (w.vida <= 0) rompe(c); return; }
    if (deRed && unidad) { const std::string deQue = armaUlt; mejTras(c, deQue, dano); armaUlt = deQue; if (vivas[c].fin >= 0 || !cosas[c].activa) return; }
    if (w.vida <= 0) { if (c == esRoyce) royceCae(c); else { muere(c); if (deRed || enCadena) pasMuere(); } return; }
    if (esEspina(c)) cabezaGolpeada(c, antesV);
    if (!(aturde || aturdeMej) || uniTipos[w.tipo].inmune || (c == esRoyce && (royceTurno || w.aturde > 0))) { ponFallo(c); return; }
    // SlamStunSpeed/Disarm/Rotation: aturdido 2,1 s, sin moverse, girar ni disparar, con sus efectos delante y detras; al acabar, StopAnimation los disipa
    const UniTipo& u = uniTipos[w.tipo];
    if (w.aturde <= 0) { fxPon("DebuffBack", c, u.esc, u.oz); fxPon("DebuffFront", c, u.esc, u.oz); }
    ponFallo(c);
    w.aturde = c == esRoyce ? CRASH_ATURDE / 2.5f : CRASH_ATURDE; w.fase = QUIETA; w.anda = false;
}
// ultimo aliento (lo pone turn.cpp): con la vida a LastStandHealth (1) o menos, Red se queda en 1 y Turn empieza solo
static bool (*ultimoAliento)(float antes) = nullptr; static int alientosG = 0;
static float sobreT = -1;      // segundos desde que Red llego a 0 sin perder funcion (oscurece; lo dibuja turn.cpp)
static bool redCae(); static float reinicia = -1; static std::map<std::string, int> rotas;      // limites.cpp: funciones que han fallado y cuantos accesos les faltan
static void danaRed(float d, const char* arma = "") {
    if (reinicia >= 0) return; if (victima < 0 && limPuesto("Egg_HatchExplosion")) d *= 2;      // DamageOutputMultiplier +1
    d *= flojera; if (victima >= 0) { danaCallado(victima, d, "Charm"); return; }
    if (redIntocable) return; if ((d = pasDanoRed(d)) <= 0) return;
    float antes = redVida; redVida -= d; danoRecibido += d;
    if (redVida <= 1 && antes > 0 && ultimoAliento && ultimoAliento(antes)) { redVida = 1; alientosG++; apunta("  combate: ultimo aliento (vida %.1f -> 1)\n", antes - d); }
    static float ultimo = -1; if (redGolpe <= 0 || relojG - ultimo > .3) { ultimo = relojG; sonidoToca("SFX/Player Sounds/PlayerOnHitBeam", C_EFECTO, false, .8f); }
    redGolpe = .12f;
    if (redVida <= 0) { sobrecargas++; redVida = RED_VIDA; apunta("  combate: Red llega a 0: sobrecarga %d (vuelve con toda la vida)\n", sobrecargas); if (redCae()) { disparaArg("OnPlayerRevive", ""); trasCura(-1, 0, 1); } }      // OnHealed: la vida vuelve entera; sin el, playerDead no se quita y el final del combate espera para siempre
    if (trasDanoF) trasDanoF(-1, redVida / RED_VIDA, arma);
}
static void lanzaHuevos(int c);       // jefe.cpp
static void naceDe(int e) {            // la unidad nace con los grupos del huevo, y el huevo se va
    const HuevoT& h = huevoTipos[vivas[e].huevo]; int t = falsos.count(e) ? -1 : uniTipoDe(h.nace); conEscudo.erase(e);
    if (t >= 0) {
        int c = nuevaCosa(h.nace, cosas[e].grupos, cosas[e].x, cosas[e].y, 1);
        if (c >= 0) { ponUnidad(c, t); Viva& w = vivas[c]; w.iaMira = w.iaAnda = w.iaAtaca = true; w.ang = vivas[e].ang; w.aturde = 1.0f; nacidos++; deHuevo.insert(cosas[c].id);
            if (!uniTipos[t].nace.empty()) fxPon(uniTipos[t].nace, c, uniTipos[t].esc, uniTipos[t].oz);
            apunta("  combate: del huevo nace %s (%u)\n", h.nace.c_str(), cosas[c].id); disparaSpawn(c); lanzaHuevos(c); }
    }
    if (!h.fxNace.empty()) fxPonEn(h.fxNace, cosas[e].x, cosas[e].y);
    suenaEn("SFX/Enemy Sounds/EggHatchAlt", cosas[e].x, cosas[e].y);
    vivas[e].huevo = -1; std::vector<int> r{e}; activa(r, false); fxQuita("", e); eventosMuerte(e);
}
static void cogeHuevo(int e, V2 red) {
    const HuevoT& h = huevoTipos[vivas[e].huevo]; huevosCogidos++; bool mala = falsos.count(e) > 0;
    if (mala) fxPonEn("EggPickupCorrupt", red.x, red.y); else if (!h.fxCoge.empty()) fxPonEn(h.fxCoge, red.x, red.y);
    sonidoToca(mala ? "SFX/Enemy Sounds/Alert_Spotted" : "SFX/Enemy Sounds/EggCollect2", C_EFECTO, false); if (mala) danaRed(10, "FakeEgg"); else pasCelula(red);
    apunta("  combate: Red recoge %s\n", cosas[e].nombre.c_str());
    vivas[e].huevo = -1; std::vector<int> r{e}; activa(r, false); fxQuita("", e); eventosMuerte(e);
}
// funciones de guion de la IA (GoEnemies/StopEnemies las llaman por grupo)
static void ponIA(lua_State* l, int que, bool si) {
    std::vector<int> r; objetivos(l, r); int n = 0;
    for (int c : r) if (c >= 0 && c < (int)vivas.size() && vivas[c].tipo >= 0) { Viva& w = vivas[c]; (que == 0 ? w.iaMira : que == 1 ? w.iaAnda : w.iaAtaca) = si; n++; }
    static int vistas; if (vistas++ < 12) apunta("  > %s%s %d unidades\n", si ? "Enable" : "Disable", que == 0 ? "TargetAI" : que == 1 ? "MoveAI" : "AttackAI", n);
}
static int fEnableTargetAI(lua_State* l) { ponIA(l, 0, true); return 0; }
static int fEnableMoveAI(lua_State* l) { ponIA(l, 1, true); return 0; }
static int fEnableAttackAI(lua_State* l) { ponIA(l, 2, true); return 0; }
static int fDisableTargetAI(lua_State* l) { ponIA(l, 0, false); return 0; }
static int fDisableMoveAI(lua_State* l) { ponIA(l, 1, false); return 0; }
static int fDisableAttackAI(lua_State* l) { ponIA(l, 2, false); return 0; }
// Attack: solo cuando el destino es Red (en la intro, unos Suppressor de atrezo disparan a cosas del decorado: eso no se hace aun)
static int fAttack(lua_State* l) {
    std::string dn = texto(l, "DestinationName"), n = texto(l, "Name"); lua_getfield(l, 1, "DestinationId"); bool otro = lua_isnumber(l, -1) && lua_tonumber(l, -1) != 1; lua_pop(l, 1);
    if (otro || (!dn.empty() && dn != "Player" && dn != "NormalPlayer") || (!n.empty() && n != "Player" && n != "NormalPlayer")) { pedidas["Attack(a otra cosa)"]++; return 0; }
    std::vector<int> r; junta(l, r, "Id", "Ids", NULL, NULL); for (int c : r) if (c >= 0 && c < (int)vivas.size() && vivas[c].tipo >= 0) vivas[c].iaMira = vivas[c].iaAtaca = true;
    return 0;
}
static int fNumAlive(lua_State* l) { std::vector<int> r; objetivos(l, r); int n = 0; for (int c : r) if (c >= 0 && sigueViva(c)) n++; lua_pushnumber(l, n); return 1; }
static int fGetHealth(lua_State* l) { std::vector<int> r; objetivos(l, r); float v = 0; for (int c : r) { if (c < 0) v = redVida; else if (c < (int)vivas.size()) v = vivas[c].vida; break; } lua_pushnumber(l, v); return 1; }
// cartas (funciones) y armas: Decker() crea, roba y juega la carta; WeaponsOn/Off = DisallowWeapon/AllowWeapon({ Name = "None" }) (solo se permite "ninguna")
static std::set<std::string> cartas; static bool armasSi = true;
static std::string nombreDe(lua_State* l) { return texto(l, "Name"); }
static int fCreateCard(lua_State*) { return 0; }
static int fDrawCard(lua_State*) { return 0; }
static void juegaCarta(const std::string& n, int s); static void vaciaRanura(int s); static void registraMejoras(lua_State* l);      // mejoras.cpp
static int fPlayCard(lua_State* l) { std::string n = nombreDe(l); if (esDos(l)) { ryCarta(n); return 0; } int s = (int)campo(l, "Slot", -1);
    lua_getfield(l, 1, "Names"); std::vector<std::string> v; if (!n.empty()) v.push_back(n); if (lua_istable(l, -1)) for (int i = 1; i <= (int)lua_objlen(l, -1); i++) { lua_rawgeti(l, -1, i); if (lua_isstring(l, -1)) v.push_back(lua_tostring(l, -1)); lua_pop(l, 1); } lua_pop(l, 1); for (auto& c : v) juegaCarta(c, s); return 0; }
static int fDiscardCard(lua_State* l) { if (esDos(l)) { if (campo(l, "Slot", 0) == 0) ryDescarta(); } else vaciaRanura((int)campo(l, "Slot", -1)); return 0; }      // el guion vacia las ocho ranuras de Royce, de la 0 a la 7
static int ryCuantas(); static void ryPonVida(int c, float v);      // royce.cpp
static int fGetNumActivePowers(lua_State* l) { lua_pushnumber(l, esDos(l) ? ryCuantas() : (int)cartas.size()); return 1; }
// funciones que hacen dano (las que en sus datos llevan proyectil con dano); si no queda ninguna, los guiones se saltan la pelea
static int fGetNumDamagingPowers(lua_State* l) { int n = 0; for (const char* c : {"Slam", "Snipe", "ClusterbombGP", "Jumper", "Bomb", "Sidearm", "Orb", "Tracker", "Uppercut", "Heal", "Hook"}) n += (int)cartas.count(c); lua_pushnumber(l, n); return 1; }
static int fAllowWeapon(lua_State* l) { if (nombreDe(l) == "None") { armasSi = false; apunta("  > armas apagadas\n"); } return 0; }
static int fDisallowWeapon(lua_State* l) { if (nombreDe(l) == "None") { armasSi = true; apunta("  > armas encendidas\n"); } return 0; }
// la mano: que funcion lleva cada ranura (X, CUADRADO, TRIANGULO, CIRCULO; controles Attack1..4). HandScreen (mejora.cpp) la cambia
static std::string mano[4] = {"Slam", "Snipe", "ClusterbombGP", "Blink"};
static int ranuraDe(const std::string& c) { if (!cartas.count(c)) return -1; for (int i = 0; i < 4; i++) if (mano[i] == c) return i; return -1; }
static const uint32_t BOTON_R[4] = {SCE_CTRL_CROSS, SCE_CTRL_SQUARE, SCE_CTRL_TRIANGLE, SCE_CTRL_CIRCLE};
static uint32_t botonDe(const std::string& c) { int i = ranuraDe(c); return i < 0 ? 0 : BOTON_R[i]; }
static bool puedeCrash() { return armasSi && cartas.count("Slam"); }
static bool puedeBreach() { return armasSi && cartas.count("Snipe"); }
static int fLockAttackTarget(lua_State* l) { std::vector<int> r; objetivos(l, r); fijado = -1; for (int k : r) if (k >= 0) fijado = k; return 0; }
static int fApplyUpwardForce(lua_State* l); static int fApplyForce(lua_State* l); static int fSwitchAllegiance(lua_State* l);
static void registraCombate(lua_State* l) {
    registraMejoras(l);
    static const luaL_Reg f[] = {{"EnableTargetAI", fEnableTargetAI}, {"EnableMoveAI", fEnableMoveAI}, {"EnableAttackAI", fEnableAttackAI}, {"DisableTargetAI", fDisableTargetAI},
        {"DisableMoveAI", fDisableMoveAI}, {"DisableAttackAI", fDisableAttackAI}, {"Attack", fAttack}, {"NumAlive", fNumAlive}, {"GetHealth", fGetHealth},
        {"SwitchAllegiance", fSwitchAllegiance}, {"ApplyUpwardForce", fApplyUpwardForce}, {"ApplyForce", fApplyForce}, {"CreateCard", fCreateCard}, {"DrawCard", fDrawCard}, {"PlayCard", fPlayCard}, {"DiscardCard", fDiscardCard}, {"GetNumActivePowers", fGetNumActivePowers}, {"GetNumDamagingPowers", fGetNumDamagingPowers}, {"AllowWeapon", fAllowWeapon}, {"LockAttackTarget", fLockAttackTarget}, {"DisallowWeapon", fDisallowWeapon}, {NULL, NULL}};
    for (const luaL_Reg* q = f; q->name; q++) { lua_pushcfunction(l, q->func); lua_setglobal(l, q->name); }
}

// rayos dibujados este fotograma (Suppressor disparando): de la unidad a Red
struct Rayo { V2 a, b; float k; };
static std::vector<Rayo> rayos;
// senuelo (FocusExecuteDecoy + stealTargeters): al ejecutar Turn, los enemigos apuntan a donde empezo Red, no a Red
static bool hayCebo = false; static V2 cebo;
static float venenoDano = 2, venenoCada = .05f, venenoDura = 3, venenoLento = .3f, voidDura = 4.25f, voidMas = .75f, voidMenos = .75f; static int voidTope = 2;      // los lee preparaFunciones (funciones.cpp)
static float debilidad(const EstadoUni& e) { return 1 + voidMas * e.nVacio; }      // APROXIMADO: DAMAGE_TAKEN como tanto por uno de mas
static int fase_ejecuta = 0;      // 1 mientras se ejecuta Turn (lo pone turn.cpp)
#include "iadatos.cpp"
#include "jefe.cpp"
#include "haunter.cpp"
#include "espina.cpp"
// ApplyUpwardForce / ApplyForce sobre una unidad: salta, vuela sin chocar y al tocar el suelo dispara OnTouchdown (el Lobber que sale del agua en Canals01).
// APROXIMADO: de fuerza a velocidad, entre 20, para que caiga en la orilla
static std::unordered_map<int, V2> vuelos; static const float FUERZA_A_VEL = 1 / 20.f, VUELO_G = 2400;
static int fApplyUpwardForce(lua_State* l) { std::vector<int> r; objetivos(l, r); float v = campo(l, "Speed", 0) * FUERZA_A_VEL;
    conRetraso(l, [r, v] { for (int c : r) if (c >= 0 && uniViva(c)) { if (esEspina(c)) { colas[c].vz = v / FUERZA_A_VEL; colas[c].suelo = false; continue; } vivas[c].z = 0; vivas[c].vz = v; vuelos[c] = {0, 0}; } }); return 0; }
static int fApplyForce(lua_State* l) { std::vector<int> r; objetivos(l, r); float v = campo(l, "Speed", 0) * FUERZA_A_VEL, a = campo(l, "Angle", 0) * 3.14159265f / 180;
    conRetraso(l, [r, v, a] { for (int c : r) { auto it = vuelos.find(c); if (it != vuelos.end()) it->second = {cosf(a) * v, -sinf(a) * v}; } }); return 0; }
static bool vuela(int c, float dt) {
    auto it = vuelos.find(c); if (it == vuelos.end()) return false; Viva& w = vivas[c]; w.anda = false;
    cosas[c].x += it->second.x * dt; cosas[c].y += it->second.y * dt; w.vz -= VUELO_G * dt; w.z += w.vz * dt; if (w.z > 0 || w.vz > 0) return true;
    w.z = w.vz = 0; vuelos.erase(it); apunta("  combate: %s (%u) toca el suelo en (%.0f, %.0f)\n", cosas[c].nombre.c_str(), cosas[c].id, cosas[c].x, cosas[c].y);
    for (auto& d : disp) if (d.tipo == "OnTouchdown" && std::find(d.cosasDe.begin(), d.cosasDe.end(), c) != d.cosasDe.end()) lanzaD(d, cosas[c].id);
    return true;
}
// lanzada por un golpe de Red. Medido en el juego (60 fps): Crash() la tiene en el aire 0,22-0,25 s y la deja a unas 90-120 unidades; sale con la misma relacion entre fuerza y salto
// que ApplyUpwardForce y con el empuje frenado por su Grip. Choca con las paredes; en el aire no actua; al caer, OnTouchdownFxAnim y TouchdownSound
struct Lanzada { V2 v; bool aire; }; static std::unordered_map<int, Lanzada> lanzadas; static V2 dirGolpe{0, 0};
static const Attrs* datosUni(int c) { if (c < 0 || c >= (int)vivas.size() || vivas[c].tipo < 0) return nullptr; auto it = iaUnis.find(uniTipos[vivas[c].tipo].nom); return it == iaUnis.end() ? nullptr : &it->second.u; }
static bool porEspalda(int c, float& mult) {
    const Attrs* u = datosUni(c); if (!u || esEspina(c) || !G.red) return false; mult = num(*u, "Life.Vulnerability", 1); float arco = num(*u, "Life.ArmorCoverage", 360) * 3.14159265f / 360; if (mult <= 1 || arco <= 0) return false;
    return fabsf(difAng(atan2f(-(G.red->y - cosas[c].y), G.red->x - cosas[c].x), vivas[c].ang)) > arco;
}
static void fxGolpe(int c, bool critico) {
    const Attrs* u = datosUni(c); if (esEspina(c)) return; const UniTipo& t = uniTipos[vivas[c].tipo]; float oz = u ? num(*u, "Life.ImpactGraphicOffset", 0) : 0;
    fxPonEn("VirusOnHit", cosas[c].x, cosas[c].y, 1, t.oz + oz); if (critico) fxPonEn("VirusCritRings", cosas[c].x, cosas[c].y, 1, t.oz + oz);
}
static void lanza(int c, float vel, float sube) {
    const Attrs* u = datosUni(c); if (!u || c == esRoyce || esEspina(c) || esSybil(vivas[c].tipo) || vuelos.count(c)) return;
    float grip = num(*u, "Thing.Grip", 5); if (grip > 1000) return;           // clavadas al suelo (Priest, Summoner, Guide)
    for (auto& m : movs) if (m.c == c) return;         // la lleva un guion
    float L = hypotf(dirGolpe.x, dirGolpe.y); if (L <= 0) return; Viva& w = vivas[c]; Lanzada& l = lanzadas[c]; l.v = {dirGolpe.x / L * vel, dirGolpe.y / L * vel}; lanzadasG++;
    if (!w.aire) { l.aire = true; w.vz = sube * FUERZA_A_VEL; } else l.aire = false;       // la que ya salta por su cuenta (Demolisher) solo se aparta
}
// true: esta en el aire por el golpe
static bool lanzadaPaso(int c, float dt) {
    auto it = lanzadas.find(c); if (it == lanzadas.end()) return false; Lanzada& l = it->second; Viva& w = vivas[c]; const Attrs* u = datosUni(c); w.anda = false;
    V2 q = mueve({cosas[c].x, cosas[c].y}, {l.v.x * dt, l.v.y * dt}); cosas[c].x = q.x; cosas[c].y = q.y; float k = expf(-(u ? num(*u, "Thing.Grip", 5) : 5) * dt); l.v.x *= k; l.v.y *= k;
    if (l.aire) { if (dt <= 0) return true; w.vz -= VUELO_G * dt; w.z += w.vz * dt; if (w.z > 0) return true;
        w.z = w.vz = 0; l.aire = false; std::string fx = u ? txt(*u, "Thing.OnTouchdownFxAnim") : "", so = u ? txt(*u, "Thing.TouchdownSound") : ""; for (char& h : so) if (h == '|') h = ' '; if (!so.empty() && so[0] == '/') so.erase(0, 1);
        if (!fx.empty()) { fxPonEn(fx, cosas[c].x, cosas[c].y); if (fx == "UppercutLandSmoke") for (int i = 0; i < 3; i++) fxPonEn("UppercutLand", cosas[c].x, cosas[c].y, azarEntre(.5f, 1.25f)); }     // VisualFx UppercutLand, tres como mucho
        if (!so.empty()) suenaEn(so.c_str(), cosas[c].x, cosas[c].y); return false; }
    if (hypotf(l.v.x, l.v.y) < 20) lanzadas.erase(it);
    return false;
}
// una unidad del lado de Red: su IA de siempre, pero su blanco es el enemigo mas cercano y el dano le llega a el
static void ponAliado(int c, float dura) {
    if (!uniViva(c) || c == esRoyce || esEspina(c) || esSybil(vivas[c].tipo) || uniTipos[vivas[c].tipo].inmune) return; EstadoUni& e = estados[c]; e.aliado = dura; vivas[c].fase = QUIETA; vivas[c].t = 0; iaEst.erase(c);
    apunta("  combate: %s (%u) cambia de bando\n", cosas[c].nombre.c_str(), cosas[c].id);
}
static int fSwitchAllegiance(lua_State* l) { std::vector<int> r; objetivos(l, r); for (int c : r) if (uniViva(c)) { if (aliada(c)) estados[c].aliado = 0; else ponAliado(c, 1e9f); } return 0; }
static void ia(int c, float dt, V2 red);
static void iaConEstado(int c, float dt, V2 red) {
    auto it = estados.find(c); if (it == estados.end()) { ia(c, dt, red); return; }
    EstadoUni& e = it->second; V2 antes{cosas[c].x, cosas[c].y}; float ang0 = vivas[c].ang; bool lento = e.veneno > 0;
    if (e.veneno > 0) { e.veneno -= dt; for (e.vTic += dt; e.vTic >= venenoCada; e.vTic -= venenoCada) { danaCallado(c, e.vDano > 0 ? e.vDano : venenoDano, "Tracker"); if (!uniViva(c)) return; } if ((e.vChispa -= dt) <= 0) { e.vChispa = .1f; fxPonEn("ArcPoison", cosas[c].x + azarEntre(-20, 20), cosas[c].y, uniTipos[vivas[c].tipo].esc, uniTipos[vivas[c].tipo].oz); } }
    if (e.vacio > 0 && (e.vacio -= dt) <= 0) e.nVacio = 0;
    flojera = e.vacio > 0 ? powf(voidMenos, (float)e.nVacio) : 1; size_t np = proysE.size();
    if (e.aliado > 0) { e.aliado -= dt; if (e.aliado <= 0) { apunta("  combate: %s (%u) vuelve a su bando\n", cosas[c].nombre.c_str(), cosas[c].id); vivas[c].fase = QUIETA; }
        int v = -1; float mejor = 1500; PARA_VIVOS(size_t, k) if ((int)k != c && blanco((int)k) && !aliada((int)k)) { float d = hypotf(cosas[k].x - antes.x, cosas[k].y - antes.y); if (d < mejor) { mejor = d; v = (int)k; } }
        if (v >= 0) { V2 em = redEmpuje, oi = oidoRed; float l1 = redLento, l2 = redLentoT, oc = redOculta; bool ce = hayCebo; hayCebo = false; redOculta = 0; victima = v; V2 meta{cosas[v].x, cosas[v].y}; oidoRed = meta; ia(c, dt, meta);
            victima = -2; redEmpuje = em; oidoRed = oi; redLento = l1; redLentoT = l2; if (redOculta <= 0) redOculta = oc; hayCebo = ce; for (size_t k = np; k < proysE.size(); k++) proysE[k].vic = v; }
        else vivas[c].anda = false;
    } else ia(c, dt, red);
    for (size_t k = np; k < proysE.size(); k++) proysE[k].dano *= flojera; flojera = 1;
    if (lento && uniViva(c)) { cosas[c].x = antes.x + (cosas[c].x - antes.x) * venenoLento; cosas[c].y = antes.y + (cosas[c].y - antes.y) * venenoLento; vivas[c].ang = ang0 + difAng(vivas[c].ang, ang0) * .1f; }
}
static void ia(int c, float dt, V2 red) {
    if (c == esRoyce) return;      // roycePaso
    if (esEspina(c)) { espina(c, dt, red); return; }
    if (vuela(c, dt)) return;
    if (esSybil(vivas[c].tipo)) { for (auto& m : movs) if (m.c == c) return; sybil(c, dt, red); return; }
    gancho(c, dt, red);
    if (esHaunt(vivas[c].tipo)) { haunt(c, dt, red); return; }
    if (esHaunter(vivas[c].tipo)) { for (auto& m : movs) if (m.c == c) return; haunter(c, dt, red); return; }
    if (uniTipos[vivas[c].tipo].nom == "Guide") { if (guiaGira) { float g = 4 * dt, f = difAng(guiaMeta, vivas[c].ang); vivas[c].ang += std::max(-g, std::min(g, f)); } return; }         // Royce (ClearAI en los datos): solo lo mueven los guiones
    if (uniTipos[vivas[c].tipo].nom == "Summoner") return;      // no se mueve ni ataca: sus refuerzos los saca el guion (SpawnWithPresentation)
    if (esZoner(vivas[c].tipo) && vivas[c].aturde <= 0) zoner(c, dt, red);
    if (iaUsa(c)) { bool guion = false; for (auto& m : movs) if (m.c == c) guion = true; if (!guion) iaDatos(c, dt, red); else iaEst[c].iniciado = false; return; }     // IA por datos (Speeder); quieta si un guion la esta moviendo
    Viva& w = vivas[c]; const UniTipo& u = uniTipos[w.tipo]; w.anda = false;
    if (w.aturde > 0) return;
    V2 obj = hayCebo ? cebo : red;
    float dx = obj.x - cosas[c].x, dy = obj.y - cosas[c].y, d = sqrtf(dx * dx + dy * dy);
    bool ve = w.iaMira && d < std::max(u.vision, 2000.f) && (hayCebo || redOculta <= 0);       // TargetAI MaxDistance 2000; con Mask() no ve a Red
    if (!ve) { w.fase = QUIETA; return; }
    // girar hacia Red a RotationSpeed
    float meta = atan2f(-dy, dx), dif = meta - w.ang; while (dif > 3.14159265f) dif -= 6.2831853f; while (dif < -3.14159265f) dif += 6.2831853f;
    float g = u.giro * 3.14159265f / 180 * dt; w.ang += fabsf(dif) <= g ? dif : (dif > 0 ? g : -g);
    w.t += dt;
    switch (w.fase) {
    case QUIETA:
        if (w.iaAtaca && u.alcance > 0 && d <= u.alcance * .95f && fabsf(dif) < .5f) { w.fase = CARGA; w.t = 0; if (esSuppressor(w.tipo)) suenaEn("SFX/Enemy Sounds/Suppressor/SuppressorCharge", cosas[c].x, cosas[c].y); break; }
        if (w.iaAnda && d > std::max(u.para, 60.f) && u.vel > 0) {          // MoveAI PATHFIND: se acerca hasta SuccessDistance (en linea recta, con choques)
            V2 p{cosas[c].x, cosas[c].y}; float st = u.vel * dt; p = mueve(p, {dx / d * st, dy / d * st}); cosas[c].x = p.x; cosas[c].y = p.y; w.anda = true;
        }
        break;
    case CARGA: if (w.t >= u.carga) { w.fase = FUEGO; w.t = 0; w.tiros = 0; if (!u.fogonazo.empty()) fxPon(u.fogonazo, c, u.esc, u.oz);
        if (esSuppressor(w.tipo)) suenaEn("SFX/Enemy Sounds/Suppressor/SuppressorAttackLoop", cosas[c].x, cosas[c].y); } break;
    case FUEGO: {
        // un proyectil por fotograma como mucho (Cooldown 0,01); el rayo es teledirigido: si Red esta a su alcance y dentro del arco, la alcanza
        int n = std::max(1, (int)(dt / std::max(u.enfria, 1 / 60.f) + .5f));
        // con senuelo, el rayo va hacia el y solo dana a Red si ella esta en su camino
        bool toca = d <= u.alcBala + RED_RADIO && fabsf(dif) < ARCO_DISPARO * 2;
        if (toca && hayCebo) { float ux = dx / std::max(d, 1.f), uy = dy / std::max(d, 1.f), rx = red.x - cosas[c].x, ry = red.y - cosas[c].y, a = rx * ux + ry * uy, l = fabsf(rx * uy - ry * ux);
            toca = a > 0 && a <= std::min(d, u.alcBala) + RED_RADIO && l < RED_RADIO + 12; }
        for (int i = 0; i < n && w.tiros < (int)u.cargador; i++) { w.tiros++; if (toca) danaRed(u.dano * u.nBalas); }
        rayos.push_back({{cosas[c].x, cosas[c].y}, obj, d <= u.alcBala + RED_RADIO ? 1.f : 0.f});
        if (w.tiros >= (int)u.cargador) { w.fase = RECARGA; w.t = 0; }
        break; }
    case RECARGA: if (w.t >= u.recarga) { w.fase = QUIETA; w.t = 0; } break;
    }
}
static float redParada = 1;      // segundos que lleva Red sin cambiar de sitio (IsMoving)
static void combatePaso(float dt, V2 red) {
    { static V2 a{0, 0}; redParada = hypotf(red.x - a.x, red.y - a.y) > .2f ? 0 : redParada + dt; a = red; }
    rayos.clear(); oidoRed = red; espinaPaso(dt, red); if (redGolpe > 0) redGolpe -= dt; CRONO("(proys)", proysPaso(dt, red)); estallidosPaso(dt, red);
    PARA_VIVOS(size_t, c) {
        Viva& w = vivas[c];
        if (w.tipo >= 0 && w.aturde > 0 && (w.aturde -= dt) <= 0) { fxQuita("DebuffBack", (int)c); fxQuita("DebuffFront", (int)c); }
        if (!lanzadas.empty() && w.tipo >= 0 && lanzadaPaso((int)c, dt)) continue;
        if (uniViva((int)c)) CRONO("(ia)", iaConEstado((int)c, dt, red));
        if (w.obs >= 0) {
            const ObsT& o = obsTipos[w.obs];
            if (cosas[c].activa && w.vida > 0) w.vida = std::min(o.hp, w.vida + o.hp * o.regen * dt);           // HealthFractionRegen
            else if (w.renace > 0 && (w.renace -= dt) <= 0) {
                float dx = red.x - cosas[c].x, dy = red.y - cosas[c].y;
                if (dx * dx + dy * dy < (o.radio + RED_RADIO + 20) * (o.radio + RED_RADIO + 20)) w.renace = .5f;     // no encima de Red
                else { w.vida = o.hp; std::vector<int> r{(int)c}; activa(r, true); suenaEn("SFX/Enemy Sounds/VirusColumnSpawnLarge", cosas[c].x, cosas[c].y); }
            }
        }
        if (w.huevo >= 0 && cosas[c].activa) {
            const HuevoT& h = huevoTipos[w.huevo];
            if (w.aire) { w.vz -= 2400 * dt; w.z += w.vz * dt; if (w.z <= 0) { w.z = 0; w.aire = false; if (!falsos.count((int)c)) { fxQuita(h.grSale, (int)c); fxPon(h.gr, (int)c); } } }
            else {
                float dx = red.x - cosas[c].x, dy = red.y - cosas[c].y, alc = h.dist + 36 + RED_RADIO;
                if (h.dist >= 0 && !conEscudo.count((int)c) && dx * dx + dy * dy < alc * alc) cogeHuevo((int)c, red);           // Interact AutoActivate
                else if (!h.nace.empty()) { bool antes = w.nace >= 2; if ((w.nace -= dt) <= 0) naceDe((int)c); else if (antes && w.nace < 2) suenaEn("SFX/Enemy Sounds/EggPreHatchAlt", cosas[c].x, cosas[c].y); }
            }
        }
    }
    if (breach.viva) {             // Breach: el rayo avanza a 4000/s y golpea una vez a cada cosa que toca
        breach.s += BREACH_VEL * dtDeRed; float s = std::min(breach.s, BREACH_ALCANCE) + BREACH_CANON;
        { static float sig = 0; if (breach.s <= BREACH_VEL * dtDeRed) sig = 0;      // VisualFx del rastro (SnipeProjectileTrailB): destellos a lo largo del rayo
          for (; sig < std::min(breach.s, BREACH_ALCANCE); sig += 110) { fxAng = atan2f(-breach.d.y, breach.d.x); fxPonEn("SnipeProjectileTrailB", breach.o.x + breach.d.x * (BREACH_CANON + sig), breach.o.y + breach.d.y * (BREACH_CANON + sig), 1, 60); fxAng = 99; } }
        PARA_VIVOS(size_t, c) if ((blanco((int)c) || obsViva((int)c)) && std::find(breach.tocados.begin(), breach.tocados.end(), (int)c) == breach.tocados.end()) {
            V2 z = dondeDa((int)c); float dx = z.x - breach.o.x, dy = z.y - breach.o.y, a = dx * breach.d.x + dy * breach.d.y, l = fabsf(dx * breach.d.y - dy * breach.d.x), R = radioDe((int)c);
            if (a > BREACH_CANON - BREACH_X - R && a < s + BREACH_X + R && l < BREACH_Y + R) { breach.tocados.push_back((int)c); dirGolpe = breach.d; golpe((int)c, BREACH_DANO, false); }
        }
        if (breach.s >= BREACH_ALCANCE + .5f * BREACH_VEL) breach.viva = false;      // el rastro (SnipeProjectileTrailA) dura 0,5 s
    }
    if (!bala.viva) return;
    bala.s += CRASH_VEL * dtDeRed; float s = std::min(bala.s, CRASH_ALCANCE) + CRASH_CANON;
    // la onda de Crash() (SlamProjectileA con sus rastros): destellos que se abren delante de Red. APROXIMADO el reparto, visto en el original
    { static float sig = 0; if (bala.s <= CRASH_VEL * dtDeRed) sig = 0;
      for (; sig < std::min(bala.s, CRASH_ALCANCE); sig += 30) { const float d = CRASH_CANON + sig, an = .12f * d; fxAng = atan2f(-bala.d.y, bala.d.x);
          const float x = bala.o.x + bala.d.x * d, y = bala.o.y + bala.d.y * d;
          fxPonEn("SlamProjectileA", x, y, 1, 40); fxPonEn("SlamProjectileTrail", x - bala.d.y * an, y + bala.d.x * an, 1, 30); fxPonEn("SlamProjectileTrail", x + bala.d.y * an, y - bala.d.x * an, 1, 30);
          if (((int)(sig / 30) & 1) == 0) fxPonEn("SlamProjectileTrailB", x, y, .6f, 30); fxAng = 99; } }
    PARA_VIVOS(size_t, c) if ((blanco((int)c) || obsViva((int)c)) && std::find(bala.tocados.begin(), bala.tocados.end(), (int)c) == bala.tocados.end()) {
        V2 z = dondeDa((int)c); float dx = z.x - bala.o.x, dy = z.y - bala.o.y, a = dx * bala.d.x + dy * bala.d.y, l = fabsf(dx * bala.d.y - dy * bala.d.x), R = radioDe((int)c);
        // la forma barre desde la boca del arma hasta donde va (NumPenetrations 999: atraviesa y golpea a cada uno una vez)
        if (a > CRASH_CANON + BALA_X0 - R && a < s + BALA_X1 + R && l < BALA_Y + R) { bala.tocados.push_back((int)c); dirGolpe = bala.d; golpe((int)c, vivas[c].obs >= 0 ? CRASH_DANO * CRASH_OBSTACULOS : CRASH_DANO); }
    }
    if (bala.s >= CRASH_ALCANCE) bala.viva = false;
}
// rayos (SuppressorBeam: la primera imagen estirada de la unidad a Red) y barra de vida de Red (provisional: la interfaz de combate es el hito 6)
static float turnoPrevision(int c, std::vector<std::string>& lineas);      // turn.cpp: la vida que quedaria con lo planeado
template <class S> static void combateDibuja(S aPant, float escPant) {
    auto it = fxPorNombre.find("SuppressorBeam"); const FxImg* m = (it != fxPorNombre.end() && !fxAnims[it->second].imgs.empty()) ? &fxAnims[it->second].imgs[rand() % fxAnims[it->second].imgs.size()] : nullptr;
    for (auto& r : rayos) {
        float x0, y0, x1, y1; aPant(r.a.x, r.a.y, x0, y0); aPant(r.b.x, r.b.y, x1, y1); y0 -= 70 * .75f * escPant; y1 -= 60 * escPant;
        float dx = x1 - x0, dy = y1 - y0, L = sqrtf(dx * dx + dy * dy); if (L < 1) continue; float nx = -dy / L, ny = dx / L, an = 34 * escPant + 8;      // APROXIMADO: grosor del rayo del Supresor en el original
        GLuint t = m ? fxPags[m->pag] : texBlanca; float u0 = m ? m->u0 : 0, v0 = m ? m->v0 : 0, u1 = m ? m->u1 : 1, v1 = m ? m->v1 : 1;
        uint32_t c = m ? 0x00ffffff : 0x0060a0ff;          // suma (alfa 0)
        if (lotesUI.empty() || lotesUI.back().first != t) lotesUI.push_back({t, 0});
        VUI q[6] = {{x0 + nx * an, y0 + ny * an, u0, v0, c}, {x1 + nx * an, y1 + ny * an, u1, v0, c}, {x0 - nx * an, y0 - ny * an, u0, v1, c},
                    {x1 + nx * an, y1 + ny * an, u1, v0, c}, {x1 - nx * an, y1 - ny * an, u1, v1, c}, {x0 - nx * an, y0 - ny * an, u0, v1, c}};
        vui.insert(vui.end(), q, q + 6); lotesUI.back().second += 6;
    }
    // nombre y vida sobre cada enemigo vivo (APROXIMADO: colocacion y tamano vistos en el original)
    PARA_VIVOS(int, c) {
        if (vivas[c].huevo >= 0 && cosas[c].activa && !vivas[c].aire && !huevoTipos[vivas[c].huevo].nace.empty()) {      // la celula que queda: nombre, "Acercate" y la cuenta
            auto t = textosJuego.find(cosas[c].nombre); float x, y; aPant(cosas[c].x, cosas[c].y, x, y); if (x < -100 || x > 1060 || y < 0 || y > 700) continue;
            x += 18; y -= 110 * escPant; const float f = fuenteChica.inter * .5f;
            if (t != textosJuego.end() && !t->second.empty()) escribe(fuenteChica, t->second, x, y, 0xffffffff, .62f);
            escribe(fuenteChica, textosJuego["InteractInstructions"], x, y + f + 6, 0xffd8c8a0, .5f);
            escribe(fuenteChica, textosJuego["HATCH"] + " " + std::to_string(std::max(0, (int)ceilf(vivas[c].nace))), x, y + 2 * f + 8, 0xffd8c8a0, .5f);
            continue;
        }
        if (vivas[c].tipo < 0 || !sigueViva(c) || aliada(c) || vivas[c].huevo >= 0) continue;
        if (vivas[c].aturde > 0 && vivas[c].vida < uniTipos[vivas[c].tipo].hp && !textosJuego["SlamStunSpeed"].empty() && c != esRoyce) { float x, y; aPant(cosas[c].x, cosas[c].y, x, y); if (x > -100 && x < 1060 && y > 0 && y < 700)      // la etiqueta de aturdido, al lado de la vida
            escribe(fuenteChica, textosJuego["SlamStunSpeed"] + ": " + std::to_string((int)ceilf(vivas[c].aturde)) + "s", x + 30, y - 110 * escPant + fuenteChica.inter * 1.3f, 0xfff0e070, .5f); }
        const float hpMax = uniTipos[vivas[c].tipo].hp; auto tn = textosJuego.find(cosas[c].nombre); if (hpMax <= 1 || tn == textosJuego.end() || tn->second.empty()) continue;
        float x, y; aPant(cosas[c].x, cosas[c].y, x, y); if (x < -100 || x > 1060 || y < 0 || y > 700) continue;
        x += 22 * escPant + 8; y -= 150 * escPant; const float ancho = 80, f = std::max(0.f, std::min(1.f, vivas[c].vida / hpMax));
        escribe(fuenteChica, tn->second, x, y, 0xffffffff, .62f);
        const float yb = y + fuenteChica.inter * .62f + 1; rectUI(x, yb, x + ancho, yb + 4, 0xc0000000); rectUI(x, yb, x + ancho * f, yb + 4, 0xff40c060);
        std::vector<std::string> prev; const float queda = turnoPrevision((int)c, prev), alto = fuenteChica.inter * .5f; float yv = yb + 5;
        for (auto& l : prev) { escribe(fuenteChica, l, x, yv, 0xffffffff, .5f); yv += alto; }
        escribe(fuenteChica, std::to_string((int)ceilf(prev.empty() ? vivas[c].vida : queda)) + "/" + std::to_string((int)hpMax), x, yv, prev.empty() ? 0xffffffff : queda > 0 ? 0xff20a0ff : 0xff3030ff, .5f);
    }
    // proyectiles de enemigos (IA por datos): su grafico girado hacia donde van, a su altura
    for (auto& q : proysE) { auto ip = fxPorNombre.find(q.gr); if (ip == fxPorNombre.end() || fxAnims[ip->second].imgs.empty()) continue;
        const auto& im = fxAnims[ip->second].imgs[(int)(relojG * 30) % fxAnims[ip->second].imgs.size()]; float x, y; aPant(q.p.x, q.p.y, x, y);
        cuadroGiro(fxPags[im.pag], x, y - q.oz * escPant, im, q.esc * escPant, q.ang, false, false, 0x00ffffff); }
    espinaDibuja(aPant, escPant);
    // Breach: SnipeProjectileA (particle_spiky_01, gira con el disparo, de blanco a gris, encoge en 0,5 s; luz azulada) y su rastro
    // SnipeProjectileTrailA (la misma imagen estirada 5x0,5 a lo largo, se apaga y encoge en 0,5 s)
    auto ib = fxPorNombre.find("SnipeProjectileA");
    if (ib != fxPorNombre.end() && !fxAnims[ib->second].imgs.empty()) {
        const FxImg& m = fxAnims[ib->second].imgs[0]; const float DUR = .22f;
        for (size_t i = destellos.size(); i-- > 0;) {
            const Destello d = destellos[i]; float v = 1 - (relojG - d.t) / DUR; if (v <= 0 || v > 1.01f) { destellos.erase(destellos.begin() + i); continue; }
            float x, y; aPant(d.x, d.y, x, y); y -= 60 * escPant; const float g = d.tam * escPant * (1.4f - .4f * v);
            auto k = [&](float c) { return (uint32_t)(c * v * 200); }; const uint32_t col = d.frio ? k(.55f) | k(.9f) << 8 | k(1) << 16 : k(1) | k(.92f) << 8 | k(.6f) << 16;
            cuadroGiro(fxPags[m.pag], x, y, m, g, 0, false, false, col); cuadroGiro(fxPags[m.pag], x, y, m, g * .55f, .8f, false, false, col);
        }
    }
    if (breach.viva && ib != fxPorNombre.end() && !fxAnims[ib->second].imgs.empty()) {
        const FxImg& m = fxAnims[ib->second].imgs[0]; GLuint tx = fxPags[m.pag];
        float ahora = breach.s / BREACH_VEL, sh = std::min(breach.s, BREACH_ALCANCE), alto = 60 * escPant, x0, y0, x1, y1;
        aPant(breach.o.x + breach.d.x * BREACH_CANON, breach.o.y + breach.d.y * BREACH_CANON, x0, y0); aPant(breach.o.x + breach.d.x * (BREACH_CANON + 100), breach.o.y + breach.d.y * (BREACH_CANON + 100), x1, y1);
        float ux = x1 - x0, uy = y1 - y0, ul = sqrtf(ux * ux + uy * uy); if (ul < .01f) ul = .01f; ux /= ul; uy /= ul; float pp = ul / 100;      // direccion y escala en pantalla
        auto aditivo = [](float r, float g, float b, float a) { auto k = [&](float v) { return (uint32_t)std::max(0.f, std::min(255.f, v * a * 255)); }; return k(r) | k(g) << 8 | k(b) << 16; };
        const int N = 14;
        for (int i = 0; i < N; i++) {               // rastro: tramos detras de la cabeza; cada punto nacio cuando paso la cabeza y vive 0,5 s
            float sa = sh * i / N, sb = sh * (i + 1) / N, edad = ahora - (sa + sb) / 2 / BREACH_VEL, v = 1 - edad / .5f; if (v <= 0) continue;
            float ax = x0 + ux * sa * pp, ay = y0 + uy * sa * pp - alto, bx = x0 + ux * sb * pp, by = y0 + uy * sb * pp - alto, w = (m.y1 - m.y0) * .2f * .5f * v * escPant * 3.2f;      // APROXIMADO: grosor visto en el original
            uint32_t col = aditivo(.6f, .85f, 1, v); float nx = -uy * w, ny = ux * w;
            if (lotesUI.empty() || lotesUI.back().first != tx) lotesUI.push_back({tx, 0});
            VUI q[6] = {{ax + nx, ay + ny, m.u0, m.v0, col}, {bx + nx, by + ny, m.u1, m.v0, col}, {ax - nx, ay - ny, m.u0, m.v1, col},
                        {bx + nx, by + ny, m.u1, m.v0, col}, {bx - nx, by - ny, m.u1, m.v1, col}, {ax - nx, ay - ny, m.u0, m.v1, col}};
            vui.insert(vui.end(), q, q + 6); lotesUI.back().second += 6;
        }
        float f = std::min(1.f, ahora / .5f), hx = x0 + ux * sh * pp, hy = y0 + uy * sh * pp - alto;
        if (f < 1) { cuadroGiro(tx, hx, hy, m, (1 - f) * escPant, atan2f(uy, ux), false, false, aditivo(1 - .5f * f, 1 - .5f * f, 1 - .5f * f, .5f + .5f * f));
                     cuadroGiro(tx, hx, hy, m, (1 - f) * escPant * 2.5f, 0, false, false, aditivo(.2f, .8f, 1, .25f * (1 - f))); }      // la luz (SnipeProjectileLight), aproximada
    }
}
static void combateInforme() {
    nota("  combate: %d golpes de Crash, %d muertes, %d huevos recogidos, %d nacidos; Red %.0f/%.0f, %.1f de dano recibido, %d sobrecargas\n",
         golpesG, muertesG, huevosCogidos, nacidos, redVida, RED_VIDA, danoRecibido, sobrecargas);
}
