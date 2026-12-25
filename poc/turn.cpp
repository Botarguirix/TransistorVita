// Turn(): planear, ejecutar y recuperar. Codigo propio, escrito a partir de como se ve en el juego y de los numeros de sus datos
// (PlayerUnits.xml: barra, gasto por distancia, espera y ritmo de recarga, velocidades al ejecutar; PlayerWeapons.xml: coste de cada funcion).
// - NADA -R-> PLANEA: el mundo se para; Red se queda y se mueve un fantasma. Lo planeado es una lista de pasos: puntos por los que pasa
//   (gastan barra por la distancia) y acciones (una funcion en un punto, con su angulo; gastan su coste). L quita la ultima accion y lo
//   andado despues; sin acciones, vuelve al principio. Sin barra no se anda ni se planea nada mas.
// - PLANEA -R-> EJECUTA: Red recorre la lista muy deprisa con el mundo casi parado; cada accion sale al llegar a ella.
// - EJECUTA -fin de la lista-> RECUPERA: tras una espera la barra se rellena; llena -> NADA.
// Eventos de guion: OnFocusBegin, OnFocusAttack, OnFocusUndo, OnFocusExecute, OnRecoveryBegin, OnFocusRecovered, OnStaminaEmpty.
// APROXIMADO: cada accion sale al instante en su punto (juego.cpp la anima deprisa); vista previa solo de Crash y Breach.
#include <set>
enum { F_NADA, F_PLANEA, F_EJECUTA, F_RECUPERA };
static const char* NOM_FASE[] = {"NONE", "PLANNING", "EXECUTING", "RECOVERING"};
static int fase = F_NADA;
static const float COSTE_PIXEL0 = .05625f; static float BARRA_MAX = 100, COSTE_PIXEL = COSTE_PIXEL0, COSTE_CRASH = 20, REGEN = 30;      // cambian con las mejoras
static const float RETRASO_REGEN = 1.5f, MUNDO_EJ = .15f, ATAQUE_EJ = .03f, RED_EJ = 40;   // PlayerUnits.xml, PlayerWeapons.xml
static float barra = BARRA_MAX, esperaRecarga = 0;
static bool focoSi = true;                         // EnableFocus / DisableFocus
static std::set<std::string> controlNo;            // ToggleControl: los apagados (Focus, Undo, UndoAlt, Attack1...)
// un paso del plan: un punto del camino (arma < 0) o una accion (arma: 0 Crash, 1 Breach, 2 Spark(), 3 Blink, 4 Bounce(), 5 Mask()).
// gastado: la barra gastada antes de este paso (para deshacer y para la interfaz)
// arma 6: usar la cosa 'cosa', sin coste
struct PasoPlan { V2 p; float gastado; int arma; float ang, coste; int cosa = -1; };
static std::vector<PasoPlan> plan; static size_t ejSig = 0;      // al ejecutar: el siguiente paso
static V2 redFija; static float angFija, barraIni; static int turnos = 0, ataquesPlaneados = 0, deshechos = 0;
static bool avisadaVacia = false;
static std::string panelTxt; static float panelT = 0, panelA = 0;          // DisplayInfoPanelText: texto de ayuda abajo, el tiempo que diga
static std::set<int> infoApagada;                                             // ToggleCustomInfo: fichas de cosas apagadas
static std::set<int> invisPlan; static std::vector<int> escondidas;      // SetThingProperty VisibleInPlanning = false: no se dibuja mientras se planea
static void escondePlan(bool si) {
    if (si) { escondidas.clear(); for (int c : invisPlan) if (c >= 0 && cosas[c].activa && cosas[c].dib >= 0 && !oculto[cosas[c].dib]) { oculto[cosas[c].dib] = true; escondidas.push_back(c); } }
    else { for (int c : escondidas) if (cosas[c].activa && cosas[c].dib >= 0) oculto[cosas[c].dib] = false; escondidas.clear(); }
}
static bool controlSi(const char* n) { return !controlNo.count(n); }
static void cambiaFase(int f) {
    int antes = fase; fase = f; nota("  > Turn(): %s -> %s (barra %.0f) [%.2f]\n", NOM_FASE[antes], NOM_FASE[f], barra, relojG);
    if (f == F_PLANEA) escondePlan(true); else if (antes == F_PLANEA) escondePlan(false);
    argAtaques = (int)std::count_if(plan.begin(), plan.end(), [](const PasoPlan& q) { return q.arma >= 0; });
    if (f == F_PLANEA) disparaTipo("OnFocusBegin");
    else if (f == F_EJECUTA) disparaTipo("OnFocusExecute");
    else if (f == F_RECUPERA) { if (antes == F_EJECUTA) disparaTipo("OnExecuteEnd"); disparaTipo("OnRecoveryBegin"); }
    else if (f == F_NADA && antes == F_RECUPERA) disparaTipo("OnFocusRecovered");
}
static bool pideTurn = false;                      // ToggleFocus (guion) o el ultimo aliento: lo hace el bucle del juego (necesita la posicion de Red)
static float redAliento = 1;                       // LastStandHealth de Red (SetLifeProperty): a 0 en el duelo con Royce, sin ultimo aliento
static int aliento(float antes) {                   // 1: se queda en 1 y Turn() solo; 2: se queda en 1 (Limiter_NoAutoFocus); 0: nada
    if (redAliento <= 0 || royceTurno || fase != F_NADA || !focoSi || !banderas["PlayerArmed"]) return 0;
    if (contadores["Limiter_NoAutoFocus"] <= 0) { pideTurn = true; return 1; }
    return antes > 1 ? 2 : 0;
}
static bool puedeTurn() { return fase == F_NADA && !royceTurno && focoSi && controlSi("Focus") && barra >= BARRA_MAX && banderas["PlayerArmed"]; }
static float gastado() { return barraIni - barra; }
static void planPunto(V2 q) { plan.push_back({q, gastado(), -1, 0, 0}); }
static void avisaVacia() { if (barra <= 0 && !avisadaVacia) { avisadaVacia = true; disparaTipo("OnStaminaEmpty"); } }
static void pasTurn();      // mejoras.cpp
// R: empezar a planear (Red se queda en redFija) o ejecutar lo planeado
static void turnoEmpieza(V2 p, float ang) {
    cambiaFase(F_PLANEA); turnos++; redFija = p; angFija = ang; barraIni = barra; plan.clear(); planPunto(p); avisadaVacia = false;
    sonidoToca("SFX/Player Sounds/FocusBegin", C_EFECTO, false);
}
static float ceboT = 0;
static void turnoEjecuta() { pasTurn(); hayCebo = true; cebo = redFija; ceboT = 0; cambiaFase(F_EJECUTA); sonidoToca("SFX/Player Sounds/FocusExecute", C_EFECTO, false); ejSig = 0; }
// el fantasma se ha movido de a a b este fotograma: gasta barra y anota el punto
static void turnoAnda(V2 a, V2 b) {
    float d = hypotf(b.x - a.x, b.y - a.y); if (d < .01f) return;
    barra -= d * COSTE_PIXEL; planPunto(b); avisaVacia();
}
// Blink planeado: el fantasma salta hasta q (no gasta por la distancia: el coste es el de la funcion)
static void turnoSalta(V2 q) { planPunto(q); }
// cuanto puede andar el fantasma este fotograma (sin barra no se mueve)
static float turnoLimite() { return barra > 0 ? barra / COSTE_PIXEL : 0; }
static const char* ARMA_T[] = {"Slam", "Snipe", "ClusterbombGP", "Blink", "Jumper", "Hide", "Use", "Sidearm", "Hook", "Tracker", "Charm", "Heal", "Bomb", "Orb", "Uppercut", "Might", "Summon"}, *CONTROL_T[] = {"Attack1", "Attack2", "Attack3", "Attack4"};
static bool turnoAtaca(V2 p, float ang, int arma, float coste = -1) {          // una funcion al planear: la anota como accion
    if (coste < 0) coste = arma ? BREACH_COSTE : COSTE_CRASH;
    int ran = ranuraDe(ARMA_T[arma]);      // el control es el de la ranura que lleva la funcion
    if (barra < coste || !controlSi(CONTROL_T[ran < 0 ? 0 : ran])) { sonidoToca("SFX/Player Sounds/CannotFocus", C_EFECTO, false); return false; }
    plan.push_back({p, gastado(), arma, ang, coste}); barra -= coste; ataquesPlaneados++;
    sonidoToca("SFX/Player Sounds/FocusAction", C_EFECTO, false);
    disparaArg("OnFocusAttack", ARMA_T[arma]); return true;      // la cabecera puede nombrar funciones
}
// X junto a algo usable al planear: se apunta en el plan (OnFocusUse) y se usa al pasar por ahi al ejecutar
static bool turnoUsa(V2 p, int c) {
    if (c < 0) return false; for (auto& s : plan) if (s.arma == 6 && s.cosa == c) return false;
    PasoPlan q{p, gastado(), 6, 0, 0}; q.cosa = c; plan.push_back(q); sonidoToca("SFX/Player Sounds/FocusAction", C_EFECTO, false); apunta("  > Turn(): usar %u planeado\n", cosas[c].id);
    for (auto& d : disp) if (d.tipo == "OnFocusUse" && (d.nombres.empty() || std::find(d.cosasDe.begin(), d.cosasDe.end(), c) != d.cosasDe.end())) lanzaD(d, cosas[c].id);
    return true;
}
static bool turnoTiene(int arma) { for (auto& s : plan) if (s.arma == arma) return true; return false; }
static bool turnoDeshace(V2& p) {                   // L
    if (!controlSi("Undo") && !controlSi("UndoAlt")) return false;
    size_t k = plan.size(); while (k > 1 && plan[k - 1].arma < 0) k--;      // k-1: la ultima accion (si la hay)
    if (k > 1) { barra = barraIni - plan[k - 1].gastado; p = plan[k - 1].p; plan.resize(k - 1); }
    else { barra = barraIni; plan.resize(1); p = redFija; }
    avisadaVacia = false; deshechos++; sonidoToca("SFX/Player Sounds/FocusUndoAlt", C_EFECTO, false); disparaTipo("OnFocusUndo"); return true;
}
// barra ya gastada por lo ejecutado (para la interfaz)
static float turnoGastoEj() { float g = 0; for (size_t i = 0; i < ejSig && i < plan.size(); i++) g = std::max(g, plan[i].gastado + plan[i].coste); return g; }
// ejecutar: avanza Red por el plan. Devuelve el angulo de una accion que toca lanzar ya (o -1) y su funcion en 'arma'. sx, sy: hacia donde va
static bool ejAtaca = false;      // Red carga o dispara dentro de Turn: el mundo va a FocusSimulationAttackSlow (0,03) y ella a 0,03 x 40 = 1,2 (medido en el juego: 1,08 s de un Breach() a otro)
static float ejRitmo() { return (ejAtaca ? ATAQUE_EJ : MUNDO_EJ) * RED_EJ; }
static bool atacandoEj = false; static float atacandoT = 0;     // una accion planeada esta saliendo: lo pone y lo quita juego.cpp
static float turnoPasoEj(V2& p, float dt, float vel, float& sx, float& sy, int& arma) {
    sx = sy = 0;
    if (atacandoEj) { if ((atacandoT += dt) < 2) return -1; atacandoEj = false; }      // 2 s reales como mucho, por si la animacion se corta
    float queda = vel * MUNDO_EJ * RED_EJ * dt;
    while (ejSig < plan.size()) {
        const PasoPlan& s = plan[ejSig];
        if (s.arma == 6) { int c = s.cosa; ejSig++; usa(c); continue; }
        if (s.arma >= 0) { ejSig++; arma = s.arma; atacandoEj = true; atacandoT = 0; return s.ang; }
        float dx = s.p.x - p.x, dy = s.p.y - p.y, d = sqrtf(dx * dx + dy * dy);
        if (d > 0) { sx = dx / d; sy = -dy / d; }
        if (d <= queda) { p = s.p; queda -= d; ejSig++; } else { p.x += dx / d * queda; p.y += dy / d * queda; return -1; }
    }
    cambiaFase(F_RECUPERA); esperaRecarga = RETRASO_REGEN; sonidoToca("SFX/Player Sounds/FocusRecovery", C_EFECTO, false); return -1;
}
static void turnoPaso(float dt) {                   // recuperar
    if (hayCebo && fase != F_EJECUTA && (ceboT += dt) > .5f) hayCebo = false;      // los enemigos vuelven a buscar a Red
    if (fase != F_RECUPERA) return;
    if (esperaRecarga > 0) { esperaRecarga -= dt; return; }
    barra = std::min(BARRA_MAX, barra + REGEN * dt); if (barra >= BARRA_MAX) cambiaFase(F_NADA);
}
// lo que el mundo avanza este fotograma
static float turnoDtMundo(float dt) { fase_ejecuta = fase == F_EJECUTA; float d = fase == F_PLANEA || royceTurno == 1 ? 0 : fase == F_EJECUTA ? dt * (ejAtaca ? ATAQUE_EJ : MUNDO_EJ) : royceTurno == 2 ? dt * MUNDO_EJ : dt;
    dtDeRed = fase == F_EJECUTA ? dt * ejRitmo() : d; return d; }
