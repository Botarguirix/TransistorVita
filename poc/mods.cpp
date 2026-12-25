// Menu MODS del port (hito 8; se incluye en juego.cpp despues de hud.cpp). SELECT lo abre y lo cierra; el juego se para mientras.
// Opciones: fuente (la original, cuatro de la Vita o una .ttf), subtitulos, tamano de los subtitulos, vista (cercana o la del original),
// resolucion del duelo final y salir.
// Se guardan en save/mods.ini. Apagadas (fuente original, subtitulos al 100 %, vista original), el juego no cambia.
//
// Fuentes .ttf: las 15 libres (SIL OFL 1.1) que van en el VPK (app0:fuentes/) y las que el jugador ponga en fuentes/ de la carpeta
// de datos. La original sigue dando todas las medidas (alto de linea y avance de cada letra), asi que ningun texto cambia de sitio:
// solo cambia el dibujo de cada letra. La .ttf se escala para que su H mida como la de la original (o menos, si su n es mas ancha).
// Las letras que la .ttf no trae salen de la original.
#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#include "third_party/stb_truetype.h"
#ifdef __vita__
#include <psp2/io/dirent.h>
#include <psp2/io/stat.h>
#include <psp2/pvf.h>
#define FUENTES_APP "app0:fuentes/"
#else
#include <filesystem>
#include <sys/stat.h>
#define FUENTES_APP "datos/app0/fuentes/"
#endif

struct FuenteTtf { std::string nom, ruta; int sistema = 0; };   // sistema: 1..4 = letra de la consola (scePvf); 0 = archivo .ttf
static std::vector<FuenteTtf> ttfs;                 // por orden: las del sistema (solo en la Vita), las del VPK y las del jugador
struct Glifo { uint32_t c; int w, h, x, y; float av; std::vector<uint8_t> alfa; };   // x, y: esquina respecto al punto de la linea base (y hacia abajo)

