// Prueba 6: una escena real con todo a la vez (dibujo con luces y bloom, video, audio, guiones y caminos).
// Datos: escena/<mapa>.bin (escena.py), mas los de las pruebas 3, 4, 5a y 5b.
#include "mapa.h"
#ifdef __vita__
#include <psp2/kernel/threadmgr.h>
#include <psp2/kernel/sysmem.h>
#include <malloc.h>
#endif
#include <array>
#include <string>
#include <functional>
int _newlib_heap_size_user = 112 * 1024 * 1024;
unsigned int sceUserMainThreadStackSize = 1024 * 1024;
extern "C" {
    int audio_inicia(void); void audio_informe(unsigned* cortes);
    int guion_inicia(const char* mapa); void guion_paso(int evento); int guion_errores(void);
    int video_inicia(int cuantos); void video_paso(void); int video_pon(int k, GLuint* t, int* w, int* h); void video_espera(void);
}
// registro: el archivo queda abierto (abrirlo en cada nota tardaba decenas de ms con el registro grande o mientras el agente lo descargaba).
// Si pasa de 1 MB se empieza de nuevo. Con notaDiferida (bucle del juego) solo se vuelca a la tarjeta en notaVuelca(), cada informe.
static FILE* notaF = nullptr; static bool notaDiferida = false;
static void notaVuelca() { if (notaF) fflush(notaF); }
static void nota(const char* f, ...) {
    if (!notaF) {
        FILE* t = fopen(DIR "resultado_escena.txt", "r"); long n = 0; if (t) { fseek(t, 0, SEEK_END); n = ftell(t); fclose(t); }
        if (n > (getenv("RECORRIDO") ? 64 : 1) * 1048576) notaF = fopen(DIR "resultado_escena.txt", "w");
        if (!notaF) notaF = fopen(DIR "resultado_escena.txt", "a"); if (!notaF) return;
        setvbuf(notaF, nullptr, _IOFBF, 65536);
    }
    va_list a; va_start(a, f); vfprintf(notaF, f, a); va_end(a); if (!notaDiferida) fflush(notaF);
}
static void memoria(const char* q) {
    SceKernelFreeMemorySizeInfo i; i.size = sizeof i; sceKernelGetFreeMemorySize(&i); struct mallinfo m = mallinfo();
    nota("memoria %s: libre para GL: VRAM %.1f, RAM %.1f, phycont %.1f | monton usado %.1f de 112 MB | sistema libre: RAM %.1f, CDRAM %.1f\n", q,
         vglMemFree(VGL_MEM_VRAM) / 1048576., vglMemFree(VGL_MEM_RAM) / 1048576., vglMemFree(VGL_MEM_PHYCONT) / 1048576., m.uordblks / 1048576., i.size_user / 1048576., i.size_cdram / 1048576.);
}

// ---- sombreadores (GLSL: vitaGL se cae al enlazar Cg por glShaderSource) ----
static const char* vsS = "attribute vec3 aPos; attribute vec2 aUV; attribute vec4 aCol; varying vec2 vUV; varying vec4 vCol; void main() { gl_Position = vec4(aPos, 1.0); vUV = aUV; vCol = aCol; }";
static const char* fsS = "precision mediump float; varying vec2 vUV; varying vec4 vCol; uniform sampler2D tex; void main() { vec4 t = texture2D(tex, vUV); gl_FragColor = vec4(t.rgb * vCol.rgb * 2.0, t.a * vCol.a); }";
static const char* fsW = "precision mediump float; varying vec2 vUV; varying vec4 vCol; uniform sampler2D tex; void main() { vec4 t = texture2D(tex, vUV); gl_FragColor = vec4(mix(t.rgb, vec3(0.9, 0.95, 0.92) * t.a, 0.82), t.a * vCol.a); }";      // silueta palida: la Red planeada de Turn()
static const char* vsP = "attribute vec3 aPos; attribute vec2 aUV; attribute vec4 aCol; attribute vec3 aMundo; attribute vec4 aMat; varying vec2 vUV; varying vec4 vCol; varying vec3 vMundo; varying vec4 vMat; void main() { gl_Position = vec4(aPos, 1.0); vUV = aUV; vCol = aCol; vMundo = aMundo; vMat = aMat; }";
static const char* fsP = "precision highp float; varying vec2 vUV; varying vec4 vCol; varying vec3 vMundo; varying vec4 vMat; uniform sampler2D tex; uniform vec4 uL[9]; vec3 luz(vec3 P, vec3 N, vec4 l, vec3 col, float dr) { vec3 L = l.xyz - P; float d = length(L); L = L / d; float a = l.w / (l.w + d); a = (a * a - 0.005) / 0.995; float q = dot(L, N) * dr + 1.0 - dr; return col * max(q * a, 0.0); } void main() { vec4 t = texture2D(tex, vUV) * vCol; vec3 N = vec3(0.0, vMat.w, vMat.w - 1.0); vec3 s = vec3(0.0, 0.0, 0.0); ";
static const char* fsP2 = " vec3 a = mix(vec3(1.0, 1.0, 1.0), uL[0].rgb, vMat.x); gl_FragColor = vec4(t.rgb * (a + s * vMat.y), t.a); }";
static const char* vsB = "attribute vec3 aPos; attribute vec2 aUV; uniform vec2 uD; varying vec2 t0; varying vec2 t1; varying vec2 t2; varying vec2 t3; varying vec2 t4; varying vec2 t5; varying vec2 t6; varying vec2 t7; void main() { gl_Position = vec4(aPos, 1.0); t0 = aUV + uD * 0.67; t1 = aUV - uD * 0.67; t2 = aUV + uD * 2.5; t3 = aUV - uD * 2.5; t4 = aUV + uD * 4.5; t5 = aUV - uD * 4.5; t6 = aUV + uD * 6.5; t7 = aUV - uD * 6.5; }";
static const char* fsB = "precision mediump float; varying vec2 t0; varying vec2 t1; varying vec2 t2; varying vec2 t3; varying vec2 t4; varying vec2 t5; varying vec2 t6; varying vec2 t7; uniform sampler2D tex; uniform float uU; void main() { vec3 s = (texture2D(tex, t0).rgb + texture2D(tex, t1).rgb) * 0.15 + (texture2D(tex, t2).rgb + texture2D(tex, t3).rgb) * 0.14 + (texture2D(tex, t4).rgb + texture2D(tex, t5).rgb) * 0.12 + (texture2D(tex, t6).rgb + texture2D(tex, t7).rgb) * 0.09; gl_FragColor = vec4(max((s - vec3(uU, uU, uU)) / (1.0 - uU), vec3(0.0, 0.0, 0.0)), 1.0); }";
static const char* vsC = "attribute vec3 aPos; attribute vec2 aUV; varying vec2 vUV; void main() { gl_Position = vec4(aPos, 1.0); vUV = aUV; }";
static const char* fsC = "precision mediump float; varying vec2 vUV; uniform sampler2D tex; uniform sampler2D base; uniform vec4 uVelo; uniform vec4 uBl; uniform vec4 uBri; void main() { vec3 b = texture2D(tex, vUV).rgb; vec3 o = texture2D(base, vUV).rgb; vec3 g = vec3(0.3, 0.59, 0.11); b = mix(vec3(dot(b, g)), b, uBl.z) * uBl.x; o = mix(vec3(dot(o, g)), o, uBl.w) * uBl.y; o = o * (vec3(1.0, 1.0, 1.0) - clamp(b, 0.0, 1.0)); gl_FragColor = vec4(mix((o + b) * uBri.rgb, uVelo.rgb, uVelo.a), 1.0); }";
static float bloomAj[5] = {.65f, 1.25f, 1, 1, 1};    // umbral, intensidad bloom y base, saturacion bloom y base (AdjustFullscreenBloom)
static const char* fsT = "precision mediump float; varying vec2 vUV; uniform sampler2D tex; uniform vec4 uVelo; uniform vec4 uBri; void main() { gl_FragColor = vec4(mix(texture2D(tex, vUV).rgb * uBri.rgb, uVelo.rgb, uVelo.a), 1.0); }";
static void (*alCapturar)() = nullptr;      // pruebas en Vita3K y consola (partida.cpp)
static float brillo[4] = {1, 1, 1, 1};      // AdjustBrightness y AdjustRed/Green/Blue (escenario.cpp)
// desenfoque radial (AdjustRadialBlurStrength/Distance): el mismo sombreador final con cinco lecturas hacia el centro. Solo mientras dura; cuanto se separan es APROXIMADO
static float radial = 0; static GLuint pR = 0; static GLuint programa(const char* v, const char* f);
static void preparaRadial() {
    std::string s = fsC, a = "vec3 o = texture2D(base, vUV).rgb;"; size_t i = s.find(a); if (i == std::string::npos) return;
    s.replace(i, a.size(), "vec2 r = (vec2(0.5, 0.5) - vUV) * uRad; vec3 o = (texture2D(base, vUV).rgb + texture2D(base, vUV + r).rgb + texture2D(base, vUV + r * 2.0).rgb + texture2D(base, vUV + r * 3.0).rgb + texture2D(base, vUV + r * 4.0).rgb) * 0.2;");
    i = s.find("uniform vec4 uBri;"); s.insert(i, "uniform float uRad; "); pR = programa(vsC, s.c_str());
}
static float velo[4] = {0, 0, 0, 0};       // color que tapa la pantalla y cuanto (lo cambian los guiones)

