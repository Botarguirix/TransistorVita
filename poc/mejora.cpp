// Mejora del Transistor (hito 7, tarea 7.9). Codigo propio; se incluye en juego.cpp despues de terminal.cpp.
// Al subir de nivel, los guiones del juego (CombatScripts: LevelUpPresentation -> PlayerProgressScripts: GrantLevelCards, ShowCardBuyScreen)
// mandan las cartas del nivel a la tienda (GiveCardToStore -> CreateCard + SendCardToStore), dicen cuantas se eligen (SetCounter STORE_CHOICES, guiones.cpp)
// y abren el menu "CardBuyScreen". Aqui esta ese menu, con aspecto propio: el titulo y la lista con icono y nombre de cada carta (textos e iconos
// de la copia del jugador: Textos, Hud3.bin y Cartas.txt de hud.py). ARRIBA/ABAJO elige, X la toma; al tomar las que tocan se cierra (OnMenuClosed).
// Las tomadas quedan como funciones guardadas. HandScreen (los puntos de acceso, CheckSocket): las cuatro ranuras y las guardadas;
// IZQUIERDA/DERECHA eligen ranura, ARRIBA/ABAJO la guardada, X la pone en la ranura (la que estaba pasa a guardadas) si cabe en la memoria
// (contador SUPPLY de los guiones; cada funcion gasta su Cost). CIRCULO la cierra (OnMenuClosed HandScreen).
// Segun el nivel, la tienda ofrece cartas (STORE_DISPLAY_WEAPONS), permisos (_UPGRADES: Meta_*) o limitadores (_LIMITERS: Egg_*, Limiter_*).
// Los permisos y limitadores comprados quedan apuntados (COMPRADO:<nombre> y lo que haga el guion con OnCardBought), pero
// aun no estan las ranuras de mejora, las pasivas de cada funcion ni el activar limitadores.
// Mientras uno de los dos esta abierto el juego se para (el mundo y los hilos de guion), como en el original con sus menus.

static std::vector<std::string> tienda, guardadas;                     // SendCardToStore; las tomadas en CardBuyScreen
static int finBoton = 0; static bool finSeguro = false;              // GameEndScreen: boton elegido (0 Recursion, 1 salir) y si pide confirmar
static void empiezaRecursion(); static void finSal();                  // partida.cpp
static int menuMejora = 0;                                             // 0 ninguno, 1 CardBuyScreen, 2 HandScreen, 3 GameEndScreen (la pantalla de fin del juego)
static std::string mejTitulo, mejLista; static int manoG = 0, cambiosMano = 0; static int mejSel = 0, mejTomadas = 0, mejAbiertas = 0, manoAbiertas = 0; static float mejA = 0;

