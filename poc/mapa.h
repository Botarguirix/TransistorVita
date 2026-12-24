// Base del port: plataforma (Vita o PC), tipos sencillos y los obstaculos del mapa. Codigo propio.
// Lee el archivo de choques que escribe mapas.py (desde la copia del usuario): 'TRM1', y en este orden
//   n1 registros de dibujo (84 bytes cada uno; aqui no se usan: el dibujo va por escena.bin),
//   n2 poligonos (cantidad de puntos + puntos x,y), n3 unidades (x, y, id).
// Los poligonos se reparten en una rejilla de cubos para preguntar rapido "que obstaculos hay cerca de este rectangulo".
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <stdarg.h>
#include <math.h>
#include <vector>
#include <unordered_map>
#include <unordered_set>
#include <algorithm>
#ifdef __vita__
#include <vitaGL.h>
#include <psp2/power.h>
#include <psp2/kernel/processmgr.h>
// vita-elf-create se cae si al final del codigo no queda hueco para su informacion del modulo; esto lo corre de sitio
extern const char relleno[4160]; __attribute__((used)) const char relleno[4160] = {1};
#define DIR "ux0:data/transistor_poc/"
static uint64_t us() { return sceKernelGetProcessTimeWide(); }
#else
#include "vitapc.h"
#define DIR "datos/"
static uint64_t us() { return std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
#endif

struct V2 { float x, y; };
struct Rect { int x, y, w, h;
    bool toca(const Rect& o) const { return o.x < x + w && x < o.x + o.w && o.y < y + h && y < o.y + o.h; } };

struct Mapa {
    struct Eje { V2 e; float a0, a1, b0, b1; };      // eje separador: normal, intervalo de Red (relativo a su sitio) y del poligono
    struct Poli { std::vector<V2> p; V2 c; Rect b; std::vector<Eje> ejes; };      // puntos, centro (media de los puntos), caja y ejes (choque.h los calcula una vez: el choque se mira miles de veces por fotograma)
    std::vector<Poli> polis; std::vector<V2> unidades;

    // division entera hacia abajo (tambien con negativos): en que cubo cae una coordenada
    static int piso(int a, int b) { return a >= 0 ? a / b : -((-a + b - 1) / b); }

    static const int CUBO = 256;
    std::unordered_map<int64_t, std::vector<int>> cubos; std::vector<int> visto; int vuelta = 0;
    static int64_t clave(int i, int j) { return ((int64_t)i << 32) ^ (uint32_t)j; }

    bool carga(const char* ruta) {
        FILE* f = fopen(ruta, "rb"); if (!f) return false;
        char tag[4]; uint32_t n[4];
        if (fread(tag, 1, 4, f) != 4 || memcmp(tag, "TRM1", 4) || fread(n, 4, 4, f) != 4) { fclose(f); return false; }
        fseek(f, 84L * n[0], SEEK_CUR);
        for (uint32_t i = 0; i < n[1]; i++) {
            uint32_t k; if (fread(&k, 4, 1, f) != 1 || k == 0) break;
            Poli q; q.p.resize(k); if (fread(q.p.data(), sizeof(V2), k, f) != k) break;
            float x0 = q.p[0].x, y0 = q.p[0].y, x1 = x0, y1 = y0, sx = 0, sy = 0;
            for (const V2& v : q.p) { x0 = std::min(x0, v.x); x1 = std::max(x1, v.x); y0 = std::min(y0, v.y); y1 = std::max(y1, v.y); sx += v.x; sy += v.y; }
            q.c = {sx / k, sy / k}; q.b = {(int)floorf(x0), (int)floorf(y0), (int)ceilf(x1 - x0) + 1, (int)ceilf(y1 - y0) + 1};
            polis.push_back(q);
        }
        for (uint32_t i = 0; i < n[2]; i++) { float v[2]; uint32_t id; if (fread(v, 4, 2, f) != 2 || fread(&id, 4, 1, f) != 1) break; unidades.push_back({v[0], v[1]}); }
        fclose(f);
        for (int id = 0; id < (int)polis.size(); id++) { const Rect& b = polis[id].b;
            for (int i = piso(b.x, CUBO); i <= piso(b.x + b.w, CUBO); i++) for (int j = piso(b.y, CUBO); j <= piso(b.y + b.h, CUBO); j++) cubos[clave(i, j)].push_back(id); }
        visto.assign(polis.size(), 0);
        return true;
    }
    // un poligono que se mueve (ascensores): cambia de cubos solo cuando hace falta
    void mueveP(int id, float dx, float dy) {
        Poli& q = polis[id]; float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f; Rect a = q.b;
        for (V2& v : q.p) { v.x += dx; v.y += dy; x0 = std::min(x0, v.x); x1 = std::max(x1, v.x); y0 = std::min(y0, v.y); y1 = std::max(y1, v.y); }
        q.c.x += dx; q.c.y += dy; q.ejes.clear(); q.b = {(int)floorf(x0), (int)floorf(y0), (int)ceilf(x1 - x0) + 1, (int)ceilf(y1 - y0) + 1}; const Rect& b = q.b;
        if (piso(a.x, CUBO) == piso(b.x, CUBO) && piso(a.y, CUBO) == piso(b.y, CUBO) && piso(a.x + a.w, CUBO) == piso(b.x + b.w, CUBO) && piso(a.y + a.h, CUBO) == piso(b.y + b.h, CUBO)) return;
        for (int i = piso(a.x, CUBO); i <= piso(a.x + a.w, CUBO); i++) for (int j = piso(a.y, CUBO); j <= piso(a.y + a.h, CUBO); j++) { auto& c = cubos[clave(i, j)]; c.erase(std::remove(c.begin(), c.end(), id), c.end()); }
        for (int i = piso(b.x, CUBO); i <= piso(b.x + b.w, CUBO); i++) for (int j = piso(b.y, CUBO); j <= piso(b.y + b.h, CUBO); j++) cubos[clave(i, j)].push_back(id);
    }
    // llama f(id) una vez por cada poligono cuya caja toca r
    template <class F> void cerca(const Rect& r, F f) {
        vuelta++;
        for (int i = piso(r.x, CUBO); i <= piso(r.x + r.w, CUBO); i++) for (int j = piso(r.y, CUBO); j <= piso(r.y + r.h, CUBO); j++) {
            auto it = cubos.find(clave(i, j)); if (it == cubos.end()) continue;
            for (int id : it->second) { if (visto[id] == vuelta) continue; visto[id] = vuelta; if (polis[id].b.toca(r)) f(id); }
        }
    }
};
