// Royce (Showdown01): el rival que tambien tiene Turn(). Codigo propio; se incluye en juego.cpp detras de poderes.cpp.
// Los numeros (velocidad, barra, carga, alcance, dano, empuje...) salen de los datos de la copia del jugador (IA4.txt: unidad Royce y armas Royce*).
// Como se comporta esta escrito para el port a partir de como se ve el duelo y de lo que esperan sus guiones (PlayerIndex = 2 en los eventos):
//   LIBRE     se mueve alrededor de Red y de vez en cuando usa una funcion en tiempo real
//   PLANEA    todo se para, Red tambien; se ve por donde ira y que usara. Si los guiones le quitan el mando (habla), espera
//   EJECUTA   el mundo y Red van casi parados y el recorre lo planeado muy deprisa
//   RECUPERA  la barra vuelve: solo se aparta, es cuando mejor se le da
//   CAIDO     sin vida: el guion le cambia las funciones y vuelve entero; la ultima vez, el guion pone el final
// Todo lo que elige (a que distancia se pone, cuantas veces ataca, cada cuanto) es APROXIMADO.
enum { RY_LIBRE, RY_PLANEA, RY_EJECUTA, RY_RECUPERA, RY_CAIDO, RY_FIN };
static const char* NOM_RY[] = {"LIBRE", "PLANEA", "EJECUTA", "RECUPERA", "CAIDO", "FIN"};
struct RyArma { bool ok = false; std::string nom, gCarga, gFuego, fxCarga, fxFuego, sCarga, sFuego, gr, fxSale, fxEstalla, sEstalla;
    float carga = 0, quieto = 0, enfria = 0, fija = 0, canon = 0, coste = 0, vel = 0, alcance = 0, dano = 0, radio = 0, radioY = 1, empuje = 0, esc = 1, oz = 0, mecha = 0, giro = 0; int botes = 0; };
struct RyPaso { V2 p; int arma; float ang, gastado; };                  // arma < 0: solo pasar por ahi
struct RyBala { V2 p, d; int arma; float falta, t = 0; int botes = 0, clase = 0; bool viva = true, dio = false; float z = 0, vz = 0, tic = 0, rastro = 0; };      // clase: 0 disparo, 1 bombita, 2 bomba puesta
struct RyCampo { V2 p; float queda; };
struct RyLinea { V2 a, b; float t; };
static struct RoyceE {
    int c = -1, est = RY_LIBRE, vidas = 0, planes = 0; float t = 0, espera = 2, barra = 100, lado = 1, tLado = 0, tCam = 0, enf[8] = {0}, dano = 0; bool mostrada = false; std::string gr;
    std::vector<V2> cam; std::vector<RyPaso> plan; size_t ej = 0; float gasto = 0; V2 visto{0, 0};
    int atq = -1, atFase = 0; float atT = 0, atAng = 0; V2 blk{0, 0}; float blkFalta = 0; float oculto = 0, veneno = 0, tVeneno = 0;
} ry;
static std::vector<RyArma> ryMano; static std::vector<RyBala> ryBalas; static std::vector<RyCampo> ryCampos; static std::vector<RyLinea> ryLineas;
static const float RY_PLANO = 2.2f, RY_ESTALLA_SOLA = 3;                    // APROXIMADO: lo que tarda en ensenar su plan; lo que aguanta una bomba sin que nadie se acerque

