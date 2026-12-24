// Menu MODS del port (hito 8; se incluye en juego.cpp despues de hud.cpp). START lo abre y lo cierra; el juego se para mientras.
// Opciones: fuente (la original o una .ttf), subtitulos, tamano de los subtitulos, vista (cercana o la del original) y salir.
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
#define FUENTES_APP "app0:fuentes/"
#else
#include <filesystem>
#include <sys/stat.h>
#define FUENTES_APP "datos/app0/fuentes/"
#endif

struct FuenteTtf { std::string nom, ruta; };
static std::vector<FuenteTtf> ttfs;                 // por orden: las del VPK y luego las del jugador, cada grupo por nombre
static Fuente origChica, origGrande;                // las originales tal como se cargaron
static int modFuente = 0, modSubs = 1, modSubTam = 0, modVista = 1;     // modSubTam: 0 = 100 %, 1 = 125 %, 2 = 150 %; modVista: 0 cercana, 1 original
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

// Fuente nueva con las medidas de o y el dibujo de la .ttf (datos en t)
static bool fuenteDeTtf(const Fuente& o, const std::vector<uint8_t>& t, Fuente& f) {
    stbtt_fontinfo fi; if (!stbtt_InitFont(&fi, t.data(), stbtt_GetFontOffsetForIndex(t.data(), 0))) return false;
    auto H = o.l.find('H'), n = o.l.find('n'); if (H == o.l.end()) return false;
    const Letra& LH = H->second; float base = LH.c[1] + LH.r[3];          // linea base de la original: el pie de su H
    int bx0, by0, bx1, by1; float s = stbtt_ScaleForPixelHeight(&fi, o.inter * .8f);
    if (stbtt_GetCodepointBox(&fi, 'H', &bx0, &by0, &bx1, &by1) && by1 > 0) s = LH.r[3] / (float)by1;
    if (n != o.l.end()) { int adv, lsb; stbtt_GetCodepointHMetrics(&fi, 'n', &adv, &lsb); float an = n->second.k[0] + n->second.k[1] + n->second.k[2];
        if (adv > 0 && an > 0) s = std::min(s, an * 1.1f / adv); }
    // primero las cajas, para saber el alto del atlas; estanterias de 1024 de ancho
    struct Caja { uint32_t c; int x0, y0, x1, y1, px, py; };
    std::vector<Caja> cs; const int W = 1024, PAD = 2; int px = PAD, py = PAD, alto = 0;
    f = o; f.tex = 0; f.tex2 = o.tex; f.w2 = o.w; f.h2 = o.h; f.deOrig.clear();
    for (auto& e : o.l) {
        uint32_t c = e.first; if (c <= ' ' || !stbtt_FindGlyphIndex(&fi, (int)c)) { if (c > ' ') f.deOrig.insert(c); continue; }
        Caja k{c}; stbtt_GetCodepointBitmapBox(&fi, (int)c, s, s, &k.x0, &k.y0, &k.x1, &k.y1);
        if (k.x1 <= k.x0 || k.y1 <= k.y0 || k.x1 - k.x0 > 500 || k.y1 - k.y0 > 500) { f.deOrig.insert(c); continue; }
        int w = k.x1 - k.x0, h = k.y1 - k.y0; if (px + w + PAD > W) { px = PAD; py += alto + PAD; alto = 0; }
        k.px = px; k.py = py; px += w + PAD; alto = std::max(alto, h); cs.push_back(k);
    }
    int Hh = 1; while (Hh < py + alto + PAD) Hh <<= 1;
    std::vector<uint8_t> a((size_t)W * Hh, 0);
    for (auto& k : cs) {
        stbtt_MakeCodepointBitmap(&fi, a.data() + (size_t)k.py * W + k.px, k.x1 - k.x0, k.y1 - k.y0, W, s, s, (int)k.c);
        Letra& L = f.l[k.c]; const Letra& O = o.l.at(k.c);
        int adv, lsb; stbtt_GetCodepointHMetrics(&fi, (int)k.c, &adv, &lsb); float A = O.k[0] + O.k[1] + O.k[2];
        L.r[0] = k.px; L.r[1] = k.py; L.r[2] = k.x1 - k.x0; L.r[3] = k.y1 - k.y0;
        L.c[0] = (int16_t)lroundf(k.x0 - O.k[0] + (A - adv * s) / 2); L.c[1] = (int16_t)lroundf(base + k.y0);   // centrada en el avance de la original
    }
    std::vector<uint32_t> rgba(a.size()); for (size_t i = 0; i < a.size(); i++) rgba[i] = a[i] * 0x01010101u;   // blanco premultiplicado
    glGenTextures(1, &f.tex); glBindTexture(GL_TEXTURE_2D, f.tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, W, Hh, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
    f.w = W; f.h = Hh; f.ok = true; return true;
}

static void aplicaFuente(int k) {
    if (k < 0 || k > (int)ttfs.size()) k = 0;
    fuenteSuelta(fuenteChica); fuenteSuelta(fuenteGrande);
    if (k == 0) { fuenteChica = origChica; fuenteGrande = origGrande; modFuente = 0; return; }
    uint64_t t0 = us(); FILE* a = fopen(ttfs[k - 1].ruta.c_str(), "rb"); std::vector<uint8_t> d;
    if (a) { fseek(a, 0, SEEK_END); long n = ftell(a); fseek(a, 0, SEEK_SET); if (n > 0 && n <= 2 * 1024 * 1024) { d.resize(n); if (fread(d.data(), 1, n, a) != (size_t)n) d.clear(); } fclose(a); }
    if (d.empty() || !fuenteDeTtf(origChica, d, fuenteChica) || !fuenteDeTtf(origGrande, d, fuenteGrande)) {
        fuenteSuelta(fuenteChica); fuenteSuelta(fuenteGrande); fuenteChica = origChica; fuenteGrande = origGrande; modFuente = 0;
        modsAviso = "No se pudo leer " + ttfs[k - 1].nom; modsAvisoT = 3; nota("mods: no se pudo leer %s\n", ttfs[k - 1].ruta.c_str()); return;
    }
    modFuente = k; nota("mods: fuente %s en %.0f ms (%d letras de la original)\n", ttfs[k - 1].nom.c_str(), (us() - t0) / 1e3, (int)fuenteGrande.deOrig.size());
}

static const float SUB_TAM[3] = {1, 1.25f, 1.5f};
static void modsAplicaResto() { SUB_ESC = .6f * SUB_TAM[modSubTam]; SUB_ANCHO = modSubTam ? 900 : 820; subtitulosVisibles = modSubs != 0; }

static void modsGuarda() {
#ifdef __vita__
    sceIoMkdir(DIR "save", 0777);
#else
    mkdir(DIR "save");
#endif
    FILE* a = fopen(DIR "save/mods.ini", "w"); if (!a) { nota("mods: no se pudo guardar save/mods.ini\n"); return; }
    fprintf(a, "font=%d\nsubs=%d\nsubsize=%d\nview=%d\n", modFuente, modSubs, modSubTam, modVista); fclose(a);
}
static void modsInicia() {
    origChica = fuenteChica; origGrande = fuenteGrande;
    listaTtf(FUENTES_APP, ttfs); size_t nApp = ttfs.size(); listaTtf(DIR "fuentes/", ttfs);
    FILE* a = fopen(DIR "save/mods.ini", "r"); int fu = 0;
    if (a) { char l[128]; while (fgets(l, sizeof l, a)) { int v; if (sscanf(l, "font=%d", &v) == 1) fu = v; else if (sscanf(l, "subs=%d", &v) == 1) modSubs = v ? 1 : 0;
        else if (sscanf(l, "subsize=%d", &v) == 1) modSubTam = std::max(0, std::min(2, v)); else if (sscanf(l, "view=%d", &v) == 1) modVista = v ? 1 : 0; } fclose(a); }
    if (fu < 0 || fu > 99 || fu > (int)ttfs.size()) fu = 0;        // si ese numero ya no existe, la original
    if (fu) aplicaFuente(fu);
    modsAplicaResto();
#ifndef __vita__
    if (getenv("MODS_ABRE")) { modsAbierto = true; modsA = 1; }          // PC: para capturas del menu
#endif
    nota("mods: %d fuentes (%d del VPK, %d del jugador); fuente %d, subtitulos %d, tamano %d, vista %d\n", (int)ttfs.size() + 1, (int)nApp, (int)(ttfs.size() - nApp), modFuente, modSubs, modSubTam, modVista);
}

// START abre o cierra; ARRIBA/ABAJO eligen, IZQUIERDA/DERECHA cambian, X en Salir sale del juego; CIRCULO tambien cierra
enum { MF_FUENTE, MF_SUBS, MF_TAM, MF_VISTA, MF_NUEVA, MF_VOLVER, MF_SALIR, MF_N };
static bool modsPaso(uint32_t nuevo, float dt) {
    if (modsAvisoT > 0) modsAvisoT -= dt;
    if (nuevo & SCE_CTRL_START) { modsAbierto = !modsAbierto; modsFila = 0; if (!modsAbierto) modsGuarda(); }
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
    std::string val[MF_N] = {modFuente ? ttfs[modFuente - 1].nom : "Original", modSubs ? "Sí" : "No", TAM[modSubTam], modVista ? "Original" : "Cercana", modsSeguro ? "X: borrar la partida" : "", "", ""};
    static const char* NOM[MF_N] = {"Fuente", "Subtítulos", "Tamaño de los subtítulos", "Vista", "Partida nueva", "Volver al juego", "Salir del juego"};
    for (int i = 0; i < MF_N; i++) {
        float y = y0 + fila * i + (i >= MF_VOLVER ? 12 : 0); bool sel = i == modsFila; uint32_t col = sel ? 0xffebffb0 : 0xffa0a0a0;
        if (sel) rectUI(x0 + 8, y - 4, x1 - 8, y + fila - 10, 0x40e5ff66, a);
        escribe(fuenteChica, NOM[i], x0 + 22, y, col, .7f, a);
        if (!val[i].empty()) { std::string v = "< " + val[i] + " >"; float w = anchoTexto(fuenteChica, v, .7f); escribe(fuenteChica, v, x1 - 22 - w, y, col, .7f, a); }
    }
    const char* ayuda = "Arriba/abajo: elegir   Izquierda/derecha: cambiar   X: aceptar   Círculo o START: cerrar";
    float w = anchoTexto(fuenteChica, ayuda, .5f); escribe(fuenteChica, ayuda, 480 - w / 2, y0 + fila * MF_N + 40, 0xffa0a0a0, .5f, a);
    if (modsFila == MF_FUENTE) { const char* m = "¿Qué tal se lee? ¡Mañana lloverá en Cloudbank! áéíóú ñ ü";
        float wm = anchoTexto(fuenteGrande, m, .55f); escribe(fuenteGrande, m, 480 - wm / 2, y0 + fila * MF_N + 70, 0xffffffff, .55f, a); }
}