static GLuint programa(const char* v, const char* f) {
    GLuint a = glCreateShader(GL_VERTEX_SHADER), c = glCreateShader(GL_FRAGMENT_SHADER), p = glCreateProgram(); GLint ok = 0; char l[512] = "";
    glShaderSource(a, 1, &v, NULL); glCompileShader(a); glGetShaderiv(a, GL_COMPILE_STATUS, &ok); if (!ok) { glGetShaderInfoLog(a, 512, NULL, l); nota("vertice: %s\n", l); }
    glShaderSource(c, 1, &f, NULL); glCompileShader(c); ok = 0; glGetShaderiv(c, GL_COMPILE_STATUS, &ok); if (!ok) { glGetShaderInfoLog(c, 512, NULL, l); nota("pixel: %s\n", l); }
    glAttachShader(p, a); glAttachShader(p, c);
    static const char* at[] = {"aPos", "aUV", "aCol", "aMundo", "aMat"};
    for (int i = 0; i < 5; i++) if (strstr(v, at[i])) glBindAttribLocation(p, i, at[i]);
    GLint ka = 0; nota("enlaza\n"); glLinkProgram(p); ok = ka; glGetProgramiv(p, GL_LINK_STATUS, &ok); if (!ok) nota("no enlaza un programa\n");
    glUseProgram(p);
    GLint u = glGetUniformLocation(p, "tex"); if (u >= 0) glUniform1i(u, 0);
    u = glGetUniformLocation(p, "base"); if (u >= 0) glUniform1i(u, 1);
    return p;
}
static GLuint programaLuz(int n) {
    static char b[4096]; strcpy(b, fsP);
    for (int i = 0; i < n; i++) { char t[96]; snprintf(t, sizeof t, " s += luz(vMundo, N, uL[%d], uL[%d].rgb, vMat.z);\n", 1 + i * 2, 2 + i * 2); strcat(b, t); }
    strcat(b, fsP2); return programa(vsP, b);
}

// ---- escena ----
struct Ob { float x, y, par, z, e[8], u0, v0, u1, v1, a0, b0, a1, b1, col[4], mat[3], pad; uint32_t pag, plano; };
static_assert(sizeof(Ob) == 120, "Ob");
struct Luz { float x, y, z, r, c[3]; };
struct VE { float dx, dy, u, v; uint32_t c; };                 // respecto al objeto, con la luz ya calculada
struct Malla { uint32_t ini; uint8_t nx, ny; };
struct VS { float x, y, z, u, v; uint32_t c; };
struct VP { float x, y, z, u, v; uint32_t c; float m[3], k[4]; };
struct Lote { GLuint t; int i0, n, o; };
typedef std::array<int8_t, 4> Cuatro;
static std::vector<Ob> obs; static std::vector<Luz> luces; static std::vector<V2> unid; static float amb[3];
static std::vector<VE> ve; static std::vector<Malla> entera, opaca; static std::vector<Rect> lim; static std::vector<Cuatro> cerca;
static std::vector<uint8_t> oculto, fijo; static std::vector<std::array<float, 3>> tinte; static std::vector<float> opac; static std::vector<V2> fijoPos;   // fijo: DrawScreenRelative (posicion en pantalla de 1920x1080)      // estado que cambian los guiones
struct Cosa { uint32_t id; float x, y, z; int dib; uint8_t activa, tipo; std::string nombre; std::vector<std::string> grupos; };   // tipo 0 obstaculo, 1 unidad
static std::vector<Cosa> cosas;
static std::vector<uint8_t> capas; static std::vector<GLuint> pag; static std::unordered_map<int, std::vector<int>> celdas; static std::vector<int> lejanos, marca; static int sello;

