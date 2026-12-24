// IA de enemigos guiada por datos (hito 7.4). Los parametros salen de port3/hud/IA.txt (ia.py, desde los XML de la copia del usuario);
// los comportamientos estan escritos para el port a partir de esos parametros y de como se ve el juego, no traducidos del motor.
// Piezas: objetivo (vision, perderlo), mover RANDOM (deambular atado a su sitio) y PATHFIND (perseguir hasta SuccessDistance),
// atacar ON_SIGHT (cargar, disparar, recargar) con un arma GUN de proyectil HOMING, y el arma al morir (area que ralentiza a Red).
// La usan las unidades cuya arma dispara proyectiles HOMING (de momento, el Speeder); el resto sigue con ia() de combate.cpp.
// Se incluye en combate.cpp, antes de ia().
#include <map>

typedef std::map<std::string, std::string> Attrs;
// empuje sobre Red (ImpactVelocity del proyectil, frenado por el Grip de _PlayerUnit). Frenado exponencial: estimacion del port, sin comprobar contra el original
static V2 redEmpuje{0, 0}; static float redAgarre = 5;
struct IaMov { std::string alg; Attrs a; };
struct IaUnidad { Attrs u, t; std::vector<IaMov> mov, ata; std::vector<std::string> armas; };
static std::unordered_map<std::string, IaUnidad> iaUnis;
static std::unordered_map<std::string, Attrs> iaArmas, iaProys;
static std::unordered_map<std::string, std::vector<Attrs>> iaEfectos; static std::unordered_map<std::string, std::vector<Attrs>> iaEfectosArma;
static float num(const Attrs& a, const char* k, float d) { auto it = a.find(k); return it == a.end() ? d : (float)atof(it->second.c_str()); }
static bool sino(const Attrs& a, const char* k, bool d) { auto it = a.find(k); return it == a.end() ? d : it->second == "true"; }
static std::string txt(const Attrs& a, const char* k) { auto it = a.find(k); return it == a.end() || it->second == "null" ? "" : it->second; }

static void cargaIA() {
    FILE* f = fopen(DIR "port3/hud/IA4.txt", "r"); if (!f) { nota("no esta port3/hud/IA4.txt (ia.py)\n"); return; }
    static char lin[8192]; IaUnidad* u = nullptr;
    auto lee = [](char* s, Attrs& a) { for (char* t = strtok(s, " \r\n"); t; t = strtok(nullptr, " \r\n")) { char* e = strchr(t, '='); if (e) { *e = 0; std::string v = e + 1; for (auto& ch : v) if (ch == '|') ch = ' '; a[t] = v; } } };
    while (fgets(lin, sizeof lin, f)) {
        char tipo = lin[0]; if (lin[1] != ' ') continue; char* r = lin + 2;
        char nom[256] = ""; int n = 0; sscanf(r, "%255s%n", nom, &n); char* resto = r + n;
        switch (tipo) {
        case 'U': u = &iaUnis[nom]; lee(resto, u->u); break;
        case 'T': if (u) lee(r, u->t); break;
        case 'M': if (u) { u->mov.push_back({nom, {}}); lee(resto, u->mov.back().a); } break;
        case 'A': if (u) { u->ata.push_back({nom, {}}); lee(resto, u->ata.back().a); } break;
        case 'W': if (u) { u->armas.clear(); for (char* t = strtok(r, " \r\n"); t; t = strtok(nullptr, " \r\n")) u->armas.push_back(t); } break;
        case 'X': lee(resto, iaArmas[nom]); break;
        case 'P': lee(resto, iaProys[nom]); break;
        case 'E': iaEfectos[nom].emplace_back(); lee(resto, iaEfectos[nom].back()); break;
        case 'F': iaEfectosArma[nom].emplace_back(); lee(resto, iaEfectosArma[nom].back()); break;      // efectos de un arma (Hide: HideStealth)
        }
    }
    fclose(f); nota("IA por datos: %d unidades, %d armas, %d proyectiles\n", (int)iaUnis.size(), (int)iaArmas.size(), (int)iaProys.size());
}