static void cargaCartas() {
    FILE* f = fopen(DIR "port3/hud/Cartas.txt", "r"); if (!f) { nota("no esta port3/hud/Cartas.txt (hud.py)\n"); return; }
    char n[96], ic[96]; while (fscanf(f, "%95s %95s", n, ic) == 2) cartaIcono[n] = ic; fclose(f);
}
static int mejElegir() { auto it = contadores.find("STORE_CHOICES"); return it != contadores.end() ? std::max(1, it->second) : 1; }      // SetCounter (guiones.cpp)
static std::vector<std::string> ofertas;                                // lo que ensena la tienda abierta
static int mejClase() { return banderas["STORE_DISPLAY_UPGRADES"] ? 1 : banderas["STORE_DISPLAY_LIMITERS"] ? 2 : 0; }
static void miraOfertas() {
    ofertas.clear(); int k = mejClase(); if (k == 0) { ofertas = tienda; return; }
    for (auto& c : contadores) if (c.second > 0 && c.first.compare(0, 7, "TIENDA:") == 0) { std::string n = c.first.substr(7); if ((n.compare(0, 5, "Meta_") == 0) == (k == 1)) ofertas.push_back(n); }
}
static bool mejoraPausa() { return menuMejora != 0; }
// memoria: la que hay (SUPPLY; 16 al entrar en Welcome01, PlayerProgressScripts) y la que gastan las funciones de la mano (Cost de cada arma)
static std::vector<std::string> limitesMios(); static void limiteCambia(const std::string& n); static void reparaFunciones(); static bool verLimites = false; static int limSel = 0;      // limites.cpp
static int memoriaTotal() { auto it = contadores.find("SUPPLY"); auto ex = contadores.find("SUPPLY_BONUS"); return (it != contadores.end() && it->second > 0 ? it->second : 16) + (ex != contadores.end() ? ex->second : 0) - (limPuesto("Limiter_SupplyPenalty") ? 6 : 0); }      // APROXIMADO: 16 si los guiones aun no lo han puesto
static int costeDe(const std::string& c) { auto it = iaArmas.find(c); return it == iaArmas.end() ? 0 : (int)num(it->second, "Cost", 0); }
static int memoriaExtra(); static void aplicaMejoras(); static void mejoraComprada(const std::string& c); static bool pulsaHueco(int fila, int col, const std::string& c); static void vaciaHueco(int fila, int col); static bool huecoAbierto(int fila, int col); static std::string* huecoDe(int fila, int col); static int mejFila = 0;      // mejoras.cpp
static const char* textoFicha(const std::string& c, int fila);
static int memoriaUsada() { int u = memoriaExtra(); for (auto& c : mano) if (cartas.count(c)) u += costeDe(c); return u; }
static float avisoMano = 0;      // HandScreen_NoPowers: segundos que queda en pantalla
static void equipa(int r, std::string c) {          // c por valor: es un elemento de guardadas, que aqui cambia
    std::string vieja = cartas.count(mano[r]) ? mano[r] : "";
    int queda = memoriaUsada() - (vieja.empty() ? 0 : costeDe(vieja)) + costeDe(c);
    if (queda > memoriaTotal()) { sonidoToca("SFX/Player Sounds/CannotFocus", C_EFECTO, false); apunta("  > mano: %s no cabe (memoria %d de %d)\n", c.c_str(), queda, memoriaTotal()); return; }
    if (!vieja.empty()) cartas.erase(vieja); mano[r] = c; cartas.insert(c);
    guardadas.erase(std::find(guardadas.begin(), guardadas.end(), c)); if (!vieja.empty()) { if (limPuesto("Limiter_NoRecycles")) rotas[vieja] = 2; else guardadas.push_back(vieja); } manoG = 0; cambiosMano++;
    sonidoToca("SFX/Menu Sounds/ImprintBIG", C_EFECTO, false);
    apunta("  > mano: ranura %d: %s -> %s (memoria %d de %d)\n", r + 1, vieja.empty() ? "-" : vieja.c_str(), c.c_str(), memoriaUsada(), memoriaTotal());
    aplicaMejoras(); disparaArg("OnCardPlayed", c);
}

static void mejoraCierra(bool avisa);
static void mejoraAbre(const std::string& n) {
    if (n == "CardBuyScreen") { menuMejora = 1; mejSel = 0; mejTomadas = 0; mejAbiertas++; mejTitulo = textoDe("CardBuyScreen_Title"); mejLista = textoDe("CardBuyScreen_CardListTitle"); miraOfertas();
        std::string v; for (auto& o : ofertas) v += " " + o; apunta("  > mejora: CardBuyScreen con %d %s, se eligen %d:%s\n", (int)ofertas.size(), mejClase() == 0 ? "cartas" : mejClase() == 1 ? "permisos" : "limitadores", mejElegir(), v.c_str()); }
    else if (n == "HandScreen") { menuMejora = 2; verLimites = false; mejFila = 0; reparaFunciones(); mejSel = 0; manoG = 0; manoAbiertas++; apunta("  > mejora: HandScreen (%d funciones, %d guardadas)\n", (int)cartas.size(), (int)guardadas.size()); }
    else if (n == "GameEndScreen") { menuMejora = 3; finBoton = 0; finSeguro = false; vidPon(2, "GameEndBackground", 4, 960, 540); apunta("  > pantalla de fin\n"); }
    if (menuMejora) disparaArg("OnMenuOpened", n);
    if (n == "CardBuyScreen" && ofertas.empty()) mejoraCierra(true);       // APROXIMADO: si no queda nada que elegir, no se ensena una lista vacia
}
static void mejoraCierra(bool avisa) {
    if (!menuMejora) return; const char* n = menuMejora == 1 ? "CardBuyScreen" : "HandScreen"; menuMejora = 0;
    if (avisa) disparaArg("OnMenuClosed", n);
}
// llamadas desde terminal.cpp para los menus que no son la terminal; true si el menu es de aqui
static bool mejoraMenu(lua_State* l, int que) {
    std::string n = texto(l, "Name"); if (n != "CardBuyScreen" && n != "HandScreen" && n != "GameEndScreen") return false;
    if (que == 0) mejoraAbre(n);
    else if (que == 1) { if ((n == "CardBuyScreen") == (menuMejora == 1)) mejoraCierra(false); }
    else if (que == 2 && n == "CardBuyScreen" && lua_istable(l, 1)) {      // SetMenuOptions: TitleText / CardListTitleText con HelpTextId
        std::string it = texto(l, "Item"); lua_getfield(l, 1, "Properties");
        if (lua_istable(l, -1)) { lua_getfield(l, -1, "HelpTextId"); if (lua_isstring(l, -1)) { std::string t = textoDe(lua_tostring(l, -1)); if (it == "TitleText") mejTitulo = t; else if (it == "CardListTitleText") mejLista = t; } lua_pop(l, 1); }
        lua_pop(l, 1);
    }
    return true;
}

