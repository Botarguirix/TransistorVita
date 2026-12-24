// Texto en pantalla (se incluye en juego.cpp): fuentes originales convertidas por fuentes.py (SpriteFont XNB -> .fnt)
// y textos del idioma (textos.py). Se dibuja en una capa de interfaz encima de la escena, en pixeles de 960x544.
// Medidas como SpriteFont.InternalDraw: kerning.X antes, el recorte (caja) desplaza la letra, kerning.Y + Z + espacio despues.
#include <unordered_map>
#include <unordered_set>
struct Letra { int16_t r[4], c[4]; float k[3]; };
// tex2/w2/h2/deOrig: con una .ttf del menu MODS (mods.cpp), las letras que no trae salen de la textura de la original
struct Fuente { GLuint tex = 0; int w = 0, h = 0, inter = 0; float esp = 0; std::unordered_map<uint32_t, Letra> l; bool ok = false;
    GLuint tex2 = 0; int w2 = 0, h2 = 0; std::unordered_set<uint32_t> deOrig; };
static inline void letraTex(const Fuente& f, uint32_t c, GLuint& t, float& w, float& h) {
    if (f.tex2 && f.deOrig.count(c)) { t = f.tex2; w = (float)f.w2; h = (float)f.h2; } else { t = f.tex; w = (float)f.w; h = (float)f.h; } }
