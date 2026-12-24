// Haunter (Units/Haunter.xml) y lo que suelta, el Haunt. El Haunter se acerca a Red, carga (ahi se le ve entero) y suelta un Haunt, que la persigue
// y estalla al tocarla o al morir; mientras recarga se esconde. El HaunterCloaker vuelve casi invisibles a todos los de su familia.
// Los numeros salen de IA4.txt (ia.py); como se combinan esta escrito para el port a partir de ellos y de como se ve el juego.
// El HaunterMover los hace mas rapidos (y con menos alcance); el HaunterShooter les da mas alcance y disparan sin ver a Red; el HaunterHealer los cura.
// Se incluye en combate.cpp, detras de jefe.cpp.
struct HaunterE { bool ini = false, ve = false, cub = false; int est = 0; float t = 0, rec = 0, tCam = 0, perdido = 0, niebla = 0, humo = 0, tCub = 0; V2 v{0, 0}, sitio{0, 0}; std::vector<V2> cam; std::vector<int> hijos; std::string gr; };
static std::unordered_map<int, HaunterE> haunters; static int hauntsG = 0, estallidosG = 0;
static float haunterVisto = 0;       // FireWeapon InvisibleDestealth del guion: segundos que aun se les ve
// que clases de Haunter estan vivas: cada una da su ventaja a todos los de la familia, ella incluida
static bool hayHaunter(const char* n) { PARA_VIVOS(size_t, k) if (vivas[k].tipo >= 0 && uniTipos[vivas[k].tipo].nom == n && uniViva((int)k)) return true; return false; }
static float efectoDe(const char* arma, const char* tipo, const char* campo, float d) { auto e = iaEfectos.find(arma); if (e != iaEfectos.end()) for (auto& a : e->second) if (txt(a, "Type") == tipo) return num(a, campo, d); return d; }
struct Estallido { V2 p; float falta; }; static std::vector<Estallido> estallidos;
enum { H_LIBRE, H_CARGA, H_TRAS };
static bool esHaunter(int t) { return t >= 0 && uniTipos[t].nom.compare(0, 7, "Haunter") == 0; }
static bool esHaunt(int t) { return t >= 0 && uniTipos[t].nom == "Haunt"; }
// el cuerpo es un video y la cabeza otro, encima del cuello (fxDibuja la coloca)
static void cuerpoHaunter(int c, HaunterE& e, const std::string& n) {
    if (n.empty() || n == e.gr || !fxTiene(n)) return;
    e.gr = n; cuerpo(c, n);
}
static void cabezaHaunter(int c, const std::string& cab) {
    if (cab.empty() || !fxTiene(cab)) return;
    int kc = -1, kb = -1; for (size_t i = 0; i < fxVivas.size(); i++) if (fxVivas[i].cosa == c) { if (fxAnims[fxVivas[i].a].nom == cab) kc = (int)i; else if (fxAnims[fxVivas[i].a].vid >= 0) kb = (int)i; }
    if (kc < 0) { const UniTipo& u = uniTipos[vivas[c].tipo]; fxPon(cab, c, u.esc, u.oz); }
    else if (kc < kb) std::swap(fxVivas[kc], fxVivas[kb]);       // la cabeza se dibuja despues del cuerpo
}
// hacia donde andar para llegar a 'a': en linea recta si se puede; si no, por el camino
static V2 haciaPunto(V2 yo, V2 a, std::vector<V2>& cam, float& tCam, float dt) {
    if (lineaLibre(yo, a)) return a;
    if ((tCam -= dt) <= 0) { tCam = .5f; cam = iaCamino(yo, a); }
    for (size_t k = std::min<size_t>(cam.size(), 12); k-- > 0;) if (lineaLibre(yo, cam[k])) return cam[k];
    return a;
}
static void aceleraA(int c, V2& v, V2 q, float acel, float dt) {
    float ax = q.x - v.x, ay = q.y - v.y, al = hypotf(ax, ay), ps = acel * dt; if (al > ps) { ax *= ps / al; ay *= ps / al; } v.x += ax; v.y += ay;
    V2 n = mueve({cosas[c].x, cosas[c].y}, {v.x * dt, v.y * dt}); cosas[c].x = n.x; cosas[c].y = n.y;
}
static void sueltaHaunt(int c, HaunterE& e, const Attrs& W) {
    const Attrs& P = iaProys[txt(W, "Projectile")]; std::string hn = txt(P, "SpawnOnDetonate"); int t = uniTipoDe(hn); if (t < 0) { static int avisos; if (avisos++ < 3) apunta("  combate: el mapa no trae %s\n", hn.c_str()); return; }
    V2 p{cosas[c].x, cosas[c].y}; float a = vivas[c].ang; for (float r = 0; r < num(W, "BarrelLength", 200); r += 24) p = mueve(p, {cosf(a) * 24, -sinf(a) * 24});
    int h = nuevaCosa(hn, {}, p.x, p.y, 1); if (h < 0) return;
    ponUnidad(h, t); Viva& w = vivas[h]; w.iaMira = w.iaAnda = w.iaAtaca = true; w.ang = a; e.hijos.push_back(h); hauntsG++;
    fxPonEn(txt(iaUnis[hn].u, "ActivateGraphic"), p.x, p.y, uniTipos[t].esc, uniTipos[t].oz); apunta("  combate: %s (%u) suelta un %s\n", cosas[c].nombre.c_str(), cosas[c].id, hn.c_str()); disparaSpawn(h);
}
static void haunter(int c, float dt, V2 red) {
    Viva& w = vivas[c]; const UniTipo& u = uniTipos[w.tipo]; HaunterE& e = haunters[c]; w.anda = false; V2 yo{cosas[c].x, cosas[c].y};
    auto iu = iaUnis.find(u.nom); if (iu == iaUnis.end() || iu->second.armas.empty()) return; const IaUnidad& D = iu->second; const std::string& arma = D.armas[0]; const Attrs& W = iaArmas[arma];
    if (!e.ini) { e.ini = true; e.gr = u.gr; suenaEn("SFX/Enemy Sounds/Haunter/HaunterOnSpawn", yo.x, yo.y); }
    cabezaHaunter(c, txt(D.u, "WeaponTrackingAnimation"));
    // sigilo: casi invisible mientras viva un HaunterCloaker, salvo al cargar, al soltar, golpeado, aturdido o si el guion lo descubre
    bool tapa = hayHaunter("HaunterCloaker"), corre = hayHaunter("HaunterMover"), lejos = hayHaunter("HaunterShooter"); float sigilo = efectoDe("HaunterCloakerBuff", "STEALTH", "Modifier", .8f);
    float rapido = corre ? efectoDe("HaunterMoverBuff", "SPEED", "Modifier", 8) : 1, visto = 1 + (lejos ? efectoDe("HaunterShooterBuff", "TARGET_RANGE", "Modifier", 8) : 0);
    float masAlc = 1 + (corre ? efectoDe("HaunterMoverBuff", "RANGE", "Modifier", -.5f) : 0) + (lejos ? efectoDe("HaunterShooterBuff", "RANGE", "Modifier", 8) : 0);
    float cargaT = num(W, "ChargeTime", 1.1f); if (corre) cargaT = std::max(.35f, cargaT / efectoDe("HaunterMoverBuff", "CHARGE_TIME", "Modifier", 10));      // APROXIMADO: el multiplicador se toma como rapidez, con un minimo para que se vea venir
    if (hayHaunter("HaunterHealer")) w.vida = std::min(u.hp, w.vida + dt / std::max(1 / 60.f, efectoDe("HaunterHealerBuff", "HEAL_OVER_TIME", "Cooldown", .01f)) * efectoDe("HaunterHealerBuff", "HEAL_OVER_TIME", "Amount", .15f));
    bool seVe = !tapa || e.est != H_LIBRE || w.golpe > 0 || w.aturde > 0 || haunterVisto > 0; float meta = seVe ? 1 : 1 - sigilo, paso = dt / 1.1f;
    w.sig = w.sig < meta ? std::min(meta, w.sig + (w.golpe > 0 ? 1 : paso)) : std::max(meta, w.sig - paso);
    if (tapa && (e.niebla -= dt) <= 0) { e.niebla = .4f; fxPonEn("StealthCloudHaunter", yo.x + azarEntre(-25, 25), yo.y + azarEntre(-25, 25), u.esc, u.oz); }
    if (w.aturde > 0) { e.v = {0, 0}; if (e.est != H_LIBRE) { e.est = H_LIBRE; e.rec = num(W, "ReloadTimeMin", 5.5f) * .5f; } cuerpoHaunter(c, e, u.gr); return; }
    V2 obj = hayCebo ? cebo : red; float dx = obj.x - yo.x, dy = obj.y - yo.y, d = std::max(1.f, hypotf(dx, dy)), hacia = atan2f(-dy, dx); e.t += dt; if (e.rec > 0) e.rec -= dt;
    bool puedeVer = w.iaMira && (hayCebo || redOculta <= 0);
    if (!puedeVer) e.ve = false;
    else if (!e.ve && (d < num(D.t, "SearchDistance", 500) * visto || w.golpe > 0)) { e.ve = true; e.perdido = 0; suenaEn("SFX/Enemy Sounds/Haunter/HaunterTargetSighted", yo.x, yo.y); fxPon("TargetAcquiredIndicator", c, u.esc, u.oz); }
    else if (e.ve && d > num(D.t, "MaxDistance", 700) * visto && e.rec <= 0) { if ((e.perdido += dt) > 3) e.ve = false; } else e.perdido = 0;      // APROXIMADO: 3 s lejos para olvidarla
    float alcance = std::min(2000.f, num(W, "WeaponRange", 400) * masAlc);
    switch (e.est) {
    case H_LIBRE: {
        if (!e.ve) { aceleraA(c, e.v, {0, 0}, 400, dt); cuerpoHaunter(c, e, u.gr); return; }
        bool linea = lejos || lineaLibre(yo, obj); e.hijos.erase(std::remove_if(e.hijos.begin(), e.hijos.end(), [](int h) { return !uniViva(h); }), e.hijos.end());
        if (w.iaAtaca && e.rec <= 0 && linea && d <= alcance && (int)e.hijos.size() < (int)num(iaProys[txt(W, "Projectile")], "SpawnCap", 4) && fabsf(difAng(hacia, w.ang)) < .4f) {
            e.est = H_CARGA; e.t = 0; e.v = {0, 0}; cuerpoHaunter(c, e, txt(W, "ChargeGraphic")); suenaEn(sinBarra(txt(W, "ChargeSound")).c_str(), yo.x, yo.y); disparaArma("OnWeaponCharging", arma, c); return; }
        V2 m = yo; float para = 80;
        if (e.rec > 0) {      // CoverSearchWhenReloading 500: un sitio alcanzable desde el que Red no lo vea; si no hay, lejos de ella
            if ((e.tCub -= dt) <= 0) { e.tCub = 1.5f; e.cub = false; float mejor = 1e9f;
                for (int i = 0; i < 16; i++) { float a = i * .3926991f, r = i & 1 ? 450.f : 260.f; V2 q{yo.x + cosf(a) * r, yo.y + sinf(a) * r}; V2 em = empuje(q); if (em.x * em.x + em.y * em.y > 4 || !lineaLibre(yo, q)) continue;
                    float dr = hypotf(q.x - obj.x, q.y - obj.y), nota = (lineaLibre(q, obj) ? 1000 : 0) + fabsf(dr - 450) + r * .2f; if (nota < mejor) { mejor = nota; e.sitio = q; e.cub = true; } } }
            if (e.cub) { m = e.sitio; para = 30; }
        } else if (!linea || d > alcance * .9f) m = haciaPunto(yo, obj, e.cam, e.tCam, dt);
        float mx = m.x - yo.x, my = m.y - yo.y, L = hypotf(mx, my); V2 q{0, 0}; if (w.iaAnda && L > para) { float v = num(D.u, "Speed", 150) * rapido; q = {mx / L * v, my / L * v}; }
        aceleraA(c, e.v, q, 500 * rapido, dt); w.anda = hypotf(e.v.x, e.v.y) > 40;      // APROXIMADO: la aceleracion
        giraHacia(w.ang, w.anda && e.rec > 0 ? atan2f(-e.v.y, e.v.x) : hacia, 6.3f, dt); std::string andar = corre ? "HaunterDash" : txt(D.u, "MoveGraphic"); if (corre && !fxTiene(andar)) andar = txt(D.u, "MoveGraphic"); cuerpoHaunter(c, e, w.anda && !andar.empty() ? andar : u.gr); break; }
    case H_CARGA: if (e.t < cargaT) break;
        e.est = H_TRAS; e.t = 0; cuerpoHaunter(c, e, txt(W, "Graphic")); suenaEn(sinBarra(txt(W, "FireSound")).c_str(), yo.x, yo.y); sueltaHaunt(c, e, W); disparaArma("OnWeaponFired", arma, c); break;
    case H_TRAS: if (e.t < std::max(num(W, "Cooldown", .65f), num(W, "DisableOwnerForDuration", 1))) break;
        e.est = H_LIBRE; e.t = 0; e.rec = azarEntre(num(W, "ReloadTimeMin", 5.5f), num(W, "ReloadTimeMax", 7.5f)); e.tCub = 0; cuerpoHaunter(c, e, txt(W, "IdleGraphic")); e.gr = u.gr; break;
    }
}
// Haunt: vuela hacia Red; a 40 de ella se mata (HaunterSuicide), y al morir estalla
static void haunt(int c, float dt, V2 red) {
    Viva& w = vivas[c]; HaunterE& e = haunters[c]; V2 yo{cosas[c].x, cosas[c].y}; const IaUnidad& D = iaUnis["Haunt"]; e.t += dt;
    if (!e.ini) { e.ini = true; e.rec = num(D.u, "Speed", 400) * (1 + azarEntre(-1, 1) * num(D.u, "SpeedVariance", .1f)); }
    if (e.t < .4f) return;                                      // lo que dura HaunterProjectileActivate
    if (w.aturde > 0) { e.v = {0, 0}; return; }
    V2 obj = hayCebo ? cebo : red; if (!hayCebo && redOculta > 0) { aceleraA(c, e.v, {0, 0}, 600, dt); return; }
    float d = hypotf(obj.x - yo.x, obj.y - yo.y); if (d < num(iaArmas["HaunterSuicide"], "WeaponRange", 40) + 6) { muere(c); return; }
    V2 m = haciaPunto(yo, obj, e.cam, e.tCam, dt); float mx = m.x - yo.x, my = m.y - yo.y, L = std::max(1.f, hypotf(mx, my));
    aceleraA(c, e.v, {mx / L * e.rec, my / L * e.rec}, 700, dt);      // APROXIMADO: la aceleracion; con ella Red puede esquivarlo
    if (hypotf(e.v.x, e.v.y) > 20) giraHacia(w.ang, atan2f(-e.v.y, e.v.x), 9, dt);
}
static void hauntMuere(int c) { estallidos.push_back({{cosas[c].x, cosas[c].y}, num(iaProys["HauntExplode"], "Fuse", .1f)}); }
static void estallidosPaso(float dt, V2 red) {
    if (haunterVisto > 0) haunterVisto -= dt;
    for (size_t i = 0; i < estallidos.size(); i++) if ((estallidos[i].falta -= dt) <= 0) {
        V2 o = estallidos[i].p; estallidos.erase(estallidos.begin() + i); i--; estallidosG++; const Attrs& P = iaProys["HauntExplode"]; int n = 0;
        float R = num(P, "DamageRadius", 300), ry = num(P, "DamageRadiusScaleY", .75f), dano = num(P, "Damage", 80), borde = num(P, "DamageRadiusFalloff", .04f);
        auto cuanto = [&](V2 z) { float k = hypotf(z.x - o.x, (z.y - o.y) / ry) / R; return k > 1 ? 0.f : dano * (1 + (borde - 1) * k); };
        fxPonEn(txt(P, "DetonateGraphic"), o.x, o.y); suenaEn(sinBarra(txt(P, "DetonateSound")).c_str(), o.x, o.y);
        float a = cuanto(red); if (a > 0) { danaRed(a, "HauntExplode"); float dx = red.x - o.x, dy = red.y - o.y, L = std::max(1.f, hypotf(dx, dy)), em = num(P, "ImpactVelocity", 2400) * a / dano; redEmpuje.x += dx / L * em; redEmpuje.y += dy / L * em; }
        PARA_VIVOS(int, c) { if (!blanco(c) && !obsViva(c)) continue; float b = cuanto(dondeDa(c)); if (b <= 0) continue; n++; golpe(c, b * (obsViva(c) ? num(iaArmas["HauntExplode"], "ObstacleDamageMultiplier", .4f) : 1), false, "HauntExplode"); }
        apunta("  combate: estalla un Haunt: Red %.0f, %d alcanzados\n", a, n);
    }
}
