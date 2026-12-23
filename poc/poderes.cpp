// Funciones que se consiguen en Welcome01: Spark() (arma ClusterbombGP) y Blink (arma Blink). Codigo propio.
// Los numeros salen de los XML de la copia del jugador (PlayerWeapons.xml), ya exportados por ia.py a IA.txt (lineas X y P):
// se leen al arrancar con los mismos mapas que usa iadatos.cpp (iaArmas, iaProys). Aqui no hay ningun numero del juego escrito a mano
// salvo los que se marcan como APROXIMADO.
//
// Spark(): un proyectil recto (ClusterbombGP) que estalla al tocar una unidad, un obstaculo, su objetivo o al acabar su alcance;
// al estallar hace dano en un radio y suelta SpawnCount bombitas (Clusterbomb2) repartidas en circulo, que vuelan hacia fuera y
// estallan a su vez. Blink: Red sale disparada en linea recta (el alcance del proyectil Blink) y, al llegar, aparta a los que esten cerca.
// Las que se consiguen en la mejora (se equipan en HandScreen, mejora.cpp): Bounce() (arma Jumper) y Mask() (arma Hide).
// Bounce(): un proyectil que va hacia el fijado y, al tocar a alguien, salta al enemigo mas cercano (NumJumps, JumpRange) con menos dano,
// velocidad y tamano (JumpDamageMultiplier...). Red se queda quieta un rato (DisableOwnerForDuration).
// Mask(): el efecto HideStealth del arma (Duration, Modifier): Red casi transparente y los enemigos dejan de verla; se acaba al atacar
// (ClearOnAttack) y el siguiente golpe es critico (GuaranteeNextProjectileCrit). La recarga empieza al acabar (CooldownStoppedInStealth).

struct PoderDatos {
    bool ok = false;
    // arma
    float alcanceFijar = 350, arcoFijar = 62, quieta = .45f, enfria = .7f, canon = 25, coste = 20; bool enPlan = false; std::string sFuego, sFuego2, grAnim, fxFuego;
    // proyectil
    float vel = 3000, alcance = 300, dano = 0, radio = 0, radioY = 1, empuje = 0; std::string grProy, grEstalla, sEstalla;
    // bombitas (Spark)
    int nHijas = 0; float hVel = 0, hDano = 0, hRadio = 0, hRadioY = 1, hOz = 0, hEsc = 1; std::string hGr, hEstalla, hSon; bool hUnaVez = false;
};
static PoderDatos pSpark, pBlink, pBounce, pMask;
static float enfSpark = 0, enfBlink = 0, enfBounce = 0, enfMask = 0, tQuieta = 0;      // tQuieta: Red sin moverse ni atacar (Bounce: DisableOwnerForDuration)
struct BounceDatos { int saltos = 0; float rSalto = 0, mDano = 1, mVel = 1, mEsc = 1, esc = 1, oz = 0; std::string grFuera; } bD;
static float maskDura = 0, maskOpac = 0; static bool maskCrit = false; static std::string maskSon;      // lo que falta para poder volver a lanzarlos (Cooldown); lo usa tambien la interfaz