static Fuente fuenteChica, fuenteGrande;            // RalewaySemiBold22 (SmallLetters) y RalewaySemiBold32 (UiText)
static std::unordered_map<std::string, std::string> textosJuego;
static bool cargaFuente(Fuente& f, const char* nom) {
    char r[128]; snprintf(r, sizeof r, DIR "port3/fuentes/%s.fnt", nom); FILE* a = fopen(r, "rb"); if (!a) { nota("no esta %s\n", r); return false; }
    char m[4]; uint32_t c[4]; if (fread(m, 1, 4, a) != 4 || memcmp(m, "TFN1", 4) || fread(c, 4, 4, a) != 4) { fclose(a); return false; }
    std::vector<uint8_t> img(c[3]); if (fread(img.data(), 1, c[3], a) != c[3]) { fclose(a); return false; }
    uint32_t n; if (fread(&f.inter, 4, 1, a) != 1 || fread(&f.esp, 4, 1, a) != 1 || fread(&n, 4, 1, a) != 1) { fclose(a); return false; }
    for (uint32_t i = 0; i < n; i++) { uint32_t cod; Letra L; if (fread(&cod, 4, 1, a) != 1 || fread(&L, sizeof L, 1, a) != 1) break; f.l[cod] = L; }
    fclose(a); f.w = c[1]; f.h = c[2];
    GLenum fmt = c[0] == 5 ? GL_COMPRESSED_RGBA_S3TC_DXT3_EXT : c[0] == 6 ? GL_COMPRESSED_RGBA_S3TC_DXT5_EXT : 0;
    glGenTextures(1, &f.tex); glBindTexture(GL_TEXTURE_2D, f.tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    if (fmt) glCompressedTexImage2D(GL_TEXTURE_2D, 0, fmt, f.w, f.h, 0, img.size(), img.data());
    else glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, f.w, f.h, 0, GL_RGBA, GL_UNSIGNED_BYTE, img.data());
    nota("fuente %s: %dx%d, %d letras\n", nom, f.w, f.h, (int)f.l.size()); f.ok = true; return true;
}
static void cargaTextos(const char* lang) {
    char r[128]; snprintf(r, sizeof r, DIR "port3/fuentes/Textos.%s.txt", lang); FILE* a = fopen(r, "r"); if (!a) { nota("no esta %s\n", r); return; }
    static char lin[4096];
    while (fgets(lin, sizeof lin, a)) { char* t = strchr(lin, '\t'); if (!t) continue; *t = 0; std::string v = t + 1; while (!v.empty() && (v.back() == '\n' || v.back() == '\r')) v.pop_back();
        size_t p; while ((p = v.find("\\n")) != std::string::npos) v.replace(p, 2, "\n");
        // etiquetas de botones del original (InputManager) -> botones de la Vita, con los controles del port
        static const char* BOT[][2] = {{"{A1}", "X"}, {"{A2}", "Cuadrado"}, {"{A3}", "Tri\u00e1ngulo"}, {"{A4}", "C\u00edrculo"}, {"{F}", "R"}, {"{U}", "L"}, {"{ST}", "START"}, {"{I}", "X"}, {"{LB}", "L"}};
        for (auto& b : BOT) while ((p = v.find(b[0])) != std::string::npos) v.replace(p, strlen(b[0]), b[1]);
        textosJuego[lin] = v; }
    fclose(a); nota("%d textos (%s)\n", (int)textosJuego.size(), lang);
}
static std::string textoDe(const std::string& id) { auto it = textosJuego.find(id); return it == textosJuego.end() ? id : it->second; }
static uint32_t utf8(const char*& s) {
    uint8_t b = *s++; if (b < 0x80) return b; int n = b >= 0xf0 ? 3 : b >= 0xe0 ? 2 : 1; uint32_t c = b & (0x3f >> n);
    while (n-- && *s) c = c << 6 | (*s++ & 0x3f); return c;
}
// ---- lotes de la capa de interfaz ----
struct VUI { float x, y, u, v; uint32_t c; };
static std::vector<VUI> vui; static std::vector<std::pair<GLuint, int>> lotesUI; static GLuint pUI, bufUI, texBlanca;
static const char* vsUI = "attribute vec3 aPos; attribute vec2 aUV; attribute vec4 aCol; varying vec2 vUV; varying vec4 vC; void main() { gl_Position = vec4(aPos.x / 480.0 - 1.0, 1.0 - aPos.y / 272.0, 0.0, 1.0); vUV = aUV; vC = aCol; }";
static const char* vsMU = "attribute vec3 aPos; attribute vec2 aUV; attribute vec4 aCol; varying vec2 vUV; varying vec4 vC; uniform float uZ; void main() { gl_Position = vec4(aPos.x / 480.0 - 1.0, 1.0 - aPos.y / 272.0, uZ, 1.0); vUV = aUV; vC = aCol; }";
static const char* fsUI = "precision mediump float; varying vec2 vUV; varying vec4 vC; uniform sampler2D tex; void main() { gl_FragColor = texture2D(tex, vUV) * vC; }";
static void cuadroUI(GLuint t, float x0, float y0, float x1, float y1, float u0, float v0, float u1, float v1, uint32_t c) {
    if (lotesUI.empty() || lotesUI.back().first != t) lotesUI.push_back({t, 0});
    VUI q[6] = {{x0, y0, u0, v0, c}, {x1, y0, u1, v0, c}, {x0, y1, u0, v1, c}, {x1, y0, u1, v0, c}, {x1, y1, u1, v1, c}, {x0, y1, u0, v1, c}};
    vui.insert(vui.end(), q, q + 6); lotesUI.back().second += 6;
}
static uint32_t premult(uint32_t c, float a) { float k = ((c >> 24) / 255.f) * a; return (uint32_t)(k * 255) << 24 | (uint32_t)(((c >> 16) & 255) * k) << 16 | (uint32_t)(((c >> 8) & 255) * k) << 8 | (uint32_t)((c & 255) * k); }
static void rectUI(float x0, float y0, float x1, float y1, uint32_t c, float a = 1) { cuadroUI(texBlanca, x0, y0, x1, y1, 0, 0, 1, 1, premult(c, a)); }
static float anchoTexto(const Fuente& f, const std::string& s, float esc = 1) {
    float x = 0, m = 0; const char* p = s.c_str();
    while (*p) { uint32_t c = utf8(p); if (c == '\n') { m = std::max(m, x); x = 0; continue; } auto it = f.l.find(c); if (it == f.l.end()) continue; x += (it->second.k[0] + it->second.k[1] + it->second.k[2] + f.esp); }
    return std::max(m, x) * esc;
}
// color en 0xAABBGGRR, como los vertices de la escena
static void escribe(const Fuente& f, const std::string& s, float x, float y, uint32_t col = 0xffffffff, float esc = 1, float a = 1) {
    if (!f.ok) return; float x0 = x; const char* p = s.c_str(); uint32_t c2 = premult(col, a);
    while (*p) {
        uint32_t c = utf8(p); if (c == '\n') { x = x0; y += f.inter * esc; continue; }
        auto it = f.l.find(c); if (it == f.l.end()) { it = f.l.find('?'); if (it == f.l.end()) continue; }
        const Letra& L = it->second; x += L.k[0] * esc;
        if (L.r[2] > 0) { float gx = x + L.c[0] * esc, gy = y + L.c[1] * esc; GLuint t; float tw, th; letraTex(f, it->first, t, tw, th);
            cuadroUI(t, gx, gy, gx + L.r[2] * esc, gy + L.r[3] * esc, L.r[0] / tw, L.r[1] / th, (L.r[0] + L.r[2]) / tw, (L.r[1] + L.r[3]) / th, c2); }
        x += (L.k[1] + L.k[2] + f.esp) * esc;
    }
}
static void iniciaUI() {
    pUI = programa(vsUI, fsUI); glGenBuffers(1, &bufUI);
    uint32_t b[16]; for (auto& k : b) k = 0xffffffff; glGenTextures(1, &texBlanca); glBindTexture(GL_TEXTURE_2D, texBlanca);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 4, 4, 0, GL_RGBA, GL_UNSIGNED_BYTE, b);
}
#include <set>
static std::set<GLuint> sinPremult;      // texturas con el color sin multiplicar por el alfa (los .vta)
// unidades dentro de la escena (capaMundo): los mismos cuadros, en lista aparte y con el pie de cada una para saber que las tapa
static std::vector<VUI> vMun; static std::vector<std::pair<GLuint, int>> lotesMun; static std::vector<std::pair<float, float>> pieMun; static GLuint pMU, bufMU; static GLint uZMU;
template <class F> static void enMundo(float x, float y, F f) {
    std::swap(vui, vMun); std::swap(lotesUI, lotesMun); lotesUI.push_back({0, 0}); f(); pieMun.resize(lotesUI.size(), {x, y}); std::swap(vui, vMun); std::swap(lotesUI, lotesMun);
}
static void enviaMundo(const std::function<float(float, float)>& z) {
    if (vMun.empty()) { lotesMun.clear(); pieMun.clear(); return; }
    if (!pMU) { pMU = programa(vsMU, fsUI); glGenBuffers(1, &bufMU); uZMU = glGetUniformLocation(pMU, "uZ"); }
    glUseProgram(pMU); glEnable(GL_BLEND); glBindBuffer(GL_ARRAY_BUFFER, bufMU); glBufferData(GL_ARRAY_BUFFER, vMun.size() * sizeof(VUI), vMun.data(), GL_DYNAMIC_DRAW);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(VUI), (void*)0); glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(VUI), (void*)8); glVertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(VUI), (void*)16);
    int i0 = 0; for (size_t k = 0; k < lotesMun.size(); k++) { auto& L = lotesMun[k]; if (!L.second) continue;
        glUniform1f(uZMU, z(pieMun[k].first, pieMun[k].second)); glBlendFuncSeparate(sinPremult.count(L.first) ? GL_SRC_ALPHA : GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        glBindTexture(GL_TEXTURE_2D, L.first); glDrawArrays(GL_TRIANGLES, i0, L.second); i0 += L.second; }
    vMun.clear(); lotesMun.clear(); pieMun.clear();
}
static void enviaUI() {          // se llama desde dibuja(), tras componer la escena y antes de mostrar el fotograma
    if (vui.empty()) return;
    glUseProgram(pUI); glEnable(GL_BLEND); glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glBindBuffer(GL_ARRAY_BUFFER, bufUI); glBufferData(GL_ARRAY_BUFFER, vui.size() * sizeof(VUI), vui.data(), GL_DYNAMIC_DRAW);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(VUI), (void*)0); glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(VUI), (void*)8);
    glVertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(VUI), (void*)16);
    int i0 = 0; for (auto& L : lotesUI) { glBlendFunc(sinPremult.count(L.first) ? GL_SRC_ALPHA : GL_ONE, GL_ONE_MINUS_SRC_ALPHA); glBindTexture(GL_TEXTURE_2D, L.first); glDrawArrays(GL_TRIANGLES, i0, L.second); i0 += L.second; }
    glDisable(GL_BLEND); vui.clear(); lotesUI.clear();
}