static void anilloPlan(float x, float y, uint32_t c, float a) {      // ovalo hueco del camino, como los del original
    rectUI(x - 4, y - 4, x + 4, y - 2, c, a); rectUI(x - 4, y + 2, x + 4, y + 4, c, a); rectUI(x - 8, y - 2, x - 4, y + 2, c, a); rectUI(x + 4, y - 2, x + 8, y + 2, c, a);
}
// vista previa del dano (visto en el original): una linea por ataque planeado que alcanza a la unidad y la vida que quedaria.
// APROXIMADO: cuenta Crash() y Breach() con la misma forma que sus proyectiles y el COMBO tras Crash(); no la espalda ni las mejoras
static float turnoPrevision(int c, std::vector<std::string>& lineas) {
    float vida = vivas[c].vida; if (fase != F_PLANEA) return vida; bool aturdida = vivas[c].aturde > 0;
    const V2 z = dondeDa(c); const float R = radioDe(c);
    // la unidad mas cercana a la Red planeada es el blanco: en ella salen tambien los ataques que no llegan (APROXIMADO)
    bool blancoCerca = !plan.empty(); if (blancoCerca) { const V2 r = plan.back().p; const float mia = hypotf(z.x - r.x, z.y - r.y);
        for (int o = 0; o < (int)vivas.size() && o < (int)cosas.size(); o++) if (o != c && vivas[o].tipo >= 0 && vivas[o].vida > 0 && cosas[o].activa && !aliada(o)) { const V2 w = dondeDa(o); if (hypotf(w.x - r.x, w.y - r.y) < mia) { blancoCerca = false; break; } } }
    for (auto& q : plan) { if (q.arma != 0 && q.arma != 1) continue;
        float dx = z.x - q.p.x, dy = z.y - q.p.y, ux = cosf(q.ang), uy = -sinf(q.ang), a = dx * ux + dy * uy, l = fabsf(dx * uy - dy * ux);
        const bool da = q.arma ? a > BREACH_CANON - BREACH_X - R && a < BREACH_ALCANCE + BREACH_CANON + BREACH_X + R && l < BREACH_Y + R
                               : a > CRASH_CANON + BALA_X0 - R && a < CRASH_ALCANCE + CRASH_CANON + BALA_X1 + R && l < BALA_Y + R;
        if (!da) { if (blancoCerca) lineas.push_back(std::string("> ") + (q.arma ? "Breach(): " : "Crash(): ") + "0 (FUERA DE ALCANCE)"); continue; }
        const bool combo = q.arma == 1 && aturdida; const float d = (q.arma ? BREACH_DANO : CRASH_DANO) * (combo ? COMBO_MULT : 1);
        vida = std::max(0.f, vida - d); if (q.arma == 0) aturdida = true;
        lineas.push_back(std::string("> ") + (q.arma ? "Breach(): " : "Crash(): ") + std::to_string((int)d) + (combo ? " (COMBO)" : ""));
    }
    return vida;
}
// al planear (aproximado al original): el mundo un poco mas oscuro, la cuadricula de puntos (DotGridComponent, cian 41,253,207), el camino grabado
// y la vista previa de cada ataque (Crash: su barrido corto; Breach: su linea de 800)
static float planA = 0;           // fundido de entrada y salida del aspecto de planear
template <class S> static void turnoDibuja(S aPant, float esc, float dt) {
    planA = std::max(0.f, std::min(1.f, planA + (fase == F_PLANEA ? dt : -dt) * 4));
    escOscura = planA;
    cosaRoja = -1; if (fase == F_PLANEA) { float a = redAng; apuntado = -1; if (apuntaBreach({red.x, red.y}, a, true) && apuntado >= 0 && apuntado < (int)cosas.size() && vivas[apuntado].tipo >= 0) cosaRoja = apuntado; }
    if (planA > 0) { sinOscurecer.assign(obs.size(), 0); for (int c = 0; c < (int)vivas.size() && c < (int)cosas.size(); c++) if (vivas[c].obs >= 0 && cosas[c].dib >= 0) sinOscurecer[cosas[c].dib] = 1; }
    if (planA > 0) {
        const float PASO = 64; float x0, y0, x1, y1; aPant(redFija.x, redFija.y, x0, y0); (void)x0; (void)y0;
        // puntos de la cuadricula en el mundo, dentro de la pantalla y a menos de 1000 de donde empezo el turno
        float wx0 = redFija.x - 1000, wy0 = redFija.y - 1000;
        for (float wy = floorf(wy0 / PASO) * PASO; wy <= redFija.y + 1000; wy += PASO) for (float wx = floorf(wx0 / PASO) * PASO; wx <= redFija.x + 1000; wx += PASO) {
            float dx = wx - redFija.x, dy = wy - redFija.y, d = sqrtf(dx * dx + dy * dy); if (d > 1000) continue;
            aPant(wx, wy, x1, y1); if (x1 < -4 || x1 > 964 || y1 < -4 || y1 > 548) continue;
            float a = planA * (.5f * (1 - d / 1000) + .25f); rectUI(x1 - 4, y1 - 1, x1 + 4, y1 + 1, 0xffa0d060, a); rectUI(x1 - 2, y1 - 2, x1 + 2, y1 + 2, 0xffa0d060, a);      // ovalos verdeazulados, como en el original
        }
        if (fase == F_PLANEA) {
            int np = 0; for (auto& q : plan) if (q.arma < 0 && np++ % 6 == 0) { aPant(q.p.x, q.p.y, x1, y1); anilloPlan(x1, y1, 0xff30c8ff, .9f); }
            for (auto& a : plan) { if (a.arma < 0) continue;
                uint32_t col = a.arma == 1 ? 0xff30c8ff : 0xff40a0ff;
                if (a.arma <= 1) { float dx = cosf(a.ang), dy = -sinf(a.ang), largo = a.arma ? BREACH_ALCANCE : CRASH_ALCANCE + CRASH_CANON;
                    for (float s = 40; s <= largo; s += 80) { aPant(a.p.x + dx * s, a.p.y + dy * s, x1, y1); anilloPlan(x1, y1, col, a.arma ? .9f - .5f * s / largo : .9f); } }
                aPant(a.p.x, a.p.y, x1, y1); rectUI(x1 - 6, y1 - 6, x1 + 6, y1 + 6, col, .9f);
            }
        }
    }
    (void)esc;
    if (sobreT >= 0) {      // visto en el original: la pantalla se oscurece un momento al quedarse sin vida. Tiempos APROXIMADOS
        sobreT += dt; float oscuro = std::max(0.f, std::min(1.f, std::min(sobreT - .5f, 3.f - sobreT)));
        if (oscuro > 0) rectUI(0, 0, 960, 544, 0xff000000, .6f * oscuro);
        if (sobreT > 3) sobreT = -1;
    }
    if (panelT > 0) panelT -= dt; panelA = std::max(0.f, std::min(1.f, panelA + (panelT > 0 ? dt : -dt) * 4));
    if (panelA > 0 && !panelTxt.empty()) {
        if (panelTxt == textoDe("Hint_NoDeathPenaltyContinue")) {      // cartel de sobrecarga del original: ancho y con esquinas verdes. Medidas APROXIMADAS
            float w = anchoTexto(fuenteChica, panelTxt, 1), v = panelA * infoUI;
            rectUI(248, 322, 712, 392, 0xd8000000, v);
            for (int i = 0; i < 4; i++) { float x = i & 1 ? 712 : 248, y = i & 2 ? 392 : 322, sx = i & 1 ? -1 : 1, sy = i & 2 ? -1 : 1;
                rectUI(std::min(x, x + 22 * sx), std::min(y, y + 3 * sy), std::max(x, x + 22 * sx), std::max(y, y + 3 * sy), 0xff7ee05a, v);
                rectUI(std::min(x, x + 3 * sx), std::min(y, y + 16 * sy), std::max(x, x + 3 * sx), std::max(y, y + 16 * sy), 0xff7ee05a, v); }
            escribe(fuenteChica, panelTxt, 480 - w / 2, 357 - fuenteChica.inter / 2, 0xffffffff, 1, v);
        } else {
        float e = .9f, w = anchoTexto(fuenteChica, panelTxt, e), h = fuenteChica.inter * e, x0 = 480 - w / 2, y0 = 358 - h / 2, v = panelA * infoUI;      // InfoPanel (960, 710)
        rectUI(x0 - 14, y0 - 8, x0 + w + 14, y0 + h + 6, 0xc0000000, v); escribe(fuenteChica, panelTxt, x0, y0, 0xffffffff, e, v);
        }
    }
}
static std::string turnoInforme() {
    char b[200]; snprintf(b, sizeof b, "  Turn(): fase %s, barra %.0f, %d turnos, %d ataques planeados, %d deshechos, plan de %d pasos, %d ultimos alientos%s\n", NOM_FASE[fase], barra, turnos, ataquesPlaneados, deshechos,
                          (int)plan.size(), alientosG, focoSi ? "" : ", desactivado por guion"); return b;
}