static PoderDatos leePoder(const char* arma) {
    PoderDatos d; auto iw = iaArmas.find(arma); if (iw == iaArmas.end()) { nota("poderes: no esta el arma %s en IA.txt\n", arma); return d; }
    const Attrs& w = iw->second; auto ip = iaProys.find(txt(w, "Projectile")); if (ip == iaProys.end()) { nota("poderes: %s sin proyectil\n", arma); return d; }
    const Attrs& p = ip->second; d.ok = true;
    d.alcanceFijar = num(w, "AutoLockRange", 350); d.arcoFijar = num(w, "AutoLockArcDistance", 62); d.quieta = num(w, "DisableOwnerForDuration", 0);
    d.enfria = num(w, "Cooldown", .5f); d.canon = num(w, "BarrelLength", 0); d.coste = num(w, "StaminaCost", 20); d.enPlan = sino(w, "CanFireWhilePlanning", false);
    d.sFuego = sinBarra(txt(w, "FireSound")); d.sFuego2 = sinBarra(txt(w, "FireSound2")); d.grAnim = txt(w, "Graphic"); d.fxFuego = txt(w, "FireFx");
    d.vel = num(p, "Speed", 3000); d.alcance = num(p, "Range", 300);
    d.dano = p.count("DamageLow") ? (num(p, "DamageLow", 0) + num(p, "DamageHigh", 0)) / 2 : num(p, "Damage", 0);
    d.radio = num(p, "DamageRadius", 0); d.radioY = num(p, "DamageRadiusScaleY", 1); d.empuje = num(p, "ImpactVelocity", 0);
    d.grProy = txt(p, "Graphic"); d.grEstalla = txt(p, "DetonateGraphic"); d.sEstalla = sinBarra(txt(p, "DetonateSound"));
    auto ih = iaProys.find(txt(p, "SpawnOnDetonate"));
    if (ih != iaProys.end()) { const Attrs& h = ih->second; d.nHijas = (int)num(p, "SpawnCount", 0);
        d.hVel = num(h, "Speed", 300); d.hDano = h.count("DamageLow") ? (num(h, "DamageLow", 0) + num(h, "DamageHigh", 0)) / 2 : num(h, "Damage", 0);
        d.hRadio = num(h, "DamageRadius", 0); d.hRadioY = num(h, "DamageRadiusScaleY", 1); d.hOz = num(h, "Thing.OffsetZ", 0); d.hEsc = num(h, "Thing.Scale", 1);
        d.hGr = txt(h, "Graphic"); d.hEstalla = txt(h, "DetonateGraphic"); d.hSon = sinBarra(txt(h, "DetonateSound")); d.hUnaVez = sino(h, "NoDamageOverlap", false); }
    for (std::string* s : {&d.sFuego, &d.sFuego2, &d.sEstalla, &d.hSon, &d.grProy, &d.grEstalla, &d.hGr, &d.hEstalla, &d.fxFuego}) if (*s == "null") s->clear();
    return d;
}
static void preparaPoderes() {
    pSpark = leePoder("ClusterbombGP"); pBlink = leePoder("Blink");
    if (pSpark.ok) nota("poderes: Spark() %.0f/s, alcance %.0f, dano %.0f en %.0f, %d bombitas de %.0f en %.0f (%s); quieta %.2f s, cada %.2f s\n",
                        pSpark.vel, pSpark.alcance, pSpark.dano, pSpark.radio, pSpark.nHijas, pSpark.hDano, pSpark.hRadio, pSpark.hGr.c_str(), pSpark.quieta, pSpark.enfria);
    pBounce = leePoder("Jumper"); pMask = leePoder("Hide");
    if (pBounce.ok) { const Attrs& p = iaProys[txt(iaArmas["Jumper"], "Projectile")];
        bD.saltos = (int)num(p, "NumJumps", 0); bD.rSalto = num(p, "JumpRange", 0); bD.mDano = num(p, "JumpDamageMultiplier", 1); bD.mVel = num(p, "JumpSpeedMultiplier", 1);
        bD.mEsc = num(p, "JumpScaleMultiplier", 1); bD.esc = num(p, "Thing.Scale", 1); bD.oz = num(p, "Thing.OffsetZ", 0); bD.grFuera = txt(p, "DissipateGraphic"); if (bD.grFuera == "null") bD.grFuera.clear();
        nota("poderes: Bounce() %.0f/s, alcance %.0f, dano %.0f, %d saltos de %.0f (x%.2f dano); quieta %.2f s, cada %.2f s, Turn() %.0f\n", pBounce.vel, pBounce.alcance, pBounce.dano, bD.saltos, bD.rSalto, bD.mDano, pBounce.quieta, pBounce.enfria, pBounce.coste); }
    if (pMask.ok) { for (auto& e : iaEfectosArma["Hide"]) if (txt(e, "Type") == "STEALTH") { maskDura = num(e, "Duration", 0); maskOpac = num(e, "Modifier", 0); maskSon = sinBarra(txt(e, "Sound")); }
        maskCrit = sino(iaArmas["Hide"], "GuaranteeNextProjectileCrit", false);
        nota("poderes: Mask() %.2f s oculta (opacidad -%.0f%%), critico %d, cada %.0f s, Turn() %.0f\n", maskDura, maskOpac * 100, (int)maskCrit, pMask.enfria, pMask.coste); }
    if (pBlink.ok) nota("poderes: Blink %.0f de salto, aparta a %.0f con %.0f; cada %.2f s; Turn(): Spark %.0f de barra, Blink %.0f%s\n", pBlink.alcance, pBlink.radio, pBlink.empuje, pBlink.enfria, pSpark.coste, pBlink.coste, pBlink.enPlan ? " (se salta al planear)" : "");
}

