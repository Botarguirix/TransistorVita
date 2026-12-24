// Jefes. Sybil (Units/Berserker.xml): Berserker, Berserker2 y Berserker3 persiguen a Red y se lanzan con un tajo; Berserker4 se arrastra herida.
// Los numeros salen de IA4.txt (ia.py); como se combinan esta escrito para el port a partir de ellos y de como se ve el juego.
// Se incluye en combate.cpp, detras de iadatos.cpp.
struct JefeE { bool ini = false; int est = 0, tajos = 0; float t = 0, rec = 0, tCam = 0, esq = 0; bool dio = false; V2 v{0, 0}, dir{0, 0}, esqV{0, 0}; std::vector<V2> cam; std::set<int> rotos; };
static std::unordered_map<int, JefeE> jefes; static int tajosG = 0, esquivasG = 0, tirosVistos = 0;
enum { J_LIBRE, J_CARGA, J_TAJO, J_ESPERA };
static const float TAJO_DURA = .3f, TAJO_LARGO = 700;       // APROXIMADO: SelfVelocity 60000 (con su Grip) son unos 700 de recorrido; con menos, en proporcion a la raiz
static bool esSybil(int t) { return t >= 0 && uniTipos[t].nom.compare(0, 9, "Berserker") == 0; }
// cambia el cuerpo de la unidad (los de Sybil son videos): quita el que lleva y pone otro
static void cuerpo(int c, const std::string& n) {
    if (n.empty() || !fxTiene(n)) return;
    for (size_t i = 0; i < fxVivas.size(); i++) if (fxVivas[i].cosa == c && fxAnims[fxVivas[i].a].vid >= 0) { fxVivas.erase(fxVivas.begin() + i); i--; }
    const UniTipo& u = uniTipos[vivas[c].tipo]; fxPon(n, c, u.esc, u.oz);
}
// OnSpawnWeapon (Berserker2: 7 huevos de Priest; Berserker3: 2 de Shielder; Berserker4: 8 vacios): caen alrededor
static void lanzaHuevos(int c) {
    const UniTipo& u = uniTipos[vivas[c].tipo]; auto iu = iaUnis.find(u.nom); if (iu == iaUnis.end()) return;
    auto iw = iaArmas.find(txt(iu->second.u, "OnSpawnWeapon")); if (iw == iaArmas.end()) return; auto ip = iaProys.find(txt(iw->second, "Projectile")); if (ip == iaProys.end()) return;
    std::string hn = txt(ip->second, "SpawnOnDetonate"); int h = -1; for (size_t i = 0; i < huevoTipos.size(); i++) if (huevoTipos[i].nom == hn) h = (int)i; if (h < 0) return;
    int n = (int)num(iw->second, "NumProjectiles", 1); float v = num(ip->second, "SpawnVelocity", 0), dv = num(ip->second, "SpawnVelocityVariance", 0);
    for (int i = 0; i < n; i++) {
        float a = azarEntre(0, 6.2831853f), d = (v + azarEntre(-dv, dv)) / 15;          // APROXIMADO: hasta donde llegan
        V2 p{cosas[c].x, cosas[c].y}; for (float r = 0; r < d; r += 24) p = mueve(p, {cosf(a) * 24, -sinf(a) * 24});
        int e = nuevaCosa(hn, {}, p.x, p.y, 2); if (e < 0) return; anotaVivo(e); Viva& w = vivas[e]; w.huevo = h; w.nace = huevoTipos[h].tNace; w.aire = true; w.vz = azarEntre(500, 900);
        fxPon(huevoTipos[h].grSale.empty() ? huevoTipos[h].gr : huevoTipos[h].grSale, e);
    }
    apunta("  combate: %s suelta %d %s\n", u.nom.c_str(), n, hn.c_str());
}
// OnWeaponCharging / OnWeaponFired de un arma enemiga: solo los disparos de guion que la nombran
static void disparaArma(const char* tipo, const std::string& arma, int c) { for (auto& d : disp) if (d.tipo == tipo && std::find(d.nombres.begin(), d.nombres.end(), arma) != d.nombres.end()) lanzaD(d, cosas[c].id); }
static void danaObstaculo(int k, float d) { vivas[k].vida -= d; vivas[k].golpe = .15f; const ObsT& o = obsTipos[vivas[k].obs]; if (!o.golpe.empty()) fxPonEn(o.golpe, cosas[k].x, cosas[k].y); if (vivas[k].vida <= 0) rompe(k); }
static void sybil(int c, float dt, V2 red) {
    Viva& w = vivas[c]; const UniTipo& u = uniTipos[w.tipo]; JefeE& e = jefes[c]; w.anda = false; V2 yo{cosas[c].x, cosas[c].y};
    auto iu = iaUnis.find(u.nom); if (iu == iaUnis.end() || iu->second.armas.empty()) return; const Attrs& U = iu->second.u; const Attrs& W = iaArmas[iu->second.armas[0]];
    V2 obj = hayCebo ? cebo : red; float dx = obj.x - yo.x, dy = obj.y - yo.y, d = std::max(1.f, hypotf(dx, dy)), hacia = atan2f(-dy, dx), vel = num(U, "Speed", 390);
    if (u.nom == "Berserker4") { if (d < 9999 && w.aturde <= 0) { V2 q = mueve(yo, {-dx / d * vel * dt, -dy / d * vel * dt}); cosas[c].x = q.x; cosas[c].y = q.y; } return; }      // RetreatFromUnit _PlayerUnit
    const Attrs& P = iaProys[txt(W, "Projectile")];
    if (!e.ini) { e.ini = true; if (sino(W, "ReloadOnCreation", false)) e.rec = num(W, "ReloadTime", 0) * .5f; }
    if (w.aturde > 0) { e.v = {0, 0}; return; }
    bool ve = w.iaMira && (hayCebo || redOculta <= 0); float alcance = num(W, "WeaponRange", 500), enfria = num(W, "Cooldown", 1); e.t += dt; if (e.rec > 0) e.rec -= dt; if (e.esq > 0) e.esq -= dt;
    // OnFiredAtWeapon (BerserkerDodge): si Red le dispara y esta libre, se aparta de lado
    if (tirosVistos != tirosRed) { tirosVistos = tirosRed; if (e.est == J_LIBRE && w.iaAnda && e.esq <= 0 && ve && fase_ejecuta == 0 && d < 900) {
        auto& D = iaArmas[txt(U, "OnFiredAtWeapon")]; float s = num(D, "SelfVelocity", 0) * (rand() & 1 ? 1 : -1); e.esqV = {-dy / d * s, dx / d * s}; e.esq = std::max(1.2f, num(D, "Cooldown", .2f));      // APROXIMADO: no mas de una cada 1,2 s
        std::string so = sinBarra(txt(D, "FireSound")); if (!so.empty()) suenaEn(so.c_str(), yo.x, yo.y); esquivasG++; } }
    if (hypotf(e.esqV.x, e.esqV.y) > 40) { V2 q = mueve(yo, {e.esqV.x * dt, e.esqV.y * dt}); cosas[c].x = q.x; cosas[c].y = q.y; yo = q; float k = expf(-num(U, "Thing.Grip", 5) * dt); e.esqV.x *= k; e.esqV.y *= k; }
    auto empieza = [&](int est) { e.est = est; e.t = 0; };
    switch (e.est) {
    case J_LIBRE: {
        if (!ve) { e.v = {0, 0}; return; } giraHacia(w.ang, hacia, 12.6f, dt);
        if (w.iaAtaca && e.rec <= 0 && d <= alcance) { empieza(J_CARGA); e.tajos = 0; cuerpo(c, txt(W, "ChargeGraphic")); suenaEn(sinBarra(txt(W, "ChargeSound")).c_str(), yo.x, yo.y); disparaArma("OnWeaponCharging", iu->second.armas[0], c); return; }
        V2 q{0, 0}; if (w.iaAnda && d > 350) { V2 m = obj;      // SuccessDistance 350
            if (!lineaLibre(yo, obj)) { if ((e.tCam -= dt) <= 0) { e.tCam = .5f; e.cam = iaCamino(yo, obj); } for (size_t k = std::min<size_t>(e.cam.size(), 12); k-- > 0;) if (lineaLibre(yo, e.cam[k])) { m = e.cam[k]; break; } }
            float L = std::max(1.f, hypotf(m.x - yo.x, m.y - yo.y)); q = {(m.x - yo.x) / L * vel, (m.y - yo.y) / L * vel}; }
        float ax = q.x - e.v.x, ay = q.y - e.v.y, al = hypotf(ax, ay), ps = std::max(300.f, num(U, "Acceleration", 100)) * dt; if (al > ps) { ax *= ps / al; ay *= ps / al; } e.v.x += ax; e.v.y += ay;      // APROXIMADO: aceleracion 300 como poco
        V2 n = mueve(yo, {e.v.x * dt, e.v.y * dt}); cosas[c].x = n.x; cosas[c].y = n.y; w.anda = hypotf(e.v.x, e.v.y) > 20; break; }
    case J_CARGA: giraHacia(w.ang, hacia, 12.6f, dt); if (e.t < num(W, "ChargeTime", 1.5f)) break;
        e.dir = {cosf(w.ang), -sinf(w.ang)}; /* fallthrough */
    tajo:
        empieza(J_TAJO); e.dio = false; e.rotos.clear(); e.tajos++; tajosG++; e.v = {0, 0}; cuerpo(c, txt(W, "Graphic")); suenaEn(sinBarra(txt(W, "FireSound")).c_str(), yo.x, yo.y); disparaArma("OnWeaponFired", iu->second.armas[0], c); break;
    case J_TAJO: {
        float largo = TAJO_LARGO * sqrtf(num(W, "SelfVelocity", 60000) / 60000), arco = num(P, "ArcSize", 60) / 2 * 3.14159265f / 180, alc = num(P, "Range", 260), dano = azarEntre(num(P, "DamageLow", 15), num(P, "DamageHigh", 20));
        PARA_VIVOS(int, k) if (obsViva(k) && !e.rotos.count(k)) { float ox = cosas[k].x - yo.x, oy = cosas[k].y - yo.y, a = ox * e.dir.x + oy * e.dir.y, l = fabsf(ox * e.dir.y - oy * e.dir.x);
            if (a > -60 && a < 160 && l < 70 + obsTipos[vivas[k].obs].radio) { e.rotos.insert(k); danaObstaculo(k, dano * num(W, "ObstacleDamageMultiplier", 1)); } }
        float st = largo * std::min(dt, TAJO_DURA) / TAJO_DURA; for (float r = 0; r < st; r += 24) { float s = std::min(24.f, st - r); yo = mueve(yo, {e.dir.x * s, e.dir.y * s}); } cosas[c].x = yo.x; cosas[c].y = yo.y;
        float rx = red.x - yo.x, ry = red.y - yo.y, rd = hypotf(rx, ry); bool delante = rx * e.dir.x + ry * e.dir.y > cosf(arco) * rd;
        if (!e.dio && ((rd < alc && delante) || rd < 90) && lineaLibre(yo, red)) { e.dio = true; danaRed(dano); float em = std::min(2500.f, num(P, "ImpactVelocity", 0)); redEmpuje.x += e.dir.x * em; redEmpuje.y += e.dir.y * em; apunta("  combate: Sybil da a Red (%.1f)\n", dano); }      // APROXIMADO: el empujon, con tope
        if (e.t >= TAJO_DURA) empieza(J_ESPERA); break; }
    case J_ESPERA: {
        bool mas = e.tajos < (int)num(W, "ClipSize", 1); if (mas) { giraHacia(w.ang, hacia, 6.3f, dt); if (e.t < enfria - TAJO_DURA) break; e.dir = {cosf(w.ang), -sinf(w.ang)}; goto tajo; }
        if (e.t < std::max(enfria, num(W, "DisableOwnerForDuration", 0)) - TAJO_DURA) break; empieza(J_LIBRE); e.rec = num(W, "ReloadTime", 3); break; }
    }
}
// Zoner (Units/Zoner.xml), ademas de su IA por datos: si Red lo mira de cerca, la deslumbra (FacedByTargetWeapon ZonerFlash: a 200, cada 6 s; el destello y la foto
// los pone el guion con OnWeaponFired); si Red le dispara, se aparta de lado (OnFiredAtWeapon ZonerDodge, cada 6 s)
struct ZonerE { float foto = 3, esq = 0; int vistos = 0; V2 v{0, 0}; };
static std::unordered_map<int, ZonerE> zoners; static int fotosG = 0;
static bool esZoner(int t) { return t >= 0 && uniTipos[t].nom.compare(0, 5, "Zoner") == 0; }
static void zoner(int c, float dt, V2 red) {
    auto n = zoners.emplace(c, ZonerE()); ZonerE& e = n.first->second; if (n.second) e.vistos = tirosRed;
    Viva& w = vivas[c]; V2 yo{cosas[c].x, cosas[c].y}; float dx = red.x - yo.x, dy = red.y - yo.y, d = std::max(1.f, hypotf(dx, dy)); if (e.foto > 0) e.foto -= dt; if (e.esq > 0) e.esq -= dt;
    bool ve = w.iaMira && w.iaAtaca && redOculta <= 0 && fase_ejecuta == 0;
    if (ve && e.foto <= 0 && d < num(iaArmas["ZonerFlash"], "WeaponRange", 200) && fabsf(difAng(atan2f(dy, -dx), redAng)) < .6f && lineaLibre(yo, red)) {
        e.foto = num(iaArmas["ZonerFlash"], "ReloadTimeMin", 6); fotosG++; const UniTipo& u = uniTipos[w.tipo]; fxPon("ZonerFlashFlare", c, u.esc, u.oz);
        suenaEn("SFX/Enemy Sounds/Zoner/ZonerFlashBang", yo.x, yo.y); apunta("  combate: un Zoner deslumbra a Red\n"); disparaArma("OnWeaponFired", "ZonerFlash", c); }
    if (e.vistos != tirosRed) { e.vistos = tirosRed; float tx = cosf(redAng), ty = -sinf(redAng); bool aMi = (-dx * tx - dy * ty) > .9f * d;
        if (ve && w.iaAnda && e.esq <= 0 && d < 800 && aMi) { const Attrs& D = iaArmas["ZonerDodge"]; float s = num(D, "SelfVelocity", 1200) * (rand() & 1 ? 1 : -1); e.v = {-dy / d * s, dx / d * s}; e.esq = num(D, "CooldownMin", 6); esquivasG++; suenaEn("SFX/Enemy Sounds/Zoner/ZonerAttacking", yo.x, yo.y); } }
    if (hypotf(e.v.x, e.v.y) > 40) { V2 q = mueve(yo, {e.v.x * dt, e.v.y * dt}); cosas[c].x = q.x; cosas[c].y = q.y; float k = expf(-num(iaUnis[uniTipos[w.tipo].nom].u, "Thing.Grip", 5) * dt); e.v.x *= k; e.v.y *= k; }
}
// Gancho del Demolisher (FacedByTargetWeapon DemolisherHook): si Red lo mira, le lanza un rayo que la persigue y, al darle, la trae a su lado sin hacerle dano,
// aunque haya un foso en medio. Lo llevan los que dice el guion y, desde ReturnToWelcome01, todos (APROXIMADO: en los datos es de su nivel 3)
struct GanchoE { float falta = 1; bool vuela = false, tira = false; V2 p{0, 0}; float t = 0, traza = 0; };
static std::unordered_map<int, GanchoE> ganchos; static int ganchosG = 0;
static bool llevaGancho(int c) {
    if (uniTipos[vivas[c].tipo].nom.compare(0, 10, "Demolisher")) return false; auto g = ganchoDe.find(c); if (g != ganchoDe.end()) return g->second;
    return mapaActual == "ReturnToWelcome01" || mapaActual == "Fairview01" || mapaActual == "Showdown01";
}
static void gancho(int c, float dt, V2 red) {
    if (!llevaGancho(c)) return; GanchoE& e = ganchos[c]; Viva& w = vivas[c]; V2 yo{cosas[c].x, cosas[c].y}; const Attrs& W = iaArmas["DemolisherHook"]; const Attrs& P = iaProys["DemolisherHook"];
    if (e.vuela) {
        float dx = red.x - e.p.x, dy = red.y - e.p.y, d = std::max(1.f, hypotf(dx, dy)), st = num(P, "Speed", 2000) * dt; e.t += dt;
        if ((e.traza -= dt) <= 0) { e.traza = .03f; fxPonEn("HookTrail", e.p.x, e.p.y, num(P, "Thing.Scale", 1.5f), num(P, "Thing.OffsetZ", 75)); }
        if (d <= st + RED_RADIO) { e.vuela = false; e.tira = true; e.t = 0; ganchosG++; apunta("  combate: el gancho de %s (%u) alcanza a Red\n", cosas[c].nombre.c_str(), cosas[c].id); if (trasDanoF) trasDanoF(-1, redVida / RED_VIDA, "DemolisherHook"); }
        else { e.p.x += dx / d * st; e.p.y += dy / d * st; if (e.t * num(P, "Speed", 2000) > num(P, "Range", 2000)) e.vuela = false; }
        return;
    }
    if (e.tira) {      // VacuumStrength 22000. APROXIMADO: 1400 por segundo hasta quedar a 140
        float dx = yo.x - red.x, dy = yo.y - red.y, d = std::max(1.f, hypotf(dx, dy)), st = 1400 * dt; e.t += dt; if ((e.traza -= dt) <= 0) { e.traza = .03f; fxPonEn("HookTrail", red.x, red.y, 1, 75); }
        if (d > 140 && e.t < 1.5f) { st = std::min(st, d - 139); G.red->x += dx / d * st; G.red->y += dy / d * st; } else e.tira = false;
        return;
    }
    if (e.falta > 0) e.falta -= dt;
    if (e.falta > 0 || !w.iaMira || !w.iaAtaca || w.aire || w.aturde > 0 || redOculta > 0 || hayCebo || fase_ejecuta) return;
    float dx = red.x - yo.x, dy = red.y - yo.y, d = std::max(1.f, hypotf(dx, dy)); if (d < 250 || d > 1000 || fabsf(difAng(atan2f(dy, -dx), redAng)) > .6f) return;
    if (w.iaAnda && !lineaLibre(yo, red)) return;      // APROXIMADO: el que esta quieto (al otro lado del foso) no necesita linea libre
    e.vuela = true; e.t = 0; e.p = yo; e.falta = azarEntre(num(W, "CooldownMin", 8), num(W, "CooldownMax", 10)); suenaEn("SFX/Enemy Sounds/Demolisher/DemolisherTractorBeam", yo.x, yo.y); disparaArma("OnWeaponFired", "DemolisherHook", c);
}