// lo que una unidad necesita, ya leido (uno por tipo de unidad, en el orden de uniTipos)
struct IaTipo {
    bool usa = false;
    float vel, acel, giro, vision, visionDanada, maxDist, quietoAlVer;
    bool requiereVista;
    bool tieneRandom = false; float giroMin, giroMax, fraccion, atadura;
    bool tienePath = false; float exito = 100, desenganche = 0;
    float bufMin, bufMax; bool paraAlAtacar = true, ataMoviendo = false, ataRetirando = false;
    float retiroDe = 0, retiroA = 0, retiroDura = 0;        // RANDOM: si Red se acerca a menos de retiroDe, se aleja (hasta retiroA o durante retiroDura)
    float carga = 0, alcance = 0, recargaMin, recargaMax, arco, canon; int cargador;
    std::string sCarga, sFuego, fxFuego, grProy, sVer;
    float pVel, pAlc, pDano, pGiro, pOz, pEsc, pEmpuje, pMecha, pRetraso, enfria, retroceso;
    std::string armaMuerte; float mRadio = 0, mRadioY = 1, mLento = 1, mDura = 0; std::string sMuerte;
    // salto (arma SELF con SelfUpwardVelocity, ataque INTERVAL: el Demolisher): sube, cae con la gravedad y al tocar el suelo dispara OnTouchdownWeapon
    // otras formas de atacar: LOB (bomba en arco), AREA (golpe alrededor de la boca, sin volar), CURA (a los suyos) y RAYO (escudo a un companero)
    enum { VUELA, LOB, AREA, CURA, RAYO } modo = VUELA; float radio = 0, radioY = 1, borde = 1, cura = 0, aturdeRed = 0; std::string grDet, sDet;
    bool rodea = false; float rodeaA = 0, rodeaDe = 0;       // CIRCLE: da vueltas a rodeaA de Red y se aparta si esta a menos de rodeaDe
    bool salta = false; float vSalto = 0, gravedad = 1024, modDist = 0;
    float oRadio = 0, oRadioY = 1, oDano = 0, oEmpuje = 0; std::string oGr, oSon;
    float hRadio = 0, hEmpuje = 0, hEnfria = .1f;          // CollisionWeapon: aparta a quien toca (DemolisherHerd)
};
static std::vector<IaTipo> iaTipos;
// que unidades se mueven por datos (el Suppressor sigue con ia() de combate.cpp; los jefes tienen su propio guion)
static bool iaVale(const std::string& n) {
    if (n.find("Friendly") != std::string::npos) return false;
    for (const char* p : {"Speeder", "Popper", "Demolisher", "Lobber", "Zoner", "Shielder", "Priest", "Flusher"}) if (n.compare(0, strlen(p), p) == 0) return true; return false;
}
static std::string sinBarra(std::string s) { if (!s.empty() && s[0] == '/') s.erase(0, 1); return s; }
static void preparaIA() {
    { auto r = iaUnis.find("_PlayerUnit"); if (r != iaUnis.end()) redAgarre = num(r->second.u, "Thing.Grip", 5); }
    iaTipos.assign(uniTipos.size(), IaTipo());
    for (size_t k = 0; k < uniTipos.size(); k++) {
        { auto i = iaUnis.find(uniTipos[k].nom); if (i != iaUnis.end()) uniTipos[k].inmune = sino(i->second.u, "ImmuneToStun", false); }
        if (!iaVale(uniTipos[k].nom)) continue;     // de momento Speeder, Popper y Demolisher (los demas siguen con ia() de combate.cpp)
        auto it = iaUnis.find(uniTipos[k].nom); if (it == iaUnis.end() || it->second.armas.empty()) continue;
        const IaUnidad& d = it->second; IaTipo& t = iaTipos[k];
        auto ia = iaArmas.find(d.armas[0]); if (ia == iaArmas.end()) continue; const Attrs& w = ia->second;
        bool salta = txt(w, "Type") == "SELF" && num(w, "SelfUpwardVelocity", 0) > 0;
        auto ip = iaProys.find(txt(w, "Projectile"));
        if (!salta && (ip == iaProys.end() || txt(w, "Type") != "GUN" || (txt(ip->second, "Type") != "HOMING" && txt(ip->second, "Type") != "STRAIGHT" && txt(ip->second, "Type") != "LOB"))) continue;
        static const Attrs vacio; const Attrs& p = ip != iaProys.end() ? ip->second : vacio; t.usa = true;
        t.vel = num(d.u, "Speed", 0); t.acel = num(d.u, "Acceleration", 4 * t.vel); t.giro = num(d.u, "RotationSpeed", 360) * 3.14159265f / 180;
        t.vision = num(d.u, "VisionRange", 900); t.visionDanada = num(d.t, "DamagedVisionRange", t.vision); t.maxDist = num(d.t, "MaxDistance", 2000);
        t.quietoAlVer = num(d.t, "TargetAcquiredDisable", 0); t.sVer = sinBarra(txt(d.t, "TargetAcquiredSound")); t.requiereVista = sino(d.t, "RequiresLoS", false);
        for (auto& m : d.mov) {
            if (m.alg == "RANDOM") { t.tieneRandom = true; t.giroMin = num(m.a, "RandomTurnIntervalMin", 3); t.giroMax = num(m.a, "RandomTurnIntervalMax", 4);
                float fr = num(m.a, "SpeedFraction", 1); t.fraccion = fr > 1 ? fr / 100 : fr; t.atadura = num(m.a, "TetherDistance", 0);
                t.retiroDe = num(m.a, "RetreatFromDistance", 0); t.retiroA = num(m.a, "RetreatToDistance", 0); t.retiroDura = num(m.a, "RetreatDuration", 0); t.paraAlAtacar = sino(m.a, "StopToAttack", true); }
            if (m.alg == "PATHFIND") { t.tienePath = true; t.exito = num(m.a, "SuccessDistance", 100); t.desenganche = num(m.a, "DisengageTime", 0); t.paraAlAtacar = sino(m.a, "StopToAttack", true); }
        }
        for (auto& m : d.mov) { if (m.alg == "CIRCLE") { t.rodea = true; t.rodeaA = num(m.a, "SuccessDistance", 400); t.rodeaDe = num(m.a, "RetreatFromDistance", 0); t.paraAlAtacar = sino(m.a, "StopToAttack", true); }
            if (m.alg == "PATHFIND" && m.a.count("CoverSearchArea") && t.exito < 450) t.exito = 450; }        // APROXIMADO: el Lobber busca donde cubrirse; aqui se queda lejos
        { std::string tp = txt(p, "Type"); t.radio = num(p, "DamageRadius", 0); t.radioY = num(p, "DamageRadiusScaleY", 1); t.borde = num(p, "DamageRadiusFalloff", 1); t.cura = num(p, "Heal", 0); t.grDet = txt(p, "DetonateGraphic"); t.sDet = sinBarra(txt(p, "DetonateSound"));
          if (tp == "LOB") t.modo = IaTipo::LOB; else if (t.cura > 0) t.modo = IaTipo::CURA; else if (tp == "STRAIGHT" && !sino(p, "AffectsEnemies", true)) t.modo = IaTipo::RAYO; else if (tp == "STRAIGHT" && t.radio > 0) t.modo = IaTipo::AREA;
          if (ip != iaProys.end()) for (auto& e : iaEfectos[ip->first]) if (txt(e, "Type") == "SPEED" && num(e, "Modifier", 1) < .1f && sino(e, "Active", true)) t.aturdeRed = num(e, "Duration", 0); }
        t.bufMin = .9f; t.bufMax = 1;
        for (auto& a : d.ata) if (a.alg == "ON_SIGHT") { t.bufMin = num(a.a, "RangeBufferMin", .9f); t.bufMax = num(a.a, "RangeBufferMax", 1);
            t.ataMoviendo = sino(a.a, "CanAttackWhileMoving", false); t.ataRetirando = sino(a.a, "CanAttackWhileRetreating", false); }
        t.carga = num(w, "ChargeTime", 0); t.alcance = num(w, "WeaponRange", t.modo == IaTipo::LOB ? t.maxDist : 500); t.exito = std::min(t.exito, std::max(20.f, t.alcance * t.bufMin * .9f)); t.recargaMin = num(w, "ReloadTimeMin", 1); t.recargaMax = num(w, "ReloadTimeMax", t.recargaMin);
        t.arco = num(w, "FiringArc", 15) * 3.14159265f / 180; t.canon = num(w, "BarrelLength", 0); t.cargador = std::max(1, (int)num(w, "ClipSize", 1));
        t.sCarga = sinBarra(txt(w, "ChargeSound")); t.sFuego = sinBarra(txt(w, "FireSound")); t.fxFuego = txt(w, "FireFx"); t.grProy = txt(p, "Graphic");
        t.pVel = num(p, "Speed", 1000); t.pAlc = num(p, "Range", 1000); t.pDano = p.count("DamageLow") ? (num(p, "DamageLow", 0) + num(p, "DamageHigh", 0)) / 2 : num(p, "Damage", 0);
        t.pMecha = num(p, "Fuse", 0); t.pRetraso = num(p, "StartDelay", 0); t.enfria = std::max(.01f, num(w, "Cooldown", .01f)); t.retroceso = num(w, "SelfVelocity", 0);
        t.pGiro = num(p, "MaxAdjustRate", 0) * 3.14159265f / 180; t.pOz = num(p, "Thing.OffsetZ", 50); t.pEsc = num(p, "Thing.Scale", 1); t.pEmpuje = num(p, "ImpactVelocity", 0);
        // arma al morir: proyectil con DamageRadius y un efecto SPEED sobre los enemigos de la unidad (Red)
        t.armaMuerte = txt(d.u, "OnDeathWeapon"); t.mRadio = 0;
        auto im = iaArmas.find(t.armaMuerte);
        if (im != iaArmas.end()) { auto pm = iaProys.find(txt(im->second, "Projectile"));
            if (pm != iaProys.end() && sino(pm->second, "AffectsEnemies", true)) { float rad = num(pm->second, "DamageRadius", 0); t.mRadioY = num(pm->second, "DamageRadiusScaleY", 1); t.sMuerte = sinBarra(txt(pm->second, "DetonateSound"));
                for (auto& e : iaEfectos[pm->first]) if (txt(e, "Type") == "SPEED") { t.mRadio = rad; t.mLento = num(e, "Modifier", 1); t.mDura = num(e, "Duration", 0); } } }
        if (salta) {
            t.salta = true; t.vSalto = num(w, "SelfUpwardVelocity", 0); t.modDist = num(w, "DistanceCooldownModifier", 0);
            t.gravedad = num(d.u, "Thing.Gravity", 1024) * num(d.u, "Thing.FallSpeedMultiplier", 1);
            auto it2 = iaArmas.find(txt(d.u, "OnTouchdownWeapon"));
            if (it2 != iaArmas.end()) { auto pt = iaProys.find(txt(it2->second, "Projectile")); if (pt != iaProys.end()) { const Attrs& q = pt->second;
                t.oRadio = num(q, "DamageRadius", 0); t.oRadioY = num(q, "DamageRadiusScaleY", 1); t.oDano = (num(q, "DamageLow", 0) + num(q, "DamageHigh", 0)) / 2;
                t.oEmpuje = num(q, "ImpactVelocity", 0); t.oGr = txt(q, "DetonateGraphic"); t.oSon = sinBarra(txt(q, "DetonateSound")); } }
            auto it3 = iaArmas.find(txt(d.u, "CollisionWeapon"));
            if (it3 != iaArmas.end()) { auto ph = iaProys.find(txt(it3->second, "Projectile")); if (ph != iaProys.end() && sino(ph->second, "AffectsEnemies", true)) {
                t.hRadio = num(ph->second, "DamageRadius", 0); t.hEmpuje = num(ph->second, "ImpactVelocity", 0); t.hEnfria = std::max(.05f, num(it3->second, "Cooldown", .1f)); } }
            nota("IA por datos: %s salta (sube %.0f, gravedad %.0f, cada %.1f s x%.0f de cerca, alcance %.0f); al caer radio %.0f, dano %.1f, empuje %.0f (%s); aparta a %.0f con %.0f\n",
                 uniTipos[k].nom.c_str(), t.vSalto, t.gravedad, t.enfria, t.modDist, t.alcance, t.oRadio, t.oDano, t.oEmpuje, t.oGr.c_str(), t.hRadio, t.hEmpuje);
            { auto ig = fxPorNombre.find(uniTipos[k].gr); nota("  grafico %s (%d imagenes, cadena %s, hija %s), escala %.2f, oz %.0f, vida %.0f\n", uniTipos[k].gr.c_str(), ig == fxPorNombre.end() ? -1 : (int)fxAnims[ig->second].imgs.size(), ig == fxPorNombre.end() ? "-" : fxAnims[ig->second].cadena.c_str(), ig == fxPorNombre.end() ? "-" : fxAnims[ig->second].hija.c_str(), uniTipos[k].esc, uniTipos[k].oz, uniTipos[k].hp); }
            continue;
        }
        nota("IA por datos: %s (vel %.0f, vision %.0f, arma %s: carga %.1f s, alcance %.0f, cargador %d cada %.2f s, proyectil %s %.0f/s, dano %.1f, mecha %.2f; retirada %.0f-%.0f)\n", uniTipos[k].nom.c_str(), t.vel, t.vision,
             d.armas[0].c_str(), t.carga, t.alcance, t.cargador, t.enfria, txt(w, "Projectile").c_str(), t.pVel, t.pDano, t.pMecha, t.retiroDe, t.retiroA);
    }
}
static bool iaUsa(int c) { int t = vivas[c].tipo; return t >= 0 && t < (int)iaTipos.size() && iaTipos[t].usa; }