static bool ryCopia = false; static float ryVida = 0;      // DarkPlayer: una copia oscura de Red con las funciones de Red; se nombran como las de Royce
static std::string ryNom(const std::string& n) { return ryCopia && n.compare(0, 5, "Royce") ? "Royce" + n : n; }
static RyArma leeRy(const std::string& n) {
    RyArma a; auto iw = iaArmas.find(n); if (iw == iaArmas.end()) return a; const Attrs& W = iw->second; auto ip = iaProys.find(txt(W, "Projectile")); if (ip == iaProys.end()) ip = iaProys.find(n);
    a.ok = true; a.nom = ryNom(n); a.gCarga = txt(W, "ChargeGraphic"); a.gFuego = txt(W, "Graphic"); a.fxCarga = txt(W, "ChargeFx"); a.fxFuego = txt(W, "FireFx"); a.sCarga = sinBarra(txt(W, "ChargeSound")); a.sFuego = sinBarra(txt(W, "FireSound"));
    a.carga = num(W, "ChargeTime", 0); a.quieto = num(W, "DisableOwnerForDuration", .3f); a.enfria = num(W, "Cooldown", 1); a.fija = num(W, "AutoLockRange", 300); a.canon = num(W, "BarrelLength", 0); a.coste = num(W, "StaminaCost", 20);
    if (ip != iaProys.end()) { const Attrs& P = ip->second; a.gr = txt(P, "Graphic"); a.fxSale = txt(P, "StartFx"); a.fxEstalla = txt(P, "DetonateGraphic"); if (a.fxEstalla.empty()) a.fxEstalla = txt(P, "DissipateGraphic"); a.sEstalla = sinBarra(txt(P, "DetonateSound"));
        a.vel = num(P, "Speed", 0); a.alcance = num(P, "Range", 0); a.dano = P.count("DamageLow") ? (num(P, "DamageLow", 0) + num(P, "DamageHigh", 0)) / 2 : num(P, "Damage", 0); a.radio = num(P, "DamageRadius", 0); a.radioY = num(P, "DamageRadiusScaleY", 1);
        a.empuje = num(P, "ImpactVelocity", 0); a.esc = num(P, "Thing.Scale", 1); a.oz = num(P, "Thing.OffsetZ", 0); a.mecha = num(P, "Fuse", 0); a.botes = (int)num(P, "NumBounces", 0); a.giro = num(P, "MaxAdjustRate", 0); }
    return a;
}
static bool ryEs(int i, const char* n) { return i >= 0 && i < (int)ryMano.size() && ryMano[i].nom == n; }
static int ryBusca(const char* n) { for (size_t i = 0; i < ryMano.size(); i++) if (ryMano[i].nom == n) return (int)i; return -1; }
static bool ryAtaca(int i) { return !ryEs(i, "RoyceBlink") && !ryEs(i, "RoyceHide") && !ryEs(i, "RoyceMight"); }      // la copia no usa Void(): sin hacer
static V2 ryLugar() { return {cosas[ry.c].x, cosas[ry.c].y}; }
static void ryPon(V2 p) { cosas[ry.c].x = p.x; cosas[ry.c].y = p.y; }
static void ryCuerpo(const std::string& n0) { std::string n = n0; if (ryCopia) { if (n == "RoyceIdleTemp") n = "MuseIdle"; else if (n == "RoyceRunTemp") n = "MuseRun"; else if (n == "RoycePowerLost") n = "MusePowerLost"; } if (n.empty() || n == ry.gr || (ryCopia && !fxTiene(n))) return; ry.gr = n; fxQuitaCuerpo(ry.c, ryCopia ? "Muse" : "Royce"); if (ry.est == RY_RECUPERA) fxPon("RoyceReloading", ry.c); const UniTipo& u = uniTipos[vivas[ry.c].tipo]; fxPon(n, ry.c, u.esc, u.oz); }
static void ryVuelve(const std::string& n) { ry.gr.clear(); ryCuerpo(n); }      // la misma animacion desde el principio
static void ryEvento(const char* t) { idxJugador = 2; for (auto& d : disp) if (d.tipo == t) lanzaD(d, cosas[ry.c].id); idxJugador = 1; }
static void ryEventoArma(const char* t, const std::string& n) { idxJugador = 2; disparaArg(t, n); idxJugador = 1; }
static void ryEstado(int e) { apunta("  > Royce: %s -> %s (barra %.0f, vida %.0f)\n", NOM_RY[ry.est], NOM_RY[e], ry.barra, vivas[ry.c].vida); ry.est = e; ry.t = 0; royceTurno = e == RY_PLANEA ? 1 : e == RY_EJECUTA ? 2 : 0; }
static void ryDanaRed(float d, V2 dir, float em, const char* arma) {
    danaRed(d, arma); ry.dano += d; float L = std::max(.01f, hypotf(dir.x, dir.y)); em = std::min(em, 2500.f); redEmpuje.x += dir.x / L * em; redEmpuje.y += dir.y / L * em;
    if (d >= 10) { fxPon("PlayerOnHitLonger", -1); apunta("  combate: %s da a Red (%.0f, vida %.0f)\n", arma, d, redVida); }
}
// cartas del segundo jugador (EquipPlayerTwoWeapon...): sus funciones
static void ryBuscaUni(bool enMarcha);
static void ryCarta(const std::string& n) { ryBuscaUni(false); RyArma a = leeRy(n); if (!a.ok) { apunta("  ! Royce: sin datos de %s\n", n.c_str()); return; } ryMano.push_back(a); apunta("  > Royce: %s (carga %.2f, coste %.0f, dano %.1f, alcance %.0f a %.0f/s)\n", n.c_str(), a.carga, a.coste, a.dano, a.alcance, a.vel); }
static void ryDescarta() { ryMano.clear(); }