// ---- funciones de guion ----
static int fSendCardToStore(lua_State* l) { std::string n = texto(l, "Name"); if (!n.empty() && std::find(tienda.begin(), tienda.end(), n) == tienda.end()) { tienda.push_back(n); apunta("  > tienda: %s\n", n.c_str()); } return 0; }
static int fNada(lua_State*) { return 0; }
static void registraMejora(lua_State* l) {
    static const luaL_Reg f[] = {{"SendCardToStore", fSendCardToStore}, {"DestroyDeck", fNada}, {nullptr, nullptr}};
    for (auto* r = f; r->name; r++) lua_register(l, r->name, r->func);
    cargaCartas();
}

// ---- mando: con un menu abierto se come los botones ----
static uint32_t mejoraMando(uint32_t nuevo) {
    if (!menuMejora) return nuevo;
    if (menuMejora == 3) {
        if (finSeguro) { if (nuevo & SCE_CTRL_CIRCLE) finSeguro = false; else if (nuevo & SCE_CTRL_CROSS) { finSeguro = false; sonidoToca("SFX/Menu Sounds/PowerSelecting", C_EFECTO, false); if (finBoton) finSal(); else empiezaRecursion(); } }
        else { if (nuevo & (SCE_CTRL_LEFT | SCE_CTRL_RIGHT)) finBoton ^= 1; if (nuevo & SCE_CTRL_CROSS) finSeguro = true; }
        return 0;
    }
    if (menuMejora == 1) {
        if (ofertas.empty()) { mejoraCierra(true); return 0; }
        if (nuevo & SCE_CTRL_UP) mejSel = (mejSel + (int)ofertas.size() - 1) % (int)ofertas.size();
        if (nuevo & SCE_CTRL_DOWN) mejSel = (mejSel + 1) % (int)ofertas.size();
        if (nuevo & SCE_CTRL_CROSS) {
            std::string c = ofertas[mejSel]; bool carta = mejClase() == 0; mejTomadas++; mejSel = 0;
            if (carta) { tienda.erase(std::find(tienda.begin(), tienda.end(), c)); guardadas.push_back(c); } else { contadores["TIENDA:" + c] = 0; contadores["COMPRADO:" + c]++; mejoraComprada(c); }
            ofertas.erase(std::find(ofertas.begin(), ofertas.end(), c));
            sonidoToca("SFX/Menu Sounds/ImprintBIG", C_EFECTO, false); apunta("  > mejora: toma %s (%d de %d)\n", c.c_str(), mejTomadas, mejElegir());
            disparaArg(carta ? "OnCardPurchased" : "OnCardBought", c);
            if (mejTomadas >= mejElegir() || ofertas.empty()) mejoraCierra(true);
        }
    } else if (verLimites) {
        auto v = limitesMios(); int n = (int)v.size(); if (n && (nuevo & SCE_CTRL_UP)) limSel = (limSel + n - 1) % n; if (n && (nuevo & SCE_CTRL_DOWN)) limSel = (limSel + 1) % n;
        if (n && (nuevo & SCE_CTRL_CROSS)) limiteCambia(v[std::min(limSel, n - 1)]);
        if (nuevo & (SCE_CTRL_CIRCLE | SCE_CTRL_RTRIGGER)) {
            verLimites = false; while (memoriaUsada() > memoriaTotal()) {      // Limiter_SupplyPenalty: lo que ya no cabe se desinstala, lo mas caro primero
                std::string c; int m = -1; for (auto& k : mano) if (cartas.count(k) && costeDe(k) > m) { m = costeDe(k); c = k; } if (m <= 0 || cartas.size() < 2) break;
                cartas.erase(c); guardadas.push_back(c); apunta("  > mano: %s no cabe y se desinstala\n", c.c_str()); } }
    } else {
        if ((nuevo & SCE_CTRL_RTRIGGER) && !limitesMios().empty()) { verLimites = true; limSel = 0; return 0; }
        if (nuevo & SCE_CTRL_LEFT) mejSel = (mejSel + 3) % 4;
        if (nuevo & SCE_CTRL_RIGHT) mejSel = (mejSel + 1) % 4;
        if (!guardadas.empty()) { int n = (int)guardadas.size(); if (nuevo & SCE_CTRL_UP) manoG = (manoG + n - 1) % n; if (nuevo & SCE_CTRL_DOWN) manoG = (manoG + 1) % n;
            if (nuevo & SCE_CTRL_CROSS) { std::string c = guardadas[std::min(manoG, n - 1)]; if (!pulsaHueco(mejFila, mejSel, c)) equipa(mejSel, c); } }
        if (nuevo & SCE_CTRL_TRIANGLE) mejFila = (mejFila + 1) % 4; if (nuevo & SCE_CTRL_SQUARE) vaciaHueco(mejFila, mejSel);
        if (nuevo & SCE_CTRL_CIRCLE) { if (cartas.empty() && !guardadas.empty()) { avisoMano = 2.5f; sonidoToca("SFX/Player Sounds/CannotFocus", C_EFECTO, false); } else mejoraCierra(true); }      // sin ninguna funcion no deja salir
    }
    return 0;
}

