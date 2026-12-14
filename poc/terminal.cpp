// Pantalla de terminal (hito 7, tarea 7.3; se incluye en juego.cpp despues de hud.cpp). TerminalScripts la maneja con OpenMenu/SetMenuOptions/ExitMenu
// sobre el menu "TerminalScreen" y espera botones por OnMenuButtonPressed ("Confirm", "Cancel" o el boton de voto elegido).
// Posiciones, colores y escalas de Game/GUI/TerminalScreen.xml (1920x1080, aqui a la mitad). Fondo provisional: un panel liso (las animaciones
// TerminalScreenStartUp/Content/Results y las imagenes de cabecera aun no estan convertidas).

struct TermItem { bool vis = false, usable = false; std::string txt, graf; };
struct TermDef { const char* n; float x, y, ancho; uint32_t col; float px; bool grande; int just; };     // px: alto de letra en 1080 (fuente x escala); just 0 izq, 1 der, 2 centro
static const TermDef termDefs[] = {
    {"TextHeaderLeft", 184, 210, 0, 0xffe5ff66, 13, false, 0}, {"TextHeaderRight", 1710, 210, 0, 0xffe5ff66, 13, false, 1},
    {"TextHeader1", 300, 280, 1300, 0xffebffb0, 40, true, 0}, {"TextHeader2", 305, 355, 1250, 0xffe5ff66, 22, false, 0}, {"TextHeader3", 305, 405, 1250, 0xff99cc66, 15, false, 0},
    {"TextTicker", 310, 241, 1400, 0xff99cc66, 13, false, 0},
    {"TextNewsBody", 410, 495, 1300, 0xff99cc4c, 26, false, 0}, {"TextNewsReply", 438, 778, 1300, 0xffe5ff66, 24, false, 0},
    {"TextVoteQuestion", 410, 495, 1300, 0xffe5ff66, 24, false, 0},
    {"TextVoteResultsHeader1", 410, 495, 1300, 0xffe5ff66, 24, false, 0}, {"TextVoteResultsHeader2", 550, 590, 1150, 0xffe5ff66, 24, false, 0},
    {"TextVoteResultA", 610, 650, 1100, 0xffe5ff66, 22, false, 0}, {"TextVoteResultB", 610, 700, 1100, 0xffe5ff66, 22, false, 0},
    {"ButtonVoteChoiceA", 590, 650, 500, 0xffe5ff66, 26, false, 0}, {"ButtonVoteChoiceB", 590, 730, 500, 0xffe5ff66, 26, false, 0},
    {"TextChoiceHeader", 400, 495, 1300, 0xffe5ff66, 24, false, 0},
    {"TextChoiceA", 480, 580, 500, 0xffe5ff66, 26, false, 0}, {"TextChoiceB", 480, 640, 500, 0xffe5ff66, 26, false, 0},
    {"TextChoiceC", 480, 700, 500, 0xffe5ff66, 26, false, 0}, {"TextChoiceD", 480, 760, 500, 0xffe5ff66, 26, false, 0},
    {"TextChoiceResult", 990, 560, 700, 0xffe5ff66, 24, false, 0},
    {"ConfirmButton", 1262, 890, 0, 0xffffffff, 24, false, 0}, {"CancelButton", 1560, 890, 0, 0xffffffff, 24, false, 0},
};
static std::unordered_map<std::string, TermItem> termItems;
static bool termAbierta = false; static float termA = 0; static int termSel = 0, termPulsados = 0, termAbiertas = 0;

static void termReinicia() {
    termItems.clear();
    termItems["TextHeaderLeft"].txt = textoDe("Terminal_HeaderLeft"); termItems["TextHeaderRight"].txt = textoDe("Terminal_HeaderRight");
    termItems["ConfirmButton"].txt = textoDe("More Info"); termItems["CancelButton"].txt = textoDe("Sign Out");
}
// texto del juego -> lineas: "\n" (barra y n) parte linea; "\Color x" y "\Format x" (codigos de formato) se quitan; {0}.. ya vienen puestos
static std::string termLimpia(const std::string& s) {
    std::string r; size_t i = 0;
    while (i < s.size()) {
        if (s[i] == '\\') {
            if (s.compare(i, 2, "\\n") == 0) { r += '\n'; i += 2; while (i < s.size() && s[i] == ' ') i++; continue; }
            if (s.compare(i, 6, "\\Color") == 0 || s.compare(i, 7, "\\Format") == 0) { i++; while (i < s.size() && s[i] != ' ') i++; while (i < s.size() && s[i] == ' ') i++; while (i < s.size() && s[i] != ' ') i++; continue; }
        }
        r += s[i++];
    }
    return r;
}
static std::vector<std::string> termLineas(const Fuente& f, const std::string& s, float esc, float ancho) {
    std::vector<std::string> out; size_t a = 0;
    while (a <= s.size()) { size_t b = s.find('\n', a); std::string par = s.substr(a, b == std::string::npos ? std::string::npos : b - a);
        if (ancho > 0) { auto v = parteLineas(f, par, esc, ancho); if (v.empty()) out.push_back(""); else out.insert(out.end(), v.begin(), v.end()); } else out.push_back(par);
        if (b == std::string::npos) break; a = b + 1; }
    return out;
}