static float ryVidaMax() { return ryVida > 0 ? ryVida : uniTipos[vivas[ry.c].tipo].hp; }
// ---- lo que suelta ----
static void ryDispara(int i, V2 p, float ang) {
    const RyArma& a = ryMano[i]; V2 d{cosf(ang), -sinf(ang)}, o{p.x + d.x * a.canon, p.y + d.y * a.canon}; ryEventoArma("OnWeaponFired", a.nom); ry.enf[i] = a.enfria;
    if (!a.sFuego.empty()) suenaEn(a.sFuego.c_str(), p.x, p.y); if (!a.fxFuego.empty()) fxPonEn(a.fxFuego, p.x, p.y); if (!a.fxSale.empty()) fxPonEn(a.fxSale, o.x, o.y);
    if (ryEs(i, "RoyceBlink")) { ry.blk = d; ry.blkFalta = a.alcance; return; }
    if (ryEs(i, "RoyceHide")) { ry.oculto = maskDura > 0 ? maskDura : 6; return; }
    if (ryEs(i, "RoyceBomb")) { RyBala q; q.p = mueve(p, {d.x * a.alcance, d.y * a.alcance}); q.d = d; q.arma = i; q.clase = 2; q.falta = RY_ESTALLA_SOLA; ryBalas.push_back(q); return; }
    if (ryEs(i, "RoyceHeal")) {      // Tap(): la onda alrededor, y se cura lo que quita
        V2 r = oidoRed; fxPonEn(a.fxEstalla, p.x, p.y); if (hypotf(r.x - p.x, (r.y - p.y) / std::max(a.radioY, .01f)) < a.radio) { ryDanaRed(a.dano, {r.x - p.x, r.y - p.y}, a.empuje, a.nom.c_str()); vivas[ry.c].vida = std::min(ryVidaMax(), vivas[ry.c].vida + a.dano); } return; }
    RyBala q; q.p = o; q.d = d; q.arma = i; q.falta = a.alcance; q.botes = a.botes; ryBalas.push_back(q);
    if (a.vel > 2000 && a.alcance > 500) ryLineas.push_back({o, {o.x + d.x * a.alcance, o.y + d.y * a.alcance}, 0});
}
static bool ryEnElipse(V2 o, V2 r, float radio, float ry_) { float dx = r.x - o.x, dy = (r.y - o.y) / std::max(ry_, .01f); return dx * dx + dy * dy < radio * radio; }
static std::vector<RyArma> ryArmas;      // las de los disparos en marcha: la mano puede cambiar antes de que lleguen
static void ryBalasPaso(float dt, V2 red) {
    static RyArma bomba; if (!bomba.ok) bomba = leeRy("RoyceBombExplode"); const float P0 = pSpark.hRadio;
    std::vector<RyBala> nuevas;
    for (auto& q : ryBalas) { if (!q.viva) continue; if (q.arma >= (int)ryArmas.size()) { q.viva = false; continue; } const RyArma& a = ryArmas[q.arma]; q.t += dt;
        if (q.clase == 1) { float st = pSpark.hVel * dt; q.p.x += q.d.x * st; q.p.y += q.d.y * st; q.vz -= 2048 * dt; q.z = std::max(0.f, q.z + q.vz * dt);
            if ((q.falta -= dt) <= 0) { q.viva = false; fxPonEn(pSpark.hEstalla, q.p.x, q.p.y); if (!pSpark.hSon.empty()) suenaEn(pSpark.hSon.c_str(), q.p.x, q.p.y); static double ult = -1; if (ryEnElipse(q.p, red, P0, pSpark.hRadioY) && relojG - ult > .4) { ult = relojG; ryDanaRed(pSpark.hDano, {red.x - q.p.x, red.y - q.p.y}, 0, "RoyceClusterbombGP"); } } continue; }
        if (q.clase == 2) {      // la bomba puesta: con Red cerca (APROXIMADO: a medio radio) o pasado un rato se enciende la mecha y estalla
            if (!q.dio && (ryEnElipse(q.p, red, bomba.radio * .5f, bomba.radioY) || (q.falta -= dt) <= 0)) { q.dio = true; q.t = 0; suenaEn("SFX/Player Sounds/Weapon_Bomb_Fuse", q.p.x, q.p.y); fxPonEn(bomba.gr, q.p.x, q.p.y, 1, 0, bomba.mecha); }
            if (q.dio && q.t >= bomba.mecha) { q.viva = false; fxPonEn(bomba.fxEstalla, q.p.x, q.p.y); suenaEn("SFX/Player Sounds/Weapon_Bomb_Detonate", q.p.x, q.p.y);
                if (ryEnElipse(q.p, red, bomba.radio, bomba.radioY)) { float k = std::min(1.f, hypotf(red.x - q.p.x, red.y - q.p.y) / bomba.radio); ryDanaRed(bomba.dano * (1 + (.4f - 1) * k), {red.x - q.p.x, red.y - q.p.y}, bomba.empuje, "RoyceBomb"); } } continue; }
        if (a.nom == "RoyceOrb") {      // va despacio y dana a quien tenga dentro (Fuse: cada cuanto)
            float st = a.vel * dt; q.p.x += q.d.x * st; q.p.y += q.d.y * st; if ((q.falta -= st) <= 0) q.viva = false;
            if (ryEnElipse(q.p, red, a.radio, .75f)) { q.tic += dt; if (q.tic >= .2f) { ryDanaRed(a.dano * q.tic / std::max(a.mecha, .01f), {1, 0}, 0, "RoyceOrb"); q.tic = 0; } } continue; }
        if (a.nom == "RoyceTracker" && redOculta <= 0) {      // persigue, girando poco a poco
            float m = atan2f(red.y - q.p.y, red.x - q.p.x), y = atan2f(q.d.y, q.d.x), f = difAng(m, y), g = a.giro * 3.14159265f / 180 * dt; y += std::max(-g, std::min(g, f)); q.d = {cosf(y), sinf(y)}; }
        float st = std::min(a.vel * dt, std::max(q.falta, 0.f)); V2 b{q.p.x + q.d.x * st, q.p.y + q.d.y * st};
        // el tramo de este fotograma contra Red
        if (!q.dio) { float rx = red.x - q.p.x, ry2 = red.y - q.p.y, k = std::max(0.f, std::min(st, rx * q.d.x + ry2 * q.d.y)), l = hypotf(rx - q.d.x * k, ry2 - q.d.y * k), an = a.nom == "RoyceSlam" ? BALA_Y : a.nom == "RoyceJumper" ? 30 : BREACH_Y;
            if (l < an + RED_RADIO) { if (a.nom != "RoyceClusterbombGP") q.dio = true;
                if (a.nom == "RoyceClusterbombGP") { b = red; q.falta = 0; }
                else { ryDanaRed(a.dano, a.nom == "RoyceHook" ? V2{-q.d.x, -q.d.y} : q.d, a.nom == "RoyceHook" ? 1500 : a.empuje, a.nom.c_str()); if (a.nom == "RoyceTracker") { q.viva = false; for (auto& e : iaEfectos[ryCopia ? "Tracker" : "RoyceTracker"]) { if (txt(e, "Type") == "DAMAGE_OVER_TIME") { ry.veneno = num(e, "Duration", 3); ry.tVeneno = num(e, "Amount", 2) / num(e, "Cooldown", .05f); fxPon("ArcSpawner", -1); } else if (txt(e, "Type") == "SPEED") { redLento = num(e, "Modifier", .7f); redLentoT = num(e, "Duration", 3); } } } } } }
        q.p = b; q.falta -= st; q.rastro += st;
        if (a.nom == "RoyceSnipeOrb" && q.rastro >= 120) { q.rastro = 0; ryCampos.push_back({q.p, 5}); }      // TrailDamageField cada 60; aqui cada 120, con el mismo ancho cubierto
        bool pared = false; if (a.nom != "RoyceSlam" && a.vel < 3500) { V2 e = empuje(q.p); if (a.botes > 0 && !paredZona.empty()) { V2 z = empujeZona({q.p.x - q.d.x * st, q.p.y - q.d.y * st}, q.p); e.x += z.x; e.y += z.y; } float L = hypotf(e.x, e.y); pared = L > 2;
            if (pared && a.botes > 0 && q.botes > 0) { q.botes--; e.x /= L; e.y /= L; float dn = q.d.x * e.x + q.d.y * e.y; if (dn < 0) { q.d.x -= 2 * dn * e.x; q.d.y -= 2 * dn * e.y; } q.p.x += e.x * (L + 2); q.p.y += e.y * (L + 2); q.dio = false; suenaEn("SFX/Player Sounds/Weapon_Jumper_Ricco", q.p.x, q.p.y); pared = false; } }
        if (q.falta <= 0 || pared) { q.viva = false; if (!a.fxEstalla.empty()) fxPonEn(a.fxEstalla, q.p.x, q.p.y);
            if (a.nom == "RoyceClusterbombGP") { if (ryEnElipse(q.p, red, a.radio, a.radioY)) ryDanaRed(a.dano, q.d, 0, "RoyceClusterbombGP");
                for (int k = 0; k < pSpark.nHijas; k++) { float g = 6.2831853f * k / pSpark.nHijas; RyBala h; h.p = q.p; h.d = {cosf(g), sinf(g)}; h.arma = q.arma; h.clase = 1; h.falta = .5f; h.vz = 400; nuevas.push_back(h); } } }
    }
    ryBalas.insert(ryBalas.end(), nuevas.begin(), nuevas.end()); ryBalas.erase(std::remove_if(ryBalas.begin(), ryBalas.end(), [](const RyBala& q) { return !q.viva; }), ryBalas.end());
    // el rastro de SnipeOrb: dano y lentitud mientras se pisa
    static float tic = 0; bool pisa = false; for (auto& k : ryCampos) { k.queda -= dt; pisa |= ryEnElipse(k.p, red, 125, .75f); }
    ryCampos.erase(std::remove_if(ryCampos.begin(), ryCampos.end(), [](const RyCampo& k) { return k.queda <= 0; }), ryCampos.end());
    if (pisa && dt > 0) { redLento = .4f; redLentoT = std::max(redLentoT, .12f); if ((tic += dt) >= .15f) { ryDanaRed(2 * tic / .15f, {1, 0}, 0, "RoyceSnipeOrb"); tic = 0; } }
    if (ry.veneno > 0) { static float tv = 0; ry.veneno -= dt; if ((tv += dt) >= .2f || ry.veneno <= 0) { ryDanaRed(std::min(9.9f, ry.tVeneno * tv), {1, 0}, 0, "RoyceTracker"); tv = 0; } if (ry.veneno <= 0) fxQuita("ArcSpawner", -1); }
    for (auto& l : ryLineas) l.t += dt; ryLineas.erase(std::remove_if(ryLineas.begin(), ryLineas.end(), [](const RyLinea& l) { return l.t > .5f; }), ryLineas.end());
}