// ---- funciones de guion ----
static int fEnableFocus(lua_State* l) { if (esDos(l)) { conRetraso(l, [] { royceFoco = true; }); return 0; } conRetraso(l, [] { focoSi = true; }); return 0; }
static int fDisableFocus(lua_State* l) { if (esDos(l)) { conRetraso(l, [] { royceFoco = false; }); return 0; } conRetraso(l, [] { focoSi = false; }); return 0; }
static int fToggleFocus(lua_State* l) { if (esDos(l)) { conRetraso(l, [] { roycePide = true; }); return 0; } conRetraso(l, [] { pideTurn = true; }); return 0; }
static int fGetStamina(lua_State* l) { lua_pushnumber(l, barra); return 1; }
static int fGetHealthFraction(lua_State* l) { lua_pushnumber(l, redVida / RED_VIDA); return 1; }
static int fToggleControl(lua_State* l) {
    std::vector<std::string> ns; std::string n = texto(l, "Name");
    lua_getfield(l, 1, "Names"); if (lua_istable(l, -1)) { lua_pushnil(l); while (lua_next(l, -2)) { if (lua_isstring(l, -1)) ns.push_back(lua_tostring(l, -1)); lua_pop(l, 1); } } lua_pop(l, 1);
    if (ns.empty() && !n.empty()) ns.push_back(n);
    lua_getfield(l, 1, "Enabled"); bool si = lua_toboolean(l, -1); lua_pop(l, 1);
    conRetraso(l, [ns, si] { for (auto& x : ns) if (si) controlNo.erase(x); else controlNo.insert(x); });
    return 0;
}
// GetClosest: de las cosas de Destination*, la mas cercana a la de Name/Id (Player = Red o su fantasma) dentro de Distance; su Id o 0
static int fGetClosest(lua_State* l) {
    std::vector<int> de, a; junta(l, de, "DestinationId", "DestinationIds", "DestinationName", "DestinationNames"); junta(l, a, "Id", "Ids", "Name", "Names");
    V2 q = a.empty() ? *G.red : lugar(a[0]); double dm = campo(l, "Distance", 0); float lim = dm > 0 ? dm * dm : 1e30f; int mejor = 0;
    for (int c : de) if (c >= 0 && cosas[c].activa) { V2 p = lugar(c); float d2 = (p.x - q.x) * (p.x - q.x) + (p.y - q.y) * (p.y - q.y); if (d2 <= lim) { lim = d2; mejor = cosas[c].id; } }
    lua_pushnumber(l, mejor); return 1;
}
static void grupoCambia(lua_State* l, bool mete) {
    std::string g = texto(l, "Name"); std::vector<int> r; junta(l, r, "Id", "Ids", nullptr, nullptr); if (g.empty()) return;
    for (int c : r) {
        if (c < 0) continue; auto& v = porNombre[g];
        if (mete) { if (std::find(v.begin(), v.end(), c) == v.end()) v.push_back(c); } else v.erase(std::remove(v.begin(), v.end(), c), v.end());
        for (auto& d : disp) if (std::find(d.nombres.begin(), d.nombres.end(), g) != d.nombres.end()) {
            if (mete) { if (std::find(d.cosasDe.begin(), d.cosasDe.end(), c) == d.cosasDe.end()) d.cosasDe.push_back(c); } else d.cosasDe.erase(std::remove(d.cosasDe.begin(), d.cosasDe.end(), c), d.cosasDe.end());
        }
    }
}
static int fAddToGroup(lua_State* l) { grupoCambia(l, true); return 0; }
static int fRemoveFromGroup(lua_State* l) { grupoCambia(l, false); return 0; }
static int fDisplayInfoPanelText(lua_State* l) {
    std::string n = texto(l, "Name"); double dur = campo(l, "Duration", 3);
    conRetraso(l, [n, dur] { panelTxt = textoDe(n); panelT = (float)dur; apunta("  > panel de ayuda: %s (%.1f s)\n", n.c_str(), dur); }); return 0;
}
static int fToggleCustomInfo(lua_State* l) {
    std::vector<int> r; objetivos(l, r); lua_getfield(l, 1, "Enabled"); bool si = lua_isnil(l, -1) ? true : lua_toboolean(l, -1); lua_pop(l, 1);
    for (int c : r) if (c >= 0) { if (si) infoApagada.erase(c); else infoApagada.insert(c); } return 0;
}
static int fSetReticleSlot(lua_State*) { return 0; }      // la reticula de apuntar con el raton (PC) no existe aqui: el apuntado es automatico
static int fSetThingProperty(lua_State* l) {
    std::string n = texto(l, "Name"); std::vector<int> r; junta(l, r, "DestinationId", "DestinationIds", "DestinationName", "DestinationNames");
    if (n == "VisibleInPlanning") { lua_getfield(l, 1, "Value"); bool v = lua_toboolean(l, -1); lua_pop(l, 1); for (int c : r) if (c >= 0) { if (v) invisPlan.erase(c); else invisPlan.insert(c); } }
    else if (n == "Graphic" && std::find_if(r.begin(), r.end(), [](int c) { return c < 0; }) != r.end()) { std::string g = texto(l, "Value"); conRetraso(l, [g] { G.grafIdle = g; }); }
    else if (n == "Grip" && std::find_if(r.begin(), r.end(), [](int c) { return c < 0; }) != r.end()) redAgarre = (float)campo(l, "Value", 5);
    else pedidas["SetThingProperty " + n]++;
    return 0;
}
static void registraTurn(lua_State* l) {
    ultimoAliento = [](float antes) { return aliento(antes) != 0; };
    static const luaL_Reg f[] = {{"EnableFocus", fEnableFocus}, {"DisableFocus", fDisableFocus}, {"ToggleFocus", fToggleFocus}, {"GetStamina", fGetStamina},
        {"GetHealthFraction", fGetHealthFraction}, {"ToggleControl", fToggleControl}, {"GetClosest", fGetClosest}, {"AddToGroup", fAddToGroup}, {"RemoveFromGroup", fRemoveFromGroup}, {"SetThingProperty", fSetThingProperty}, {"DisplayInfoPanelText", fDisplayInfoPanelText}, {"ToggleCustomInfo", fToggleCustomInfo}, {"SetReticleSlot", fSetReticleSlot}, {nullptr, nullptr}};
    for (const luaL_Reg* q = f; q->name; q++) { lua_pushcfunction(l, q->func); lua_setglobal(l, q->name); }
}