// ---- funciones de guion ----
static std::string termTexto(lua_State* l, int idx, const char* k) { lua_getfield(l, idx, k); std::string v = lua_isstring(l, -1) ? lua_tostring(l, -1) : ""; bool hay = !lua_isnil(l, -1); lua_pop(l, 1); return hay ? v : std::string("\x01"); }
static bool mejoraMenu(lua_State* l, int que); static void registraMejora(lua_State* l);      // en mejora.cpp: CardBuyScreen y HandScreen
static int fOpenMenu(lua_State* l) { if (texto(l, "Name") != "TerminalScreen") { if (!mejoraMenu(l, 0)) pedidas["OpenMenu(otro)"]++; return 0; } traza(31, "OpenMenu TerminalScreen");
    termReinicia(); termAbierta = true; termSel = 0; termAbiertas++; return 0; }
static int fExitMenu(lua_State* l) { if (texto(l, "Name") == "TerminalScreen") termAbierta = false; else mejoraMenu(l, 1); return 0; }
static int fSetMenuOptions(lua_State* l) {
    if (texto(l, "Name") != "TerminalScreen") { mejoraMenu(l, 2); return 0; }
    if (!lua_istable(l, 1)) return 0;
    std::string it = texto(l, "Item"); lua_getfield(l, 1, "Properties"); if (!lua_istable(l, -1)) { lua_pop(l, 1); return 0; }
    int p = lua_gettop(l); TermItem& t = termItems[it];
    lua_getfield(l, p, "IsVisible"); if (!lua_isnil(l, -1)) t.vis = lua_toboolean(l, -1); lua_pop(l, 1);
    lua_getfield(l, p, "IsUseable"); if (!lua_isnil(l, -1)) t.usable = lua_toboolean(l, -1); lua_pop(l, 1);
    std::string v = termTexto(l, p, "RawText"); if (v != "\x01") t.txt = v;
    v = termTexto(l, p, "HelpTextId"); if (v != "\x01") t.txt = textoDe(v);
    v = termTexto(l, p, "AddText"); if (v != "\x01") t.txt += v;
    v = termTexto(l, p, "Graphic"); if (v != "\x01") t.graf = v;
    lua_pop(l, 1); return 0;
}
// GetDisplayName: el texto del juego con sus {0}, {1}... cambiados por Params
static int fGetDisplayName(lua_State* l) {
    std::string s = textoDe(texto(l, "Text"));
    if (lua_istable(l, 1)) { lua_getfield(l, 1, "Params"); if (lua_istable(l, -1)) for (int i = 1; ; i++) { lua_rawgeti(l, -1, i); if (lua_isnil(l, -1)) { lua_pop(l, 1); break; }
        std::string val = lua_isstring(l, -1) ? lua_tostring(l, -1) : ""; lua_pop(l, 1); std::string k = "{" + std::to_string(i - 1) + "}"; for (size_t q; (q = s.find(k)) != std::string::npos; ) s.replace(q, k.size(), val); } lua_pop(l, 1); }
    lua_pushstring(l, s.c_str()); return 1;
}
static int fRandomFloat(lua_State* l) { double a = lua_tonumber(l, 1), b = lua_tonumber(l, 2); lua_pushnumber(l, a + (b - a) * (rand() / (double)RAND_MAX)); return 1; }
static int fGetDebugChoice(lua_State* l) { lua_pushnumber(l, -1); return 1; }          // -1: sin votos forzados (GatherStatsData usa los DefaultCounts)
static int fHaveGlobalStats(lua_State* l) { lua_pushboolean(l, 0); return 1; }        // sin estadisticas en linea
static int fGetConfigOptionValue(lua_State* l) { std::string n = texto(l, "Name"); if (n == "UseMouse") lua_pushstring(l, "False"); else lua_pushnumber(l, 0); return 1; }
static void registraTerminal(lua_State* l) {
    static const luaL_Reg f[] = {{"OpenMenu", fOpenMenu}, {"ExitMenu", fExitMenu}, {"CloseMenu", fExitMenu}, {"SetMenuOptions", fSetMenuOptions}, {"GetDisplayName", fGetDisplayName},
        {"RandomFloat", fRandomFloat}, {"GetDebugChoice", fGetDebugChoice}, {"HaveGlobalStats", fHaveGlobalStats}, {"GetConfigOptionValue", fGetConfigOptionValue}, {nullptr, nullptr}};
    for (auto* r = f; r->name; r++) lua_register(l, r->name, r->func);
    registraMejora(l);
}