static void mundo(const Ob& o, float dx, float dy, float* m) {    // RenderMesh: plano en el suelo o de pie
    if (o.plano) { m[0] = o.x + dx; m[1] = (o.y + dy + o.z * .866f) * 2; m[2] = -o.z; }
    else { m[0] = o.x + dx; m[1] = o.y * 2; m[2] = dy * 1.1547f; }
}
static uint32_t ilumina(const Ob& o, float dx, float dy) {
    float m[3], s[3]; mundo(o, dx, dy, m);
    for (int i = 0; i < 3; i++) s[i] = 1 - o.mat[0] + o.mat[0] * amb[i];
    if (o.mat[1] > 0) for (auto& l : luces) {
        float a = l.x - m[0], b = l.y - m[1], c = l.z - m[2], d = sqrtf(a * a + b * b + c * c) + 1e-3f, at = l.r / (l.r + d); at = (at * at - .005f) / .995f;
        float q = (o.plano ? -c : b) / d * o.mat[2] + 1 - o.mat[2], f = at * q * o.mat[1];
        if (f > 0) for (int i = 0; i < 3; i++) s[i] += l.c[i] * f;
    }
    uint32_t r = 0; for (int i = 0; i < 3; i++) r |= (uint32_t)std::min(255.f, s[i] * o.col[i] * 127.5f) << (8 * i);
    return r | (uint32_t)(o.col[3] * 255) << 24;
}
// rehacer la luz calculada cuando un guion cambia la del mapa: unas 2500 esquinas por fotograma
static size_t reilumI = 0; static bool reilumVa = false, reilumOtra = false;
static void reiluminaPide() { if (reilumVa) reilumOtra = true; else { reilumVa = true; reilumI = 0; } }
static void reilumina() {
    for (int n = 0; reilumVa && n < 2500;) {
        if (reilumI >= obs.size()) { reilumI = 0; reilumVa = reilumOtra; reilumOtra = false; break; }
        const Ob& o = obs[reilumI]; for (const Malla* m : {&entera[reilumI], &opaca[reilumI]}) if (m->nx) for (int k = 0; k < (m->nx + 1) * (m->ny + 1); k++, n++) { VE& v = ve[m->ini + k]; v.c = ilumina(o, v.dx, v.dy); }
        reilumI++; n++;
    }
}
// SetDrawLayer: el indice es el orden de dibujo; los que cambian de capa llevan su propio puesto
static std::unordered_map<int, float> puesto; static int redCapa = 6;
static float ordenDe(int i) { if (!puesto.empty()) { auto it = puesto.find(i); if (it != puesto.end()) return it->second; } return (float)i; }
static int capaOrden(int c) { return c == 3 ? -1 : c; }
static void cambiaCapa(int i, int c) {
    if (i < 0 || i >= (int)capas.size() || capas[i] == c) return; capas[i] = (uint8_t)c; size_t j = 0;
    for (; j < obs.size(); j++) { if ((int)j == i || puesto.count((int)j)) continue; int d = capaOrden(capas[j]), e = capaOrden(c); if (d > e || (d == e && c == 6 && obs[j].pad > obs[i].pad)) break; }
    puesto[i] = (float)j - .5f + 1e-3f * (puesto.size() % 400);
}
// lo que un guion mueve cambia de sitio en el orden de dibujo: dentro de la capa 6 se ordena por altura (pad)
static void reordena(int i, float dy) {
    static std::unordered_map<int, float> pendiente; obs[i].pad += dy;
    if (capas[i] != 6 || fabsf(pendiente[i] += dy) < 24) return; pendiente[i] = 0; puesto.erase(i); size_t j = 0;      // solo cuando se ha movido lo bastante
    for (; j < obs.size(); j++) { if ((int)j == i || puesto.count((int)j)) continue; int d = capaOrden(capas[j]); if (d > 6 || (d == 6 && obs[j].pad > obs[i].pad)) break; }
    puesto[i] = (float)j - .5f + 1e-3f * (puesto.size() % 400);
}
static Malla teje(const Ob& o, float a0, float b0, float a1, float b1) {
    float w = hypotf(o.e[2] - o.e[0], o.e[3] - o.e[1]) * (a1 - a0), h = hypotf(o.e[4] - o.e[0], o.e[5] - o.e[1]) * (b1 - b0);
    Malla k; k.ini = ve.size(); k.nx = std::min(6, std::max(1, (int)(w / 256 + .5f))); k.ny = std::min(6, std::max(1, (int)(h / 256 + .5f)));
    for (int j = 0; j <= k.ny; j++) for (int i = 0; i <= k.nx; i++) {
        float a = a0 + (a1 - a0) * i / k.nx, b = b0 + (b1 - b0) * j / k.ny; VE v;
        v.dx = o.e[0] + (o.e[2] - o.e[0]) * a + (o.e[4] - o.e[0]) * b; v.dy = o.e[1] + (o.e[3] - o.e[1]) * a + (o.e[5] - o.e[1]) * b;
        v.u = o.u0 + (o.u1 - o.u0) * a; v.v = o.v0 + (o.v1 - o.v0) * b; v.c = ilumina(o, v.dx, v.dy); ve.push_back(v);
    }
    return k;
}
static int cel(int a, int b) { return (a + 4096) * 8192 + b + 4096; }
static const char* carpetaEscena = "escena";
static bool carga(const char* n) {
    uint64_t t0 = us(); char r[128]; snprintf(r, sizeof r, DIR "%s/%s.bin", carpetaEscena, n);
    FILE* f = fopen(r, "rb"); if (!f) { nota("no esta %s\n", r); return false; }
    char id[4]; uint32_t c[4]; if (fread(id, 1, 4, f) != 4 || fread(c, 4, 4, f) != 4 || fread(amb, 4, 3, f) != 3) return false;
    if (pag.size()) glDeleteTextures(pag.size(), pag.data());
    pag.assign(c[0], 0); glGenTextures(c[0], pag.data()); double mb = 0;
    for (auto t : pag) {
        uint32_t h[3]; if (fread(h, 4, 3, f) != 3) return false;
        void* b = malloc(h[2]); if (!b || fread(b, 1, h[2], f) != h[2]) { nota("textura cortada\n"); return false; }
        glBindTexture(GL_TEXTURE_2D, t); glCompressedTexImage2D(GL_TEXTURE_2D, 0, GL_COMPRESSED_RGBA_S3TC_DXT5_EXT, h[0], h[1], 0, h[2], b); free(b); mb += h[2] / 1048576.;
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    }
    luces.resize(c[2]); unid.resize(c[3]); obs.resize(c[1]);
    if (fread(luces.data(), 28, c[2], f) != c[2] || fread(unid.data(), 8, c[3], f) != c[3] || fread(obs.data(), 120, c[1], f) != c[1]) { nota("escena cortada\n"); return false; }
    cosas.clear(); char m4[4]; uint32_t nc;
    if (fread(m4, 1, 4, f) == 4 && !memcmp(m4, "COSA", 4) && fread(&nc, 4, 1, f) == 1) for (uint32_t i = 0; i < nc; i++) {
        Cosa k; uint8_t b[22]; if (fread(b, 1, 22, f) != 22) break;
        memcpy(&k.id, b, 4); memcpy(&k.x, b + 4, 12); memcpy(&k.dib, b + 16, 4); k.activa = b[20]; k.tipo = b[21];
        int n = fgetc(f); k.nombre.resize(n); if (n && fread(&k.nombre[0], 1, n, f) != (size_t)n) break;
        int g = fgetc(f); for (int j = 0; j < g; j++) { int l = fgetc(f); std::string q(l, 0); if (l && fread(&q[0], 1, l, f) != (size_t)l) break; k.grupos.push_back(q); }
        cosas.push_back(k);
    }
    fclose(f); uint64_t t1 = us();
    capas.resize(c[1]); oculto.resize(c[1]); opac.assign(c[1], 1); tinte.assign(c[1], {1, 1, 1}); fijo.assign(c[1], 0); fijoPos.assign(c[1], V2{960, 540});
    for (uint32_t i = 0; i < c[1]; i++) { capas[i] = (obs[i].plano >> 8) & 255; oculto[i] = (obs[i].plano >> 16) & 1; obs[i].plano &= 1; }   // escena.py: capa en el byte 2, inactivo en el bit 16
    ve.clear(); entera.clear(); opaca.clear(); lim.clear(); celdas.clear(); lejanos.clear(); cerca.clear(); marca.assign(c[1], 0); sello = 0;
    for (uint32_t i = 0; i < c[1]; i++) {
        Ob& o = obs[i]; entera.push_back(teje(o, 0, 0, 1, 1));
        if (o.a1 > o.a0) opaca.push_back(teje(o, o.a0, o.b0, o.a1, o.b1)); else opaca.push_back({0, 0, 0});
        float x0 = 1e9, y0 = 1e9, x1 = -1e9, y1 = -1e9;
        for (int k = 0; k < 4; k++) { x0 = std::min(x0, o.e[k * 2]); x1 = std::max(x1, o.e[k * 2]); y0 = std::min(y0, o.e[k * 2 + 1]); y1 = std::max(y1, o.e[k * 2 + 1]); }
        Rect q{(int)(o.x + x0) - 1, (int)(o.y + y0) - 1, (int)(x1 - x0) + 2, (int)(y1 - y0) + 2}; lim.push_back(q);
        if (o.par != 1) lejanos.push_back(i);
        else for (int a = Mapa::piso(q.x, 1024); a <= Mapa::piso(q.x + q.w, 1024); a++) for (int b = Mapa::piso(q.y, 1024); b <= Mapa::piso(q.y + q.h, 1024); b++) celdas[cel(a, b)].push_back(i);
        // las 4 luces que mas le afectan, para el modo por pixel
        float m[3]; mundo(o, (x0 + x1) / 2, (y0 + y1) / 2, m); float rad = hypotf(x1 - x0, y1 - y0) / 2; std::vector<std::pair<float, int>> s;
        for (size_t l = 0; l < luces.size() && o.mat[1] > 0; l++) {
            auto& L = luces[l]; float A = L.x - m[0], B = L.y - m[1], C = L.z - m[2], d = std::max(0.f, sqrtf(A * A + B * B + C * C) - rad) / L.r + 1, k = 1 / (d * d), mx = std::max(L.c[0], std::max(L.c[1], L.c[2]));
            if (k * mx > .005f && k > .005f) s.push_back({-k * mx, (int)l});
        }
        std::sort(s.begin(), s.end()); Cuatro w{-1, -1, -1, -1}; for (size_t k = 0; k < 4 && k < s.size(); k++) w[k] = s[k].second;
        std::sort(w.begin(), w.end(), std::greater<int8_t>()); cerca.push_back(w);
    }
    nota("%s: %u objetos, %u luces, %u vertices, %.1f MB de texturas; leer %.1f s, preparar %.1f s\n", n, (unsigned)c[1], (unsigned)c[2], (unsigned)ve.size(), mb, (t1 - t0) / 1e6, (us() - t1) / 1e6);
    return true;
}