// estado por unidad (indice de cosa)
struct IaEstado { bool iniciado = false, conObjetivo = false, danada = false; V2 casa{0, 0}, v{0, 0}, ultima{0, 0}; float rumbo = 0, tRumbo = 0, quieta = 0, buf = 1, tVista = 0, retiro = 0, tDisparo = 0, tRecarga = 0, tSonFuego = 0; int disparos = 0; bool vista = false, libre = true; float tCamino = 0, tSalto = 0, tAparta = 0; std::vector<V2> camino; };
static std::unordered_map<int, IaEstado> iaEst;
// proyectiles de enemigos
struct ProyE { V2 p; float ang, vel, falta, dano, giro, oz, esc; std::string gr; bool vivo; float empuje, mecha, espera; const IaTipo* bomba = nullptr; V2 de{0, 0}, a{0, 0}; float t = 0, dura = 0; int vic = -2; };     // vic: la unidad contra la que va (la lanza una aliada); mecha: s de vida (Fuse; 0 = sin); espera: StartDelay
static std::vector<ProyE> proysE;
static float iaReloj = 0;                          // tiempo de combate (lo avanza proysPaso)
static float redLento = 1, redLentoT = 0;          // efecto SPEED del arma al morir del Speeder sobre Red

static bool lineaLibre(V2 a, V2 b) {                // sin obstaculos de choque entre a y b (muestras cada 40)
    float dx = b.x - a.x, dy = b.y - a.y, L = sqrtf(dx * dx + dy * dy); int n = (int)(L / 40);
    for (int i = 1; i < n; i++) { V2 q{a.x + dx * i / n, a.y + dy * i / n}; V2 e = empuje(q); if (e.x * e.x + e.y * e.y > 4) return false; }
    return true;
}
static float difAng(float a, float b) { float d = a - b; while (d > 3.14159265f) d -= 6.2831853f; while (d < -3.14159265f) d += 6.2831853f; return d; }
static void giraHacia(float& ang, float meta, float vel, float dt) { float d = difAng(meta, ang), g = vel * dt; ang += fabsf(d) <= g ? d : (d > 0 ? g : -g); ang = difAng(ang, 0); }