// ---- una funcion: cargar, soltar y volver ----
static void ryEmpieza(int i, float ang) {
    const RyArma& a = ryMano[i]; ry.atq = i; ry.atFase = 1; ry.atT = 0; ry.atAng = ang; vivas[ry.c].ang = ang; V2 p = ryLugar();
    if (a.nom != "RoyceHide") ry.oculto = 0;      // ClearOnAttack
    if (a.carga > 0) { ryVuelve(a.gCarga); if (!a.sCarga.empty()) suenaEn(a.sCarga.c_str(), p.x, p.y); if (!a.fxCarga.empty()) fxPon(a.fxCarga, ry.c); ryEventoArma("OnWeaponCharging", a.nom); }
}
static bool ryAtaque(float dt) {      // true mientras dura
    if (ry.atq < 0) return false; if (ry.atq >= (int)ryMano.size()) { ry.atq = -1; return false; } const RyArma& a = ryMano[ry.atq]; ry.atT += dt;
    if (ry.atFase == 1) { if (ry.atT < a.carga) return true; if (!a.fxCarga.empty()) fxQuita(a.fxCarga, ry.c); ry.atFase = 2; ry.atT = 0; if (!a.gFuego.empty()) ryVuelve(a.gFuego); ryDispara(ry.atq, ryLugar(), ry.atAng); return true; }
    if (ry.blkFalta > 0) { const float L = ryMano[ry.atq].alcance; float st = std::min(ry.blkFalta, L / BLINK_DURA * dt); V2 p = ryLugar(), q = p; for (float s = st; s > 0; s -= 20) q = mueve(q, {ry.blk.x * std::min(20.f, s), ry.blk.y * std::min(20.f, s)}); ryPon(q); ry.blkFalta -= st;
        if (hypotf(q.x - p.x, q.y - p.y) < st * .3f) ry.blkFalta = 0; if (ry.blkFalta <= 0) { ry.blkFalta = 0; if (!a.fxEstalla.empty()) fxPonEn(a.fxEstalla, q.x, q.y); } return true; }
    if (ry.atT < a.quieto) return true; ry.atq = -1; return false;
}

// ---- el plan ----
static V2 ryBlinkA(V2 p, float ang, float L) { while (L > 0) { float st = std::min(20.f, L); V2 q = mueve(p, {cosf(ang) * st, -sinf(ang) * st}); float h = hypotf(q.x - p.x, q.y - p.y); p = q; L -= st; if (h < st * .3f) break; } return p; }
// dentro de las paredes de la pelea, con sitio para el cuerpo
static bool ryDentro(V2 p) { size_t n = paredZona.size(); if (n < 3) return true; bool d = false; for (size_t i = 0, j = n - 1; i < n; j = i++) { V2 u = paredZona[i], v = paredZona[j]; if ((u.y > p.y) != (v.y > p.y) && p.x < (v.x - u.x) * (p.y - u.y) / (v.y - u.y) + u.x) d = !d;
        float ex = v.x - u.x, ey = v.y - u.y, L = std::max(1.f, ex * ex + ey * ey), k = std::max(0.f, std::min(1.f, ((p.x - u.x) * ex + (p.y - u.y) * ey) / L)); if (hypotf(p.x - u.x - ex * k, p.y - u.y - ey * k) < 28) return false; } return d; }