// ---- mando: con la terminal abierta se come los botones (Red no hace nada) ----
static bool termVotoActivo() { auto a = termItems.find("ButtonVoteChoiceA"); return a != termItems.end() && a->second.vis && a->second.usable; }
static void termBoton(const char* n) { termPulsados++; traza(32, "terminal: boton %s", n); disparaArg("OnMenuButtonPressed", n); }
static uint32_t termMando(uint32_t nuevo) {
    if (!termAbierta) return nuevo;
    if (termVotoActivo() && (nuevo & (SCE_CTRL_UP | SCE_CTRL_DOWN))) termSel ^= 1;
    if (nuevo & SCE_CTRL_CROSS) termBoton(termVotoActivo() ? (termSel ? "ButtonVoteChoiceB" : "ButtonVoteChoiceA") : "Confirm");
    else if (nuevo & SCE_CTRL_CIRCLE) termBoton("Cancel");
    return 0;
}
// para el piloto: lo que pide la pantalla ahora (1 X, 2 CIRCULO para salir de los resultados)
static int termPide() { if (!termAbierta) return 0; auto r = termItems.find("TextVoteResultB"); return r != termItems.end() && r->second.vis && !r->second.txt.empty() ? 2 : 1; }

// ---- dibujo ----
static void termDibuja(float dt) {
    termA += (termAbierta ? 4 : -5) * dt; termA = std::max(0.f, std::min(1.f, termA)); if (termA <= 0) return;
    float a = termA;
    rectUI(0, 0, 960, 544, 0xff000000, .55f * a);
    float X0 = hX(150), Y0 = hY(170), X1 = hX(1770), Y1 = hY(950);
    rectUI(X0, Y0, X1, Y1, 0xff1e1a08, .93f * a);                     // panel (ABGR: verde azulado oscuro)
    const float lineas[4] = {Y0, Y1 - 1, hY(225), hY(460)};
    for (int k = 0; k < 4; k++) rectUI(X0, lineas[k], X1, lineas[k] + 1, 0xffe5ff66, .5f * a);
    rectUI(X0, Y0, X0 + 1, Y1, 0xffe5ff66, .5f * a); rectUI(X1 - 1, Y0, X1, Y1, 0xffe5ff66, .5f * a);
    bool voto = termVotoActivo();
    for (auto& d : termDefs) {
        auto it = termItems.find(d.n); if (it == termItems.end() || !it->second.vis || it->second.txt.empty()) continue;
        const Fuente& f = d.grande ? fuenteGrande : fuenteChica; float esc = d.px * .5f / f.inter * 1.25f;
        std::string s = termLimpia(it->second.txt); float x = hX(d.x), y = hY(d.y);
        bool boton = strncmp(d.n, "ButtonVote", 10) == 0 || strncmp(d.n, "TextChoice", 10) == 0 && d.n[10] >= 'A' && d.n[10] <= 'D' && d.n[11] == 0;
        if (boton) { bool sel = voto && (termSel == (d.n[16] == 'B' ? 1 : 0)); rectUI(x - 6, y - 10, x + hX(d.ancho), y + 10, sel ? 0xffe5ff66 : 0xff4c6626, (sel ? .35f : .25f) * a); y -= f.inter * esc / 2; }
        if (!strcmp(d.n, "ConfirmButton") || !strcmp(d.n, "CancelButton")) {   // boton del mando + su texto
            bool x_ = d.n[0] == 'C' && d.n[1] == 'o'; rectUI(x - 9, y - 9, x + 9, y + 9, x_ ? 0xffd08a3c : 0xff4c4ce0, a);
            escribe(fuenteChica, x_ ? "X" : "O", x - anchoTexto(fuenteChica, x_ ? "X" : "O", .55f) / 2, y - fuenteChica.inter * .55f / 2, 0xffffffff, .55f, a);
            escribe(f, s, x + 14, y - f.inter * esc / 2, d.col, esc, a); continue; }
        if (!strcmp(d.n, "TextTicker")) { while (!s.empty() && anchoTexto(f, s, esc) > hX(d.ancho)) { s.pop_back(); while (!s.empty() && (s.back() & 0xc0) == 0x80) s.pop_back(); } }   // sin marquesina: se recorta
        auto ls = termLineas(f, s, esc, d.ancho > 0 && strcmp(d.n, "TextTicker") ? hX(d.ancho) : 0);
        for (auto& ln : ls) { float xx = d.just == 1 ? x - anchoTexto(f, ln, esc) : x; escribe(f, ln, xx, y, d.col, esc, a); y += f.inter * esc * 1.1f; }
    }
}
static std::string termInforme() { char b[160]; snprintf(b, sizeof b, "  terminal: abierta %d veces, %d botones%s\n", termAbiertas, termPulsados, termAbierta ? " (abierta ahora)" : ""); return b; }
