// La espina (Units/Monster.xml), el jefe de Monster01. Se incluye en combate.cpp, detras de jefe.cpp.
// - La cola (MonsterTail): cae del cielo donde dice el guion, se queda clavada un momento y vuelve a subir. Donde cae y cada cuanto lo llevan los guiones
//   (OnWeaponFired de MonsterStomp y de MonsterStompTouchdown). No se le puede hacer dano.
// - La cabeza (MonsterHead): fija, mira a Red y le lanza un chorro que va detras de ella; al bajar de cierta vida echa huevos.
// - El golpe desde la pared (MonsterSurpriseAttack, FireWeapon del guion).
// Los numeros salen de IA4.txt (ia.py); como se combinan esta escrito para el port a partir de ellos y de como se ve el juego.
struct ColaE { bool ini = false, grav = true, suelo = false, carga = false; float vz = 0, t = 0; };
struct CabezaE { bool ini = false; int est = 0, tiros = 0; float t = 0, rec = 0, meta = -1, alto = 0, huevosT = 0; int huevos = 0; };
static std::unordered_map<int, ColaE> colas; static std::unordered_map<int, CabezaE> cabezas; static int pisotonesG = 0, chorrosG = 0, sorpresasG = 0;
struct Chorro { V2 de, a; float z, t, dura; }; static std::vector<Chorro> chorros;          // cada disparo del chorro, de la boca a donde cae
struct Charco { V2 p; float t; }; static std::vector<Charco> charcos;                        // y lo que tarda en estallar
static bool esCabeza(int c) { return esEspina(c) && uniTipos[vivas[c].tipo].nom == "MonsterHead"; }
static float medio(const Attrs& p, const char* a, const char* b) { return (num(p, a, 0) + num(p, b, 0)) / 2; }
// dano en una elipse a Red (con empujon) y, si 'todos', tambien a lo demas que se puede romper
static bool zonaEspina(V2 en, float rx, float ry, float dano, float empuje, const char* arma, bool todos, float porObs) {
    float dx = oidoRed.x - en.x, dy = oidoRed.y - en.y, ex = dx / (rx + RED_RADIO), ey = dy / (ry + RED_RADIO); bool da = ex * ex + ey * ey < 1;
    if (da) { float L = std::max(1.f, hypotf(dx, dy)); danaRed(dano); redEmpuje.x += dx / L * std::min(empuje, 2500.f); redEmpuje.y += dy / L * std::min(empuje, 2500.f); apunta("  combate: %s da a Red (%.1f)\n", arma, dano); }      // APROXIMADO: el empujon, con tope
    if (todos) for (int k = 0; k < (int)vivas.size(); k++) { bool o = obsViva(k); if (!o && (!uniViva(k) || esEspina(k))) continue; float x = (cosas[k].x - en.x) / rx, y = (cosas[k].y - en.y) / ry; if (x * x + y * y > 1) continue;
        if (o) danaObstaculo(k, dano * porObs); else golpe(k, dano, false, arma); }
    return da;
}
// cambia el cuerpo de la cola
static void ponCola(int c, const char* n) {
    for (size_t i = 0; i < fxVivas.size(); i++) if (fxVivas[i].cosa == c && fxAnims[fxVivas[i].a].nom.compare(0, 11, "MonsterTail") == 0) { fxVivas.erase(fxVivas.begin() + i); i--; }
    const UniTipo& u = uniTipos[vivas[c].tipo]; fxPon(n, c, u.esc, u.oz);
}
static void cola(int c, float dt) {
    Viva& w = vivas[c]; ColaE& e = colas[c]; const UniTipo& u = uniTipos[w.tipo]; V2 yo{cosas[c].x, cosas[c].y};
    static const Attrs& W = iaArmas["MonsterStomp"]; static const Attrs& A = iaArmas["MonsterStompTouchdown"]; static const Attrs& P = iaProys["MonsterStompTouchdown"];
    if (!e.ini) { e.ini = true; w.z = 2000; e.vz = 0; ponCola(c, "MonsterTail"); }          // OffsetZ 2000 en el mapa: empieza arriba
    if (!e.suelo) {
        float g = num(iaUnis[u.nom].u, "Thing.Gravity", 1024) * num(iaUnis[u.nom].u, "Thing.FallSpeedMultiplier", 1), antes = e.vz; if (e.grav) e.vz -= g * dt; w.z += e.vz * dt;
        if (antes > 0 && e.vz <= 0) ponCola(c, "MonsterTail");
        if (w.z > 0) return;
        w.z = e.vz = 0; e.suelo = true; e.carga = false; e.t = 0; pisotonesG++; ponCola(c, txt(A, "Graphic").c_str());
        fxPonEn(txt(P, "StartFx2"), yo.x, yo.y); fxPonEn(txt(P, "DetonateGraphic"), yo.x, yo.y); suenaEn(sinBarra(txt(P, "DetonateSound")).c_str(), yo.x, yo.y);
        if (w.opac > 0) { float r = num(P, "DamageRadius", 300); zonaEspina(yo, r, r * num(P, "DamageRadiusScaleY", 1), medio(P, "DamageLow", "DamageHigh"), num(P, "ImpactVelocity", 0), "MonsterStomp", true, num(A, "ObstacleDamageMultiplier", 1)); }
        apunta("  combate: la cola cae en (%.0f, %.0f); Red (%.0f, %.0f)\n", yo.x, yo.y, oidoRed.x, oidoRed.y); disparaArma("OnWeaponFired", "MonsterStompTouchdown", c); return;
    }
    if (!w.iaAtaca || !e.grav) { e.t = std::min(e.t, num(A, "DisableOwnerForDuration", 1.25f)); return; }
    if ((e.t += dt) < num(A, "DisableOwnerForDuration", 1.25f) + num(W, "ChargeTime", .2f)) return;
    e.suelo = false; e.vz = num(W, "SelfUpwardVelocity", 25000); w.z = 1; ponCola(c, txt(W, "Graphic").c_str()); fxPonEn(txt(W, "FireFx"), yo.x, yo.y); suenaEn(sinBarra(txt(W, "FireSound")).c_str(), yo.x, yo.y);
    disparaArma("OnWeaponFired", "MonsterStomp", c);
}
// el cuerpo de la cabeza llega hasta el camino: se la alcanza en su borde (APROXIMADO: el rectangulo que rodea su forma, con su escala)
static V2 dondeDa(int c) {
    V2 p{cosas[c].x, cosas[c].y}; if (!esCabeza(c)) return p; float k = uniTipos[vivas[c].tipo].esc;
    return {std::max(p.x - 300 * k, std::min(p.x + 550 * k, oidoRed.x)), std::max(p.y - 350 * k, std::min(p.y + 100 * k, oidoRed.y))};
}
static V2 bocaDe(int c) { const UniTipo& u = uniTipos[vivas[c].tipo]; return {cosas[c].x + 100 * u.esc + cosf(vivas[c].ang) * 150 * u.esc, cosas[c].y - sinf(vivas[c].ang) * 90 * u.esc}; }      // APROXIMADO: la boca, vista en pantalla
static const float ALTO_BOCA = 200;
static void cabeza(int c, float dt, V2 red) {
    Viva& w = vivas[c]; CabezaE& e = cabezas[c]; const UniTipo& u = uniTipos[w.tipo]; const Attrs& U = iaUnis[u.nom].u;
    static const Attrs& W = iaArmas["MonsterBeam"]; static const Attrs& P = iaProys["MonsterBeam"]; static const Attrs& B = iaArmas["MonsterBreath"];
    if (!e.ini) { e.ini = true; e.rec = azarEntre(num(W, "ReloadTimeMin", 2.75f), num(W, "ReloadTimeMax", 4)); if (e.alto <= 0) e.alto = num(U, "Life.LastStandHealth", 2200); w.ang = 4.7124f; }
    V2 obj = hayCebo ? cebo : red; bool ve = w.iaAtaca && (hayCebo || redOculta <= 0); float dx = obj.x - cosas[c].x, dy = obj.y - cosas[c].y, hacia = angulo(atan2f(-dy, dx));
    // mira a Red; sacudida por el guion (SetGoalAngle), va hacia el angulo pedido. Entre RightAngleHardClamp y LeftAngleHardClamp
    float meta = ve ? hacia : e.meta >= 0 ? e.meta : w.ang, lim0 = num(U, "RightAngleHardClamp", 183) * .0174533f, lim1 = num(U, "LeftAngleHardClamp", 359) * .0174533f; if (meta < lim0) meta = meta < 1.5708f ? lim1 : lim0; meta = std::min(meta, lim1);
    { float g = (ve ? 200 : 400) * .0174533f * dt, d = meta - w.ang; w.ang += fabsf(d) <= g ? d : d > 0 ? g : -g; }
    // el aliento: NumProjectiles huevos, uno cada ProjectileInterval, que caen alrededor de Red (APROXIMADO: donde caen)
    if (e.huevos > 0 && (e.huevosT -= dt) <= 0) {
        e.huevosT = num(B, "ProjectileInterval", .1f); e.huevos--; const Attrs& Q = iaProys["MonsterBreath"]; std::string hn = txt(Q, "SpawnOnDetonate"); int h = -1; for (size_t i = 0; i < huevoTipos.size(); i++) if (huevoTipos[i].nom == hn) h = (int)i;
        if (h >= 0) { float a = azarEntre(0, 6.2831853f), r = azarEntre(80, 380); V2 p = red; for (float s = 0; s < r; s += 24) p = mueve(p, {cosf(a) * 24, -sinf(a) * 24});
            int k = nuevaCosa(hn, {}, p.x, p.y, 2); if (k >= 0) { Viva& q = vivas[k]; q.huevo = h; q.nace = huevoTipos[h].tNace; q.aire = true; q.vz = azarEntre(600, 1000); fxPon(huevoTipos[h].grSale.empty() ? huevoTipos[h].gr : huevoTipos[h].grSale, k); } }
    }
    Viva& v = vivas[c]; e.t += dt; if (e.rec > 0) e.rec -= dt;          // vivas puede haber crecido
    if (!ve) { e.est = 0; return; }
    if (e.est == 0) { if (e.rec > 0 || fabsf(hacia - v.ang) > .4f) return; e.est = 1; e.t = 0; V2 b = bocaDe(c); fxPonEn(txt(W, "ChargeFx"), b.x, b.y, 1, ALTO_BOCA); suenaEn(sinBarra(txt(W, "ChargeSound")).c_str(), red.x, red.y); disparaArma("OnWeaponCharging", "MonsterBeam", c); return; }
    if (e.est == 1) { if (e.t < num(W, "ChargeTime", 1)) return; e.est = 2; e.t = 0; e.tiros = 0; chorrosG++; suenaEn(sinBarra(txt(W, "FireSound")).c_str(), red.x, red.y); disparaArma("OnWeaponFired", "MonsterBeam", c); }
    static V2 punto; if (e.tiros == 0) punto = {obj.x - 60, obj.y};
    // LeadFactor -2: apunta detras de Red. APROXIMADO: el punto del chorro la persigue algo mas despacio de lo que ella corre
    { float x = obj.x - punto.x, y = obj.y - punto.y, d = hypotf(x, y), s = 260 * dt; if (d > s) { x *= s / d; y *= s / d; } punto.x += x; punto.y += y; }
    while (e.t >= 0 && e.tiros < (int)num(W, "ClipSize", 50)) { V2 b = bocaDe(c); float d = hypotf(punto.x - b.x, punto.y - b.y); chorros.push_back({b, punto, ALTO_BOCA, 0, std::max(.05f, d / num(P, "Speed", 2000))}); e.tiros++; e.t -= num(W, "Cooldown", .1f); }
    if (e.tiros >= (int)num(W, "ClipSize", 50)) { e.est = 0; e.rec = azarEntre(num(W, "ReloadTimeMin", 2.75f), num(W, "ReloadTimeMax", 4)); }
}
static void espina(int c, float dt, V2 red) { if (esCabeza(c)) cabeza(c, dt, red); else { sinBlanco.insert(c); cola(c, dt); } }
// LastStandWeapon: al cruzar LastStandHealth (el guion la va bajando) echa el aliento
static void cabezaGolpeada(int c, float antes) {
    if (!esCabeza(c)) return; CabezaE& e = cabezas[c]; if (e.alto <= 0 || antes <= e.alto || vivas[c].vida > e.alto) return;
    const Attrs& B = iaArmas["MonsterBreath"]; e.huevos = (int)num(B, "NumProjectiles", 12); e.huevosT = 0; e.est = 0; e.rec = std::max(e.rec, 1.5f); V2 b = bocaDe(c); fxPonEn(txt(B, "FireFx"), b.x, b.y, 1, ALTO_BOCA);
    suenaEn(sinBarra(txt(B, "ClipStartSound")).c_str(), oidoRed.x, oidoRed.y); apunta("  combate: la espina echa %d huevos (vida %.0f)\n", e.huevos, vivas[c].vida); disparaArma("OnWeaponFired", "MonsterBreath", c);
}
// DormantOnDeath: el cuerpo se queda donde estaba, con la cabeza ardiendo
static void quitaCuerpo(int c) { for (size_t i = 0; i < fxVivas.size(); i++) { const std::string& n = fxAnims[fxVivas[i].a].nom; if ((fxVivas[i].cosa == c || (fxVivas[i].fijo && fxVivas[i].fx == cosas[c].x && fxVivas[i].fy == cosas[c].y)) && n.compare(0, 7, "Monster") == 0) { fxVivas.erase(fxVivas.begin() + i); i--; } } }
static void cuerpoMuerto(const std::string& n, int c) { if (!esCabeza(c)) return; const UniTipo& u = uniTipos[vivas[c].tipo]; quitaCuerpo(c); fxAng = vivas[c].ang; fxPonEn(n, cosas[c].x, cosas[c].y, u.esc, u.oz); fxAng = 99; }
static void cabezaMuere(int c) { chorros.clear(); charcos.clear(); cuerpoMuerto(uniTipos[vivas[c].tipo].muerte, c); }
static void sorpresa(V2 en) {
    const Attrs& P = iaProys["MonsterSurpriseAttack"]; float r = num(P, "DamageRadius", 200); sorpresasG++; suenaEn(sinBarra(txt(P, "DetonateSound")).c_str(), en.x, en.y);
    if (zonaEspina(en, r * num(P, "DamageRadiusScaleX", 1), r * num(P, "DamageRadiusScaleY", 1), medio(P, "DamageLow", "DamageHigh"), num(P, "ImpactVelocity", 0), "MonsterSurpriseAttack", true, 1)) { redLento = 0; redLentoT = 1; }
    for (auto& d : disp) if (d.tipo == "OnWeaponFired" && std::find(d.nombres.begin(), d.nombres.end(), "MonsterSurpriseAttack") != d.nombres.end()) lanzaD(d);
}
static void espinaPaso(float dt, V2) {
    if (chorros.empty() && charcos.empty()) return; const Attrs& D = iaProys["MonsterBeam"]; const Attrs& P = iaProys["MonsterBeamBlast"];
    for (size_t i = 0; i < chorros.size(); i++) { Chorro& q = chorros[i]; if ((q.t += dt) < q.dura) continue; V2 a = q.a; chorros.erase(chorros.begin() + i); i--;
        if (hypotf(a.x - oidoRed.x, a.y - oidoRed.y) < num(D, "DamageRadius", 20) + RED_RADIO) danaRed(num(D, "Damage", 2));
        fxPonEn(txt(P, "Graphic"), a.x, a.y); if (charcos.size() % 3 == 0) fxPonEn(txt(P, "StartFx"), a.x, a.y); charcos.push_back({a, num(P, "Fuse", .5f)}); }
    for (size_t i = 0; i < charcos.size(); i++) if ((charcos[i].t -= dt) <= 0) { V2 a = charcos[i].p; charcos.erase(charcos.begin() + i); i--; float r = num(P, "DamageRadius", 215);
        fxPonEn(txt(P, "DetonateGraphic"), a.x, a.y); suenaEn(sinBarra(txt(P, "DetonateSound")).c_str(), a.x, a.y);
        zonaEspina(a, r, r * num(P, "DamageRadiusScaleY", 1), medio(P, "DamageLow", "DamageHigh"), num(P, "ImpactVelocity", 0) * .05f, "MonsterBeam", false, 1); }      // APROXIMADO: el empujon, diez veces por segundo, al 5 %
}
template <class S> static void espinaDibuja(S aPant, float escPant) {
    auto it = fxPorNombre.find("MonsterBeamLoop"); if (it == fxPorNombre.end() || fxAnims[it->second].imgs.empty()) return; const auto& im = fxAnims[it->second].imgs;
    for (auto& q : chorros) { float k = q.t / q.dura, x0, y0, x1, y1; aPant(q.de.x, q.de.y - q.z, x0, y0); aPant(q.a.x, q.a.y, x1, y1); const FxImg& m = im[(int)(relojG * 30) % im.size()];
        cuadroGiro(fxPags[m.pag], x0 + (x1 - x0) * k, y0 + (y1 - y0) * k, m, .8f * escPant, atan2f(y1 - y0, x1 - x0), false, false, 0x00ffffff); }
}
