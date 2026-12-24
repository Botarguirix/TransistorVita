// Interfaz de combate y subtitulos (hito 6; se incluye en juego.cpp despues de turn.cpp). Imagenes de hud.py ('HUD1'), posiciones de InGameUI.xml (1920x1080, aqui a la mitad).
// - Barra de Turn() (HealthUI): arriba; tramos de andar, de cada ataque (con su nombre) y lo que queda libre; al ejecutar se van quitando los hechos.
// - Vida (WeaponUI.UpdateHealthBar): abajo; la vida que se acaba de perder baja despacio (healthMeter) y el brillo del extremo la sigue.
// - Ranuras (WeaponUI): panel con cuatro ranuras; X = Crash, CUADRADO = Breach (la traduccion de botones de los textos); gris si no se puede usar.
// - Los guiones las encienden y apagan con FadeUIComponent (UIScripts: HpBarFill, WeaponPanel..., StaminaBar).
// - Subtitulos (Subtitles): al sonar una voz, su linea; fila B para Royce, Red y Sybil; se quitan 0,5 s despues de acabar.
// APROXIMADO: fondo de la barra sin animar (FocusBarBGLoop, primer fotograma); sin lineas a los objetivos (ElbowLine), pasivas, mejoras ni velo de poca vida.
struct HudImg { float u0, v0, u1, v1, x0, y0, x1, y1; };
static GLuint hudTex = 0; static std::unordered_map<std::string, HudImg> hudImgs;
static const float HK = .5f;                                         // de 1920x1080 a 960x544
static inline float hX(float x) { return x * HK; } static inline float hY(float y) { return y * 544 / 1080.f; }
static void cargaHud() {
    FILE* f = fopen(DIR "port3/hud/Hud3.bin", "rb"); if (!f) { nota("no esta %s\n", DIR "port3/hud/Hud3.bin"); return; }      // Hud3: con los iconos de las funciones (la consola no deja sobrescribir)
    char mg[4]; uint32_t np = 0, ni = 0; fread(mg, 1, 4, f); fread(&np, 4, 1, f); fread(&ni, 4, 1, f);
    for (uint32_t i = 0; i < np; i++) {
        uint32_t h[3]; fread(h, 4, 3, f); void* b = malloc(h[2]); fread(b, 1, h[2], f);
        if (i == 0) { glGenTextures(1, &hudTex); glBindTexture(GL_TEXTURE_2D, hudTex); glCompressedTexImage2D(GL_TEXTURE_2D, 0, GL_COMPRESSED_RGBA_S3TC_DXT5_EXT, h[0], h[1], 0, h[2], b);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR); }
        free(b);
    }
    for (uint32_t i = 0; i < ni; i++) { char n[64]; float fl[9]; fread(n, 1, 64, f); fread(fl, 4, 9, f); n[63] = 0;
        hudImgs[n] = {fl[0], fl[1], fl[2], fl[3], fl[5], fl[6], fl[7], fl[8]}; }
    fclose(f); nota("interfaz: %d imagenes\n", (int)hudImgs.size());
}
static const HudImg* hi(const char* n) { auto it = hudImgs.find(n); return it == hudImgs.end() ? nullptr : &it->second; }
// imagen centrada en (cx, cy) de 1080, a escala s; frac recorta por la derecha (setWidthFraction); aditivo: suma (Material Emissive)
static void hudImg(const HudImg* m, float cx, float cy, float s, float a, uint32_t col = 0xffffffff, float frac = 1, bool aditivo = false) {
    if (!m || a <= 0 || !hudTex) return;
    float x0 = m->x0, x1 = m->x0 + (m->x1 - m->x0) * frac, u1 = m->u0 + (m->u1 - m->u0) * frac;
    uint32_t c = premult(col, a); if (aditivo) c &= 0x00ffffff;
    cuadroUI(hudTex, hX(cx + x0 * s), hY(cy + m->y0 * s), hX(cx + x1 * s), hY(cy + m->y1 * s), m->u0, m->v0, u1, m->v1, c);
}
// imagen estirada de xa a xb (1080), centrada en cy
static bool hudSuma = false;           // dibujar sumando (alfa 0 con la mezcla premultiplicada)
static uint32_t hudCol(uint32_t col, float a) { uint32_t c = premult(col, a); return hudSuma ? c & 0x00ffffff : c; }
static void hudEstira(const HudImg* m, float xa, float xb, float cy, float a, uint32_t col = 0xffffffff) {
    if (!m || a <= 0 || xb <= xa) return;
    cuadroUI(hudTex, hX(xa), hY(cy + m->y0), hX(xb), hY(cy + m->y1), m->u0, m->v0, m->u1, m->v1, hudCol(col, a));
}
// ---- visibilidad (FadeUIComponent) ----
struct HudFundido { float v = 0, meta = 0, vel = 4; void paso(float dt) { v += std::max(-vel * dt, std::min(vel * dt, meta - v)); } };
static HudFundido hudVida, hudArmas, hudBarra;
static void hudFunde(const std::vector<std::string>& n, float fr, float vel) {
    for (auto& s : n) {
        HudFundido* g = (s == "HpBarFill" || s == "HpBar") ? &hudVida : (s == "WeaponPanel" || s == "WeaponImage" || s == "SlotImage") ? &hudArmas : (s == "StaminaBar" || s == "StaminaBack") ? &hudBarra : nullptr;
        if (g) { g->meta = fr; g->vel = vel > 0 ? vel : 999; }
    }
}
// ---- barra de Turn() ----
static const float BX0 = 130, BX1 = 1790, BY = 90, BW = BX1 - BX0;
static float hudDestello = 0; static int faseAntesHud = F_NADA;
static std::string mayus(std::string s) { for (size_t i = 0; i < s.size(); i++) { unsigned char c = s[i]; if (c >= 'a' && c <= 'z') s[i] -= 32; else if (c == 0xc3 && i + 1 < s.size() && (unsigned char)s[i + 1] >= 0xa0) s[++i] -= 32; } return s; }
// tramo: 0 andar, 1 ataque, 2 libre (focus_bar_walk/power/unused)
static void hudTramo(int k, float xa, float xb, float a, const std::string& txt = "", uint32_t col = 0xffffffff) {
    float w = xb - xa; if (w <= 0) return;
    static const char* N[3][3] = {{"focus_bar_walk_fill", "focus_bar_walk_cap_left", "focus_bar_walk_cap_right"},
                                  {"focus_bar_power_fill", "focus_bar_power_cap_left", "focus_bar_power_cap_right"},
                                  {"focus_bar_unused_fill_tile", "focus_bar_unused_cap_left", "focus_bar_unused_cap_right"}};
    const HudImg *f = hi(N[k][0]), *cl = hi(N[k][1]), *cr = hi(N[k][2]); if (!f || !cl || !cr) return;
    float wl = cl->x1 - cl->x0, wr = cr->x1 - cr->x0;
    if (w > 24 && w > wl + wr) {
        hudEstira(f, xa + wl, xb - wr, BY, a, col);
        cuadroUI(hudTex, hX(xa), hY(BY + cl->y0), hX(xa + wl), hY(BY + cl->y1), cl->u0, cl->v0, cl->u1, cl->v1, hudCol(col, a));
        cuadroUI(hudTex, hX(xb - wr), hY(BY + cr->y0), hX(xb), hY(BY + cr->y1), cr->u0, cr->v0, cr->u1, cr->v1, hudCol(col, a));
    } else hudEstira(f, xa, xb, BY, a, col);
    if (k == 0 && w > 64) hudImg(hi("focus_bar_walk_icon"), (xa + xb) / 2, BY, .6f, a);
    if (!txt.empty()) { float e = .55f, tw = anchoTexto(fuenteChica, txt, e); if (tw < hX(w) + 6) escribe(fuenteChica, txt, hX((xa + xb) / 2) - tw / 2, hY(BY) - fuenteChica.inter * e / 2, 0xffffffff, e, a); }
}
static void hudBarraDibuja() {
    float a = hudBarra.v; if (a <= 0) return;
    hudImg(hi("focusbarbg0001"), 960, BY, 1, a);
    auto xDe = [](float gasto) { return BX0 + BW * std::max(0.f, std::min(1.f, gasto / BARRA_MAX)); };
    float cur = xDe(BARRA_MAX - std::max(0.f, barra));
    if (fase == F_PLANEA || fase == F_EJECUTA) {
        float corte = BX0;            // al ejecutar: lo ya recorrido desaparece
        if (fase == F_EJECUTA) corte = xDe(turnoGastoEj());
        float prev = BX0;
        for (auto& at : plan) { if (at.arma < 0) continue;
            float x0 = xDe(at.gastado), x1 = x0 + BW * at.coste / BARRA_MAX;
            hudTramo(0, std::max(prev, corte), x0, a);
            if (x1 > corte) hudTramo(1, std::max(x0, corte), x1, a, mayus(textoDe(ARMA_T[at.arma])));
            prev = x1;
        }
        hudTramo(0, std::max(prev, corte), cur, a);
    }
    float da = std::min(1.f, hudDestello);
    hudTramo(2, cur, BX1, a);
    if (da > 0) { hudSuma = true; hudTramo(2, cur, BX1, a * da * .8f); hudSuma = false; }      // destello blanco al llenarse, sumado
}
// ---- vida y ranuras ----
static float hudMedidor = 1, hudMedEspera = 0;
static void hudVidaDibuja(float dt) {
    float vida = std::max(0.f, redVida / RED_VIDA);
    if (vida >= hudMedidor) { hudMedidor = vida; hudMedEspera = .6f; } else if ((hudMedEspera -= dt) <= 0) hudMedidor = std::max(vida, hudMedidor - .5f * dt);
    float a = hudVida.v; if (a <= 0) return;
    const float CX = 955, CY = 875;
    hudImg(hi("hp_bar_fill_hit"), CX, CY, 1, a, 0xffffffff, hudMedidor);
    hudImg(hi("hp_bar_fill"), CX, CY, 1, a, 0xffffffff, vida);
    hudImg(hi("hp_bar_front"), CX + 10, CY, 1, a);
    if (vida < 1) hudImg(hi("hp_bar_end_glow"), 750 + (1140 - 750) * hudMedidor, CY, 1, a, vida != hudMedidor ? 0xff0000ff : 0xffffffff, 1, true);
}
// icono de una funcion: las cuatro de serie por su nombre en Hud3.bin; las demas, por Cartas.txt (hud.py; lo carga mejora.cpp)
static std::unordered_map<std::string, std::string> cartaIcono;
static const char* iconoDe(const std::string& c) {
    if (c == "Slam") return "power_slam01"; if (c == "Snipe") return "power_snipe01"; if (c == "ClusterbombGP") return "power_clusterbomb01"; if (c == "Blink") return "power_blink_01";
    auto it = cartaIcono.find(c); return it == cartaIcono.end() ? nullptr : it->second.c_str();
}
// si la funcion se puede usar ya (gris si no): en recarga, sin barra al planear, sin armas...
static bool funcionUsable(const std::string& c) {
    bool armado = banderas["PlayerArmed"] && armasSi, nada = fase == F_NADA, pl = fase == F_PLANEA;
    if (c == "Slam") return puedeCrash() && (nada || (pl && barra >= COSTE_CRASH));
    if (c == "Snipe") return puedeBreach() && (nada || (pl && barra >= BREACH_COSTE));
    if (c == "ClusterbombGP") return pSpark.ok && armado && ((nada && enfSpark <= 0) || (pl && barra >= pSpark.coste));
    if (c == "Blink") return pBlink.ok && armado && ((nada && enfBlink <= 0) || (pl && barra >= pBlink.coste));
    if (c == "Jumper") return pBounce.ok && armado && ((nada && enfBounce <= 0 && tQuieta <= 0) || (pl && barra >= pBounce.coste));
    if (c == "Hide") return pMask.ok && armado && ((nada && enfMask <= 0 && redOculta <= 0) || (pl && barra >= pMask.coste));
    { int f = funDe(c); if (f >= 0) return funs[f].d.ok && armado && ((nada && funLibre(f) && tQuieta <= 0) || (pl && f != FN_HELP && barra >= funs[f].d.coste)); }
    return false;
}
static void hudArmasDibuja() {
    float a = hudArmas.v; if (a <= 0) return;
    const float PX = 960, PY = 940; static const float DX[4] = {-149, -48, 50, 149};
    static const char* BOT[4] = {"hud_slot_icon_front_cross", "hud_slot_icon_front_square", "hud_slot_icon_front_triangle", "hud_slot_icon_front_circle"};
    for (int i = 0; i < 4; i++) {
        float wx = PX + DX[i], wy = PY + 15; const char* ic = nullptr; bool usable = false;
        if (cartas.count(mano[i])) { ic = iconoDe(mano[i]); usable = funcionUsable(mano[i]) && controlSi(CONTROL_T[i]); }
        else if (rotas.count(mano[i])) { ic = iconoDe(mano[i]); if (ic) hudImg(hi(ic), wx, wy, .39f, a, 0xff202060); ic = nullptr; }      // sobrecargada
        if (ic) { hudImg(hi(ic), wx, wy, .39f, a, usable ? 0xffffffff : 0xff808080); hudImg(hi("hud_active_slot"), wx, wy - 34, 1, a); }
        hudImg(hi(BOT[i]), wx, wy - 6, 1, a);
    }
}
// ---- subtitulos ----
static std::unordered_map<std::string, std::string> subLineas;
struct SubFila { std::string txt; std::vector<std::string> ls; float a = 0, quita = -1; bool on = false; };
static SubFila subA, subB; static int subMostrados = 0;
static void cargaSubtitulos(const char* lang) {
    char r[128]; snprintf(r, sizeof r, DIR "port3/fuentes/Subtitulos.%s.txt", lang); FILE* f = fopen(r, "r"); if (!f) { nota("no esta %s\n", r); return; }
    static char lin[2048];
    while (fgets(lin, sizeof lin, f)) { char* t = strchr(lin, '\t'); if (!t) continue; *t = 0; std::string v = t + 1; while (!v.empty() && (v.back() == '\n' || v.back() == '\r')) v.pop_back(); subLineas[lin] = v; }
    fclose(f); nota("%d subtitulos (%s)\n", (int)subLineas.size(), lang);
}
static std::vector<std::string> parteLineas(const Fuente& f, const std::string& s, float esc, float ancho) {
    std::vector<std::string> r; std::string cur; size_t i = 0;
    while (i <= s.size()) {
        size_t j = s.find(' ', i); if (j == std::string::npos) j = s.size();
        std::string w = s.substr(i, j - i), prueba = cur.empty() ? w : cur + " " + w;
        if (!cur.empty() && anchoTexto(f, prueba, esc) > ancho) { r.push_back(cur); cur = w; } else cur = prueba;
        i = j + 1;
    }
    if (!cur.empty()) r.push_back(cur); return r;
}
static float SUB_ESC = .6f, SUB_ANCHO = 820;            // los cambia el menu MODS (tamano de los subtitulos)
static bool subtitulosVisibles = true;
static void subtituloPon(const std::string& ev) {           // el evento es /VO/<ID>
    size_t b = ev.find_last_of('/'); std::string id = b == std::string::npos ? ev : ev.substr(b + 1);
    auto it = subLineas.find(id); if (it == subLineas.end() || it->second.empty()) return;
    bool alt = !id.compare(0, 5, "Royce") || !id.compare(0, 3, "Red") || !id.compare(0, 5, "Sybil");      // IsAltSubtitleActor
    SubFila& s = alt ? subB : subA; s.txt = it->second; s.ls = parteLineas(fuenteGrande, s.txt, SUB_ESC, SUB_ANCHO); s.on = true; s.quita = -1; subMostrados++;
}
// Royce habla por su cuenta: su frase puede sonar a la vez que la del Transistor (mundo.cpp)
static std::string vozActual, vozRoyce;      // la frase que suena de cada uno (mundo.cpp)
static bool esDeRoyce(const std::string& ev) { size_t b = ev.find_last_of('/'); return ev.compare(b == std::string::npos ? 0 : b + 1, 5, "Royce") == 0; }
static bool subBRoyce = false;
static void subFilaDibuja(SubFila& s, float y, uint32_t col, float dt) {
    if (s.on && (&s == &subB && subBRoyce ? vozRoyce : vozActual).empty()) { if (s.quita < 0) s.quita = .5f; else if ((s.quita -= dt) <= 0) s.on = false; }   // FadeDelay 0,5 tras OnSoundDone
    s.a = std::max(0.f, std::min(1.f, s.a + (s.on ? dt : -dt) / .25f)); if (s.a <= 0 || s.ls.empty()) return;
    float fila = fuenteGrande.inter * SUB_ESC, h = fila * s.ls.size(), y0 = hY(y) - h / 2;
    hudImg(hi("subtitle_shadow"), 960, y, .75f, s.a * .2f);                // BackgroundOpacity 0,2 en juego
    for (size_t i = 0; i < s.ls.size(); i++) {
        float w = anchoTexto(fuenteGrande, s.ls[i], SUB_ESC), x = 480 - w / 2, yy = y0 + fila * i;
        escribe(fuenteGrande, s.ls[i], x, yy + 1, 0xff000000, SUB_ESC, s.a);      // sombra (ShadowOffsetY 1)
        escribe(fuenteGrande, s.ls[i], x, yy, col, SUB_ESC, s.a);
    }
}
static void hudDibujaTodo(float dt) {
    hudVida.paso(dt); hudArmas.paso(dt); hudBarra.paso(dt);
    if (faseAntesHud == F_RECUPERA && fase == F_NADA) hudDestello = 1; faseAntesHud = fase; if (hudDestello > 0) hudDestello -= dt * 2;
    hudBarraDibuja();
    hudImg(hi("hud_back"), 960, 940, 1, hudArmas.v);      // orden de WeaponUI: panel, vida, ranuras
    hudVidaDibuja(dt); hudArmasDibuja();
}
static void subtitulosDibuja(float dt) {          // encima de los menus
    if (!subtitulosVisibles) { subA.on = subB.on = false; subA.a = subB.a = 0; return; }
    subFilaDibuja(subA, 155, 0xffccffe5, dt);     // (0,9; 1; 0,8) en ABGR
    subFilaDibuja(subB, 235, 0xffb2ccff, dt);     // (1; 0,8; 0,7)
}
static std::string hudInforme() {
    char b[200]; snprintf(b, sizeof b, "  interfaz: vida %.2f, ranuras %.2f, barra %.2f; %d subtitulos mostrados%s\n", hudVida.v, hudArmas.v, hudBarra.v, subMostrados, subA.on || subB.on ? " (uno en pantalla)" : "");
    return b;
}