#ifdef __vita__
// Letras del sistema (scePvf): se leen de la consola, el VPK no lleva esos archivos. Mismo metodo que en DeadEstateVita.
static ScePvfPointer pvfPide(ScePvfPointer, ScePvfU32 n) { return malloc(n); }
static ScePvfPointer pvfCambia(ScePvfPointer, ScePvfPointer p, ScePvfU32 n) { return realloc(p, n); }
static void pvfSuelta(ScePvfPointer, ScePvfPointer p) { free(p); }
static ScePvfLibId pvfLib = nullptr; static ScePvfFontId pvfF = nullptr; static int pvfEstilo = 0;
static bool pvfAbre(int estilo) {
    ScePvfError err = 0;
    if (!pvfLib) { ScePvfInitRec ini{}; ini.maxNumFonts = 2; ini.allocFunc = pvfPide; ini.reallocFunc = pvfCambia; ini.freeFunc = pvfSuelta; pvfLib = scePvfNewLib(&ini, &err); if (!pvfLib) return false; scePvfSetResolution(pvfLib, 72.f, 72.f); }
    if (pvfEstilo == estilo) return true;
    if (pvfF) { scePvfClose(pvfF); pvfF = nullptr; pvfEstilo = 0; }
    ScePvfFontStyleInfo st{}; st.languageCode = SCE_PVF_LANGUAGE_LATIN; st.familyCode = estilo == 4 ? SCE_PVF_FAMILY_SERIF : SCE_PVF_FAMILY_SANSERIF;
    st.style = estilo == 1 ? SCE_PVF_STYLE_BOLD : estilo == 3 ? SCE_PVF_STYLE_NARROW : SCE_PVF_STYLE_REGULAR;
    ScePvfFontIndex idx = scePvfFindOptimumFont(pvfLib, &st, &err);
    if (idx >= 0) pvfF = scePvfOpen(pvfLib, idx, SCE_PVF_FILEBASEDSTREAM, &err);
    if (!pvfF) pvfF = scePvfOpenDefaultLatinFontOnSharedMemory(pvfLib, &err);
    if (!pvfF) { nota("mods: letra del sistema %d: 0x%08X\n", estilo, (unsigned)err); return false; }
    pvfEstilo = estilo; return true;
}
// deja la fuente en el tamano con el que su H mide 'alto' y su n no pasa de 'ancho'
static void pvfTamano(float alto, float ancho) {
    float px = alto * 1.4f; scePvfSetCharSize(pvfF, px, px); ScePvfCharInfo ci{};
    if (scePvfGetCharInfo(pvfF, 'H', &ci) >= 0 && ci.glyphMetrics.height64 > 0) px *= alto * 64.f / ci.glyphMetrics.height64;
    scePvfSetCharSize(pvfF, px, px);
    if (ancho > 0 && scePvfGetCharInfo(pvfF, 'n', &ci) >= 0) { float av = ci.glyphMetrics.horizontalAdvance64 / 64.f; if (av > ancho) { px *= ancho / av; scePvfSetCharSize(pvfF, px, px); } }
}
static bool pvfGlifo(uint32_t c, Glifo& g) {
    if (!scePvfIsElement(pvfF, (ScePvfCharCode)c)) return false;
    ScePvfCharInfo ci{}; if (scePvfGetCharInfo(pvfF, (ScePvfCharCode)c, &ci) < 0) return false;
    const ScePvfIGlyphMetricsInfo& m = ci.glyphMetrics; if (!m.width64 || !m.height64) return false;
    int izq = (int)floorf(m.horizontalBearingX64 / 64.f) - 1, arriba = (int)ceilf(m.horizontalBearingY64 / 64.f) + 1;
    g.c = c; g.w = (int)ceilf(m.width64 / 64.f) + 3; g.h = (int)ceilf(m.height64 / 64.f) + 3; g.x = izq; g.y = -arriba; g.av = m.horizontalAdvance64 / 64.f;
    if (g.w > 500 || g.h > 500) return false;
    g.alfa.assign((size_t)g.w * g.h, 0);
    ScePvfUserImageBufferRec ib{}; ib.pixelFormat = SCE_PVF_USERIMAGE_DIRECT8; ib.xPos64 = -izq * 64; ib.yPos64 = arriba * 64; ib.rect.width = (ScePvfU16)g.w; ib.rect.height = (ScePvfU16)g.h; ib.bytesPerLine = (ScePvfU16)g.w; ib.buffer = g.alfa.data();
    return scePvfGetCharGlyphImage(pvfF, (ScePvfCharCode)c, &ib) >= 0;
}
#endif
static Fuente origChica, origGrande;                // las originales tal como se cargaron
static int modFuente = 0, modSubs = 1, modSubTam = 0, modVista = 1, modDuelo = 0;     // modSubTam: 0 = 100 %, 1 = 125 %, 2 = 150 %; modVista: 0 cercana, 1 original;
// modDuelo: el duelo final (Showdown01) a 720x408 (0, llega a 60) o a 960x544 como el resto (1)
static bool modsAbierto = false, modsSalir = false, modsNueva = false, modsSeguro = false;      /* modsSeguro: partida nueva pedida una vez; se confirma con otra X */ static int modsFila = 0; static float modsA = 0;
static std::string modsAviso; static float modsAvisoT = 0;

static void listaTtf(const char* dir, std::vector<FuenteTtf>& v) {
    std::vector<std::string> ns;
#ifdef __vita__
    SceUID d = sceIoDopen(dir); if (d < 0) return; SceIoDirent e;
    while (sceIoDread(d, &e) > 0) ns.push_back(e.d_name);
    sceIoDclose(d);
#else
    std::error_code ec; for (auto& e : std::filesystem::directory_iterator(dir, ec)) ns.push_back(e.path().filename().string());
#endif
    std::sort(ns.begin(), ns.end());
    for (auto& n : ns) {
        if (n.size() < 5 || strcasecmp(n.c_str() + n.size() - 4, ".ttf")) continue;
        std::string nom = n.substr(0, n.size() - 4); for (auto& ch : nom) if (ch == '_') ch = ' ';
        v.push_back({nom, std::string(dir) + n});
    }
}