// un proyectil de Spark (madre o bombita)
struct PoderProy { V2 p, d; float vel, falta, oz, esc, z = 0, vz = 0; bool hija, vivo = true; int objetivo = -1, tanda = 0; };
static std::vector<PoderProy> poderProys; static int tandaSpark = 0; static std::unordered_map<int, std::vector<int>> tocadosTanda;
static int sparksG = 0, blinksG = 0;

// ---- Mask() ----
static int masksG = 0, bouncesG = 0, rebotesG = 0;
static int maskGrupo = -1; static float maskNiebla = 0;      // su ambiente en bucle y la niebla que deja (StealthCloudSpawner: StealthCloud cada 0,2 s)
static void maskCalla() { if (maskGrupo >= 0) sonidoGrupoQuita(maskGrupo, .4f); maskGrupo = -1; }
static void ponMascara(V2 p) {
    redOculta = maskDura; enfMask = 0; if (maskCrit) critRed = true; masksG++;
    if (!pMask.fxFuego.empty()) fxPonEn(pMask.fxFuego, p.x, p.y);
    if (!pMask.sFuego.empty()) sonidoToca(pMask.sFuego, C_EFECTO, false); if (!pMask.sFuego2.empty() && rand() % 10 < 4) sonidoToca(pMask.sFuego2, C_EFECTO, false, 1.33f);
    maskCalla(); if (!maskSon.empty() && sonidoToca(maskSon, C_EFECTO, true, .6f, .2f)) maskGrupo = sUltGrupo[sLimpia(maskSon)]; maskNiebla = 0;
    disparaArg("OnWeaponFired", "Hide"); apunta("  combate: Mask() en (%.0f, %.0f): oculta %.2f s\n", p.x, p.y, maskDura);
}
static void quitaMascara(const char* por) { if (redOculta > 0) { redOculta = 0; maskCalla(); enfMask = pMask.enfria; apunta("  combate: Mask() se acaba (%s)\n", por); } }
static void mascaraPaso(float dt) {
    if (redOculta > 0 && (maskNiebla -= dt) <= 0) { maskNiebla = .2f; fxPonEn("StealthCloud", G.red->x, G.red->y); }
    if (redOculta > 0) { if ((redOculta -= dt) <= 0) { redOculta = 0; maskCalla(); enfMask = pMask.enfria; apunta("  combate: Mask() se acaba (tiempo)\n"); } }
    else enfMask -= dt;
    enfBounce -= dt;
}
// dano en una elipse (radio, radio*radioY) a las unidades y obstaculos con vida; con 'tanda', cada uno una vez por Spark (NoDamageOverlap)
static void danaEnArea(V2 o, float radio, float radioY, float dano, int tanda, const char* arma) {
    if (radio <= 0 || dano <= 0) return;
    for (size_t c = 0; c < vivas.size(); c++) {
        if (!blanco((int)c) && !obsViva((int)c)) continue;
        V2 z = dondeDa((int)c); float dx = z.x - o.x, dy = (z.y - o.y) / std::max(radioY, .01f), r = radio + radioDe((int)c) * .5f;
        if (dx * dx + dy * dy > r * r) continue;
        if (tanda > 0) { auto& v = tocadosTanda[tanda]; if (std::find(v.begin(), v.end(), (int)c) != v.end()) continue; v.push_back((int)c); }
        golpe((int)c, dano, false, arma);
    }
}
static void estallaSpark(PoderProy& q) {
    const PoderDatos& d = pSpark; q.vivo = false;
    if (!q.hija) {
        if (!d.grEstalla.empty()) fxPonEn(d.grEstalla, q.p.x, q.p.y);
        if (!d.sEstalla.empty()) suenaEn(d.sEstalla.c_str(), q.p.x, q.p.y);
        danaEnArea(q.p, d.radio, d.radioY, d.dano, 0, "Spark()");
        // SpawnsEvenlySpaced: las bombitas, repartidas en circulo
        for (int k = 0; k < d.nHijas; k++) { float a = 6.2831853f * k / d.nHijas; PoderProy h; h.p = q.p; h.d = {cosf(a), sinf(a)}; h.vel = d.hVel;
            // APROXIMADO: las bombitas son LOB sin alcance en sus datos; vuelan 0,5 s hacia fuera con un arco de su OffsetZ
            h.falta = d.hVel * .5f; h.oz = d.hOz; h.esc = d.hEsc; h.hija = true; h.tanda = q.tanda; h.vz = 400; poderProys.push_back(h); }
    } else {
        if (!d.hEstalla.empty()) fxPonEn(d.hEstalla, q.p.x, q.p.y);
        if (!d.hSon.empty()) suenaEn(d.hSon.c_str(), q.p.x, q.p.y);
        danaEnArea(q.p, d.hRadio, d.hRadioY, d.hDano, d.hUnaVez ? q.tanda : 0, "Spark()");
    }
}
static void disparaSpark(V2 p, float ang, int objetivo) {
    const PoderDatos& d = pSpark; PoderProy q; q.d = {cosf(ang), -sinf(ang)}; q.p = {p.x + q.d.x * d.canon, p.y + q.d.y * d.canon};
    q.vel = d.vel; q.falta = d.alcance; q.oz = 70; q.esc = 1; q.hija = false; q.objetivo = objetivo; q.tanda = ++tandaSpark; tocadosTanda[q.tanda].clear();
    // DetonateAtTarget: con un objetivo fijado mas cerca que el alcance, estalla en el
    if (objetivo >= 0) { float dx = cosas[objetivo].x - q.p.x, dy = cosas[objetivo].y - q.p.y; q.falta = std::min(q.falta, sqrtf(dx * dx + dy * dy)); }
    poderProys.push_back(q); sparksG++; quitaMascara("Spark()");
    if (!d.sFuego.empty()) sonidoToca(d.sFuego, C_EFECTO, false); if (!d.sFuego2.empty() && rand() % 10 < 4) sonidoToca(d.sFuego2, C_EFECTO, false, 1.33f);
    disparaArg("OnWeaponFired", "ClusterbombGP");
    apunta("  combate: Spark() hacia %.0f grados%s\n", ang * 57.2958f, objetivo >= 0 ? " (fijado)" : "");
}
static void bouncePaso(float dt);      // mas abajo
static void poderesPaso(float dt) {
    bouncePaso(dt); mascaraPaso(dt);
    for (size_t i = 0; i < poderProys.size(); i++) { PoderProy& q = poderProys[i]; if (!q.vivo) continue;
        float st = q.vel * dt; q.p.x += q.d.x * st; q.p.y += q.d.y * st; q.falta -= st;
        if (q.hija) { q.vz -= 1024 * dt * 2; q.z = std::max(0.f, q.z + q.vz * dt); if (q.falta <= 0) { PoderProy c = q; estallaSpark(c); poderProys[i].vivo = false; } continue; }
        bool choca = q.falta <= 0;
        if (!choca) { V2 e = empuje(q.p); choca = e.x * e.x + e.y * e.y > 4; }                         // CheckObstacleImpact
        if (!choca) for (size_t c = 0; c < vivas.size() && !choca; c++) if (blanco((int)c) || obsViva((int)c)) {      // CheckUnitImpact
            V2 z = dondeDa((int)c); float dx = z.x - q.p.x, dy = z.y - q.p.y, r = radioDe((int)c); if (dx * dx + dy * dy < r * r) choca = true; }
        if (choca) { PoderProy c = q; estallaSpark(c); poderProys[i].vivo = false; }
    }
    poderProys.erase(std::remove_if(poderProys.begin(), poderProys.end(), [](const PoderProy& q) { return !q.vivo; }), poderProys.end());
}
// ---- Bounce() ----
struct BounceProy { V2 p, d; float vel, dano, esc, falta; int obj, saltos, ultimo = -1; bool vivo = true; };
static std::vector<BounceProy> bounces;
static void disparaBounce(V2 p, float ang, int obj) {
    BounceProy q; q.d = {cosf(ang), -sinf(ang)}; q.p = {p.x + q.d.x * pBounce.canon, p.y + q.d.y * pBounce.canon}; q.vel = pBounce.vel; q.dano = pBounce.dano; q.esc = bD.esc;
    q.falta = pBounce.alcance; q.obj = obj; q.saltos = bD.saltos; bounces.push_back(q); bouncesG++; quitaMascara("Bounce()");
    if (!pBounce.fxFuego.empty()) fxPonEn(pBounce.fxFuego, q.p.x, q.p.y);
    if (!pBounce.sFuego.empty()) sonidoToca(pBounce.sFuego, C_EFECTO, false); if (!pBounce.sFuego2.empty() && rand() % 10 < 4) sonidoToca(pBounce.sFuego2, C_EFECTO, false, 1.33f);
    disparaArg("OnWeaponFired", "Jumper"); apunta("  combate: Bounce() hacia %.0f grados%s\n", ang * 57.2958f, obj >= 0 ? " (fijado)" : "");
}
static void bouncePaso(float dt) {
    for (auto& q : bounces) { if (!q.vivo) continue;
        // APROXIMADO: con objetivo vivo, el proyectil lo persigue (asi salta de uno a otro); sin el, recto
        if (q.obj >= 0 && (uniViva(q.obj) || obsViva(q.obj))) { V2 z = dondeDa(q.obj); float dx = z.x - q.p.x, dy = z.y - q.p.y, L = std::max(1.f, sqrtf(dx * dx + dy * dy)); q.d = {dx / L, dy / L}; }
        float st = q.vel * dt; q.p.x += q.d.x * st; q.p.y += q.d.y * st; q.falta -= st;
        int toca = -1; for (size_t c = 0; c < vivas.size() && toca < 0; c++) if ((int)c != q.ultimo && (blanco((int)c) || obsViva((int)c))) {
            V2 z = dondeDa((int)c); float dx = z.x - q.p.x, dy = z.y - q.p.y, r = radioDe((int)c); if (dx * dx + dy * dy < r * r) toca = (int)c; }
        if (toca >= 0) {
            golpe(toca, q.dano, false, "Bounce()"); suenaEn("SFX/Player Sounds/Weapon_Jumper_Ricco", q.p.x, q.p.y);
            int sig = -1; float mejor = bD.rSalto * bD.rSalto;          // el siguiente: la unidad viva mas cercana (no la recien tocada)
            if (q.saltos > 0) for (size_t c = 0; c < vivas.size(); c++) if ((int)c != toca && blanco((int)c)) { float dx = cosas[c].x - q.p.x, dy = cosas[c].y - q.p.y, d2 = dx * dx + dy * dy; if (d2 < mejor) { mejor = d2; sig = (int)c; } }
            if (sig >= 0) { q.obj = sig; q.ultimo = toca; q.saltos--; q.dano *= bD.mDano; q.vel *= bD.mVel; q.esc *= bD.mEsc; q.falta = bD.rSalto + 100; rebotesG++; }
            else { q.vivo = false; if (!bD.grFuera.empty()) fxPonEn(bD.grFuera, q.p.x, q.p.y); }
        } else if (q.falta <= 0) { q.vivo = false; if (!bD.grFuera.empty()) fxPonEn(bD.grFuera, q.p.x, q.p.y); }
    }
    bounces.erase(std::remove_if(bounces.begin(), bounces.end(), [](const BounceProy& q) { return !q.vivo; }), bounces.end());
}
template <class S> static void poderesDibuja(S aPant, float escPant) {
    { auto ip = fxPorNombre.find(pBounce.grProy); if (ip != fxPorNombre.end() && !fxAnims[ip->second].imgs.empty()) for (auto& q : bounces) {
        const auto& im = fxAnims[ip->second].imgs[(int)(relojG * 30) % fxAnims[ip->second].imgs.size()]; float x, y; aPant(q.p.x, q.p.y, x, y);
        cuadroGiro(fxPags[im.pag], x, y - bD.oz * .866f * escPant, im, q.esc * escPant, atan2f(-q.d.y, q.d.x), false, false, 0x00ffffff); } }
    for (auto& q : poderProys) { const std::string& n = q.hija ? pSpark.hGr : pSpark.grProy; auto ip = fxPorNombre.find(n); if (ip == fxPorNombre.end() || fxAnims[ip->second].imgs.empty()) continue;
        const auto& im = fxAnims[ip->second].imgs[(int)(relojG * 30) % fxAnims[ip->second].imgs.size()]; float x, y; aPant(q.p.x, q.p.y, x, y);
        cuadroGiro(fxPags[im.pag], x, y - (q.oz + q.z) * .866f * escPant, im, q.esc * escPant, atan2f(-q.d.y, q.d.x), false, false, 0x00ffffff); }
}