// un objeto que se mueve o cambia de tamano deja la rejilla y se comprueba siempre (si no, desaparece al salir de su celda)
static std::vector<uint8_t> suelto;
static std::unordered_map<int, V2> repite;      // WrapThing: segunda copia del objeto a un periodo de distancia (escenario.cpp)
static void sueltaCelda(int d) {
    if (suelto.size() != obs.size()) suelto.assign(obs.size(), 0); if (suelto[d]) return; suelto[d] = 1;
    if (obs[d].par != 1) return; for (auto& c : celdas) c.second.erase(std::remove(c.second.begin(), c.second.end(), d), c.second.end()); lejanos.push_back(d);
}
static float VW = 1920, VH = 1088;
static void (*capaMundo)(const std::function<float(float, float)>& z) = nullptr;      // las unidades, dentro de la escena: z(x, y del pie) da su profundidad
static void (*capaUI)() = nullptr;      // interfaz encima de todo (la pone juego.cpp)
static void vista(float w) { VW = w; VH = w * 544 / 960; }
static GLuint pS, pW, pP[5], pB, pC, pT; static GLint uL[5], uD, uU;
static GLuint fb[3], ft[3], rb; static int RW, RH; static GLuint bufV, bufI, bufF, bufP;
static GLuint juegos[2][2][3];
static void destino(int k, int w, int h, bool prof) {
    glGenTextures(1, &ft[k]); glBindTexture(GL_TEXTURE_2D, ft[k]); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glGenFramebuffers(1, &fb[k]); glBindFramebuffer(GL_FRAMEBUFFER, fb[k]); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, ft[k], 0);
    if (prof) { glGenRenderbuffers(1, &rb); glBindRenderbuffer(GL_RENDERBUFFER, rb); glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, w, h); glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, rb); }
    GLenum e = glCheckFramebufferStatus(GL_FRAMEBUFFER); if (e != GL_FRAMEBUFFER_COMPLETE) nota("destino %d incompleto: %x\n", k, e);
}
static bool RW_hecha = false;
static void resolucion(int w, int h) {
    int q = w == 960; if (RW_hecha) glFinish(); RW_hecha = true; RW = w; RH = h;      // la primera vez no hay nada que esperar (y Vita3K se queda parado si aun no se ha dibujado)
    if (!juegos[q][0][0]) { destino(0, w, h, true); destino(1, w / 4, h / 4, false); destino(2, w / 4, h / 4, false); memcpy(juegos[q][0], fb, sizeof fb); memcpy(juegos[q][1], ft, sizeof ft); }
    memcpy(fb, juegos[q][0], sizeof fb); memcpy(ft, juegos[q][1], sizeof ft);
}
static void pleno() {
    glBindBuffer(GL_ARRAY_BUFFER, bufF); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 20, (void*)0); glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 20, (void*)12);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}