// camino (PATHFIND sin linea libre): busqueda en anchura por una rejilla de celdas de 32 alrededor de la unidad;
// una celda esta libre si los obstaculos no empujan su centro. Devuelve los puntos de 'de' a 'a' (vacio si no hay)
static std::vector<V2> iaCamino(V2 de, V2 a) {
    const int R = 36, N = 2 * R + 1; const float C = 32;              // ventana de 73x73 celdas (~2300 de lado)
    static std::vector<signed char> libre; static std::vector<short> desde; libre.assign(N * N, -1); desde.assign(N * N, -1);
    auto centro = [&](int i) { return V2{de.x + (i % N - R) * C, de.y + (i / N - R) * C}; };
    auto esLibre = [&](int i) { if (libre[i] < 0) { V2 e = empuje(centro(i)); libre[i] = e.x * e.x + e.y * e.y <= 4; } return libre[i] == 1; };
    int ini = R * N + R, fx = R + (int)lroundf((a.x - de.x) / C), fy = R + (int)lroundf((a.y - de.y) / C);
    if (fx < 0 || fy < 0 || fx >= N || fy >= N) return {};
    int fin = fy * N + fx; static std::vector<int> cola; cola.clear(); cola.push_back(ini); desde[ini] = (short)ini;
    for (size_t q = 0; q < cola.size(); q++) { int i = cola[q]; if (i == fin) break; int x = i % N, y = i / N;
        static const int dx[8] = {1, -1, 0, 0, 1, 1, -1, -1}, dy[8] = {0, 0, 1, -1, 1, -1, 1, -1};
        for (int k = 0; k < 8; k++) { int nx = x + dx[k], ny = y + dy[k]; if (nx < 0 || ny < 0 || nx >= N || ny >= N) continue; int j = ny * N + nx;
            if (desde[j] >= 0 || !esLibre(j)) continue;
            if (k >= 4 && (!esLibre(y * N + nx) || !esLibre(ny * N + x))) continue;         // en diagonal, sin cortar esquinas
            desde[j] = (short)i; cola.push_back(j); } }
    if (desde[fin] < 0) return {};
    std::vector<V2> r; for (int i = fin; i != ini; i = desde[i]) r.push_back(centro(i)); std::reverse(r.begin(), r.end()); return r;
}
// golpe de zona sobre Red: dano (menos hacia el borde), empujon y, si el arma lo dice, un momento sin poder andar
static void zonaDana(const IaTipo& t, V2 en, const char* quien) {
    if (!t.grDet.empty()) fxPonEn(t.grDet, en.x, en.y); if (!t.sDet.empty()) suenaEn(t.sDet.c_str(), en.x, en.y);
    float dx = oidoRed.x - en.x, dy = oidoRed.y - en.y, r = t.radio + RED_RADIO, d = sqrtf(dx * dx + dy / std::max(t.radioY, .01f) * dy / std::max(t.radioY, .01f)); if (d > r) return;
    float k = 1 + (t.borde - 1) * d / r, L = std::max(1.f, sqrtf(dx * dx + dy * dy)); danaRed(t.pDano * k); redEmpuje.x += dx / L * std::min(t.pEmpuje, 2500.f) * k; redEmpuje.y += dy / L * std::min(t.pEmpuje, 2500.f) * k;      // APROXIMADO: el empujon, con tope
    if (t.aturdeRed > 0) { redLento = 0; redLentoT = t.aturdeRed; } apunta("  combate: %s da a Red en zona (%.1f)\n", quien, t.pDano * k);
}
// Priest y Shielder: su objetivo son los suyos, no Red
static void iaApoyo(int c, float dt) {
    Viva& w = vivas[c]; const IaTipo& t = iaTipos[w.tipo]; IaEstado& s = iaEst[c]; if (w.aturde > 0 || !w.iaAtaca) return; V2 yo{cosas[c].x, cosas[c].y};
    if (t.modo == IaTipo::CURA) {        // a todos los que tenga cerca y no esten enteros; un pulso cada Cooldown, como mucho uno por fotograma de 1/60
        bool alguno = false; PARA_VIVOS(size_t, k) if ((int)k != c && uniViva((int)k) && vivas[k].tipo != w.tipo) { float dx = cosas[k].x - yo.x, dy = (cosas[k].y - yo.y) / std::max(t.radioY, .01f), m = uniTipos[vivas[k].tipo].hp;
            if (dx * dx + dy * dy < t.radio * t.radio && vivas[k].vida < m) { vivas[k].vida = std::min(m, vivas[k].vida + t.cura * dt / std::max(t.enfria, 1 / 60.f)); alguno = true; } }
        { static float t0 = -9; if (alguno) { if (iaReloj - t0 > 2) apunta("  combate: Priest cura a los suyos\n"); t0 = iaReloj; } }
        if (alguno && !t.fxFuego.empty() && iaReloj - s.tSonFuego > 1) { s.tSonFuego = iaReloj; fxPon(t.fxFuego, c, uniTipos[w.tipo].esc, uniTipos[w.tipo].oz); if (!t.sFuego.empty()) suenaEn(t.sFuego.c_str(), yo.x, yo.y); }
        return; }
    int mejor = -1; float md = t.alcance; PARA_VIVOS(size_t, k) if ((int)k != c && uniViva((int)k)) { int q = vivas[k].tipo; if (q < (int)iaTipos.size() && iaTipos[q].usa && iaTipos[q].modo == IaTipo::RAYO) continue;
        float dx = cosas[k].x - yo.x, dy = cosas[k].y - yo.y, d = sqrtf(dx * dx + dy * dy); if (d < md && lineaLibre(yo, {cosas[k].x, cosas[k].y})) { md = d; mejor = (int)k; } }
    if (mejor < 0) { w.t = 0; return; } giraHacia(w.ang, atan2f(-(cosas[mejor].y - yo.y), cosas[mejor].x - yo.x), t.giro, dt); w.t += dt; if (w.t < t.carga) return;
    { static float t0 = -9; if (iaReloj - t0 > 2) apunta("  combate: Shielder protege a %s (%u)\n", cosas[mejor].nombre.c_str(), cosas[mejor].id); t0 = iaReloj; } escudo[mejor] = .15f; rayos.push_back({yo, {cosas[mejor].x, cosas[mejor].y}, 1.f});
}
static void iaDatos(int c, float dt, V2 red) {
    Viva& w = vivas[c]; const IaTipo& t = iaTipos[w.tipo]; IaEstado& s = iaEst[c]; w.anda = false;
    V2 yo{cosas[c].x, cosas[c].y};
    // su sitio (para la atadura de RANDOM): donde esta al empezar; se renueva si un guion la ha llevado a otra parte (Teleport, Move)
    if (s.iniciado && (fabsf(yo.x - s.ultima.x) + fabsf(yo.y - s.ultima.y) > 300)) s.iniciado = false;
    if (!s.iniciado) { s.iniciado = true; s.casa = yo; s.rumbo = w.ang; s.tRumbo = azarEntre(t.giroMin, t.giroMax); }
    s.ultima = yo;
    if (w.aturde > 0) { s.v = {0, 0}; return; }
    V2 obj = hayCebo ? cebo : red;
    float dx = obj.x - yo.x, dy = obj.y - yo.y, d = sqrtf(dx * dx + dy * dy);
    // vista: comprobar la linea cada 0,25 s
    if ((s.tVista -= dt) <= 0) { s.tVista = .25f; s.libre = lineaLibre(yo, obj); s.vista = !t.requiereVista || s.libre; }        // libre: sin paredes en medio (para el camino); vista: lo que pide RequiresLoS
    if (w.golpe > 0) s.danada = true;
    if (!w.iaMira || (redOculta > 0 && !hayCebo)) s.conObjetivo = false;      // con Mask() (STEALTH) pierde a Red
    else if (!s.conObjetivo) {
        if (d < (s.danada ? t.visionDanada : t.vision) && s.vista) { s.conObjetivo = true; s.quieta = t.quietoAlVer; s.buf = azarEntre(t.bufMin, t.bufMax); if (!t.sVer.empty() && t.sVer != "null") suenaEn(t.sVer.c_str(), yo.x, yo.y); }
    } else if (d > t.maxDist) s.conObjetivo = false;
    if (s.quieta > 0) { s.quieta -= dt; giraHacia(w.ang, atan2f(-dy, dx), t.giro, dt); return; }       // se para un momento al ver a Red
    bool apoyo = t.modo == IaTipo::CURA || t.modo == IaTipo::RAYO; if (apoyo) iaApoyo(c, dt);
    // ataque: cargar (sin moverse), disparar, recargar
    V2 quiere{0, 0}; float velMax = t.vel;
    if (!apoyo) w.t += dt;
    if (t.salta) {
        // en el aire: sube y cae; al tocar el suelo, la onda (OnTouchdownWeapon) y la espera hasta el siguiente salto,
        // mas larga cuanto mas cerca esta el objetivo (DistanceCooldownModifier: hasta xN a 100 o menos)
        w.fase = w.aire ? FUEGO : QUIETA;          // en el aire, el cuerpo con el grafico del arma de salto (DemolisherDown; fx.cpp lo cambia en la fase de fuego)
        if (w.aire) { w.vz -= t.gravedad * dt; w.z += w.vz * dt;
            if (w.z <= 0) { w.z = 0; w.vz = 0; w.aire = false;
                if (!t.oGr.empty() && t.oGr != "null") fxPonEn(t.oGr, yo.x, yo.y);
                if (!t.oSon.empty() && t.oSon != "null") suenaEn(t.oSon.c_str(), yo.x, yo.y);
                float rx = red.x - yo.x, ry = (red.y - yo.y) / std::max(t.oRadioY, .01f), rr = t.oRadio + RED_RADIO;
                if (t.oRadio > 0 && rx * rx + ry * ry < rr * rr) { danaRed(t.oDano); float L = std::max(1.f, sqrtf((red.x - yo.x) * (red.x - yo.x) + (red.y - yo.y) * (red.y - yo.y)));
                    redEmpuje.x += (red.x - yo.x) / L * t.oEmpuje; redEmpuje.y += (red.y - yo.y) / L * t.oEmpuje; apunta("  combate: %s cae junto a Red (%.1f)\n", cosas[c].nombre.c_str(), t.oDano); }
                float cerca = d > 1 ? std::min(1.f, std::max(0.f, 10000 / (d * d))) : 1;
                s.tSalto = t.enfria * (t.modDist > 0 ? 1 + (t.modDist - 1) * cerca : 1); } }
        else if ((s.tSalto -= dt) <= 0 && s.conObjetivo && w.iaAtaca && d <= t.alcance) { w.aire = true; w.vz = t.vSalto; apunta("  combate: %s salta (Red a %.0f)\n", cosas[c].nombre.c_str(), d); }
        // aparta a Red si la toca (CollisionWeapon), en el suelo
        if (t.hRadio > 0 && !w.aire && (s.tAparta -= dt) <= 0 && d < t.hRadio + RED_RADIO) { s.tAparta = t.hEnfria; redEmpuje.x += dx / std::max(d, 1.f) * t.hEmpuje; redEmpuje.y += dy / std::max(d, 1.f) * t.hEmpuje; }
    } else {
    if (w.fase == CARGA) { giraHacia(w.ang, atan2f(-dy, dx), t.giro, dt);
        if (w.t >= t.carga) { w.fase = FUEGO; w.t = 0; s.disparos = 0; s.tDisparo = 0; if (!t.fxFuego.empty()) fxPon(t.fxFuego, c, uniTipos[w.tipo].esc, uniTipos[w.tipo].oz); } }
    if (w.fase == FUEGO) {          // el cargador entero, un disparo cada Cooldown, apuntando mientras (AimWhileCompletingAttack)
        giraHacia(w.ang, atan2f(-dy, dx), t.giro, dt);
        for (s.tDisparo -= dt; s.tDisparo <= 0 && s.disparos < t.cargador; s.tDisparo += t.enfria) {
            float a = w.ang; V2 boca{yo.x + cosf(a) * t.canon, yo.y - sinf(a) * t.canon}; s.disparos++;
            ProyE q{boca, a, t.pVel, t.pAlc, t.pDano, t.pGiro, t.pOz, t.pEsc, t.grProy, true, t.pEmpuje, t.pMecha, t.pRetraso};
            if (t.modo == IaTipo::LOB) { q.bomba = &t; q.de = yo; q.a = obj; q.dura = std::max(.6f, d / 900); }         // APROXIMADO: cuanto tarda el arco en caer
            if (t.modo == IaTipo::AREA) { q.bomba = &t; q.de = q.a = boca; q.dura = std::max(.05f, t.pRetraso); }
            proysE.push_back(q);
            // APROXIMADO: un sonido de disparo cada 0,2 s como mucho (FMOD limita las instancias de cada evento; 20 disparos seguidos llenaban las voces)
            if (!t.sFuego.empty() && iaReloj - s.tSonFuego >= .2f) { s.tSonFuego = iaReloj; suenaEn(t.sFuego.c_str(), yo.x, yo.y); }
            s.v.x += cosf(a) * t.retroceso; s.v.y -= sinf(a) * t.retroceso;          // SelfVelocity (el Popper retrocede al disparar)
        }
        if (s.disparos >= t.cargador && w.t >= .3f) { w.fase = RECARGA; w.t = 0; s.tRecarga = azarEntre(t.recargaMin, t.recargaMax); } }
    else if (w.fase == RECARGA) { if (w.t >= s.tRecarga) { w.fase = QUIETA; w.t = 0; s.buf = azarEntre(t.bufMin, t.bufMax); } }
    }
    bool atacando = !t.salta && (w.fase == CARGA || w.fase == FUEGO);
    if (!apoyo && s.conObjetivo && w.iaAtaca && w.fase == QUIETA && s.vista && d <= t.alcance * s.buf && fabsf(difAng(atan2f(-dy, dx), w.ang)) < t.arco) {
        w.fase = CARGA; w.t = 0; if (!t.sCarga.empty()) suenaEn(t.sCarga.c_str(), yo.x, yo.y); atacando = true; }
    // movimiento: retirarse si Red se acerca demasiado (RANDOM con Retreat*); al atacar se para salvo que pueda atacar moviendose o retirandose
    if (s.conObjetivo && t.retiroDe > 0 && s.retiro <= 0 && d < t.retiroDe) s.retiro = t.retiroDura;
    if (s.retiro > 0 && ((s.retiro -= dt) <= 0 || d > t.retiroA)) s.retiro = 0;
    bool para = atacando && t.paraAlAtacar && !t.ataMoviendo && !(s.retiro > 0 && t.ataRetirando);
    if (w.iaAnda && s.retiro > 0 && !para) { quiere = {-dx / std::max(d, 1.f), -dy / std::max(d, 1.f)}; }
    else if (w.iaAnda && !para) {
        if (s.conObjetivo && t.rodea) {          // CIRCLE: si esta lejos se acerca, si esta muy cerca se aparta y si no, gira alrededor (cada unidad en su sentido)
            float ux = dx / std::max(d, 1.f), uy = dy / std::max(d, 1.f), g = c & 1 ? 1.f : -1.f, k = d > t.rodeaA * 1.15f ? 1.f : d < t.rodeaDe ? -1.f : 0; if (k > 0 && !s.libre) g *= 2;
            float lx = -uy * g, ly = ux * g, qx = ux * k + lx * (k ? .5f : 1), qy = uy * k + ly * (k ? .5f : 1), L = std::max(.01f, sqrtf(qx * qx + qy * qy)); quiere = {qx / L, qy / L};
        } else if (s.conObjetivo && t.tienePath && t.modo != IaTipo::RAYO) {
            if (d > t.exito) { float a = atan2f(dy, dx);
                // si la linea recta esta tapada, sigue un camino por la rejilla (se rehace cada 0,5 s): va al punto mas lejano del camino que se ve
                if (!s.libre) { if ((s.tCamino -= dt) <= 0) { s.tCamino = .5f; s.camino = iaCamino(yo, obj); }
                    if (!s.camino.empty()) { V2 m = s.camino[0]; for (size_t k = std::min<size_t>(s.camino.size(), 12); k-- > 0;) if (lineaLibre(yo, s.camino[k])) { m = s.camino[k]; break; }
                        a = atan2f(m.y - yo.y, m.x - yo.x); } }
                else s.camino.clear();
                quiere = {cosf(a), sinf(a)}; }
        } else if (t.tieneRandom) {
            if ((s.tRumbo -= dt) <= 0) { s.tRumbo = azarEntre(t.giroMin, t.giroMax); s.rumbo = azarEntre(0, 6.2831853f); }
            float hx = s.casa.x - yo.x, hy = s.casa.y - yo.y;
            if (t.atadura > 0 && hx * hx + hy * hy > t.atadura * t.atadura) s.rumbo = atan2f(hy, hx);       // vuelve hacia su sitio
            quiere = {cosf(s.rumbo), sinf(s.rumbo)}; velMax = t.vel * t.fraccion;
        }
    }
    // aceleracion hacia la velocidad que quiere
    V2 meta{quiere.x * velMax, quiere.y * velMax}; float ax = meta.x - s.v.x, ay = meta.y - s.v.y, al = sqrtf(ax * ax + ay * ay), paso = t.acel * dt;
    if (al > paso) { ax *= paso / al; ay *= paso / al; } s.v.x += ax; s.v.y += ay;
    float sp = sqrtf(s.v.x * s.v.x + s.v.y * s.v.y);
    if (sp > 1) {
        V2 np = mueve(yo, {s.v.x * dt, s.v.y * dt}); cosas[c].x = np.x; cosas[c].y = np.y; w.anda = sp > 20; yo = np;
        if (!atacando) giraHacia(w.ang, s.conObjetivo ? atan2f(-dy, dx) : atan2f(-s.v.y, s.v.x), t.giro, dt);
    } else if (s.conObjetivo) giraHacia(w.ang, atan2f(-dy, dx), t.giro, dt);
    s.ultima = yo;
}
static void iaMuere(int c) {           // arma al morir: area que ralentiza a Red (si esta dentro)
    if (!iaUsa(c)) return; const IaTipo& t = iaTipos[vivas[c].tipo]; iaEst.erase(c);
    if (t.mRadio <= 0) return;
    if (!t.sMuerte.empty()) suenaEn(t.sMuerte.c_str(), cosas[c].x, cosas[c].y);
    float dx = oidoRed.x - cosas[c].x, dy = (oidoRed.y - cosas[c].y) / std::max(t.mRadioY, .01f);
    if (dx * dx + dy * dy < t.mRadio * t.mRadio && t.mDura > 0) { redLento = t.mLento; redLentoT = t.mDura; apunta("  combate: %s ralentiza a Red (x%.2f, %.0f s)\n", cosas[c].nombre.c_str(), t.mLento, t.mDura); }
}
static void proysPaso(float dt, V2 redDe) {
    iaReloj += dt; for (auto& e : escudo) if (e.second > 0) e.second -= dt;
    if (redLentoT > 0 && (redLentoT -= dt) <= 0) redLento = 1;
    const V2 oiR = oidoRed; V2 emP = redEmpuje; bool deAliada = false;
    for (size_t iq = 0; iq < proysE.size(); iq++) if (proysE[iq].vivo) { ProyE& q = proysE[iq]; V2 red = redDe; if (deAliada) { oidoRed = oiR; redEmpuje = emP; deAliada = false; } victima = -2;
        if (q.vic >= 0) { if (!uniViva(q.vic)) { q.vivo = false; continue; } red = {cosas[q.vic].x, cosas[q.vic].y}; emP = redEmpuje; victima = q.vic; oidoRed = red; deAliada = true; }
        if (q.bomba) { q.t += dt; float k = std::min(1.f, q.t / q.dura); q.p = {q.de.x + (q.a.x - q.de.x) * k, q.de.y + (q.a.y - q.de.y) * k}; q.oz = 4 * k * (1 - k) * 260 * std::min(1.f, q.dura); if (k >= 1) { q.vivo = false; zonaDana(*q.bomba, q.a, q.bomba->modo == IaTipo::LOB ? "una bomba" : "un golpe"); } continue; }
        if (q.espera > 0) { q.espera -= dt; continue; }
        if (q.mecha > 0 && (q.mecha -= dt) <= 0) { q.vivo = false; continue; }
        float dx = red.x - q.p.x, dy = red.y - q.p.y; giraHacia(q.ang, atan2f(-dy, dx), q.giro, dt);
        float st = q.vel * dt; q.p.x += cosf(q.ang) * st; q.p.y -= sinf(q.ang) * st; q.falta -= st;
        float ex = red.x - q.p.x, ey = red.y - q.p.y;
        if (ex * ex + ey * ey < (RED_RADIO + 16) * (RED_RADIO + 16)) { q.vivo = false; danaRed(q.dano); redEmpuje.x += cosf(q.ang) * q.empuje; redEmpuje.y -= sinf(q.ang) * q.empuje; apunta("  combate: proyectil enemigo da a Red (%.1f)\n", q.dano); }
        else if (q.falta <= 0) q.vivo = false;
        else { V2 e = empuje(q.p); if (e.x * e.x + e.y * e.y > 4) q.vivo = false; }          // choca con la pared
    }
    victima = -2; if (deAliada) { oidoRed = oiR; redEmpuje = emP; }
    proysE.erase(std::remove_if(proysE.begin(), proysE.end(), [](const ProyE& q) { return !q.vivo; }), proysE.end());
}