static void fuenteSuelta(Fuente& f) { if (f.tex && f.tex != origChica.tex && f.tex != origGrande.tex) glDeleteTextures(1, &f.tex); f = Fuente(); }

// Fuente nueva con las medidas de o y el dibujo de los glifos (atlas en estanterias de 1024 de ancho)
static void armaFuente(const Fuente& o, const std::vector<Glifo>& gs, Fuente& f) {
    auto H = o.l.find('H'); const Letra& LH = H->second; float base = LH.c[1] + LH.r[3];          // linea base de la original: el pie de su H
    const int W = 1024, PAD = 2; std::vector<std::pair<int, int>> sitio; int px = PAD, py = PAD, alto = 0;
    for (auto& g : gs) { if (px + g.w + PAD > W) { px = PAD; py += alto + PAD; alto = 0; } sitio.push_back({px, py}); px += g.w + PAD; alto = std::max(alto, g.h); }
    int Hh = 1; while (Hh < py + alto + PAD) Hh <<= 1;
    std::vector<uint8_t> a((size_t)W * Hh, 0);
    for (size_t i = 0; i < gs.size(); i++) { const Glifo& g = gs[i];
        for (int y = 0; y < g.h; y++) memcpy(a.data() + (size_t)(sitio[i].second + y) * W + sitio[i].first, g.alfa.data() + (size_t)y * g.w, g.w);
        Letra& L = f.l[g.c]; const Letra& O = o.l.at(g.c); float A = O.k[0] + O.k[1] + O.k[2];
        L.r[0] = sitio[i].first; L.r[1] = sitio[i].second; L.r[2] = g.w; L.r[3] = g.h;
        L.c[0] = (int16_t)lroundf(g.x - O.k[0] + (A - g.av) / 2); L.c[1] = (int16_t)lroundf(base + g.y);   // centrada en el avance de la original
    }
    std::vector<uint32_t> rgba(a.size()); for (size_t i = 0; i < a.size(); i++) rgba[i] = a[i] * 0x01010101u;   // blanco premultiplicado
    glGenTextures(1, &f.tex); glBindTexture(GL_TEXTURE_2D, f.tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, W, Hh, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
    f.w = W; f.h = Hh; f.ok = true;
}

static bool fuenteDeSistema(const Fuente& o, int estilo, Fuente& f) {
#ifdef __vita__
    auto H = o.l.find('H'), n = o.l.find('n'); if (H == o.l.end() || !pvfAbre(estilo)) return false;
    pvfTamano(H->second.r[3], n != o.l.end() ? (n->second.k[0] + n->second.k[1] + n->second.k[2]) * 1.1f : 0);
    f = o; f.tex = 0; f.tex2 = o.tex; f.w2 = o.w; f.h2 = o.h; f.deOrig.clear();
    std::vector<Glifo> gs;
    for (auto& e : o.l) { uint32_t c = e.first; if (c <= ' ') { f.deOrig.insert(c); continue; } Glifo g; if (pvfGlifo(c, g)) gs.push_back(std::move(g)); else f.deOrig.insert(c); }
    if (gs.empty()) return false;
    armaFuente(o, gs, f); return true;
#else
    return false;
#endif
}

// Lo mismo con el dibujo de la .ttf (datos en t)
static bool fuenteDeTtf(const Fuente& o, const std::vector<uint8_t>& t, Fuente& f) {
    stbtt_fontinfo fi; if (!stbtt_InitFont(&fi, t.data(), stbtt_GetFontOffsetForIndex(t.data(), 0))) return false;
    auto H = o.l.find('H'), n = o.l.find('n'); if (H == o.l.end()) return false;
    const Letra& LH = H->second;
    int bx0, by0, bx1, by1; float s = stbtt_ScaleForPixelHeight(&fi, o.inter * .8f);
    if (stbtt_GetCodepointBox(&fi, 'H', &bx0, &by0, &bx1, &by1) && by1 > 0) s = LH.r[3] / (float)by1;
    if (n != o.l.end()) { int adv, lsb; stbtt_GetCodepointHMetrics(&fi, 'n', &adv, &lsb); float an = n->second.k[0] + n->second.k[1] + n->second.k[2];
        if (adv > 0 && an > 0) s = std::min(s, an * 1.1f / adv); }
    f = o; f.tex = 0; f.tex2 = o.tex; f.w2 = o.w; f.h2 = o.h; f.deOrig.clear();
    std::vector<Glifo> gs;
    for (auto& e : o.l) {
        uint32_t c = e.first; if (c <= ' ' || !stbtt_FindGlyphIndex(&fi, (int)c)) { f.deOrig.insert(c); continue; }     // el espacio, tambien de la original: su caja no vale en el atlas nuevo
        int x0, y0, x1, y1; stbtt_GetCodepointBitmapBox(&fi, (int)c, s, s, &x0, &y0, &x1, &y1);
        if (x1 <= x0 || y1 <= y0 || x1 - x0 > 500 || y1 - y0 > 500) { f.deOrig.insert(c); continue; }
        int adv, lsb; stbtt_GetCodepointHMetrics(&fi, (int)c, &adv, &lsb);
        Glifo g{c, x1 - x0, y1 - y0, x0, y0, adv * s, {}}; g.alfa.assign((size_t)g.w * g.h, 0);
        stbtt_MakeCodepointBitmap(&fi, g.alfa.data(), g.w, g.h, g.w, s, s, (int)c); gs.push_back(std::move(g));
    }
    armaFuente(o, gs, f); return true;
}

static void aplicaFuente(int k) {
    if (k < 0 || k > (int)ttfs.size()) k = 0;
    fuenteSuelta(fuenteChica); fuenteSuelta(fuenteGrande);
    if (k == 0) { fuenteChica = origChica; fuenteGrande = origGrande; modFuente = 0; return; }
    uint64_t t0 = us(); const int sis = ttfs[k - 1].sistema; FILE* a = sis ? nullptr : fopen(ttfs[k - 1].ruta.c_str(), "rb"); std::vector<uint8_t> d;
    if (a) { fseek(a, 0, SEEK_END); long n = ftell(a); fseek(a, 0, SEEK_SET); if (n > 0 && n <= 2 * 1024 * 1024) { d.resize(n); if (fread(d.data(), 1, n, a) != (size_t)n) d.clear(); } fclose(a); }
    if (sis ? !fuenteDeSistema(origChica, sis, fuenteChica) || !fuenteDeSistema(origGrande, sis, fuenteGrande)
            : d.empty() || !fuenteDeTtf(origChica, d, fuenteChica) || !fuenteDeTtf(origGrande, d, fuenteGrande)) {
        fuenteSuelta(fuenteChica); fuenteSuelta(fuenteGrande); fuenteChica = origChica; fuenteGrande = origGrande; modFuente = 0;
        modsAviso = "No se pudo leer " + ttfs[k - 1].nom; modsAvisoT = 3; nota("mods: no se pudo leer %s %s\n", ttfs[k - 1].nom.c_str(), ttfs[k - 1].ruta.c_str()); return;
    }
    modFuente = k; nota("mods: fuente %s en %.0f ms (%d letras de la original)\n", ttfs[k - 1].nom.c_str(), (us() - t0) / 1e3, (int)fuenteGrande.deOrig.size());
}

static const float SUB_TAM[3] = {1, 1.25f, 1.5f};
static void modsAplicaResto() {
    SUB_ESC = .6f * SUB_TAM[modSubTam]; SUB_ANCHO = modSubTam ? 900 : 820; subtitulosVisibles = modSubs != 0;
    if (mapaActual == "Showdown01") { int w = modDuelo ? 960 : 720; if (RW != w) { resolucion(w, modDuelo ? 544 : 408); nota("mods: duelo final a %dx%d\n", RW, RH); } }
}

static void modsGuarda() {
#ifdef __vita__
    sceIoMkdir(DIR "save", 0777);
#else
    mkdir(DIR "save");
#endif
    FILE* a = fopen(DIR "save/mods.ini", "w"); if (!a) { nota("mods: no se pudo guardar save/mods.ini\n"); return; }
    fprintf(a, "fontn=%s\nsubs=%d\nsubsize=%d\nview=%d\nfinal=%d\n", modFuente ? ttfs[modFuente - 1].nom.c_str() : "", modSubs, modSubTam, modVista, modDuelo); fclose(a);
}
static void modsInicia() {
    origChica = fuenteChica; origGrande = fuenteGrande;
#ifdef __vita__
    { int k = 1; for (const char* n : {"Vita negrita", "Vita normal", "Vita estrecha", "Vita con remates"}) ttfs.push_back({n, "", k++}); }
#endif
    const size_t nSis = ttfs.size(); listaTtf(FUENTES_APP, ttfs); size_t nApp = ttfs.size() - nSis; listaTtf(DIR "fuentes/", ttfs);
    FILE* a = fopen(DIR "save/mods.ini", "r"); int fu = 0;
    if (a) { char l[128]; while (fgets(l, sizeof l, a)) { int v; char nom[96] = ""; if (sscanf(l, "font=%d", &v) == 1) fu = v > 0 ? v + (int)nSis : 0;     // ajustes de antes de las letras de la Vita: el numero contaba solo las .ttf
        else if (sscanf(l, "fontn=%95[^\r\n]", nom) == 1) { fu = 0; for (size_t i = 0; i < ttfs.size(); i++) if (ttfs[i].nom == nom) fu = (int)i + 1; }
        else if (sscanf(l, "final=%d", &v) == 1) modDuelo = v ? 1 : 0; else if (sscanf(l, "subs=%d", &v) == 1) modSubs = v ? 1 : 0;
        else if (sscanf(l, "subsize=%d", &v) == 1) modSubTam = std::max(0, std::min(2, v)); else if (sscanf(l, "view=%d", &v) == 1) modVista = v ? 1 : 0; } fclose(a); }
    if (fu < 0 || fu > 99 || fu > (int)ttfs.size()) fu = 0;        // si ese numero ya no existe, la original
    if (fu) aplicaFuente(fu);
    modsAplicaResto();
#ifndef __vita__
    if (getenv("MODS_ABRE")) { modsAbierto = true; modsA = 1; }          // PC: para capturas del menu
#endif
    nota("mods: %d fuentes (%d de la Vita, %d del VPK, %d del jugador); fuente %d, subtitulos %d, tamano %d, vista %d, final %d\n", (int)ttfs.size() + 1, (int)nSis, (int)nApp, (int)(ttfs.size() - nSis - nApp), modFuente, modSubs, modSubTam, modVista, modDuelo);
}

// SELECT abre o cierra; ARRIBA/ABAJO eligen, IZQUIERDA/DERECHA cambian, X en Salir sale del juego; CIRCULO tambien cierra
enum { MF_FUENTE, MF_SUBS, MF_TAM, MF_VISTA, MF_DUELO, MF_NUEVA, MF_VOLVER, MF_SALIR, MF_N };
static bool modsPaso(uint32_t nuevo, float dt) {
    if (modsAvisoT > 0) modsAvisoT -= dt;
    SceCtrlData m{}; sceCtrlPeekBufferPositive(0, &m, 1);      // L+R+SELECT es la ayuda de pruebas que salta los guiones: no abre el menu
    if ((nuevo & SCE_CTRL_SELECT) && !(m.buttons & (SCE_CTRL_LTRIGGER | SCE_CTRL_RTRIGGER))) { modsAbierto = !modsAbierto; modsFila = 0; if (!modsAbierto) modsGuarda(); }
    else if (modsAbierto) {
        if (nuevo & SCE_CTRL_CIRCLE) { modsAbierto = false; modsGuarda(); }
        if (nuevo & SCE_CTRL_UP) modsFila = (modsFila + MF_N - 1) % MF_N;
        if (nuevo & SCE_CTRL_DOWN) modsFila = (modsFila + 1) % MF_N;
        int d = (nuevo & SCE_CTRL_RIGHT) ? 1 : (nuevo & SCE_CTRL_LEFT) ? -1 : 0;
        if (d) { int n = (int)ttfs.size() + 1;
            if (modsFila == MF_FUENTE) aplicaFuente((modFuente + d + n) % n);
            else if (modsFila == MF_SUBS) modSubs ^= 1;
            else if (modsFila == MF_TAM) modSubTam = (modSubTam + d + 3) % 3;
            else if (modsFila == MF_VISTA) modVista ^= 1;
            else if (modsFila == MF_DUELO) modDuelo ^= 1;
            modsAplicaResto(); }
        if (nuevo & SCE_CTRL_CROSS) { if (modsFila == MF_VOLVER) { modsAbierto = false; modsGuarda(); } else if (modsFila == MF_SALIR) { modsGuarda(); modsSalir = true; } else if (modsFila == MF_NUEVA) { if (modsSeguro) { modsGuarda(); modsNueva = true; } else modsSeguro = true; } }
        if (modsFila != MF_NUEVA) modsSeguro = false;
    }
    modsA = std::max(0.f, std::min(1.f, modsA + (modsAbierto ? dt : -dt) * 6));
    return modsAbierto;
}
static void modsDibuja() {
    if (modsAvisoT > 0) { float w = anchoTexto(fuenteChica, modsAviso, .6f); rectUI(480 - w / 2 - 10, 500, 480 + w / 2 + 10, 524, 0xc0000000); escribe(fuenteChica, modsAviso, 480 - w / 2, 503, 0xffffffff, .6f); }
    if (modsA <= 0) return; float a = modsA;
    rectUI(0, 0, 960, 544, 0xa0000000, a);
    const float x0 = 250, x1 = 710, y0 = 120, fila = 38; rectUI(x0, y0 - 60, x1, y0 + fila * MF_N + 30, 0xe0141414, a);
    rectUI(x0, y0 - 60, x1, y0 - 57, 0xffe5ff66, a);            // filo del color de la interfaz del juego
    escribe(fuenteGrande, "MODS", x0 + 20, y0 - 48, 0xffebffb0, .8f, a);
    static const char* TAM[3] = {"100 %", "125 %", "150 %"};
    std::string val[MF_N] = {modFuente ? ttfs[modFuente - 1].nom : "Original", modSubs ? "Sí" : "No", TAM[modSubTam], modVista ? "Original" : "Cercana", modDuelo ? "960x544" : "720x408", modsSeguro ? "X: borrar la partida" : "", "", ""};
    static const char* NOM[MF_N] = {"Fuente", "Subtítulos", "Tamaño de los subtítulos", "Vista", "Resolución del duelo final", "Partida nueva", "Volver al juego", "Salir del juego"};
    for (int i = 0; i < MF_N; i++) {
        float y = y0 + fila * i + (i >= MF_VOLVER ? 12 : 0); bool sel = i == modsFila; uint32_t col = sel ? 0xffebffb0 : 0xffa0a0a0;
        if (sel) rectUI(x0 + 8, y - 4, x1 - 8, y + fila - 10, 0x40e5ff66, a);
        escribe(fuenteChica, NOM[i], x0 + 22, y, col, .7f, a);
        if (!val[i].empty()) { std::string v = "< " + val[i] + " >"; float w = anchoTexto(fuenteChica, v, .7f); escribe(fuenteChica, v, x1 - 22 - w, y, col, .7f, a); }
    }
    const char* ayuda = "Arriba/abajo: elegir   Izquierda/derecha: cambiar   X: aceptar   Círculo o SELECT: cerrar";
    float w = anchoTexto(fuenteChica, ayuda, .5f); escribe(fuenteChica, ayuda, 480 - w / 2, y0 + fila * MF_N + 40, 0xffa0a0a0, .5f, a);
    if (modsFila == MF_FUENTE) { const char* m = "¿Qué tal se lee? ¡Mañana lloverá en Cloudbank! áéíóú ñ ü";
        float wm = anchoTexto(fuenteGrande, m, .55f); escribe(fuenteGrande, m, 480 - wm / 2, y0 + fila * MF_N + 70, 0xffffffff, .55f, a); }
}