enum { LUZ_PIXEL = 1, BLOOM = 2, OCULTA = 4, PERSONAJES = 8 };
struct Tiempos { double recoge = 0, malla = 0, envia = 0, total = 0; int n = 0, obj = 0, lotes = 0, vert = 0; };
static std::vector<int> vis; static std::vector<VS> sv; static std::vector<VP> spv; static std::vector<uint16_t> si; static std::vector<Lote> lot;

static void seis(int a, int b, int c, int d) { uint16_t m[6] = {(uint16_t)a, (uint16_t)b, (uint16_t)c, (uint16_t)b, (uint16_t)d, (uint16_t)c}; si.insert(si.end(), m, m + 6); }
static int cosaRoja = -1;      // el enemigo apuntado al planear Turn(): se dibuja en rojo
static std::vector<uint8_t> sinOscurecer;      // por obstaculo: los bloques de Proceso (con vida) siguen iluminados
static float escOscura = 0;      // Turn() planeando: el escenario casi a negro (visto en el original); las unidades y Red no pasan por aqui
static void pintaMalla(const Malla& k, const Ob& o, float cx, float cy, float z, size_t desde) {
    GLuint t = pag[o.pag]; uint32_t b = sv.size(); if (lot.size() == desde || lot.back().t != t) lot.push_back({t, (int)si.size(), 0, 0});
    size_t io = &o - &obs[0]; bool fj = fijo[io];
    float bx = fj ? fijoPos[io].x - 960 : (o.x - cx) / o.par, by = fj ? fijoPos[io].y - 540 : (o.y - cy) / o.par; const float ex = fj ? 1 / 960.f : 2 / VW, ey = fj ? 1 / 540.f : 2 / VH; const VE* p = &ve[k.ini]; int nv = (k.nx + 1) * (k.ny + 1);
    sv.resize(b + nv); VS* d = &sv[b];
    for (int i = 0; i < nv; i++) d[i] = {(bx + p[i].dx) * ex, (by + p[i].dy) * -ey, z, p[i].u, p[i].v, p[i].c};
    float a = opac[io]; if (a < 1) for (int i = 0; i < nv; i++) d[i].c = (d[i].c & 0xffffff) | (uint32_t)((d[i].c >> 24) * a) << 24;
    const auto& tn = tinte[io]; if (tn[0] < 1 || tn[1] < 1 || tn[2] < 1) for (int i = 0; i < nv; i++) { uint32_t c = d[i].c;   // SetRed/Green/Blue
        d[i].c = (c & 0xff000000) | (uint32_t)(((c >> 16) & 255) * tn[2]) << 16 | (uint32_t)(((c >> 8) & 255) * tn[1]) << 8 | (uint32_t)((c & 255) * tn[0]); }
    if (escOscura > 0 && !(io < sinOscurecer.size() && sinOscurecer[io])) { uint32_t f = (uint32_t)(256 * (1 - .82f * escOscura)); for (int i = 0; i < nv; i++) { uint32_t c = d[i].c; d[i].c = (c & 0xff000000) | ((((c >> 16) & 255) * f >> 8) << 16) | ((((c >> 8) & 255) * f >> 8) << 8) | ((c & 255) * f >> 8); } }
    for (int j = 0; j < k.ny; j++) for (int i = 0; i < k.nx; i++) { int q = b + j * (k.nx + 1) + i, r = q + k.nx + 1; seis(q, q + 1, r, r + 1); }
    lot.back().n = si.size() - lot.back().i0;
}
// un personaje dibujado entre el escenario (de momento solo Red): textura de video, centro de la imagen en (x, y + oy)
struct Pj { bool on = false; float x, y, alto, w, h, oy; GLuint tex; uint32_t c[4]; bool silueta = false; } red, fantasma;      // fantasma: Red planeando con Turn() (red se queda quieta)
static int silI0 = -1;      // primer indice del lote de la silueta, en este fotograma
static void pintaRed(const Pj& red, float cx, float cy, float z) {
    const float ex = 2 / VW, ey = 2 / VH; float bx = red.x - cx, by = red.y + red.oy - cy, a = red.w / 2, b = red.h / 2; uint32_t q = sv.size();
    sv.push_back({(bx - a) * ex, -(by - b) * ey, z, 0, 0, red.c[0]}); sv.push_back({(bx + a) * ex, -(by - b) * ey, z, 1, 0, red.c[1]});
    sv.push_back({(bx - a) * ex, -(by + b) * ey, z, 0, 1, red.c[2]}); sv.push_back({(bx + a) * ex, -(by + b) * ey, z, 1, 1, red.c[3]});
    lot.push_back({red.tex, (int)si.size(), 6, 0}); if (red.silueta) silI0 = (int)si.size(); seis(q, q + 1, q + 2, q + 3);
}
static void formatoS() {
    glUseProgram(pS); glBindBuffer(GL_ARRAY_BUFFER, bufV);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 24, (void*)0); glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 24, (void*)12); glVertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, 24, (void*)20);
}
static void envia(size_t a, size_t b) {      // el lote de la silueta va con su sombreador
    for (size_t i = a; i < b; i++) { const bool sil = lot[i].i0 == silI0; if (sil) { formatoS(); glUseProgram(pW); }
        glBindTexture(GL_TEXTURE_2D, lot[i].t); glDrawElements(GL_TRIANGLES, lot[i].n, GL_UNSIGNED_SHORT, (void*)(intptr_t)(lot[i].i0 * 2)); if (sil) formatoS(); }
}