static float ryDistancia(int i) { const RyArma& a = ryMano[i]; return std::max(90.f, std::min(a.fija, a.canon + a.alcance) * (a.nom == "RoyceBomb" ? 0 : .7f)); }      // a que distancia le conviene usar cada una
static void ryPlanea(V2 red) {
    ry.plan.clear(); ry.ej = 0; ry.gasto = 0; V2 p = ryLugar(); ry.plan.push_back({p, -1, 0, 0}); std::vector<int> con; for (size_t i = 0; i < ryMano.size(); i++) if (ryAtaca((int)i)) con.push_back((int)i);
    int bk = ryBusca("RoyceBlink"), hd = ryBusca("RoyceHide"); V2 o = red; if (redOculta > 0) o = ry.visto;      // con Mask() va a donde la vio
    for (int n = 0; n < 5 && !con.empty(); n++) {
        int i = con[rand() % con.size()]; if (n == 0) for (int k : con) if (ryMano[k].coste > ryMano[i].coste) i = k;      // primero la mas cara: luego no llega
        float queda = BARRA_MAX - ry.gasto; if (ryMano[i].coste > queda) { for (int k : con) if (ryMano[k].coste < ryMano[i].coste) i = k; if (ryMano[i].coste > queda) break; }
        float D = ryDistancia(i), da = hypotf(o.x - p.x, o.y - p.y);
        if (da > D + 250 && bk >= 0 && queda >= ryMano[bk].coste + ryMano[i].coste) { float a = atan2f(-(o.y - p.y), o.x - p.x); ry.plan.push_back({p, bk, a, ry.gasto}); ry.gasto += ryMano[bk].coste; p = ryBlinkA(p, a, std::min(ryMano[bk].alcance, da - 90)); ry.plan.push_back({p, -1, 0, ry.gasto}); queda = BARRA_MAX - ry.gasto; }
        V2 mejor = p; float md = 1e9f;      // un sitio desde donde le llegue, a mano y a la vista
        for (int k = 0; k < 14; k++) { float a = 6.2831853f * (k + rand() % 100 / 100.f) / 14, r = D * (.75f + .3f * (rand() % 100) / 100); V2 q{o.x + cosf(a) * r, o.y + sinf(a) * r}; V2 e = empuje(q); if (e.x * e.x + e.y * e.y > 4 || !ryDentro(q) || !lineaLibre(p, q) || !lineaLibre(q, o)) continue;
            float d = hypotf(q.x - p.x, q.y - p.y) + rand() % 80; if (d < md && d * COSTE_PIXEL + ryMano[i].coste <= queda) { md = d; mejor = q; } }
        if (md > 1e8f && (da > D * 1.3f || !lineaLibre(p, o))) break;
        ry.gasto += hypotf(mejor.x - p.x, mejor.y - p.y) * COSTE_PIXEL; p = mejor; ry.plan.push_back({p, -1, 0, ry.gasto}); ry.plan.push_back({p, i, atan2f(-(o.y - p.y), o.x - p.x), ry.gasto}); ry.gasto += ryMano[i].coste; ryEventoArma("OnFocusAttack", ryMano[i].nom);
    }
    if (hd >= 0 && ry.gasto + ryMano[hd].coste <= BARRA_MAX) { ry.plan.push_back({p, hd, 0, ry.gasto}); ry.gasto += ryMano[hd].coste; }
    if (ry.gasto + 6 < BARRA_MAX) { float a = atan2f(-(p.y - o.y), p.x - o.x) + (rand() % 100 - 50) / 60.f; V2 q = ryBlinkA(p, a, std::min(360.f, (BARRA_MAX - ry.gasto) / COSTE_PIXEL)); ry.gasto += hypotf(q.x - p.x, q.y - p.y) * COSTE_PIXEL; ry.plan.push_back({q, -1, 0, ry.gasto}); }      // con lo que queda, se aparta
    if (ry.plan.size() < 2 || std::none_of(ry.plan.begin(), ry.plan.end(), [](const RyPaso& s) { return s.arma >= 0; })) { std::vector<V2> cm = iaCamino(ryLugar(), o); float g = 0; V2 a = ryLugar(); ry.plan.resize(1); for (auto& q : cm) { g += hypotf(q.x - a.x, q.y - a.y) * COSTE_PIXEL; if (g > 60) break; a = q; ry.plan.push_back({q, -1, 0, g}); } ry.gasto = std::min(g, 60.f); }
    int n = 0; for (auto& s : ry.plan) n += s.arma >= 0; argAtaques = n; ry.planes++; std::string v; for (auto& s : ry.plan) if (s.arma >= 0) v += " " + ryMano[s.arma].nom; apunta("  > Royce planea:%s (barra %.0f)\n", v.c_str(), ry.gasto);
}
// por donde va su fantasma en el instante k (0..1) del plan
static V2 ryFantasma(float k, float& ang, size_t& hasta, int& arma) {
    float g = k * ry.gasto; V2 p = ry.plan[0].p; hasta = 0; arma = -1; for (size_t i = 1; i < ry.plan.size(); i++) { const RyPaso& s = ry.plan[i], &a = ry.plan[i - 1]; if (s.arma >= 0) { if (s.gastado > g) break; ang = s.ang; arma = s.arma; hasta = i; p = s.p; continue; }
        float de = a.gastado + (a.arma >= 0 ? ryMano[a.arma].coste : 0); if (s.p.x != a.p.x || s.p.y != a.p.y) ang = atan2f(-(s.p.y - a.p.y), s.p.x - a.p.x); if (g < s.gastado && s.gastado > de) { float f = std::max(0.f, (g - de) / (s.gastado - de)); p = {a.p.x + (s.p.x - a.p.x) * f, a.p.y + (s.p.y - a.p.y) * f}; hasta = i - 1; if (f > 0) arma = -1; break; } p = s.p; arma = -1; hasta = i; }
    return p;
}
static bool ryDerrotado() { lua_getglobal(L, "royceDefeated"); bool v = lua_toboolean(L, -1); lua_pop(L, 1); return v; }
// combate.cpp: se queda sin vida
static void royceCae(int c) {
    if (c != ry.c || ry.est >= RY_CAIDO) return; Viva& w = vivas[c]; w.vida = 0; w.aturde = 0; fxQuita("DebuffBack", c); fxQuita("DebuffFront", c); bool eje = ry.est == RY_EJECUTA; ry.vidas++; ry.atq = -1; ry.blkFalta = 0; ry.oculto = 0; ry.plan.clear(); ryBalas.clear(); ryCampos.clear(); ry.veneno = 0; fxQuita("ArcSpawner", -1);
    apunta("  combate: Royce se queda sin vida (%d); a Red le ha quitado %.0f\n", ry.vidas, ry.dano); ryEstado(RY_CAIDO); ryVuelve("RoycePowerLost");
    if (ryCopia) {      // cada vez que cae pierde una funcion; sin ninguna, se acabo (es lo que mira su guion con GetNumActivePowers)
        if (!ryMano.empty()) { size_t k = rand() % ryMano.size(); apunta("  > la copia pierde %s; le quedan %d\n", ryMano[k].nom.c_str(), (int)ryMano.size() - 1); ryMano.erase(ryMano.begin() + k); }
        if (ryMano.empty()) { lua_pushboolean(L, 1); lua_setglobal(L, "royceDefeated"); } } if (eje) { ryEvento("OnExecuteEnd"); ryEvento("OnRecoveryBegin"); }
    ryEvento("OnPlayerLifeLost"); if (ryDerrotado()) ryEstado(RY_FIN);
}
// ArmorCoverage y Vulnerability: de frente aguanta; por la espalda, mas dano
static float royceDano(int c, float d) { if (c != ry.c || ryCopia) return d; static float arco = 0, vul = 1; if (arco == 0) { auto& u = iaUnis["Royce"].u; arco = num(u, "ArmorCoverage", 240) * 3.14159265f / 360; vul = num(u, "Vulnerability", 1.5f); }
    V2 p = ryLugar(); float a = atan2f(-(G.red->y - p.y), G.red->x - p.x); return fabsf(difAng(a, vivas[c].ang)) > arco ? d * vul : d; }