// Blink: Red recorre 'alcance' en linea recta en muy poco tiempo, chocando con las paredes; al llegar, el empujon (DamageRadius, ImpactVelocity)
struct BlinkEstado { bool activo = false; V2 d{0, 0}; float falta = 0; } blinkE;
static const float BLINK_DURA = .1f;        // APROXIMADO: el proyectil Blink tiene Fuse 0,075 s; Red recorre el salto en 0,1 s
static void empiezaBlink(V2 p, float ang) {
    const PoderDatos& d = pBlink; blinkE.activo = true; blinkE.d = {cosf(ang), -sinf(ang)}; blinkE.falta = d.alcance; blinksG++;
    if (!d.fxFuego.empty()) fxPonEn(d.fxFuego, p.x, p.y);
    if (!d.sFuego.empty()) sonidoToca(d.sFuego, C_EFECTO, false); if (!d.sFuego2.empty() && rand() % 10 < 4) sonidoToca(d.sFuego2, C_EFECTO, false, 1.33f);
    disparaArg("OnWeaponFired", "Blink");
    apunta("  combate: Blink desde (%.0f, %.0f) hacia %.0f grados\n", p.x, p.y, ang * 57.2958f);
}
// Blink al planear (CanFireWhilePlanning): donde quedaria Red, a pasos de 10 contra las paredes (como pasoBlink, sin tiempo)
static V2 destinoBlink(V2 p, float ang) {
    V2 d{cosf(ang), -sinf(ang)}; float falta = pBlink.alcance;
    while (falta > 0) { float st = std::min(10.f, falta); V2 q = mueve(p, {d.x * st, d.y * st}); float h = sqrtf((q.x - p.x) * (q.x - p.x) + (q.y - p.y) * (q.y - p.y)); p = q; falta -= st; if (h < st * .3f) break; }
    return p;
}
static V2 pasoBlink(V2 p, float dt) {          // devuelve donde queda Red
    if (!blinkE.activo) return p;
    const PoderDatos& d = pBlink; float st = std::min(blinkE.falta, d.alcance / BLINK_DURA * dt); V2 q = mueve(p, {blinkE.d.x * st, blinkE.d.y * st});
    float hecho = sqrtf((q.x - p.x) * (q.x - p.x) + (q.y - p.y) * (q.y - p.y)); blinkE.falta -= st;
    if (blinkE.falta <= 0 || hecho < st * .3f) {        // llega (o una pared lo para)
        blinkE.activo = false; if (!d.grEstalla.empty()) fxPonEn(d.grEstalla, q.x, q.y);
        for (size_t c = 0; c < vivas.size(); c++) if (uniViva((int)c)) { float dx = cosas[c].x - q.x, dy = (cosas[c].y - q.y) / std::max(d.radioY, .01f);
            if (dx * dx + dy * dy < d.radio * d.radio) { float L = std::max(1.f, sqrtf(dx * dx + dy * dy)); V2 np = mueve({cosas[c].x, cosas[c].y}, {dx / L * d.empuje * .15f, dy / L * d.empuje * .15f}); cosas[c].x = np.x; cosas[c].y = np.y; } }      // APROXIMADO: el empujon como un desplazamiento de 0,15 s a ImpactVelocity
        apunta("  combate: Blink llega a (%.0f, %.0f)\n", q.x, q.y);
    }
    return q;
}