// ---- dibujo ----
static void mejIcono(const std::string& carta, float x, float y, float esc, float a, bool gris) {
    const char* ic = iconoDe(carta); if (!ic) return; const HudImg* h = hi(ic); if (!h) return;
    hudImg(h, x, y, esc, a, gris ? 0xff808080 : 0xffffffff);
}
// GameEndScreen (sitios y colores de Game/GUI/GameEndScreen.xml): su video de fondo en bucle, los dos botones y, al elegir, la pregunta
static void finMenuDibuja(float dt) {
    static float a = 0, d = 0; a = std::min(1.f, a + dt); d += finSeguro ? dt * 5 : -dt * 5; d = std::max(0.f, std::min(1.f, d));
    if (vidAcabado(2)) vidPon(2, "GameEndBackground", 4, 960, 540); rectUI(0, 0, 960, 544, 0xff000000, a); vidDibuja(2, dt, a);
    const float e = 26 * .5f / fuenteChica.inter * 1.25f;
    for (int i = 0; i < 2; i++) { std::string s = mayus(textoDe(i ? "GameEndScreen_Exit" : "GameEndScreen_NewGamePlusAlt")); float w = anchoTexto(fuenteChica, s, e), x = hX(i ? 1390 : 600), y = hY(930);
        if (i == finBoton) rectUI(x - w / 2 - 14, y + 14, x + w / 2 + 14, y + 15, 0xff63d9ff, a); escribe(fuenteChica, s, x - w / 2, y - fuenteChica.inter * e / 2, i == finBoton ? 0xff63d9ff : 0xff0d4aab, e, a); }
    if (d <= 0) return; rectUI(0, 0, 960, 544, 0xff000000, .82f * d);
    auto v = termLineas(fuenteChica, termLimpia(textoDe(finBoton ? "GameEndScreen_ExitConfirmAlt" : "GameEndScreen_NewGamePlusConfirmAlt")), e, 560); float alto = fuenteChica.inter * e * 1.15f, y = 250 - alto * v.size() / 2;
    for (auto& s : v) { escribe(fuenteChica, s, 200, y, 0xffffffff, e, d); y += alto; }
    escribe(fuenteChica, "X  Confirmar      O  Volver", 200, hY(905), 0xffffffff, e * .8f, d);
}
static void mejoraDibuja(float dt) {
    if (menuMejora == 3) { finMenuDibuja(dt); return; }
    mejA += (menuMejora ? 4 : -5) * dt; mejA = std::max(0.f, std::min(1.f, mejA)); if (mejA <= 0) return;
    float a = mejA; static int ultimo = 1; if (menuMejora) ultimo = menuMejora;
    rectUI(0, 0, 960, 544, 0xff000000, .6f * a);
    float X0 = hX(360), Y0 = hY(170), X1 = hX(1560), Y1 = hY(930);
    rectUI(X0, Y0, X1, Y1, 0xff1e1a08, .93f * a);
    rectUI(X0, Y0, X1, Y0 + 1, 0xffe5ff66, .5f * a); rectUI(X0, Y1 - 1, X1, Y1, 0xffe5ff66, .5f * a); rectUI(X0, Y0, X0 + 1, Y1, 0xffe5ff66, .5f * a); rectUI(X1 - 1, Y0, X1, Y1, 0xffe5ff66, .5f * a);
    const float eG = 20 * .5f / fuenteGrande.inter * 1.25f, eC = 13 * .5f / fuenteChica.inter * 1.25f;
    if (ultimo == 1) {
        escribe(fuenteGrande, termLimpia(mejTitulo), hX(420), hY(200), 0xffebffb0, eG, a);
        char paso[48]; snprintf(paso, sizeof paso, "  (%d / %d)", std::min(mejTomadas + 1, mejElegir()), mejElegir());
        escribe(fuenteChica, termLimpia(mejLista) + paso, hX(420), hY(290), 0xffe5ff66, eC, a);
        int ini = std::max(0, std::min(mejSel - 2, (int)ofertas.size() - 4));      // caben cuatro; la lista corre con la elegida
        for (int i = ini; i < (int)ofertas.size() && i < ini + 4; i++) {
            float y = hY(400 + 130 * (float)(i - ini)); bool sel = i == mejSel;
            rectUI(hX(400), y - hY(60), hX(1520), y + hY(60), sel ? 0xffe5ff66 : 0xff4c6626, (sel ? .3f : .18f) * a);
            mejIcono(ofertas[i], hX(500) * 2, y * 2, .3f, a, false);
            escribe(fuenteGrande, textoDe(ofertas[i]), hX(620), y - fuenteGrande.inter * eG / 2, sel ? 0xffebffb0 : 0xffe5ff66, eG, a);
        }
        float bx = hX(1300), by = hY(880); rectUI(bx - 9, by - 9, bx + 9, by + 9, 0xffd08a3c, a);
        escribe(fuenteChica, "X", bx - anchoTexto(fuenteChica, "X", .55f) / 2, by - fuenteChica.inter * .55f / 2, 0xffffffff, .55f, a);
    } else if (verLimites) {
        escribe(fuenteGrande, "LIMITADORES", hX(420), hY(200), 0xffebffb0, eG, a); auto v = limitesMios(); int ini = std::max(0, std::min(limSel - 2, (int)v.size() - 5));
        for (int i = ini; i < (int)v.size() && i < ini + 5; i++) { float y = hY(330 + 110 * (float)(i - ini)); bool sel = i == limSel, on = limPuesto(v[i].c_str());
            rectUI(hX(400), y - hY(50), hX(1520), y + hY(50), sel ? 0xffe5ff66 : 0xff4c6626, (sel ? .3f : .18f) * a); if (on) rectUI(hX(400), y - hY(50), hX(410), y + hY(50), 0xff63d9ff, a);
            mejIcono(v[i], hX(470) * 2, y * 2, .3f, a, !on); escribe(fuenteGrande, textoDe(v[i]), hX(560), y - fuenteGrande.inter * eG / 2, on ? 0xff63d9ff : 0xffe5ff66, eG, a);
            const char* s = on ? "PUESTO" : "QUITADO"; escribe(fuenteChica, s, hX(1480) - anchoTexto(fuenteChica, s, eC), y - fuenteChica.inter * eC / 2, on ? 0xff63d9ff : 0xffe5ff66, eC, a); }
        escribe(fuenteChica, "X  Poner o quitar      R  Volver", hX(420), hY(880), 0xffe5ff66, eC, a);
    } else {
        if ((avisoMano -= dt) > 0) escribe(fuenteChica, textoDe(mapaActual == "Showdown01" ? "HandScreen_NoPowersShowdown" : "HandScreen_NoPowers"), hX(420), hY(835), 0xff5a7dff, eC, a * std::min(1.f, avisoMano * 2));
        if (!limitesMios().empty()) escribe(fuenteChica, "R  Limitadores", hX(1000), hY(885), 0xffe5ff66, eC, a); escribe(fuenteChica, "X  Poner     /\\  Hueco     []  Quitar", hX(420), hY(885), 0xffe5ff66, eC, a);
        // HandScreen: las cuatro ranuras (como el HUD; la elegida, marcada), la memoria y debajo las funciones guardadas
        static const char* BOT[4] = {"X", "[]", "/\\", "O"};
        for (int i = 0; i < 4; i++) { float x = hX(560 + 270 * (float)i), y = hY(320); bool sel = i == mejSel && mejFila == 0;
            rectUI(x - hX(85), y - hY(85), x + hX(85), y + hY(85), sel ? 0xffe5ff66 : 0xff4c6626, (sel ? .3f : .25f) * a);
            if (cartas.count(mano[i]) || rotas.count(mano[i])) { bool rota = !cartas.count(mano[i]); mejIcono(mano[i], x * 2, y * 2, .34f, a, rota); if (rota) { const char* s = "SOBRECARGADA"; escribe(fuenteChica, s, x - anchoTexto(fuenteChica, s, eC * .8f) / 2, y + hY(60), 0xff4c4ce0, eC * .8f, a); } float w = anchoTexto(fuenteChica, textoDe(mano[i]), eC); escribe(fuenteChica, textoDe(mano[i]), x - w / 2, y + hY(86), 0xffe5ff66, eC, a); }
            for (int k = 1; k < 4; k++) { float hx = k == 3 ? x : x + hX(k == 1 ? -48 : 48), hy = hY(k == 3 ? 575 : 475), l = hX(42); bool ab = huecoAbierto(k, i), s2 = i == mejSel && mejFila == k; std::string* h = huecoDe(k, i);
                rectUI(hx - l, hy - l, hx + l, hy + l, s2 ? 0xffe5ff66 : ab ? 0xff4c6626 : 0xff202020, (s2 ? .35f : .25f) * a); if (h && !h->empty()) mejIcono(*h, hx * 2, hy * 2, .16f, a, false); else if (!ab) escribe(fuenteChica, "-", hx - 3, hy - fuenteChica.inter * eC / 2, 0xff606060, eC, a); }
            float w = anchoTexto(fuenteChica, BOT[i], eC); escribe(fuenteChica, BOT[i], x - w / 2, y - hY(125), 0xffebffb0, eC, a); }
        char mem[64]; snprintf(mem, sizeof mem, "MEMORIA %d / %d", memoriaUsada(), memoriaTotal());
        escribe(fuenteChica, mem, hX(420), hY(630), 0xffe5ff66, eC, a); escribe(fuenteChica, "MEJORAS", hX(385), hY(460), 0xffe5ff66, eC * .7f, a); escribe(fuenteChica, "PASIVAS", hX(385), hY(560), 0xffe5ff66, eC * .7f, a);
        if (!guardadas.empty()) { const char* t = textoFicha(guardadas[std::min(manoG, (int)guardadas.size() - 1)], mejFila); if (t) escribe(fuenteChica, t, hX(760), hY(630), 0xffebffb0, eC, a); }
        for (size_t i = 0; i < guardadas.size(); i++) { float x = hX(480 + 180 * (float)((int)i - std::max(0, std::min(manoG - 2, (int)guardadas.size() - 6)))), y = hY(755); if (x < hX(400) || x > hX(1500)) continue; bool sel = (int)i == manoG;
            rectUI(x - hX(75), y - hY(75), x + hX(75), y + hY(75), sel ? 0xffe5ff66 : 0xff4c6626, (sel ? .3f : .18f) * a); mejIcono(guardadas[i], x * 2, y * 2, .29f, a, !sel);
            float w = anchoTexto(fuenteChica, textoDe(guardadas[i]), eC); escribe(fuenteChica, textoDe(guardadas[i]), x - w / 2, y + hY(78), 0xffe5ff66, eC, a); }
        float bx = hX(1300), by = hY(880); rectUI(bx - 9, by - 9, bx + 9, by + 9, 0xff4c4ce0, a);
        escribe(fuenteChica, "O", bx - anchoTexto(fuenteChica, "O", .55f) / 2, by - fuenteChica.inter * .55f / 2, 0xffffffff, .55f, a);
    }
}
static std::string mejoraInforme() {
    std::string g; for (auto& c : guardadas) g += " " + c;
    std::string m; for (auto& c : mano) m += " " + (cartas.count(c) ? c : std::string("-"));
    char b[400]; snprintf(b, sizeof b, "  mejora: CardBuyScreen %d veces, HandScreen %d veces (%d cambios); mano:%s, memoria %d de %d; tienda %d, guardadas:%s%s\n", mejAbiertas, manoAbiertas, cambiosMano, m.c_str(), memoriaUsada(), memoriaTotal(), (int)tienda.size(), g.empty() ? " ninguna" : g.c_str(), menuMejora ? " (menu abierto)" : "");
    char c[200]; snprintf(c, sizeof c, "  poderes: Bounce() %d (%d rebotes), Mask() %d, %d criticos%s\n", bouncesG, rebotesG, masksG, criticosG, redOculta > 0 ? " (Red oculta)" : ""); return std::string(b) + c;
}