static void dibuja(float cx, float cy, int modo, Tiempos& r) {
    uint64_t t0 = us(); Rect cam{(int)(cx - VW / 2), (int)(cy - VH / 2), (int)VW, (int)VH}; const float ex = 2 / VW, ey = 2 / VH;
    vis.clear(); sello++;
    for (int a = Mapa::piso(cam.x, 1024); a <= Mapa::piso(cam.x + cam.w, 1024); a++) for (int b = Mapa::piso(cam.y, 1024); b <= Mapa::piso(cam.y + cam.h, 1024); b++) {
        auto it = celdas.find(cel(a, b)); if (it == celdas.end()) continue;
        for (int i : it->second) if (marca[i] != sello) { marca[i] = sello; if (!oculto[i] && !fijo[i] && opac[i] > 0 && cam.toca(lim[i])) vis.push_back(i); }
    }
    for (int i : lejanos) { if (oculto[i] || fijo[i] || opac[i] <= 0) continue; Rect q = lim[i]; const Ob& o = obs[i]; q.x += (int)((o.x - cx) / o.par - (o.x - cx)); q.y += (int)((o.y - cy) / o.par - (o.y - cy)); bool toca = cam.toca(q); if (!toca && !repite.empty()) { auto it = repite.find(i); if (it != repite.end()) { q.x += (int)(it->second.x / o.par); q.y += (int)(it->second.y / o.par); toca = cam.toca(q); } } if (toca) vis.push_back(i); }
    if (puesto.empty()) std::sort(vis.begin(), vis.end()); else { static std::vector<std::pair<float, int>> po; po.clear(); for (int i : vis) po.push_back({ordenDe(i), i}); std::sort(po.begin(), po.end()); for (size_t k = 0; k < po.size(); k++) vis[k] = po[k].second; }      // el indice ya es el orden de dibujo
    for (int pj = 1; pj <= 2; pj++) {       // Red (-1) y su fantasma (-2) entran donde les toca: capa, luego altura (y del poligono), luego x
        const Pj& red = pj == 1 ? ::red : fantasma; if (!red.on) continue;
        auto antes = [&](int i) { if (i < 0) return true; int c = capas[i] == 3 ? -1 : capas[i]; if (c != redCapa || c != 6) return c < redCapa; const Ob& o = obs[i]; return o.pad < red.alto || (o.pad == red.alto && o.x <= red.x); };
        vis.insert(std::partition_point(vis.begin(), vis.end(), antes), -pj);
    }
    size_t nMundo = vis.size();
    for (size_t i = 0; i < fijo.size(); i++) if (fijo[i] && !oculto[i] && opac[i] > 0) vis.push_back(i);   // lo fijo a la pantalla, encima de todo
    uint64_t t1 = us();
    int n = vis.size(); sv.clear(); spv.clear(); si.clear(); silI0 = -1, lot.clear(); float dz = 1.8f / (n + 2);
    // lo opaco, de delante a detras: tapa lo que queda debajo
    if (modo & OCULTA) for (int k = n - 1; k >= 0; k--) if (vis[k] >= 0 && opac[vis[k]] >= 1 && opaca[vis[k]].nx && sv.size() < 30000) pintaMalla(opaca[vis[k]], obs[vis[k]], cx, cy, .9f - dz * (k + 1), 0);
    size_t corte = lot.size();
    if (modo & LUZ_PIXEL) {
        Cuatro act{-2, -2, -2, -2};
        for (int k = 0; k < n; k++) {
            int id = vis[k], b = spv.size(); if (id < 0) continue; const Ob& o = obs[id]; GLuint t = pag[o.pag];
            if (lot.size() == corte || lot.back().t != t || act != cerca[id]) { lot.push_back({t, (int)si.size(), 0, id}); act = cerca[id]; }
            float bx = (o.x - cx) / o.par, by = (o.y - cy) / o.par; uint32_t c = 0; for (int i = 0; i < 4; i++) c |= (uint32_t)(o.col[i] * 255) << (8 * i);
            for (int q = 0; q < 4; q++) {
                VP v; v.x = (bx + o.e[q * 2]) * ex; v.y = -(by + o.e[q * 2 + 1]) * ey; v.z = .9f - dz * (k + .5f); v.u = q & 1 ? o.u1 : o.u0; v.v = q & 2 ? o.v1 : o.v0; v.c = c;
                mundo(o, o.e[q * 2], o.e[q * 2 + 1], v.m); v.k[0] = o.mat[0]; v.k[1] = o.mat[1]; v.k[2] = o.mat[2]; v.k[3] = o.plano ? 0 : 1; spv.push_back(v);
            }
            seis(b, b + 1, b + 2, b + 3); lot.back().n += 6;
        }
    } else for (int k = 0; k < n && sv.size() < 64000; k++) { if (vis[k] < 0) pintaRed(vis[k] == -1 ? red : fantasma, cx, cy, .9f - dz * (k + .5f)); else { int i = vis[k]; float z = .9f - dz * (k + .5f); pintaMalla(entera[i], obs[i], cx, cy, z, corte); if (!repite.empty()) { auto it = repite.find(i); if (it != repite.end()) pintaMalla(entera[i], obs[i], cx - it->second.x, cy - it->second.y, z, corte); } } }
    size_t finEsc = lot.size();
    if (modo & PERSONAJES) for (int k = 0; k < 8; k++) {
        GLuint t; int w, h; if (!video_pon(k, &t, &w, &h)) continue;
        float x = ((k * 397) % 1300 - 650) / 960.f, y = ((k * 211) % 700 - 350) / 544.f, a = w * ex, b = h * ey; int q = sv.size();   // al 50 %: medio ancho = w
        sv.push_back({x - a, y + b, -.95f, 0, 0, 0xff808080}); sv.push_back({x + a, y + b, -.95f, 1, 0, 0xff808080}); sv.push_back({x - a, y - b, -.95f, 0, 1, 0xff808080}); sv.push_back({x + a, y - b, -.95f, 1, 1, 0xff808080});
        lot.push_back({t, (int)si.size(), 6, 0}); seis(q, q + 1, q + 2, q + 3);
    }
    uint64_t t2 = us();
    glBindFramebuffer(GL_FRAMEBUFFER, fb[0]); glViewport(0, 0, RW, RH); glEnable(GL_DEPTH_TEST); glDepthMask(GL_TRUE); glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, bufI); if (si.size()) glBufferData(GL_ELEMENT_ARRAY_BUFFER, si.size() * 2, si.data(), GL_DYNAMIC_DRAW);
    if (sv.size()) { glBindBuffer(GL_ARRAY_BUFFER, bufV); glBufferData(GL_ARRAY_BUFFER, sv.size() * 24, sv.data(), GL_DYNAMIC_DRAW); formatoS(); }
    if (modo & OCULTA) { glDepthFunc(GL_LESS); glDisable(GL_BLEND); envia(0, corte); glDepthMask(GL_FALSE); } else glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND); glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    if ((modo & LUZ_PIXEL) && spv.size()) {
        glBindBuffer(GL_ARRAY_BUFFER, bufP); glBufferData(GL_ARRAY_BUFFER, spv.size() * sizeof(VP), spv.data(), GL_DYNAMIC_DRAW); int antes = -1;
        glEnableVertexAttribArray(3); glEnableVertexAttribArray(4);
        static const int of[5] = {0, 12, 20, 24, 36}, nc[5] = {3, 2, 4, 3, 4};
        for (size_t i = corte; i < finEsc; i++) {
            auto& w = cerca[lot[i].o]; int nl = 0; float d[36]; memset(d, 0, sizeof d); memcpy(d, amb, 12);
            for (int k = 0; k < 4; k++) if (w[k] >= 0) { auto& L = luces[w[k]]; float* q = d + 4 + nl * 8; q[0] = L.x; q[1] = L.y; q[2] = L.z; q[3] = L.r; memcpy(q + 4, L.c, 12); nl++; }
            if (nl != antes) { glUseProgram(pP[nl]); antes = nl; for (int a = 0; a < 5; a++) glVertexAttribPointer(a, nc[a], a == 2 ? GL_UNSIGNED_BYTE : GL_FLOAT, a == 2, sizeof(VP), (void*)(intptr_t)of[a]); }
            glUniform4fv(uL[nl], 9, d); envia(i, i + 1);
        }
        glDisableVertexAttribArray(3); glDisableVertexAttribArray(4);
        if (sv.size()) formatoS();
    } else envia(corte, finEsc);
    if (capaMundo) { capaMundo([&](float x, float y) {      // mismo sitio que tendria Red con ese pie: tapan solo las partes opacas de lo que queda delante
            auto antes = [&](int i) { if (i < 0) return (i == -1 ? ::red : fantasma).alto <= y; int c = capas[i] == 3 ? -1 : capas[i]; if (c != 6) return c < 6; const Ob& o = obs[i]; return o.pad < y || (o.pad == y && o.x <= x); };
            size_t k = std::partition_point(vis.begin(), vis.begin() + nMundo, antes) - vis.begin(); return .9f - dz * (k + .5f); });
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, bufI); if (sv.size()) { glBindBuffer(GL_ARRAY_BUFFER, bufV); formatoS(); } glEnable(GL_BLEND); glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA); }
    glDisable(GL_DEPTH_TEST);
    envia(finEsc, lot.size());
    glDisable(GL_BLEND); glDisableVertexAttribArray(2); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    if (modo & BLOOM) {
        glUseProgram(pB); glViewport(0, 0, RW / 4, RH / 4);
        glBindFramebuffer(GL_FRAMEBUFFER, fb[1]); glBindTexture(GL_TEXTURE_2D, ft[0]); glUniform2f(uD, 2.f / RW * 1.5f, 0); glUniform1f(uU, std::min(bloomAj[0], .95f)); pleno();
        glBindFramebuffer(GL_FRAMEBUFFER, fb[2]); glBindTexture(GL_TEXTURE_2D, ft[1]); glUniform2f(uD, 0, 2.f / RH * 1.5f); glUniform1f(uU, 0); pleno();
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0); glViewport(0, 0, 960, 544);
    if (modo & BLOOM) { bool conR = pR && radial > .02f; glUseProgram(conR ? pR : pC); if (conR) glUniform1f(glGetUniformLocation(pR, "uRad"), std::min(.03f, .008f * radial)); glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, ft[0]); glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, ft[2]); }
    else { glUseProgram(pT); glBindTexture(GL_TEXTURE_2D, ft[0]); }
    { GLint pr; glGetIntegerv(GL_CURRENT_PROGRAM, &pr); glUniform4fv(glGetUniformLocation(pr, "uVelo"), 1, velo); glUniform4fv(glGetUniformLocation(pr, "uBri"), 1, brillo); if (modo & BLOOM) glUniform4fv(glGetUniformLocation(pr, "uBl"), 1, bloomAj + 1); }
    pleno(); glEnableVertexAttribArray(2);
    if (capaUI) capaUI();
    if (alCapturar) alCapturar(); uint64_t t3 = us(); vglSwapBuffers(GL_FALSE);
    r.recoge += t1 - t0; r.malla += t2 - t1; r.envia += t3 - t2; r.total += us() - t0; r.n++; r.obj += n; r.lotes += lot.size(); r.vert += sv.size() + spv.size();
}
#ifndef JUEGO
static std::vector<V2> camaras() {      // donde hay personajes y las 8 zonas con mas objetos
    std::vector<V2> c = unid; std::unordered_map<int, int> d; for (auto& o : obs) d[((int)(o.x / 960) + 1000) * 10000 + (int)(o.y / 540) + 1000]++;
    std::vector<std::pair<int, int>> o; for (auto& p : d) o.push_back({p.second, p.first}); std::sort(o.rbegin(), o.rend());
    for (size_t i = 0; i < 8 && i < o.size(); i++) c.push_back({(o[i].second / 10000 - 1000) * 960 + 480.f, (o[i].second % 10000 - 1000) * 540 + 270.f});
    return c;
}
static void compara(const char* nom, const std::vector<V2>& cams, int modo) {
    Tiempos s; double peor = 0; V2 donde{0, 0};
    for (auto& c : cams) {
        Tiempos z; for (int f = 0; f < 5; f++) dibuja(c.x, c.y, modo, z);
        glFinish(); Tiempos r; uint64_t t = us(); for (int f = 0; f < 20; f++) dibuja(c.x + f, c.y, modo, r);
        glFinish(); double m = (us() - t) / 20000.;
        s.recoge += r.recoge; s.malla += r.malla; s.envia += r.envia; s.n += r.n; s.obj += r.obj; s.lotes += r.lotes; s.vert += r.vert; s.total += m; if (m > peor) { peor = m; donde = c; }
    }
    double k = s.n * 1000.;
    nota("  %s: %.2f ms, peor sitio %.2f (%.0f,%.0f) | CPU: recoger %.2f, malla %.2f, enviar %.2f | %d objetos, %d lotes, %d vertices\n", nom, s.total / cams.size(), peor, donde.x, donde.y, s.recoge / k, s.malla / k, s.envia / k, s.obj / s.n, s.lotes / s.n, s.vert / s.n);
    GLenum e = glGetError(); if (e) nota("  error GL %x\n", e);
}
int main() {
    nota("--- prueba nueva ---\n");
    vglSetupRenderTargetScenesNum(1, 4);
    vglInitExtended(0, 960, 544, 16 * 1024 * 1024, SCE_GXM_MULTISAMPLE_NONE); vglWaitVblankStart(GL_FALSE);
    scePowerSetArmClockFrequency(444); scePowerSetBusClockFrequency(222); scePowerSetGpuClockFrequency(222); scePowerSetGpuXbarClockFrequency(166);
    memoria("al empezar");
    pS = programa(vsS, fsS); pW = programa(vsS, fsW); for (int i = 0; i < 5; i++) { pP[i] = programaLuz(i); uL[i] = glGetUniformLocation(pP[i], "uL"); }
    pB = programa(vsB, fsB); uD = glGetUniformLocation(pB, "uD"); uU = glGetUniformLocation(pB, "uU"); pC = programa(vsC, fsC); pT = programa(vsC, fsT);
    static const float q[20] = {-1, 1, 0, 0, 1, 1, 1, 0, 1, 1, -1, -1, 0, 0, 0, 1, -1, 0, 1, 0};
    glGenBuffers(1, &bufV); glGenBuffers(1, &bufI); glGenBuffers(1, &bufP); glGenBuffers(1, &bufF); glBindBuffer(GL_ARRAY_BUFFER, bufF); glBufferData(GL_ARRAY_BUFFER, sizeof q, q, GL_STATIC_DRAW);
    for (int i = 0; i < 3; i++) glEnableVertexAttribArray(i);
    glDisable(GL_CULL_FACE); resolucion(720, 408);
    nota("programas listos\n"); memoria("con programas");
    static const char* mapas[] = {"Canals01"}; std::vector<V2> cams;
    for (const char* nom : mapas) {
        if (!carga(nom)) { nota("fallo\n"); sceKernelExitProcess(0); }
        cams = camaras();
        for (int k = 0; k < 4; k++) {
            resolucion(k & 1 ? 720 : 960, k & 1 ? 408 : 544); vista(k & 2 ? 1440 : 1920); nota(" %dx%d, se ven %.0fx%.0f\n", RW, RH, VW, VH);
            compara("luz precalculada", cams, 0);
            compara("luz precalculada + tapado", cams, OCULTA);
            compara("luz precalculada + tapado + bloom", cams, OCULTA | BLOOM);
        }
    }
    // ---- todo a la vez, con el ultimo mapa ----
    memoria("con la escena");
    Mapa* m = new Mapa; bool okM = m->carga(DIR "mapas6/Canals01.bin"), okV = video_inicia(8), okG = guion_inicia("Fairview01"), okA = audio_inicia();
    nota("caminos %d, video %d, guiones %d, audio %d\n", okM, okV, okG, okA); memoria("con todo");
    for (int k = 0; k < 4; k++) for (int c = 1; c < 3; c++) {
        resolucion(k & 1 ? 720 : 960, k & 1 ? 408 : 544); vista(k & 2 ? 1440 : 1920); int modo = OCULTA | (c > 1 ? 0 : BLOOM) | PERSONAJES;
        Tiempos r; double tG = 0, tC = 0, tV = 0, tE = 0, peorG = 0, peor = 0; int largos = 0, muy = 0; unsigned c0, c1; audio_informe(&c0);
        uint64_t ini = us(), antes = ini; const int F = 1200; srand(3);
        for (int f = 0; f < F; f++) {
            V2 s = cams[(f / 50) % cams.size()]; float w = (f % 50) * 4.f, cx = s.x + w, cy = s.y + w * .5f;    // recorre los sitios moviendo la camara
            uint64_t t = us(); guion_paso(f % 6 == 0); double g = us() - t; tG += g; peorG = std::max(peorG, g);
            t = us(); if (okV) video_paso(); tV += us() - t;
            dibuja(cx, cy, modo, r);
            t = us(); if (okV) video_espera(); tE += us() - t;
            t = us(); double d = (t - antes) / 1000.; antes = t; if (f > 5) { peor = std::max(peor, d); if (d > 16.67) largos++; if (d > 33.3) muy++; }
        }
        audio_informe(&c1); double n = F * 1000.;
        nota("TODO a %dx%d, vista %.0f, %s: %.2f ms por fotograma, peor %.1f; %d de %d pasan de 16,7 y %d de 33 | CPU: guiones %.2f (peor %.1f), caminos %.2f, video %.2f + espera %.2f, recoger %.2f, malla %.2f, enviar %.2f | audio: %u cortes\n", RW, RH, VW, c > 1 ? "sin bloom" : "con bloom",
             (antes - ini) / n, peor, largos, F, muy, tG / n, peorG / 1000, tC / n, tV / n, tE / n, r.recoge / n, r.malla / n, r.envia / n, c1 - c0);
    }
    memoria("al final"); nota("errores de guion %d\nfin de medidas\n", guion_errores());
    // para verlo y capturarlo: 4 vistas de 12 s, con vsync: {sitio}, resolucion, vista, modo
    vglWaitVblankStart(GL_TRUE);
    for (int s = 0; s < 4; s++) {
        V2 c = s < 3 ? V2{6800, 5400} : cams[1]; resolucion(s == 2 ? 720 : 960, s == 2 ? 408 : 544); vista(s ? 1440 : 1920); Tiempos r;
        for (int f = 0; f < 720; f++) { if (okV) video_paso(); dibuja(c.x, c.y, OCULTA | BLOOM | (s == 3 ? PERSONAJES : 0), r); if (okV) video_espera(); }
        nota("vista %d vista\n", s);
    }
    nota("fin\n"); sceKernelExitProcess(0); return 0;
}
#endif