static void ryAnda(V2 yo, V2 q, float vel, float dt, bool mira, V2 red) {
    float dx = q.x - yo.x, dy = q.y - yo.y, d = hypotf(dx, dy); if (d < 8) { ryCuerpo("RoyceIdleTemp"); return; }
    V2 n = mueve(yo, {dx / d * std::min(vel * dt, d), dy / d * std::min(vel * dt, d)}); ryPon(n); bool va = hypotf(n.x - yo.x, n.y - yo.y) > vel * dt * .2f; if (!va) ry.lado = -ry.lado;
    float m = atan2f(-dy, dx), g = 12 * dt, f = difAng(m, vivas[ry.c].ang); vivas[ry.c].ang += std::max(-g, std::min(g, f)); (void)mira; (void)red; ryCuerpo(va ? "RoyceRunTemp" : "RoyceIdleTemp");
}
// los guiones reparten las cartas al cargar, antes de que haya unidades: hasta que el mundo anda, no encontrarlo no cierra la busqueda
static void ryBuscaUni(bool enMarcha) {
    static bool mirado = false; if (mirado) return; mirado = enMarcha;
    PARA_VIVOS(size_t, k) if ((cosas[k].nombre == "Royce" || cosas[k].nombre == "DarkPlayer") && vivas[k].tipo >= 0) { mirado = true; ry.c = (int)k; esRoyce = (int)k; ryCopia = cosas[k].nombre == "DarkPlayer"; ry.gr = uniTipos[vivas[k].tipo].gr; ry.visto = {cosas[k].x, cosas[k].y}; vivas[k].vida = uniTipos[vivas[k].tipo].hp;
        nota("%s: vida %.0f en (%.0f, %.0f), %d funciones\n", cosas[k].nombre.c_str(), vivas[k].vida, cosas[k].x, cosas[k].y, (int)ryMano.size()); }
}
static int ryCuantas() { return (int)ryMano.size(); }
static void ryPonVida(int c, float v) { if (c == ry.c && ry.c >= 0) { ryVida = v; vivas[c].vida = v; } }
// dt: el del mundo; dtR: el de verdad (el plan no va con el mundo, que esta parado)
static void roycePaso(float dt, float dtR, V2 red) {
    ryBuscaUni(true); if (ry.c < 0 || !cosas[ry.c].activa) return;
    if (!ryMano.empty()) { if (ryBalas.empty()) ryArmas = ryMano; else if (ryArmas.size() < ryMano.size()) ryArmas.resize(ryMano.size()); }
    Viva& w = vivas[ry.c]; V2 yo = ryLugar(); const float VEL = uniTipos[w.tipo].vel; if (redOculta <= 0) ry.visto = red; ryBalasPaso(dt, red);
    w.sig += ((ry.oculto > 0 ? .2f : 1.f) - w.sig) * std::min(1.f, dtR * 6); if (ry.oculto > 0) ry.oculto -= dt; for (float& e : ry.enf) e -= dt;
    if (ry.est == RY_FIN) return; ry.t += ry.est == RY_PLANEA || ry.est == RY_EJECUTA ? dtR : dt;
    if (ry.est == RY_CAIDO) { if (ry.t < 2.5f) return; ryArmas = ryMano; w.vida = ryVidaMax(); ry.barra = BARRA_MAX; ryEstado(RY_LIBRE); ry.espera = 2.5f; ryVuelve("RoyceIdleTemp"); ryEvento("OnPlayerRevive"); return; }
    const bool redTurno = fase == F_PLANEA || fase == F_EJECUTA;
    if (ry.est == RY_PLANEA) {      // ensena el plan; hablando (sin mando), espera
        float k = ry.t / RY_PLANO; if (k < 1 || !royceMando) return; ry.plan.empty() ? (void)0 : (void)(ry.ej = 1); ryEstado(RY_EJECUTA); sonidoToca("SFX/Player Sounds/FocusExecute", C_EFECTO, false); ryEvento("OnFocusExecute"); return; }
    if (ry.est == RY_EJECUTA) {
        float q = dtR * MUNDO_EJ * RED_EJ; for (auto& v : fxVivas) if (v.cosa == ry.c && fxAnims[v.a].vid >= 0) v.t += q - dt;      // su cuerpo, al ritmo al que va el
        if (ryAtaque(q)) return; yo = ryLugar(); float queda = VEL * q;
        while (ry.ej < ry.plan.size()) { const RyPaso s = ry.plan[ry.ej]; if (s.arma >= 0) { ry.ej++; ryEmpieza(s.arma, s.ang); return; }
            float dx = s.p.x - yo.x, dy = s.p.y - yo.y, d = hypotf(dx, dy); if (d > 400 && ry.ej && ry.plan[ry.ej - 1].arma >= 0) { ry.ej++; continue; } if (d > 1) w.ang = atan2f(-dy, dx); if (d <= queda) { yo = s.p; queda -= d; ry.ej++; ryPon(yo); } else { yo.x += dx / d * queda; yo.y += dy / d * queda; ryPon(yo); ryCuerpo("RoyceRunTemp"); return; } }
        ry.barra = std::max(0.f, BARRA_MAX - ry.gasto); ryEstado(RY_RECUPERA); ryEvento("OnExecuteEnd"); ryEvento("OnRecoveryBegin"); ry.gr.clear(); ryCuerpo("RoyceIdleTemp"); return; }
    if (w.aturde > 0) { if (ry.atq >= 0) { ry.atq = -1; ry.blkFalta = 0; } ryCuerpo("RoyceIdleTemp"); return; }
    if (ry.est == RY_RECUPERA) { if (ry.t > RETRASO_REGEN) ry.barra = std::min(BARRA_MAX, ry.barra + REGEN * dt);
        if (ry.barra >= BARRA_MAX) { fxQuita("RoyceReloading", ry.c); ryEstado(RY_LIBRE); fxPon("RoyceReloadComplete", ry.c); ry.espera = 2 + rand() % 25 / 10.f; ryEvento("OnFocusRecovered"); } }
    if (dt <= 0) return; if (ryAtaque(dt)) return;
    if (!royceMando || G.sinMando) { ryCuerpo("RoyceIdleTemp"); float g = 6 * dt, f = difAng(atan2f(-(red.y - yo.y), red.x - yo.x), w.ang); w.ang += std::max(-g, std::min(g, f)); return; }
    if (ry.est == RY_LIBRE && !redTurno && (roycePide || (royceFoco && (ry.espera -= dt) <= 0))) {
        roycePide = false; ryEstado(RY_PLANEA); ryVuelve("RoyceIdleTemp"); sonidoToca("SFX/Player Sounds/FocusBegin", C_EFECTO, false); ryEvento("OnFocusBegin"); ryPlanea(red); return; }
    // andar: a media distancia y dando vueltas; recuperandose, mas lejos
    V2 o = ry.visto; float dx = yo.x - o.x, dy = yo.y - o.y, d = std::max(1.f, hypotf(dx, dy)), D = ry.est == RY_RECUPERA ? 620 : 380; bool ve = lineaLibre(yo, o);
    if ((ry.tLado -= dt) <= 0) { ry.tLado = 1.2f + rand() % 20 / 10.f; if (rand() % 2) ry.lado = -ry.lado; }
    if (!ve && ry.est == RY_LIBRE) { V2 q = haciaPunto(yo, o, ry.cam, ry.tCam, dt); ryAnda(yo, q, VEL, dt, false, o); }
    else { float k = std::max(-1.f, std::min(1.f, (D - d) / 120)), tx = -dy / d * ry.lado, ty = dx / d * ry.lado, vx = dx / d * k + tx * (1 - .7f * fabsf(k)), vy = dy / d * k + ty * (1 - .7f * fabsf(k)); ryAnda(yo, {yo.x + vx * 200, yo.y + vy * 200}, VEL, dt, true, o); }
    // una funcion suelta: solo con la barra llena (como Red) y a tiro
    static float suelta = 1.5f; if (ry.est == RY_LIBRE && ve && redOculta <= 0 && (suelta -= dt) <= 0) { suelta = 1.4f + rand() % 12 / 10.f; std::vector<int> v; for (size_t i = 0; i < ryMano.size() && i < 8; i++) if (ry.enf[i] <= 0 && (ryAtaca((int)i) ? d < ryMano[i].fija + 40 : ryEs((int)i, "RoyceHide") ? ry.oculto <= 0 && rand() % 4 == 0 : d > 550)) v.push_back((int)i);
        if (!v.empty()) ryEmpieza(v[rand() % v.size()], atan2f(-(o.y - yo.y), o.x - yo.x)); }
}

// ---- dibujo ----
template <class S> static void ryVideo(S aPant, float esc, const std::string& n, V2 p, float ang, float t, float alfa, uint32_t col) {
    auto it = fxPorNombre.find(n); if (it == fxPorNombre.end() || fxAnims[it->second].vid < 0) return; const FxAnim& a = fxAnims[it->second]; const Anim& A = fxVideos[a.vid].an; const float ESCALA_VID = escVid(A); int nf = fxNf(a), dir = 0;
    if (a.angulos > 1) { ang = fmodf(ang, 6.2831853f); if (ang < 0) ang += 6.2831853f; float ps = 6.2831853f / a.angulos; dir = (int)((ang + ps / 2) / ps) % a.angulos; }
    float L = fxLargo(a); GLuint tx = fxVideoTex(a.vid, dir * nf + fxImagen(a, L > 0 ? fmodf(t, L) : 0)); if (!tx) return; sinPremult.insert(tx); float x, y, w = A.w / ESCALA_VID / 2 * a.esc * esc, h = A.h / ESCALA_VID / 2 * a.esc * esc; aPant(p.x + a.ox, p.y + a.oy, x, y);
    cuadroUI(tx, x - w, y - h, x + w, y + h, 0, 0, 1, 1, (col & 0xffffff) | (uint32_t)(alfa * 255) << 24);
}
template <class S> static void ryImagen(S aPant, float esc, const std::string& n, V2 p, float alto, float es, float ang, float alfa) {
    auto it = fxPorNombre.find(n); if (it == fxPorNombre.end() || fxAnims[it->second].imgs.empty()) return; const FxAnim& a = fxAnims[it->second]; const FxImg& m = a.imgs[(int)(relojG * 30) % a.imgs.size()]; float x, y; aPant(p.x, p.y, x, y);
    uint32_t c = (uint32_t)(std::min(1.f, a.b * alfa) * 255) << 16 | (uint32_t)(std::min(1.f, a.g * alfa) * 255) << 8 | (uint32_t)(std::min(1.f, a.r * alfa) * 255); cuadroGiro(fxPags[m.pag], x, y - alto * .866f * esc, m, es * a.esc * esc, ang, false, false, c);
}
template <class S> static void royceDibuja(S aPant, float esc, float dt) {
    if (ry.c < 0) return;
    for (auto& k : ryCampos) ryImagen(aPant, esc, "OrbUpgradeDamageFieldFX", k.p, 0, 1, 0, std::min(1.f, k.queda));
    for (auto& l : ryLineas) { float v = 1 - l.t / .5f; for (int i = 0; i < 16; i++) { float s = (i + .5f) / 16; ryImagen(aPant, esc, "SnipeProjectileTrailA", {l.a.x + (l.b.x - l.a.x) * s, l.a.y + (l.b.y - l.a.y) * s}, 70, .5f * v, atan2f(l.b.y - l.a.y, l.b.x - l.a.x), v); } }
    for (auto& q : ryBalas) { if (q.clase == 2) { ryImagen(aPant, esc, "LoadBombLoop", q.p, 0, .75f, 0, 1); continue; } if (q.clase == 1) { ryImagen(aPant, esc, pSpark.hGr, q.p, pSpark.hOz + q.z, pSpark.hEsc, 0, 1); continue; }
        if (q.arma < (int)ryArmas.size()) { const RyArma& a = ryArmas[q.arma]; ryImagen(aPant, esc, a.gr, q.p, a.oz, a.esc, atan2f(q.d.y, q.d.x), 1); } }
    static float A = 0; A = std::max(0.f, std::min(1.f, A + (ry.est == RY_PLANEA ? dt : -dt) * 4));
    if (A > 0) {
        rectUI(0, 0, 960, 544, 0xff0d0d20, .30f * A); V2 c = ryLugar(); const float PASO = 64; float x, y;
        for (float wy = floorf((c.y - 1000) / PASO) * PASO; wy <= c.y + 1000; wy += PASO) for (float wx = floorf((c.x - 1000) / PASO) * PASO; wx <= c.x + 1000; wx += PASO) { float d = hypotf(wx - c.x, wy - c.y); if (d > 1000) continue; aPant(wx, wy, x, y); if (x < -4 || x > 964 || y < -4 || y > 548) continue; rectUI(x - 2, y - 2, x + 2, y + 2, 0xff0f99ff, A * (.6f * (1 - d / 1000) + .3f)); }
        if (ry.est == RY_PLANEA && !ry.plan.empty()) {
            float ang = vivas[ry.c].ang; size_t h = 0; int arma = -1; V2 p = ryFantasma(std::min(1.f, ry.t / RY_PLANO), ang, h, arma);
            auto puntos = [&](V2 a, V2 b, float cada, float r, uint32_t col) { float L = hypotf(b.x - a.x, b.y - a.y); for (float s = 0; s < L; s += cada) { aPant(a.x + (b.x - a.x) * s / L, a.y + (b.y - a.y) * s / L, x, y); rectUI(x - r, y - r, x + r, y + r, col, .9f); } };
            for (size_t i = 1; i <= h && i < ry.plan.size(); i++) { const RyPaso& s = ry.plan[i]; if (s.arma < 0) { puntos(ry.plan[i - 1].p, s.p, 24, 2, 0xffb0d8ff); continue; } if (s.arma >= (int)ryMano.size()) continue; const RyArma& a = ryMano[s.arma]; float l = ryAtaca(s.arma) ? a.canon + std::min(a.alcance, 800.f) : 0; puntos(s.p, {s.p.x + cosf(s.ang) * l, s.p.y - sinf(s.ang) * l}, 18, 3, 0xff0f99ff); aPant(s.p.x, s.p.y, x, y); rectUI(x - 6, y - 6, x + 6, y + 6, 0xff0f60ff, .9f); }
            if (h < ry.plan.size()) puntos(ry.plan[h].p, p, 24, 2, 0xffb0d8ff);
            ryVideo(aPant, esc, arma < 0 ? (ryCopia ? "MuseRun" : "RoyceRunTemp") : ryMano[arma].gFuego.empty() ? (ryCopia ? "MuseIdle" : "RoyceIdleTemp") : ryMano[arma].gFuego, p, ang, ry.t, .7f, 0xff70b0ff);      // el que se mueve, medio transparente
        }
    }
    // su vida, encima (APROXIMADO: una barra propia)
    const Viva& w = vivas[ry.c]; if (hudVida.v > 0 && (banderas["ShowdownBegins"] || (ryCopia && cosas[ry.c].activa)) && ry.est < RY_CAIDO && w.sig > .5f) { V2 p = ryLugar(); float x, y; aPant(p.x, p.y - 215, x, y); float f = std::max(0.f, w.vida / std::max(1.f, ryVidaMax())), W = 46;
        rectUI(x - W - 2, y - 2, x + W + 2, y + 7, 0xff000000, .6f * hudVida.v); rectUI(x - W, y, x - W + 2 * W * f, y + 5, 0xff3040ff, hudVida.v); for (int i = 0; i < 4 - ry.vidas && !ryCopia; i++) rectUI(x - W + i * 9, y + 10, x - W + i * 9 + 6, y + 14, 0xffffffff, .8f * hudVida.v); }
}
static void royceInforme() { if (ry.c >= 0) nota("  Royce en (%.0f, %.0f); camara a (%.0f, %.0f), fija %d, %d objetivos\n", cosas[ry.c].x, cosas[ry.c].y, G.cam.x, G.cam.y, (int)G.camFija, (int)G.camObj.size()); if (ry.c >= 0) nota("  Royce: %s, vida %.0f, barra %.0f, %d veces sin vida, %d planes, %.0f de dano a Red, %d disparos en marcha, mando %d, foco %d\n", NOM_RY[ry.est], vivas[ry.c].vida, ry.barra, ry.vidas, ry.planes, ry.dano, (int)ryBalas.size(), (int)royceMando, (int)royceFoco); }
